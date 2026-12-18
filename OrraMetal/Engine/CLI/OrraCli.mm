// ============================================================================
// OrraCli.mm — Unified Pure C++20 / Objective-C++ Native `orra` Engine CLI
//
// Dispatches all 15 native OrraMetal Engine subsystems directly in-process:
//   1.  lint          -> engine::core::governance::EngineGovernance::runLint
//   2.  mirror / boundaries -> EngineGovernance::auditMirrorAndBoundaries
//   3.  schema        -> EngineGovernance::{verifySchemas,generateSchemas}
//   4.  index         -> EngineGovernance::generateEngineIndex
//   5.  explain       -> EngineGovernance::explainQuery
//   6.  scaffold      -> EngineGovernance::scaffoldModule
//   7.  doctor        -> EngineGovernance::runDoctor
//   8.  presets       -> engine::core::presets::PresetCatalogEngine
//   9.  shader        -> engine::shaders::{OrraCanonicalShaderLibrary,
//                        OrraMaterialComposer,OrraShaderChecker,
//                        OrraShaderExchange,OrraShaderIR}
//   10. graph         -> engine::graph::{GraphAuthoringService,GraphCompiler,
//                        GraphInterpreter} (+ JSON-line `serve` / `once`)
//   11. htn           -> engine::ai::htn::{HtnCompiler,HtnDomainEvaluator}
//   12. cook / validate / resources -> engine::cooker::{cookDirectory,
//                        CookCanaryValidator,StaticResourceCompiler}
//   13. lock / provenance / bind / package -> engine::build::{MachineLock,
//                        ProvenanceGuard,BindingBuilder,AtomicPackager}
//   14. bridge        -> engine::bridge::{DccBridgeEngine,DccLiveSyncClient}
//   15. capture + test -> engine::diagnostics::capture::CaptureSessionController,
//                        MotionAndContactAuditor, CaptureProofVerifier,
//                        LightSurveyReader, ProceduralSurfaceBaker,
//                        engine::testing::{OrraTestRunner,ContractSuiteLibrary}
//
// 100% Engine-generic: zero game/project-layer references, zero external libs.
// Compiles cleanly under -std=c++20 -O2 -Wall -Wextra -Werror -fobjc-arc.
// ============================================================================

#include "Engine/CLI/OrraCli.h"

#include "Engine/AI/HTN/HtnCompiler.hpp"
#include "Engine/Bridge/DccBridgeEngine.hpp"
#include "Engine/Build/BuildProvenanceAndPackager.hpp"
#include "Engine/Build/DeterministicResourceBroker.hpp"
#include "Engine/Build/MachineLock.hpp"
#include "Engine/Cooker/AssetCookerFrontends.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Diagnostics/EngineGovernance.hpp"
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.hpp"
#include "Engine/Core/PresetCatalogEngine.hpp"
#include "Engine/Diagnostics/CaptureAndPlateStudio.hpp"
#include "Engine/Diagnostics/CaptureProofAndVisualRegression.hpp"
#include "Engine/Graph/GraphAuthoringService.hpp"
#include "Engine/Import/StandardAssetImporters.hpp"
#include "Engine/Lighting/LightSurveyReader.hpp"
#include "Engine/Materials/MaterialGraphCompiler.hpp"
#include "Engine/Procedural/ProceduralSurfaceBakes.hpp"
#include "Engine/Scripting/OrraScriptCompiler.hpp"
#include "Engine/Shaders/OrraCanonicalShaderLibrary.hpp"
#include "Engine/Shaders/OrraMaterialComposer.hpp"
#include "Engine/Shaders/OrraShaderChecker.hpp"
#include "Engine/Shaders/OrraShaderExchange.hpp"
#include "Engine/Shaders/OrraShaderIR.hpp"
#include "Engine/Testing/OrraTestRunner.hpp"
#include "Engine/UI/FontAndTextEngine.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <locale>
#include <optional>
#include <set>
#include <spawn.h>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

extern char** environ;

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::cli {

namespace cli_detail {

// Application data resolves from the selected workspace, including --root.
// Do not export it through ORRA_CONFIG_OVERRIDES. Child tools and the game
// have their own registries, and a session override must remain last.
inline engine::core::ConfigRegistry cliRegistry( const std::filesystem::path& root ) {
	const char* application = std::getenv( "ORRA_CLI_APPLICATION_OVERRIDES" );
	return engine::core::ConfigRegistry( root, nullptr, application ? application : "" );
}

// ============================================================================
// Strict RFC 8259 JSON Builder & Safe File / Parsing Utilities
// ============================================================================

class JsonBuilder {
	std::string out_{};

public:
	JsonBuilder() { out_.reserve( 512u ); }

	void raw( std::string_view s ) { out_.append( s ); }
	void ch( char c ) { out_.push_back( c ); }

	void str( std::string_view s ) { engine::core::detail::appendJsonEscapedString( out_, s ); }

	void key( std::string_view k ) {
		str( k );
		out_.push_back( ':' );
	}

	void boolean( bool b ) { out_.append( b ? "true" : "false" ); }
	void nullVal() { out_.append( "null" ); }
	void u64( uint64_t v ) { out_.append( std::to_string( v ) ); }
	void i64( int64_t v ) { out_.append( std::to_string( v ) ); }

	void num( double v ) {
		if ( !std::isfinite( v ) ) {
			out_.append( "null" );
			return;
		}
		if ( v == 0.0 ) {
			out_.append( "0" );
			return;
		}
		std::ostringstream oss;
		oss.imbue( std::locale::classic() );
		oss << std::setprecision( 12 ) << v;
		out_.append( oss.str() );
	}

	void strArray( const std::vector<std::string>& items ) {
		out_.push_back( '[' );
		for ( size_t i = 0u; i < items.size(); ++i ) {
			if ( i > 0u ) {
				out_.push_back( ',' );
			}
			str( items[i] );
		}
		out_.push_back( ']' );
	}

	[[nodiscard]] std::string take() { return std::move( out_ ); }
};

[[nodiscard]] inline std::string toLowerAscii( std::string_view s ) {
	std::string out;
	out.reserve( s.size() );
	for ( const unsigned char c : s ) {
		out.push_back( static_cast<char>( std::tolower( c ) ) );
	}
	return out;
}

[[nodiscard]] inline bool parseUint32Strict( std::string_view s, uint32_t& out ) noexcept {
	if ( s.empty() ) {
		return false;
	}
	uint32_t v = 0u;
	const auto [ptr, ec] = std::from_chars( s.data(), s.data() + s.size(), v );
	if ( ec != std::errc{} || ptr != s.data() + s.size() ) {
		return false;
	}
	out = v;
	return true;
}

[[nodiscard]] inline bool parseUint64Strict( std::string_view s, uint64_t& out ) noexcept {
	if ( s.empty() ) {
		return false;
	}
	uint64_t v = 0u;
	const auto [ptr, ec] = std::from_chars( s.data(), s.data() + s.size(), v );
	if ( ec != std::errc{} || ptr != s.data() + s.size() ) {
		return false;
	}
	out = v;
	return true;
}

[[nodiscard]] inline bool parseDoubleStrict( std::string_view s, double& out ) {
	if ( s.empty() ) {
		return false;
	}
	std::string copy( s );
	char* endPtr = nullptr;
	const double v = std::strtod( copy.c_str(), &endPtr );
	if ( endPtr == nullptr || *endPtr != '\0' || !std::isfinite( v ) ) {
		return false;
	}
	out = v;
	return true;
}

[[nodiscard]] inline bool readTextFile( const std::filesystem::path& path, std::string& outText,
										std::string& outError ) {
	std::error_code ec;
	if ( !std::filesystem::exists( path, ec ) || !std::filesystem::is_regular_file( path, ec ) ) {
		outError = "file does not exist or is not a regular file: " + path.string();
		return false;
	}
	std::ifstream ifs( path, std::ios::binary );
	if ( !ifs ) {
		outError = "failed to open file for reading: " + path.string();
		return false;
	}
	std::ostringstream ss;
	ss << ifs.rdbuf();
	if ( ifs.bad() ) {
		outError = "I/O error reading file: " + path.string();
		return false;
	}
	outText = std::move( ss ).str();
	return true;
}

[[nodiscard]] inline bool readBinaryFile( const std::filesystem::path& path, std::vector<uint8_t>& outBytes,
										  std::string& outError ) {
	std::error_code ec;
	if ( !std::filesystem::exists( path, ec ) || !std::filesystem::is_regular_file( path, ec ) ) {
		outError = "file does not exist or is not a regular file: " + path.string();
		return false;
	}
	std::ifstream ifs( path, std::ios::binary | std::ios::ate );
	if ( !ifs ) {
		outError = "failed to open binary file: " + path.string();
		return false;
	}
	const std::streamsize sz = ifs.tellg();
	if ( sz < 0 ) {
		outError = "failed to determine file size: " + path.string();
		return false;
	}
	ifs.seekg( 0, std::ios::beg );
	outBytes.resize( static_cast<size_t>( sz ) );
	if ( sz > 0 && !ifs.read( reinterpret_cast<char*>( outBytes.data() ), sz ) ) {
		outError = "failed to read binary file bytes: " + path.string();
		return false;
	}
	return true;
}

[[nodiscard]] inline bool writeTextFile( const std::filesystem::path& path, std::string_view text,
										 std::string& outError ) {
	std::error_code ec;
	if ( path.has_parent_path() ) {
		std::filesystem::create_directories( path.parent_path(), ec );
	}
	std::ofstream ofs( path, std::ios::binary | std::ios::trunc );
	if ( !ofs ) {
		outError = "failed to open output file for writing: " + path.string();
		return false;
	}
	ofs.write( text.data(), static_cast<std::streamsize>( text.size() ) );
	ofs.flush();
	if ( !ofs ) {
		outError = "failed writing output file: " + path.string();
		return false;
	}
	return true;
}

[[nodiscard]] inline bool writeBinaryFile( const std::filesystem::path& path, std::span<const uint8_t> bytes,
										   std::string& outError ) {
	std::error_code ec;
	if ( path.has_parent_path() ) {
		std::filesystem::create_directories( path.parent_path(), ec );
	}
	std::ofstream ofs( path, std::ios::binary | std::ios::trunc );
	if ( !ofs ) {
		outError = "failed to open binary output file: " + path.string();
		return false;
	}
	if ( !bytes.empty() ) {
		ofs.write( reinterpret_cast<const char*>( bytes.data() ), static_cast<std::streamsize>( bytes.size() ) );
	}
	ofs.flush();
	if ( !ofs ) {
		outError = "failed writing binary output file: " + path.string();
		return false;
	}
	return true;
}

[[nodiscard]] inline size_t countLines( std::string_view text ) noexcept {
	if ( text.empty() ) {
		return 0u;
	}
	size_t lines = 1u;
	for ( const char c : text ) {
		if ( c == '\n' ) {
			++lines;
		}
	}
	return lines;
}

[[nodiscard]] inline bool hasHelpFlag( const std::vector<std::string>& args ) noexcept {
	for ( const auto& a : args ) {
		if ( a == "--help" || a == "-h" ) {
			return true;
		}
	}
	return false;
}

inline int emitError( const CliDispatchContext& ctx, std::ostream& out, std::ostream& err, int exitCode,
					  std::string_view command, std::string_view message ) {
	if ( ctx.jsonOutput ) {
		JsonBuilder j;
		j.ch( '{' );
		j.key( "schema_version" );
		j.u64( kOrraCliSchemaVersion );
		j.ch( ',' );
		j.key( "ok" );
		j.boolean( false );
		j.ch( ',' );
		j.key( "command" );
		j.str( command );
		j.ch( ',' );
		j.key( "exit_code" );
		j.i64( exitCode );
		j.ch( ',' );
		j.key( "error" );
		j.str( message );
		j.ch( '}' );
		out << j.take() << '\n';
	}
	err << "orra " << command << ": error: " << message << '\n';
	return exitCode;
}

inline void resolveWorkspaceRoots( const std::filesystem::path& explicitRoot, std::filesystem::path& outRepoRoot,
								   std::filesystem::path& outOrraRoot ) {
	std::error_code ec;
	if ( !explicitRoot.empty() ) {
		const std::filesystem::path cand = std::filesystem::weakly_canonical( explicitRoot, ec );
		const std::filesystem::path base = ec ? explicitRoot : cand;
		if ( std::filesystem::is_directory( base / "Engine" / "Config", ec ) ) {
			outOrraRoot = base;
			outRepoRoot = base.has_parent_path() ? base.parent_path() : base;
			return;
		}
		if ( std::filesystem::is_directory( base / "OrraMetal" / "Engine" / "Config", ec ) ) {
			outRepoRoot = base;
			outOrraRoot = base / "OrraMetal";
			return;
		}
		outOrraRoot = engine::core::detail::discoverConfigRoot( base );
		outRepoRoot = ( outOrraRoot.filename() == "OrraMetal" && outOrraRoot.has_parent_path() )
						  ? outOrraRoot.parent_path()
						  : base;
		return;
	}

	outOrraRoot = engine::core::detail::discoverConfigRoot( {} );
	if ( outOrraRoot.filename() == "OrraMetal" && outOrraRoot.has_parent_path() ) {
		outRepoRoot = outOrraRoot.parent_path();
	} else {
		outRepoRoot = outOrraRoot;
	}
}

// ============================================================================
// Global Help & Version
// ============================================================================

inline int emitVersion( const CliDispatchContext& ctx, std::ostream& out ) {
	if ( ctx.jsonOutput ) {
		JsonBuilder j;
		j.ch( '{' );
		j.key( "schema_version" );
		j.u64( kOrraCliSchemaVersion );
		j.ch( ',' );
		j.key( "ok" );
		j.boolean( true );
		j.ch( ',' );
		j.key( "tool" );
		j.str( "orra" );
		j.ch( ',' );
		j.key( "version" );
		j.str( kOrraCliVersion );
		j.ch( ',' );
		j.key( "subcommand_groups" );
		j.u64( kOrraCliSubcommandGroupCount );
		j.ch( ',' );
		j.key( "orra_root" );
		j.str( ctx.orraRoot.string() );
		j.ch( ',' );
		j.key( "default_output_format" );
		j.str( ctx.config.defaultOutputFormat );
		j.ch( '}' );
		out << j.take() << '\n';
	} else {
		out << "orra " << kOrraCliVersion << " (native C++20/Metal 3.1 engine CLI, "
			<< kOrraCliSubcommandGroupCount << " native subsystem groups)\n";
	}
	return 0;
}

inline int emitTopLevelHelp( const CliDispatchContext& ctx, std::ostream& out ) {
	static constexpr std::array<std::pair<std::string_view, std::string_view>, 15> kGroups = { {
		{ "lint", "Pre-flight C++/MSL/JSON/Markdown linter (EngineGovernance::runLint)" },
		{ "mirror|boundaries", "Config mirror & domain isolation auditor (auditMirrorAndBoundaries)" },
		{ "schema", "JSON Schema Draft 2020-12 verifier & generator (verify|generate)" },
		{ "index", "Machine-readable engine capability index builder (generateEngineIndex)" },
		{ "explain", "Semantic explainer for error codes, configs & presets (explainQuery)" },
		{ "scaffold", "Engine module & mirrored config scaffolder (scaffoldModule)" },
		{ "doctor|adoption", "Workspace/catalog health check & Core vs Frontier module adoption auditor" },
		{ "presets", "Preset catalog tool (list|search|inspect|validate|stack|diff|compose|stats)" },
		{ "shader|material-compile",
		  "Native shader engine & layered BSDF material graph compiler (shader|material-compile)" },
		{ "graph|script-compile",
		  "Node graph compiler/interpreter/service & OrraScript compiler (graph|script-compile)" },
		{ "htn", "Decima HTN AOT compiler & evaluator (compile|check|eval)" },
		{ "cook|validate|resources|import",
		  "Asset cooker, 18-canary validator, ORR1 compiler & glTF/USD/FBX/Alembic importer" },
		{ "lock|provenance|bind|package", "Machine lock, provenance guard, binding builder & atomic packager" },
		{ "bridge", "DCC bridge & live-sync (import|cook|check-osl|live-sync|install)" },
		{ "capture|test|font-inspect",
		  "Capture/plate/proof/survey/bake studio, native test runner & SFNT/OpenType font inspector" },
	} };

	if ( ctx.jsonOutput ) {
		JsonBuilder j;
		j.ch( '{' );
		j.key( "schema_version" );
		j.u64( kOrraCliSchemaVersion );
		j.ch( ',' );
		j.key( "ok" );
		j.boolean( true );
		j.ch( ',' );
		j.key( "tool" );
		j.str( "orra" );
		j.ch( ',' );
		j.key( "version" );
		j.str( kOrraCliVersion );
		j.ch( ',' );
		j.key( "commands" );
		j.ch( '[' );
		for ( size_t i = 0u; i < kGroups.size(); ++i ) {
			if ( i > 0u ) {
				j.ch( ',' );
			}
			j.ch( '{' );
			j.key( "name" );
			j.str( kGroups[i].first );
			j.ch( ',' );
			j.key( "summary" );
			j.str( kGroups[i].second );
			j.ch( '}' );
		}
		j.raw( "]}" );
		out << j.take() << '\n';
	} else {
		out << "orra " << kOrraCliVersion << " — Unified Native Engine CLI\n\n"
			<< "Usage:\n"
			<< "  orra [--root <path>] [--json] <command> [args...]\n"
			<< "  orra --version | --help\n\n"
			<< "Commands (15 native Engine subsystem groups):\n";
		for ( const auto& [name, summary] : kGroups ) {
			out << "  " << std::left << std::setw( 28 ) << name << summary << '\n';
		}
		out << "\nRun `orra <command> --help` for subcommand-specific options.\n";
	}
	return 0;
}

// ============================================================================
// 1..7: EngineGovernance Subcommands
//       (lint, mirror/boundaries, schema, index, explain, scaffold, doctor)
// ============================================================================

inline std::string spliceJsonMemberIntoObject( std::string_view jsonObj, std::string_view key,
											   std::string_view rawJsonValue ) {
	std::string out( jsonObj );
	while ( !out.empty() && std::isspace( static_cast<unsigned char>( out.back() ) ) ) {
		out.pop_back();
	}
	if ( out.empty() || out.back() != '}' ) {
		return out;
	}
	out.pop_back();
	while ( !out.empty() && std::isspace( static_cast<unsigned char>( out.back() ) ) ) {
		out.pop_back();
	}
	const bool needsComma = !out.empty() && out.back() != '{';
	if ( needsComma ) {
		out.push_back( ',' );
	}
	out.push_back( '\n' );
	out.append( "  " );
	engine::core::detail::appendJsonEscapedString( out, key );
	out.append( ": " );
	out.append( rawJsonValue );
	out.append( "\n}" );
	return out;
}

inline std::string formatDiagnosticsJsonArray( const std::vector<engine::core::governance::GovernanceDiagnostic>& diags ) {
	JsonBuilder j;
	j.ch( '[' );
	for ( size_t i = 0u; i < diags.size(); ++i ) {
		if ( i > 0u ) {
			j.ch( ',' );
		}
		j.raw( diags[i].toJson() );
	}
	j.ch( ']' );
	return j.take();
}

inline int cmdLint( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
					std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra lint [--rule <name>]... [--boundaries|--include-boundaries] [--config-drift] [--no-docs] [--no-mermaid] [paths...] [--json]\n";
		return 0;
	}
	engine::core::governance::LintOptions opts{};
	opts.workspaceRoot = ctx.orraRoot;
	for ( size_t i = 0u; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--rule" && i + 1u < args.size() ) {
			opts.enabledRuleNames.push_back( args[++i] );
		} else if ( a == "--boundaries" || a == "--include-boundaries" ) {
			opts.includeBoundaries = true;
		} else if ( a == "--config-drift" ) {
			opts.includeConfigDrift = true;
		} else if ( a == "--no-docs" ) {
			opts.includeDocLinksAndAnchors = false;
		} else if ( a == "--no-mermaid" ) {
			opts.includeMermaid = false;
		} else if ( !a.empty() && a[0] != '-' ) {
			opts.scanPaths.emplace_back( a );
		} else {
			return emitError( ctx, out, err, 2, "lint", "unknown or incomplete option: " + a );
		}
	}

	engine::core::governance::EngineGovernance gov( ctx.orraRoot );
	const auto rep = gov.runLint( opts );
	if ( ctx.jsonOutput ) {
		std::string payload = rep.reportJson;
		if ( payload.find( "\"diagnostics\"" ) == std::string::npos ) {
			payload = spliceJsonMemberIntoObject( payload, "diagnostics", formatDiagnosticsJsonArray( rep.diagnostics ) );
		}
		out << payload << ( payload.ends_with( '\n' ) ? "" : "\n" );
	} else {
		out << "lint: " << ( rep.ok() ? "PASS" : "FAIL" ) << " (errors=" << rep.counts.errors
			<< ", warnings=" << rep.counts.warnings << ")\n";
		for ( const auto& d : rep.diagnostics ) {
			out << "  [" << d.rule << "] " << d.file << ":" << d.line << " - " << d.message << '\n';
		}
	}
	return rep.ok() ? 0 : 1;
}

inline int cmdMirrorOrBoundaries( const CliDispatchContext& ctx, std::string_view invokedName,
								  const std::vector<std::string>& args, std::ostream& out, std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra " << invokedName
			<< " [--include-tests] [--mirror-only] [--boundaries-only] [--json]\n";
		return 0;
	}
	engine::core::governance::MirrorBoundaryOptions opts{};
	opts.workspaceRoot = ctx.orraRoot;
	opts.checkMirror = true;
	opts.checkBoundaries = true;
	if ( invokedName == "boundaries" ) {
		opts.checkMirror = false;
	}
	for ( size_t i = 0u; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--include-tests" ) {
			opts.includeTests = true;
		} else if ( a == "--mirror-only" ) {
			opts.checkMirror = true;
			opts.checkBoundaries = false;
		} else if ( a == "--boundaries-only" ) {
			opts.checkMirror = false;
			opts.checkBoundaries = true;
		} else if ( a == "--all" ) {
			opts.checkMirror = true;
			opts.checkBoundaries = true;
		} else {
			return emitError( ctx, out, err, 2, invokedName, "unknown option: " + a );
		}
	}

	engine::core::governance::EngineGovernance gov( ctx.orraRoot );
	const auto rep = gov.auditMirrorAndBoundaries( opts );
	if ( ctx.jsonOutput ) {
		out << rep.reportJson << ( rep.reportJson.ends_with( '\n' ) ? "" : "\n" );
	} else {
		out << invokedName << ": " << ( rep.ok() ? "PASS" : "FAIL" )
			<< " (mirror_violations=" << rep.mirrorViolations.size()
			<< ", boundary_violations=" << rep.boundaryViolations.size() << ")\n";
		for ( const auto& d : rep.mirrorViolations ) {
			out << "  [mirror:" << d.rule << "] " << d.file << ":" << d.line << " - " << d.message << '\n';
		}
		for ( const auto& d : rep.boundaryViolations ) {
			out << "  [boundary:" << d.rule << "] " << d.file << ":" << d.line << " - " << d.message << '\n';
		}
	}
	return rep.ok() ? 0 : 1;
}

inline int cmdSchema( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
					  std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra schema <verify|generate> [--out <dir>] [--filter <subpath>] [--dry-run] [--json]\n";
		return 0;
	}
	std::string action = "verify";
	std::filesystem::path outDir = ctx.repoRoot / "Saved" / "OrraMetal" / "Schemas";
	std::string filter;
	bool dryRun = false;

	size_t idx = 0u;
	if ( !args.empty() && !args[0].empty() && args[0][0] != '-' ) {
		action = args[0];
		idx = 1u;
	}
	for ( size_t i = idx; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--out" && i + 1u < args.size() ) {
			outDir = args[++i];
		} else if ( a == "--filter" && i + 1u < args.size() ) {
			filter = args[++i];
		} else if ( a == "--dry-run" ) {
			dryRun = true;
		} else {
			return emitError( ctx, out, err, 2, "schema", "unknown or incomplete option: " + a );
		}
	}

	engine::core::governance::EngineGovernance gov( ctx.orraRoot );
	if ( action == "verify" ) {
		const auto rep = gov.verifySchemas( ctx.orraRoot, filter );
		if ( ctx.jsonOutput ) {
			out << rep.reportJson << ( rep.reportJson.ends_with( '\n' ) ? "" : "\n" );
		} else {
			out << "schema verify: " << ( rep.ok() ? "PASS" : "FAIL" ) << " (errors=" << rep.counts.errors
				<< ", diagnostics=" << rep.diagnostics.size() << ")\n";
		}
		return rep.ok() ? 0 : 1;
	}
	if ( action == "generate" ) {
		const auto rep = gov.generateSchemas( outDir, ctx.orraRoot, filter, !dryRun );
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( rep.ok() );
			j.ch( ',' );
			j.key( "dry_run" );
			j.boolean( dryRun );
			j.ch( ',' );
			j.key( "out_dir" );
			j.str( rep.outDir.string() );
			j.ch( ',' );
			j.key( "manifest_path" );
			j.str( rep.manifestPath.string() );
			j.ch( ',' );
			j.key( "schemas_emitted" );
			j.u64( rep.schemasEmitted );
			j.ch( ',' );
			j.key( "cpp_bound_schemas" );
			j.u64( rep.cppBoundSchemas );
			j.ch( ',' );
			j.key( "inferred_fallback_schemas" );
			j.u64( rep.inferredFallbackSchemas );
			j.ch( ',' );
			j.key( "total_bounded_properties" );
			j.u64( rep.totalBoundedProperties );
			j.ch( ',' );
			j.key( "elapsed_ms" );
			j.num( rep.elapsedMs );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "schema generate: " << ( rep.ok() ? "PASS" : "FAIL" )
				<< " (emitted=" << rep.schemasEmitted << ", cpp_bound=" << rep.cppBoundSchemas
				<< ", inferred=" << rep.inferredFallbackSchemas << ")\n";
		}
		return rep.ok() ? 0 : 1;
	}
	return emitError( ctx, out, err, 2, "schema", "expected action 'verify' or 'generate', got: " + action );
}

inline int cmdIndex( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
					 std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra index [--out <file.json>] [--json]\n";
		return 0;
	}
	std::filesystem::path outPath;
	for ( size_t i = 0u; i < args.size(); ++i ) {
		if ( args[i] == "--out" && i + 1u < args.size() ) {
			outPath = args[++i];
		} else {
			return emitError( ctx, out, err, 2, "index", "unknown or incomplete option: " + args[i] );
		}
	}

	engine::core::governance::EngineGovernance gov( ctx.orraRoot );
	const auto rep = gov.generateEngineIndex( ctx.orraRoot, outPath );
	if ( ctx.jsonOutput ) {
		out << rep.indexJson << ( rep.indexJson.ends_with( '\n' ) ? "" : "\n" );
	} else {
		out << "index: " << ( rep.ok() ? "PASS" : "FAIL" ) << " (subsystems=" << rep.subsystems.size()
			<< ", studios=" << rep.studios.size() << ", bytes=" << rep.indexJson.size()
			<< ( rep.wroteFile ? ( ", wrote=" + rep.outputPath.string() ) : "" ) << ")\n";
	}
	return rep.ok() ? 0 : 1;
}

inline int cmdExplain( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
					   std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra explain <query> [--json]\n";
		return 0;
	}
	std::string query;
	for ( const auto& a : args ) {
		if ( !a.empty() && a[0] == '-' ) {
			return emitError( ctx, out, err, 2, "explain", "unknown option: " + a );
		}
		if ( !query.empty() ) {
			query.push_back( ' ' );
		}
		query.append( a );
	}
	if ( query.empty() ) {
		return emitError( ctx, out, err, 2, "explain", "missing required <query> argument" );
	}

	engine::core::governance::EngineGovernance gov( ctx.orraRoot );
	const auto rep = gov.explainQuery( query, ctx.orraRoot );
	if ( ctx.jsonOutput ) {
		out << rep.reportJson << ( rep.reportJson.ends_with( '\n' ) ? "" : "\n" );
	} else {
		out << "explain '" << rep.query << "': " << ( rep.ok ? "OK" : "NOT_FOUND" )
			<< " (error_matches=" << rep.errorMatches.size()
			<< ", config_matches=" << rep.configMatches.size() << ")\n";
	}
	return rep.ok ? 0 : 1;
}

inline int cmdScaffold( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
						std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra scaffold <ModulePath> [--metal|--gpu] [--bus] [--dry-run] [--force] [--json]\n";
		return 0;
	}
	engine::core::governance::ScaffoldOptions opts{};
	opts.workspaceRoot = ctx.orraRoot;
	for ( size_t i = 0u; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--metal" || a == "--gpu" ) {
			opts.withGpu = true;
		} else if ( a == "--bus" ) {
			opts.withBus = true;
		} else if ( a == "--dry-run" ) {
			opts.dryRun = true;
		} else if ( a == "--force" ) {
			opts.force = true;
		} else if ( !a.empty() && a[0] != '-' && opts.moduleSpec.empty() ) {
			opts.moduleSpec = a;
		} else {
			return emitError( ctx, out, err, 2, "scaffold", "unexpected argument: " + a );
		}
	}
	if ( opts.moduleSpec.empty() ) {
		return emitError( ctx, out, err, 2, "scaffold", "missing required <ModulePath> argument" );
	}

	engine::core::governance::EngineGovernance gov( ctx.orraRoot );
	const auto rep = gov.scaffoldModule( opts );
	if ( ctx.jsonOutput ) {
		JsonBuilder j;
		j.ch( '{' );
		j.key( "schema_version" );
		j.u64( 1u );
		j.ch( ',' );
		j.key( "ok" );
		j.boolean( rep.ok );
		j.ch( ',' );
		j.key( "dry_run" );
		j.boolean( rep.dryRun );
		j.ch( ',' );
		j.key( "module_path" );
		j.str( rep.modulePath );
		j.ch( ',' );
		j.key( "cpp_namespace" );
		j.str( rep.cppNamespace );
		j.ch( ',' );
		j.key( "config_rel_path" );
		j.str( rep.configRelPath );
		j.ch( ',' );
		j.key( "files" );
		j.ch( '[' );
		for ( size_t i = 0u; i < rep.files.size(); ++i ) {
			if ( i > 0u ) {
				j.ch( ',' );
			}
			const auto& f = rep.files[i];
			j.ch( '{' );
			j.key( "rel_path" );
			j.str( f.relPath );
			j.ch( ',' );
			j.key( "kind" );
			j.str( f.kind );
			j.ch( ',' );
			j.key( "line_count" );
			j.u64( f.lineCount );
			j.ch( ',' );
			j.key( "byte_size" );
			j.u64( f.byteSize );
			j.ch( ',' );
			j.key( "written" );
			j.boolean( f.written );
			j.ch( '}' );
		}
		j.raw( "],\"diagnostics\":[" );
		for ( size_t i = 0u; i < rep.diagnostics.size(); ++i ) {
			if ( i > 0u ) {
				j.ch( ',' );
			}
			j.raw( rep.diagnostics[i].toJson() );
		}
		j.raw( "]}" );
		out << j.take() << '\n';
	} else {
		out << "scaffold " << rep.modulePath << ": " << ( rep.ok ? "OK" : "FAIL" )
			<< " (dry_run=" << ( rep.dryRun ? "true" : "false" ) << ", files=" << rep.files.size() << ")\n";
		for ( const auto& f : rep.files ) {
			out << "  " << ( f.written ? "[WROTE] " : "[PLAN]  " ) << f.relPath << " (" << f.lineCount
				<< " lines)\n";
		}
	}
	return rep.ok ? 0 : 1;
}

inline int cmdDoctor( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
					  std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra doctor [--json]\n";
		return 0;
	}
	if ( !args.empty() ) {
		return emitError( ctx, out, err, 2, "doctor", "unexpected argument: " + args.front() );
	}

	engine::core::governance::EngineGovernance gov( ctx.orraRoot );
	const auto rep = gov.runDoctor( ctx.orraRoot );
	if ( ctx.jsonOutput ) {
		std::string payload = rep.reportJson;
		if ( payload.find( "\"diagnostics\"" ) == std::string::npos ) {
			payload = spliceJsonMemberIntoObject( payload, "diagnostics", formatDiagnosticsJsonArray( rep.diagnostics ) );
		}
		out << payload << ( payload.ends_with( '\n' ) ? "" : "\n" );
	} else {
		out << "doctor: " << ( rep.ok ? "HEALTHY" : "UNHEALTHY" ) << " (errors=" << rep.errors
			<< ", warnings=" << rep.warnings << ", elapsed_ms=" << rep.elapsedMs << ")\n";
	}
	return rep.ok ? 0 : 1;
}

inline int cmdAdoption( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
						std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra adoption [--json] [--markdown] [--binary <path>] [--check-platform]\n"
			   "                     [--consumer <dir>]... [--dep-dir <dir>] [--dep <file.d>]...\n"
			   "                     [--obj <name>]... [--manifest <path>] [--receipts-dir <dir>] [--receipt <file>]...\n";
		return 0;
	}

	bool markdownOut = false;
	bool checkPlatform = false;
	engine::core::platform::ModuleAdoptionAuditRequest req{};
	req.engineRoot = ctx.orraRoot / "Engine";
	req.workspaceRoot = ctx.repoRoot;
	req.includeLiveUseRegistry = true;

	for ( size_t i = 0u; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--markdown" || a == "--md" ) {
			markdownOut = true;
		} else if ( a == "--check-platform" ) {
			checkPlatform = true;
		} else if ( a == "--binary" && i + 1u < args.size() ) {
			req.consumerBinaryPath = args[++i];
		} else if ( a == "--consumer" && i + 1u < args.size() ) {
			req.consumerSourceRoots.emplace_back( args[++i] );
		} else if ( a == "--dep-dir" && i + 1u < args.size() ) {
			req.buildDepDir = args[++i];
		} else if ( a == "--dep" && i + 1u < args.size() ) {
			req.extraDepFiles.emplace_back( args[++i] );
		} else if ( a == "--obj" && i + 1u < args.size() ) {
			req.expectedBuildObjects.push_back( args[++i] );
		} else if ( a == "--manifest" && i + 1u < args.size() ) {
			req.buildManifestPath = args[++i];
		} else if ( a == "--receipts-dir" && i + 1u < args.size() ) {
			req.sessionReceiptsDir = args[++i];
		} else if ( a == "--receipt" && i + 1u < args.size() ) {
			req.explicitReceiptFiles.emplace_back( args[++i] );
		} else if ( !a.empty() && a[0] != '-' && req.consumerBinaryPath.empty() ) {
			req.consumerBinaryPath = a;
		} else {
			return emitError( ctx, out, err, 2, "adoption", "unknown or incomplete option: " + a );
		}
	}

	// If no explicit consumer source roots were supplied, dynamically discover peer
	// non-Engine directories under ctx.orraRoot without hardcoding any consumer name.
	if ( req.consumerSourceRoots.empty() ) {
		std::error_code ec;
		if ( std::filesystem::is_directory( ctx.orraRoot, ec ) && !ec ) {
			for ( const auto& de : std::filesystem::directory_iterator( ctx.orraRoot, ec ) ) {
				if ( ec || !de.is_directory( ec ) ) {
					continue;
				}
				const std::string nm = de.path().filename().string();
				if ( nm.empty() || nm[0] == '.' || nm == "Engine" || nm == "tests" || nm == "Saved" ||
					 nm == "build" ) {
					continue;
				}
				req.consumerSourceRoots.push_back( de.path() );
			}
			std::sort( req.consumerSourceRoots.begin(), req.consumerSourceRoots.end() );
		}
	}

	auto registry = cliRegistry( ctx.orraRoot );
	engine::core::platform::ModuleAdoptionAndPlatformConfig cfg{};
	if ( auto loaded = engine::core::platform::loadModuleAdoptionAndPlatformConfig( registry ); loaded ) {
		cfg = *loaded.value();
	}

	const auto summary = engine::core::platform::ModuleAdoptionAuditor::audit( req, cfg );

	std::optional<engine::core::platform::PlatformCheckReport> platRep;
	bool platformOk = true;
	if ( checkPlatform ) {
		engine::core::platform::PlatformCapabilities caps{};
#ifdef __OBJC__
		@autoreleasepool {
			id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
			caps = engine::core::platform::probeLivePlatformCapabilities( dev, cfg );
		}
#else
		caps.topology = engine::core::platform::queryCpuTopology( cfg );
#endif
		platRep = engine::core::platform::verifyStartupPlatformCapabilities( caps, cfg );
		platformOk = platRep->passed || !platRep->strictFailEnabled;
	}

	const bool binaryOk = !summary.binary.provided ||
						  summary.binary.parseStatus == engine::core::platform::MachOParseStatus::Ok;
	const bool overallOk = binaryOk && platformOk;

	if ( ctx.jsonOutput ) {
		std::string payload = summary.toJson();
		payload = spliceJsonMemberIntoObject( payload, "ok", overallOk ? "true" : "false" );
		if ( platRep.has_value() ) {
			payload = spliceJsonMemberIntoObject( payload, "platform", platRep->toJson() );
		}
		out << payload << '\n';
	} else if ( markdownOut ) {
		out << summary.toMarkdown();
		if ( platRep.has_value() ) {
			out << "\n## Platform Check\n\n- " << platRep->formatSummary() << '\n';
		}
	} else {
		auto printTier = [&]( std::string_view label, const engine::core::platform::AdoptionCountsPod& c ) {
			out << "  " << std::left << std::setw( 10 ) << label << "total=" << c.totalModules
				<< " reached=" << c.reachedCount() << " (included=" << c.levelIncluded
				<< ", compiled=" << c.levelCompiled << ", linked=" << c.levelLinked
				<< ", configured=" << c.levelConfigured << ", ran=" << c.levelRan << ", none=" << c.levelNone
				<< ")\n";
		};
		out << "adoption: " << ( overallOk ? "OK" : "FAIL" ) << '\n';
		printTier( "core", summary.coreModules );
		printTier( "frontier", summary.frontierModules );
		printTier( "all", summary.allModules );
		if ( summary.binary.provided ) {
			out << "  binary: " << summary.binary.path << " (status="
				<< engine::core::platform::machOParseStatusName( summary.binary.parseStatus )
				<< ", LC_SYMTAB symbols=" << summary.binary.totalSymbols
				<< ", n_ext=" << summary.binary.definedExternalSymbols
				<< ", n_stab=" << summary.binary.stabRecords << ")\n";
		}
		if ( platRep.has_value() ) {
			out << "  " << platRep->formatSummary() << '\n';
		}
	}
	return overallOk ? 0 : 1;
}

// ============================================================================
// 8. PresetCatalogEngine (`presets`)
// ============================================================================

inline int cmdPresets( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
					   std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra presets <list|search|inspect|validate|stack|diff|compose|stats> [options] [--json]\n";
		return 0;
	}
	std::string action = "stats";
	size_t idx = 0u;
	if ( !args.empty() && !args[0].empty() && args[0][0] != '-' ) {
		action = args[0];
		idx = 1u;
	}

	engine::core::presets::PresetCatalogEngine eng( ctx.orraRoot );
	if ( auto disc = eng.discover(); !disc ) {
		return emitError( ctx, out, err, 1, "presets", disc.error().format() );
	}

	if ( action == "stats" ) {
		const auto st = eng.stats();
		if ( ctx.jsonOutput ) {
			out << st.reportJson << ( st.reportJson.ends_with( '\n' ) ? "" : "\n" );
		} else {
			out << "presets stats: total=" << eng.presets().size()
				<< ", categories=" << st.byCategory.size() << ", domains=" << st.byDomain.size() << '\n';
		}
		return 0;
	}

	if ( action == "list" ) {
		engine::core::presets::PresetFilterQuery fq{};
		for ( size_t i = idx; i < args.size(); ++i ) {
			const auto& a = args[i];
			if ( a == "--category" && i + 1u < args.size() ) {
				fq.category = args[++i];
			} else if ( a == "--domain" && i + 1u < args.size() ) {
				fq.domain = args[++i];
			} else if ( a == "--tag" && i + 1u < args.size() ) {
				fq.tag = args[++i];
			} else if ( a == "--catalog" && i + 1u < args.size() ) {
				fq.catalog = args[++i];
			} else if ( a == "--limit" && i + 1u < args.size() ) {
				uint64_t lim = 0u;
				if ( !parseUint64Strict( args[++i], lim ) ) {
					return emitError( ctx, out, err, 2, "presets list", "invalid --limit integer" );
				}
				fq.limit = static_cast<size_t>( lim );
			} else {
				return emitError( ctx, out, err, 2, "presets list", "unknown option: " + a );
			}
		}
		const auto items = eng.list( fq );
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "count" );
			j.u64( items.size() );
			j.ch( ',' );
			j.key( "presets" );
			j.ch( '[' );
			for ( size_t i = 0u; i < items.size(); ++i ) {
				if ( i > 0u ) {
					j.ch( ',' );
				}
				const auto* e = items[i];
				j.ch( '{' );
				j.key( "id" );
				j.str( e->id );
				j.ch( ',' );
				j.key( "category" );
				j.str( e->category );
				j.ch( ',' );
				j.key( "domain" );
				j.str( e->domain );
				j.ch( ',' );
				j.key( "title" );
				j.str( e->title );
				j.ch( ',' );
				j.key( "stack_layer" );
				j.u64( e->recommendedStackLayer );
				j.ch( ',' );
				j.key( "is_catalog" );
				j.boolean( e->isCatalog );
				j.ch( '}' );
			}
			j.raw( "]}" );
			out << j.take() << '\n';
		} else {
			for ( const auto* e : items ) {
				out << e->id << " [" << e->category << "/" << e->domain << "] " << e->title << '\n';
			}
		}
		return 0;
	}

	if ( action == "search" ) {
		std::string query;
		engine::core::presets::PresetFilterQuery fq{};
		for ( size_t i = idx; i < args.size(); ++i ) {
			const auto& a = args[i];
			if ( a == "--category" && i + 1u < args.size() ) {
				fq.category = args[++i];
			} else if ( a == "--domain" && i + 1u < args.size() ) {
				fq.domain = args[++i];
			} else if ( a == "--limit" && i + 1u < args.size() ) {
				uint64_t lim = 0u;
				if ( !parseUint64Strict( args[++i], lim ) ) {
					return emitError( ctx, out, err, 2, "presets search", "invalid --limit integer" );
				}
				fq.limit = static_cast<size_t>( lim );
			} else if ( !a.empty() && a[0] != '-' ) {
				if ( !query.empty() ) {
					query.push_back( ' ' );
				}
				query.append( a );
			} else {
				return emitError( ctx, out, err, 2, "presets search", "unknown option: " + a );
			}
		}
		if ( query.empty() ) {
			return emitError( ctx, out, err, 2, "presets search", "missing search query" );
		}
		const auto rep = eng.search( query, fq );
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "query" );
			j.str( rep.query );
			j.ch( ',' );
			j.key( "total_presets" );
			j.u64( rep.totalPresets );
			j.ch( ',' );
			j.key( "total_matches" );
			j.u64( rep.totalMatches );
			j.ch( ',' );
			j.key( "elapsed_ms" );
			j.num( rep.elapsedMs );
			j.ch( ',' );
			j.key( "hits" );
			j.ch( '[' );
			for ( size_t i = 0u; i < rep.hits.size(); ++i ) {
				if ( i > 0u ) {
					j.ch( ',' );
				}
				const auto& h = rep.hits[i];
				j.ch( '{' );
				j.key( "id" );
				j.str( h.id );
				j.ch( ',' );
				j.key( "score" );
				j.num( h.score );
				j.ch( ',' );
				j.key( "category" );
				j.str( h.category );
				j.ch( ',' );
				j.key( "domain" );
				j.str( h.domain );
				j.ch( ',' );
				j.key( "title" );
				j.str( h.title );
				j.ch( '}' );
			}
			j.raw( "]}" );
			out << j.take() << '\n';
		} else {
			out << "presets search '" << rep.query << "': " << rep.totalMatches << " matches\n";
			for ( const auto& h : rep.hits ) {
				out << "  " << h.id << " (score=" << h.score << ") " << h.title << '\n';
			}
		}
		return 0;
	}

	if ( action == "inspect" ) {
		if ( idx >= args.size() ) {
			return emitError( ctx, out, err, 2, "presets inspect", "missing preset id" );
		}
		auto res = eng.inspect( args[idx] );
		if ( !res ) {
			return emitError( ctx, out, err, 1, "presets inspect", res.error().format() );
		}
		if ( ctx.jsonOutput ) {
			out << res.value().reportJson << ( res.value().reportJson.ends_with( '\n' ) ? "" : "\n" );
		} else {
			out << res.value().entry.id << " (" << res.value().entry.title
				<< "): modules=" << res.value().modules.size()
				<< ", changed_keys=" << res.value().changedLeafKeys << '\n';
		}
		return 0;
	}

	if ( action == "validate" ) {
		std::string subpath;
		for ( size_t i = idx; i < args.size(); ++i ) {
			if ( ( args[i] == "--subpath" || args[i] == "--path" ) && i + 1u < args.size() ) {
				subpath = args[++i];
			} else if ( !args[i].empty() && args[i][0] != '-' && subpath.empty() ) {
				subpath = args[i];
			} else {
				return emitError( ctx, out, err, 2, "presets validate", "unknown option: " + args[i] );
			}
		}
		const auto rep = eng.validateCatalog( subpath );
		if ( ctx.jsonOutput ) {
			out << rep.reportJson << ( rep.reportJson.ends_with( '\n' ) ? "" : "\n" );
		} else {
			out << "presets validate: " << ( rep.ok() ? "PASS" : "FAIL" ) << " (errors=" << rep.errors.size()
				<< ")\n";
		}
		return rep.ok() ? 0 : 1;
	}

	if ( action == "stack" ) {
		engine::core::presets::StackMergeOptions sopts{};
		for ( size_t i = idx; i < args.size(); ++i ) {
			const auto& a = args[i];
			if ( a == "--export" && i + 1u < args.size() ) {
				sopts.exportDir = args[++i];
				sopts.materializeToDisk = true;
			} else if ( !a.empty() && a[0] != '-' ) {
				sopts.presetIds.push_back( a );
			} else {
				return emitError( ctx, out, err, 2, "presets stack", "unknown option: " + a );
			}
		}
		if ( sopts.presetIds.empty() ) {
			return emitError( ctx, out, err, 2, "presets stack", "provide at least one preset id" );
		}
		auto res = eng.stackMerge( sopts );
		if ( !res ) {
			return emitError( ctx, out, err, 1, "presets stack", res.error().format() );
		}
		if ( ctx.jsonOutput ) {
			out << res.value().reportJson << ( res.value().reportJson.ends_with( '\n' ) ? "" : "\n" );
		} else {
			out << "presets stack: layers=" << res.value().resolvedIds.size()
				<< ", modules=" << res.value().modulesTouched.size()
				<< ", conflicts=" << res.value().nonIdenticalConflictCount << '\n';
		}
		return 0;
	}

	if ( action == "diff" ) {
		if ( idx + 1u >= args.size() ) {
			return emitError( ctx, out, err, 2, "presets diff", "expected two preset ids: <idA> <idB>" );
		}
		auto res = eng.diffPresets( args[idx], args[idx + 1u] );
		if ( !res ) {
			return emitError( ctx, out, err, 1, "presets diff", res.error().format() );
		}
		if ( ctx.jsonOutput ) {
			out << res.value().reportJson << ( res.value().reportJson.ends_with( '\n' ) ? "" : "\n" );
		} else {
			out << "presets diff: changed=" << res.value().changedKeys << ", only_a=" << res.value().onlyInAKeys
				<< ", only_b=" << res.value().onlyInBKeys << '\n';
		}
		return 0;
	}

	if ( action == "compose" ) {
		engine::core::presets::ComposeRecipeOptions copts{};
		for ( size_t i = idx; i < args.size(); ++i ) {
			const auto& a = args[i];
			if ( a == "--perf" && i + 1u < args.size() ) {
				copts.perf = args[++i];
			} else if ( a == "--genre" && i + 1u < args.size() ) {
				copts.genre = args[++i];
			} else if ( a == "--camera" && i + 1u < args.size() ) {
				copts.camera = args[++i];
			} else if ( a == "--color" && i + 1u < args.size() ) {
				copts.color = args[++i];
			} else if ( a == "--lighting" && i + 1u < args.size() ) {
				copts.lighting = args[++i];
			} else if ( a == "--world" && i + 1u < args.size() ) {
				copts.world = args[++i];
			} else if ( a == "--authoring" && i + 1u < args.size() ) {
				copts.authoring = args[++i];
				copts.includeAuthoringAxis = true;
			} else if ( a == "--include-authoring" ) {
				copts.includeAuthoringAxis = true;
			} else if ( a == "--count" && i + 1u < args.size() ) {
				if ( !parseUint32Strict( args[++i], copts.count ) ) {
					return emitError( ctx, out, err, 2, "presets compose", "invalid --count integer" );
				}
			} else if ( a == "--seed" && i + 1u < args.size() ) {
				if ( !parseUint64Strict( args[++i], copts.seed ) ) {
					return emitError( ctx, out, err, 2, "presets compose", "invalid --seed integer" );
				}
			} else {
				return emitError( ctx, out, err, 2, "presets compose", "unknown option: " + a );
			}
		}
		auto res = eng.composeRecipe( copts );
		if ( !res ) {
			return emitError( ctx, out, err, 1, "presets compose", res.error().format() );
		}
		if ( ctx.jsonOutput ) {
			out << res.value().reportJson << ( res.value().reportJson.ends_with( '\n' ) ? "" : "\n" );
		} else {
			out << "presets compose: recipes=" << res.value().recipes.size()
				<< ", space=" << res.value().combinatorialRecipeSpace << '\n';
		}
		return 0;
	}

	return emitError( ctx, out, err, 2, "presets", "unknown presets subcommand: " + action );
}

// ============================================================================
// 9. Native C++20 Shader Engine (`shader`)
//    (cartridges | compose | check | exchange | osl-check | ir-info)
// ============================================================================

inline int cmdShader( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
					  std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra shader <cartridges|compose|check|exchange|osl-check|ir-info> [options] [--json]\n";
		return 0;
	}
	std::string action = "cartridges";
	size_t idx = 0u;
	if ( !args.empty() && !args[0].empty() && args[0][0] != '-' ) {
		action = args[0];
		idx = 1u;
	}

	// 9a. `shader cartridges`
	if ( action == "cartridges" ) {
		std::string keyFilter;
		std::string familyFilter;
		bool runWhiteFurnace = false;
		for ( size_t i = idx; i < args.size(); ++i ) {
			const auto& a = args[i];
			if ( a == "--key" && i + 1u < args.size() ) {
				keyFilter = args[++i];
			} else if ( a == "--family" && i + 1u < args.size() ) {
				familyFilter = args[++i];
			} else if ( a == "--white-furnace" ) {
				runWhiteFurnace = true;
			} else {
				return emitError( ctx, out, err, 2, "shader cartridges", "unknown option: " + a );
			}
		}

		const auto& catalog = engine::shaders::canonicalCartridgeCatalog();
		const std::string famLow = toLowerAscii( familyFilter );
		std::vector<const engine::shaders::CanonicalCartridgeDesc*> selected;
		selected.reserve( catalog.size() );
		for ( const auto& desc : catalog ) {
			if ( !keyFilter.empty() && keyFilter != desc.uniqueKey ) {
				continue;
			}
			if ( !famLow.empty() ) {
				const std::string fn = toLowerAscii( engine::shaders::cartridgeFamilyName( desc.family ) );
				const std::string fidStr = std::to_string( static_cast<uint32_t>( desc.family ) );
				if ( fn.find( famLow ) == std::string::npos && fidStr != famLow ) {
					continue;
				}
			}
			selected.push_back( &desc );
		}

		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "total_catalog_count" );
			j.u64( catalog.size() );
			j.ch( ',' );
			j.key( "family_count" );
			j.u64( engine::shaders::kCanonicalFamilyCount );
			j.ch( ',' );
			j.key( "matched_count" );
			j.u64( selected.size() );
			j.ch( ',' );
			j.key( "cartridges" );
			j.ch( '[' );
			for ( size_t i = 0u; i < selected.size(); ++i ) {
				if ( i > 0u ) {
					j.ch( ',' );
				}
				const auto* d = selected[i];
				j.ch( '{' );
				j.key( "id" );
				j.u64( static_cast<uint32_t>( d->id ) );
				j.ch( ',' );
				j.key( "key" );
				j.str( d->uniqueKey );
				j.ch( ',' );
				j.key( "display_name" );
				j.str( d->displayName );
				j.ch( ',' );
				j.key( "family" );
				j.str( engine::shaders::cartridgeFamilyName( d->family ) );
				j.ch( ',' );
				j.key( "alu_ops_estimate" );
				j.u64( d->aluOpsEstimate );
				j.ch( ',' );
				j.key( "register_count_estimate" );
				j.u64( d->registerCountEstimate );
				j.ch( ',' );
				j.key( "sram_bytes_estimate" );
				j.u64( d->sramBytesEstimate );
				j.ch( ',' );
				j.key( "maya_openpbr" );
				j.str( d->mayaOpenPbrMapping );
				j.ch( ',' );
				j.key( "blender_principled" );
				j.str( d->blenderPrincipledMapping );
				j.ch( ',' );
				j.key( "ue5_hlsl_tag" );
				j.str( d->ue5HlslTag );
				if ( runWhiteFurnace ) {
					const engine::shaders::CartridgeWhiteFurnaceQuery wq{
						static_cast<uint32_t>( d->id ), 128u, 0.72f, 295.15f,
						simd_make_float4( 0.5f, 0.5f, 0.0f, 0.0f )
					};
					const auto wf = engine::shaders::evaluateCartridgeWhiteFurnaceCpu( d->defaultParams, wq );
					j.ch( ',' );
					j.key( "white_furnace_max_albedo" );
					j.num( static_cast<double>( wf.directionalAlbedoAndMax.w ) );
				}
				j.ch( '}' );
			}
			j.raw( "]}" );
			out << j.take() << '\n';
		} else {
			out << "Canonical shader cartridges: " << selected.size() << " / " << catalog.size() << '\n';
			for ( const auto* d : selected ) {
				out << "  [" << static_cast<uint32_t>( d->id ) << "] " << d->uniqueKey << " ("
					<< engine::shaders::cartridgeFamilyName( d->family ) << ") - " << d->displayName << '\n';
			}
		}
		return 0;
	}

	// 9b. `shader compose`
	if ( action == "compose" ) {
		std::string baseKey;
		std::string overlayKey;
		double blend = 0.5;
		for ( size_t i = idx; i < args.size(); ++i ) {
			const auto& a = args[i];
			if ( a == "--base" && i + 1u < args.size() ) {
				baseKey = args[++i];
			} else if ( a == "--overlay" && i + 1u < args.size() ) {
				overlayKey = args[++i];
			} else if ( a == "--blend" && i + 1u < args.size() ) {
				if ( !parseDoubleStrict( args[++i], blend ) || blend < 0.0 || blend > 1.0 ) {
					return emitError( ctx, out, err, 2, "shader compose", "--blend must be in [0, 1]" );
				}
			} else {
				return emitError( ctx, out, err, 2, "shader compose", "unknown option: " + a );
			}
		}

		if ( !baseKey.empty() && !overlayKey.empty() ) {
			const auto* baseDesc = engine::shaders::findCartridgeByKey( baseKey );
			const auto* ovDesc = engine::shaders::findCartridgeByKey( overlayKey );
			if ( baseDesc == nullptr || ovDesc == nullptr ) {
				return emitError( ctx, out, err, 1, "shader compose",
								  "unknown cartridge key for --base or --overlay" );
			}
			const auto merged = engine::shaders::composeCartridges(
				baseDesc->defaultParams, ovDesc->defaultParams, static_cast<float>( blend ) );
			const engine::shaders::CartridgeWhiteFurnaceQuery wq{
				0u, 256u, 0.72f, 295.15f, simd_make_float4( 0.5f, 0.5f, 0.0f, 0.0f )
			};
			const auto wf = engine::shaders::evaluateCartridgeWhiteFurnaceCpu( merged, wq );
			const bool conserved = ( wf.directionalAlbedoAndMax.w <= 1.005f );
			if ( ctx.jsonOutput ) {
				JsonBuilder j;
				j.ch( '{' );
				j.key( "schema_version" );
				j.u64( 1u );
				j.ch( ',' );
				j.key( "ok" );
				j.boolean( conserved );
				j.ch( ',' );
				j.key( "mode" );
				j.str( "cartridge_blend" );
				j.ch( ',' );
				j.key( "base_key" );
				j.str( baseKey );
				j.ch( ',' );
				j.key( "overlay_key" );
				j.str( overlayKey );
				j.ch( ',' );
				j.key( "blend" );
				j.num( blend );
				j.ch( ',' );
				j.key( "white_furnace_max_albedo" );
				j.num( static_cast<double>( wf.directionalAlbedoAndMax.w ) );
				j.ch( ',' );
				j.key( "energy_conserved" );
				j.boolean( conserved );
				j.ch( '}' );
				out << j.take() << '\n';
			} else {
				out << "shader compose (" << baseKey << " + " << overlayKey
					<< "): white_furnace_max=" << wf.directionalAlbedoAndMax.w
					<< ( conserved ? " PASS\n" : " FAIL\n" );
			}
			return conserved ? 0 : 1;
		}

		// Default: 5-layer OrraMaterialComposer full stack pack + white-furnace audit
		engine::shaders::OrraMaterialComposerConfig mcfg{};
		engine::shaders::OrraMaterialComposer composer;
		composer.initialize( mcfg, 16u );
		const auto desc = engine::shaders::makeComposedPresetFullFiveLayer();
		uint32_t matSlot = 0u;
		const bool packed = composer.composeIntoSlot( desc, matSlot );
		if ( !packed || composer.gpuBlocks().empty() ) {
			return emitError( ctx, out, err, 1, "shader compose", "failed to pack 5-layer material block" );
		}
		const auto& blk = composer.gpuBlocks()[matSlot];
		const auto wf = engine::shaders::auditComposedWhiteFurnaceCpu( blk, 0.72f, 256u );
		const bool conserved =
			( wf.albedoRgbAndMaxChannel.w <= mcfg.whiteFurnaceMaxAlbedo ) && ( wf.minSampleAndTransmittance.w > 0.5f );
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( conserved );
			j.ch( ',' );
			j.key( "mode" );
			j.str( "five_layer_composer" );
			j.ch( ',' );
			j.key( "material_id" );
			j.u64( matSlot );
			j.ch( ',' );
			j.key( "active_layer_mask" );
			j.u64( blk.header.activeLayerMask );
			j.ch( ',' );
			j.key( "bindless_base_slot" );
			j.u64( blk.header.bindlessBaseSlot );
			j.ch( ',' );
			j.key( "bindless_slot_stride" );
			j.u64( blk.header.bindlessSlotStride );
			j.ch( ',' );
			j.key( "gpu_block_bytes" );
			j.u64( sizeof( engine::shaders::ComposedMaterialGpuBlock ) );
			j.ch( ',' );
			j.key( "white_furnace_max_albedo" );
			j.num( static_cast<double>( wf.albedoRgbAndMaxChannel.w ) );
			j.ch( ',' );
			j.key( "combined_transmittance" );
			j.num( static_cast<double>( wf.minSampleAndTransmittance.y ) );
			j.ch( ',' );
			j.key( "energy_conserved" );
			j.boolean( conserved );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "shader compose (5-layer): slot=" << blk.header.bindlessBaseSlot
				<< ", wf_max=" << wf.albedoRgbAndMaxChannel.w
				<< ", T=" << wf.minSampleAndTransmittance.y
				<< ( conserved ? " PASS\n" : " FAIL\n" );
		}
		return conserved ? 0 : 1;
	}

	// 9c. `shader check` (Gates 1, 3, 5, 7 CPU reference suite via OrraShaderChecker)
	if ( action == "check" ) {
		std::filesystem::path inputGraphPath;
		for ( size_t i = idx; i < args.size(); ++i ) {
			if ( args[i] == "--input" && i + 1u < args.size() ) {
				inputGraphPath = args[++i];
			} else if ( !args[i].empty() && args[i][0] != '-' && inputGraphPath.empty() ) {
				inputGraphPath = args[i];
			} else {
				return emitError( ctx, out, err, 2, "shader check", "unknown option: " + args[i] );
			}
		}

		engine::build::FeatureCartridgeRegistry reg;
		engine::build::FeatureCartridgeSpec baseFeat{};
		baseFeat.featureId = "orra_cli_pbr_core";
		baseFeat.displayName = "Orra CLI PBR Core";
		baseFeat.sourceFile = "Engine/Shaders/OrraShaderChecker.h";
		baseFeat.sourceLine = 1u;
		baseFeat.shaderSource = "inline float orraCliProbeHelper(float x) { return x; }\n";
		baseFeat.exportedSymbols = { "orraCliProbeHelper" };
		engine::build::FeatureBindingSpec bufSpec{};
		bufSpec.slotIndex = 0u;
		bufSpec.name = "materialUniforms";
		bufSpec.expectedStrideBytes = 64u;
		bufSpec.stageName = "compute";
		baseFeat.bufferBindings.push_back( bufSpec );
		(void)reg.registerCartridge( std::move( baseFeat ) );

		std::vector<engine::shaders::ShaderGraphDocument> docs;
		if ( !inputGraphPath.empty() ) {
			std::string rawText;
			std::string ioErr;
			if ( !readTextFile( inputGraphPath, rawText, ioErr ) ) {
				return emitError( ctx, out, err, 1, "shader check", ioErr );
			}
			engine::shaders::ShaderGraphDocument doc{};
			doc.graphName = inputGraphPath.stem().string();
			doc.dccOrigin = "json";
			doc.sourceFile = inputGraphPath.string();
			doc.rawSerializedJson = std::move( rawText );
			docs.push_back( std::move( doc ) );
		} else {
			engine::shaders::ShaderGraphDocument doc{};
			doc.graphName = "orra_native_pbr_probe";
			doc.dccOrigin = "blender";
			doc.sourceFile = "<memory>";
			doc.rawSerializedJson =
				R"({"name":"PbrProbe","nodes":[{"name":"Principled","type":"ShaderNodeBsdfPrincipled"}]})";
			docs.push_back( std::move( doc ) );
		}

		engine::shaders::OrraShaderChecker checker;
		const std::array<std::string, 1> selectedFeats = { "orra_cli_pbr_core" };
		engine::build::FeatureValidationEnvironment env{};
		env.enforceConfigKeys = false;
		env.enforceAbiStrides = false;
		env.enforceFrameworks = false;

		const auto g1 = checker.runGate1PreFlight( reg, selectedFeats, env, docs );

		engine::shaders::CheckerMaterialParams mat{};
		mat.baseColorMetallic = simd_make_float4( 0.55f, 0.50f, 0.45f, 0.0f );
		mat.roughnessIorWetnessAge = simd_make_float4( 0.35f, 1.50f, 0.0f, 0.0f );
		mat.sheenCoatParams = simd_make_float4( 0.10f, 0.50f, 0.15f, 0.12f );
		mat.energyScale = 1.0f;
		mat.faultInjectionMask = 0u;
		const auto g3 = checker.runGate3CpuReference( mat );

		engine::shaders::TbdrBudgetInput tbdr{};
		const auto g5 = checker.runGate5StaticBudget( tbdr );

		std::vector<engine::shaders::ShaderBindingRecord> expectedBindings;
		if ( g1.resolvedBundle.has_value() ) {
			expectedBindings = engine::shaders::OrraShaderChecker::extractExpectedBindingsFromBundle(
				g1.resolvedBundle.value() );
		}
		const auto g7 = checker.runGate7BindingProvenance( expectedBindings, expectedBindings, expectedBindings );

		const bool allPassed = g1.passed && g3.passed && g5.passed && g7.passed;
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( allPassed );
			j.ch( ',' );
			j.key( "gate1_preflight" );
			j.ch( '{' );
			j.key( "passed" );
			j.boolean( g1.passed );
			j.ch( ',' );
			j.key( "nodes_visited" );
			j.u64( g1.nodesVisited );
			j.ch( ',' );
			j.key( "osl_violations" );
			j.u64( g1.oslViolations.size() );
			j.ch( '}' );
			j.ch( ',' );
			j.key( "gate3_physics_fuzz" );
			j.ch( '{' );
			j.key( "passed" );
			j.boolean( g3.passed );
			j.ch( ',' );
			j.key( "white_furnace_passed" );
			j.boolean( g3.whiteFurnacePassed );
			j.ch( ',' );
			j.key( "helmholtz_passed" );
			j.boolean( g3.helmholtzPassed );
			j.ch( ',' );
			j.key( "helmholtz_max_abs_err" );
			j.num( static_cast<double>( g3.helmholtzMaxAbsError ) );
			j.ch( ',' );
			j.key( "corner_fuzz_passed" );
			j.boolean( g3.cornerFuzzPassed );
			j.ch( ',' );
			j.key( "corner_nan_count" );
			j.u64( g3.cornerCounters.nanCount );
			j.ch( '}' );
			j.ch( ',' );
			j.key( "gate5_tbdr_budget" );
			j.ch( '{' );
			j.key( "passed" );
			j.boolean( g5.passed );
			j.ch( ',' );
			j.key( "roofline_grade" );
			j.str( std::string( 1u, g5.metrics.rooflineGrade ) );
			j.ch( ',' );
			j.key( "imageblock_bytes" );
			j.u64( g5.metrics.imageblockMemoryBytes );
			j.ch( '}' );
			j.ch( ',' );
			j.key( "gate7_binding_provenance" );
			j.ch( '{' );
			j.key( "passed" );
			j.boolean( g7.passed );
			j.ch( ',' );
			j.key( "verified_bound" );
			j.u64( g7.verifiedBoundCount );
			j.ch( ',' );
			j.key( "omission_canary_caught" );
			j.boolean( g7.omissionCanaryCaughtOmission );
			j.ch( '}' );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "shader check: " << ( allPassed ? "PASS" : "FAIL" ) << " (G1=" << ( g1.passed ? "PASS" : "FAIL" )
				<< ", G3=" << ( g3.passed ? "PASS" : "FAIL" ) << ", G5=" << g5.metrics.rooflineGrade
				<< ", G7=" << ( g7.passed ? "PASS" : "FAIL" ) << ")\n";
		}
		return allPassed ? 0 : 1;
	}

	// 9d. `shader exchange`
	if ( action == "exchange" ) {
		std::filesystem::path inputPath;
		std::string fromFmt = "mtlx";
		std::string toFmt = "metal";
		std::filesystem::path outPath;
		for ( size_t i = idx; i < args.size(); ++i ) {
			const auto& a = args[i];
			if ( a == "--input" && i + 1u < args.size() ) {
				inputPath = args[++i];
			} else if ( a == "--from" && i + 1u < args.size() ) {
				fromFmt = toLowerAscii( args[++i] );
			} else if ( a == "--to" && i + 1u < args.size() ) {
				toFmt = toLowerAscii( args[++i] );
			} else if ( a == "--out" && i + 1u < args.size() ) {
				outPath = args[++i];
			} else {
				return emitError( ctx, out, err, 2, "shader exchange", "unknown option: " + a );
			}
		}

		engine::shaders::OrraShaderExchangeConfig exCfg{};
		engine::shaders::CanonicalShaderGraph graph{};
		uint32_t importedMapped = 0u;
		uint32_t importedDropped = 0u;
		bool oslRejected = false;

		if ( !inputPath.empty() ) {
			std::string rawText;
			std::string ioErr;
			if ( !readTextFile( inputPath, rawText, ioErr ) ) {
				return emitError( ctx, out, err, 1, "shader exchange", ioErr );
			}
			engine::shaders::ExchangeReport imp{};
			if ( fromFmt == "blender" ) {
				imp = engine::shaders::importBlenderNodeTreeJson( rawText, exCfg );
			} else if ( fromFmt == "maya-json" || fromFmt == "maya" ) {
				imp = engine::shaders::importMayaJson( rawText, exCfg );
			} else if ( fromFmt == "maya-ma" ) {
				imp = engine::shaders::importMayaAsciiMa( rawText, exCfg );
			} else if ( fromFmt == "mtlx" || fromFmt == "materialx" ) {
				imp = engine::shaders::importMaterialX( rawText, exCfg );
			} else if ( fromFmt == "usda" || fromFmt == "usd" ) {
				imp = engine::shaders::importUsdShadeUsda( rawText, exCfg );
			} else if ( fromFmt == "gltf" ) {
				imp = engine::shaders::importGltfPbrJson( rawText, exCfg );
			} else {
				return emitError( ctx, out, err, 2, "shader exchange", "unsupported --from format: " + fromFmt );
			}
			oslRejected = imp.oslViolationDetected;
			importedMapped = imp.mappedCount;
			importedDropped = imp.droppedCount;
			if ( !imp.ok ) {
				return emitError( ctx, out, err, 1, "shader exchange",
								  oslRejected ? ( "OSL forbidden at " + imp.oslViolationPath )
											  : "shader import failed" );
			}
			graph = std::move( imp.graph );
		} else {
			graph.materialName = "OrraCanonicalProbe";
			graph.params.baseColor = { 0.48f, 0.36f, 0.28f };
			graph.params.roughness = 0.38f;
			graph.params.metallic = 0.0f;
			graph.params.ior = 1.50f;
			graph.params.coatWeight = 0.25f;
			graph.params.coatRoughness = 0.12f;
			const auto roundTripMtlx = engine::shaders::exportMaterialX( graph, exCfg );
			const auto reImp = engine::shaders::importMaterialX( roundTripMtlx.primaryText, exCfg );
			if ( !reImp.ok ) {
				return emitError( ctx, out, err, 1, "shader exchange", "self-check MaterialX round-trip failed" );
			}
			graph = reImp.graph;
			importedMapped = reImp.mappedCount;
			importedDropped = reImp.droppedCount;
		}

		engine::shaders::ExportArtifact exp{};
		if ( toFmt == "blender" ) {
			exp = engine::shaders::exportBlenderNodeTreeJson( graph, exCfg );
		} else if ( toFmt == "maya-json" || toFmt == "maya" ) {
			exp = engine::shaders::exportMayaLookdevXJson( graph, exCfg );
		} else if ( toFmt == "maya-ma" ) {
			exp = engine::shaders::exportMayaAsciiMa( graph, exCfg );
		} else if ( toFmt == "mtlx" || toFmt == "materialx" ) {
			exp = engine::shaders::exportMaterialX( graph, exCfg );
		} else if ( toFmt == "usda" || toFmt == "usd" ) {
			exp = engine::shaders::exportUsdShadeUsda( graph, exCfg );
		} else if ( toFmt == "gltf" ) {
			exp = engine::shaders::exportGltfPbrJson( graph, exCfg );
		} else if ( toFmt == "metal" ) {
			exp = engine::shaders::exportMetal31( graph, exCfg );
		} else if ( toFmt == "hlsl" || toFmt == "ue5" ) {
			exp = engine::shaders::exportUe5HlslUsh( graph, exCfg );
		} else {
			return emitError( ctx, out, err, 2, "shader exchange", "unsupported --to format: " + toFmt );
		}

		if ( !exp.ok ) {
			return emitError( ctx, out, err, 1, "shader exchange", "shader export failed" );
		}
		if ( !outPath.empty() ) {
			std::string ioErr;
			if ( !writeTextFile( outPath, exp.primaryText, ioErr ) ) {
				return emitError( ctx, out, err, 1, "shader exchange", ioErr );
			}
		}

		const auto parity = engine::shaders::CrossDccParityHarness::evaluateFourWayUnified( graph, exCfg );
		const bool ok = exp.ok && parity.allPassed && !oslRejected;
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( ok );
			j.ch( ',' );
			j.key( "material_name" );
			j.str( graph.materialName );
			j.ch( ',' );
			j.key( "from" );
			j.str( fromFmt );
			j.ch( ',' );
			j.key( "to" );
			j.str( toFmt );
			j.ch( ',' );
			j.key( "imported_mapped" );
			j.u64( importedMapped );
			j.ch( ',' );
			j.key( "imported_dropped" );
			j.u64( importedDropped );
			j.ch( ',' );
			j.key( "exported_mapped" );
			j.u64( exp.mappedCount );
			j.ch( ',' );
			j.key( "exported_bytes" );
			j.u64( exp.primaryText.size() );
			j.ch( ',' );
			j.key( "four_way_parity_passed" );
			j.boolean( parity.allPassed );
			j.ch( ',' );
			j.key( "white_furnace_blender" );
			j.num( static_cast<double>( parity.whiteFurnaceBlender ) );
			j.ch( ',' );
			j.key( "white_furnace_maya" );
			j.num( static_cast<double>( parity.whiteFurnaceMaya ) );
			j.ch( ',' );
			j.key( "white_furnace_orra_metal" );
			j.num( static_cast<double>( parity.whiteFurnaceOrraMetal ) );
			j.ch( ',' );
			j.key( "white_furnace_ue5_hlsl" );
			j.num( static_cast<double>( parity.whiteFurnaceUe5Hlsl ) );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << parity.summary << " (exported_bytes=" << exp.primaryText.size() << ")\n";
		}
		return ok ? 0 : 1;
	}

	// 9e. `shader osl-check`
	if ( action == "osl-check" ) {
		std::filesystem::path inputPath;
		for ( size_t i = idx; i < args.size(); ++i ) {
			if ( args[i] == "--input" && i + 1u < args.size() ) {
				inputPath = args[++i];
			} else if ( !args[i].empty() && args[i][0] != '-' && inputPath.empty() ) {
				inputPath = args[i];
			} else {
				return emitError( ctx, out, err, 2, "shader osl-check", "unknown option: " + args[i] );
			}
		}

		std::string jsonText =
			R"({"name":"NativeCleanGraph","nodes":[{"name":"BSDF","type":"ShaderNodeBsdfPrincipled","children":[{"name":"Mix","type":"ShaderNodeMix"}]}]})";
		std::string sourceLabel = "<builtin_clean_graph>";
		if ( !inputPath.empty() ) {
			std::string ioErr;
			if ( !readTextFile( inputPath, jsonText, ioErr ) ) {
				return emitError( ctx, out, err, 1, "shader osl-check", ioErr );
			}
			sourceLabel = inputPath.string();
		}

		// Defense-in-depth: BOTH OrraShaderChecker Gate 1 recursive scanner AND DccBridgeEngine auditOslJson
		engine::shaders::OrraShaderChecker checker;
		engine::build::FeatureCartridgeRegistry emptyReg;
		engine::build::FeatureValidationEnvironment env{};
		engine::shaders::ShaderGraphDocument doc{};
		doc.graphName = sourceLabel;
		doc.dccOrigin = "dcc";
		doc.sourceFile = sourceLabel;
		doc.rawSerializedJson = jsonText;
		const std::array<engine::shaders::ShaderGraphDocument, 1> docs = { doc };
		const auto g1 = checker.runGate1PreFlight( emptyReg, {}, env, docs );
		const auto bridgeOsl = engine::bridge::auditOslJson( jsonText );
		const bool clean = g1.oslViolations.empty() && bridgeOsl.passed;

		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( clean );
			j.ch( ',' );
			j.key( "source" );
			j.str( sourceLabel );
			j.ch( ',' );
			j.key( "nodes_visited" );
			j.u64( g1.nodesVisited );
			j.ch( ',' );
			j.key( "max_nesting_depth" );
			j.u64( g1.maxNestingDepthSeen );
			j.ch( ',' );
			j.key( "checker_violations" );
			j.u64( g1.oslViolations.size() );
			j.ch( ',' );
			j.key( "bridge_findings" );
			j.u64( bridgeOsl.findings.size() );
			j.ch( ',' );
			j.key( "violations" );
			j.ch( '[' );
			for ( size_t i = 0u; i < g1.oslViolations.size(); ++i ) {
				if ( i > 0u ) {
					j.ch( ',' );
				}
				const auto& v = g1.oslViolations[i];
				j.ch( '{' );
				j.key( "dcc" );
				j.str( v.dccOrigin );
				j.ch( ',' );
				j.key( "node_type" );
				j.str( v.nodeType );
				j.ch( ',' );
				j.key( "nested_path" );
				j.str( v.nestedPath );
				j.ch( ',' );
				j.key( "message" );
				j.str( v.message );
				j.ch( '}' );
			}
			j.raw( "]}" );
			out << j.take() << '\n';
		} else {
			out << "shader osl-check (" << sourceLabel << "): " << ( clean ? "CLEAN" : "OSL_FORBIDDEN" )
				<< " (nodes=" << g1.nodesVisited << ", violations=" << g1.oslViolations.size() << ")\n";
		}
		return clean ? 0 : 1;
	}

	// 9f. `shader ir-info`
	if ( action == "ir-info" ) {
		engine::shaders::IrBuilder b( "orra_cli_ir_probe" );
		const auto nWs = b.param( 0u, engine::shaders::PhysicalType::NormalsWorld, "world_normal" );
		(void)nWs;
		const auto srgb = b.param( 1u, engine::shaders::PhysicalType::sRGB, "base_color_srgb", true );
		const auto lin = b.colorConvert( srgb, engine::shaders::PhysicalType::LinearRec709, "base_color_lin" );
		const auto rPerc = b.param( 2u, engine::shaders::PhysicalType::RoughnessPerceptual, "roughness", true );
		const auto alpha = b.squareRoughness( rPerc, "alpha_roughness" );
		const auto ndh = b.constScalar( 0.85f, engine::shaders::PhysicalType::ScalarDimensionless, "ndoth" );
		const auto ndv = b.constScalar( 0.75f, engine::shaders::PhysicalType::ScalarDimensionless, "ndotv" );
		const auto ndl = b.constScalar( 0.80f, engine::shaders::PhysicalType::ScalarDimensionless, "ndotl" );
		const auto ndf = b.ggxNdf( ndh, alpha, "ggx_ndf" );
		const auto vis = b.smithGgxVis( ndv, ndl, alpha, "smith_vis" );
		const auto specScalar =
			b.mul( ndf, vis, engine::shaders::PhysicalType::ScalarDimensionless, "spec_scalar" );
		const auto fres = b.fresnelSchlick( lin, ndv, "fresnel_schlick" );
		const auto shaded = b.mul( fres, specScalar, engine::shaders::PhysicalType::LinearRec709, "shaded_rgb" );
		(void)b.output( shaded, engine::shaders::PhysicalType::LinearRec709, "out_radiance" );

		engine::shaders::IrValidator validator;
		const auto valRes = validator.validate( b.graph() );
		engine::shaders::IrDerivativePass derivPass;
		const auto derivRes = derivPass.run( b.graph() );
		engine::shaders::IrAutodiffPass adPass;
		const auto adRes = adPass.buildAdjointGraph( b.graph(), specScalar );
		engine::shaders::IrCodegenMetal metalGen;
		const auto metalOut = metalGen.emit( derivRes.graph );
		engine::shaders::IrCodegenHlsl hlslGen;
		const auto hlslOut = hlslGen.emit( derivRes.graph );
		const auto bytecode = engine::shaders::compileIrGraphToBytecode( b.graph() );

		const bool ok = valRes.ok() && adRes.succeeded && metalOut.ok && hlslOut.ok && bytecode.valid;
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( ok );
			j.ch( ',' );
			j.key( "physical_type_count" );
			j.u64( engine::shaders::kIrPhysicalTypeCount );
			j.ch( ',' );
			j.key( "protocol_count" );
			j.u64( engine::shaders::kIrProtocolKindCount );
			j.ch( ',' );
			j.key( "forward_nodes" );
			j.u64( b.graph().nodes.size() );
			j.ch( ',' );
			j.key( "toksvig_nodes_inserted" );
			j.u64( derivRes.insertedToksvigNodes );
			j.ch( ',' );
			j.key( "adjoint_nodes" );
			j.u64( adRes.adjointGraph.nodes.size() );
			j.ch( ',' );
			j.key( "bytecode_instructions" );
			j.u64( bytecode.instructions.size() );
			j.ch( ',' );
			j.key( "metal_lines" );
			j.u64( countLines( metalOut.source ) );
			j.ch( ',' );
			j.key( "hlsl_lines" );
			j.u64( countLines( hlslOut.source ) );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "shader ir-info: " << ( ok ? "PASS" : "FAIL" )
				<< " (types=" << engine::shaders::kIrPhysicalTypeCount
				<< ", protocols=" << engine::shaders::kIrProtocolKindCount
				<< ", fwd_nodes=" << b.graph().nodes.size()
				<< ", toksvig=" << derivRes.insertedToksvigNodes
				<< ", adjoint_nodes=" << adRes.adjointGraph.nodes.size()
				<< ", bytecode=" << bytecode.instructions.size() << ")\n";
		}
		return ok ? 0 : 1;
	}

	return emitError( ctx, out, err, 2, "shader", "unknown shader subcommand: " + action );
}

// ============================================================================
// 10. Graph Authoring Service (`graph`)
//     (check|compile|interpret|shader-check|publish|inspect|diff|list|serve|once)
// ============================================================================

inline constexpr std::string_view kBuiltinSelfCheckGraphJson =
	R"({"version":1,"name":"OrraSelfCheck","domain":"gameplay","inputs":{"x":"float"},"nodes":[{"id":"y","op":"sat","args":["x"]}],"outputs":{"out":"y"}})";

inline constexpr std::string_view kBuiltinShaderSelfCheckGraphJson =
	R"({"version":1,"name":"OrraShaderSelfCheck","domain":"shader","inputs":{"x":"float"},"nodes":[{"id":"y","op":"sat","args":["x"]}],"outputs":{"out":"y"}})";

inline int cmdGraph( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
					 std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra graph <check|compile|interpret|shader-check|publish|inspect|diff|list|serve|once> "
			   "[file...] [--graphs-root <dir>] [--resources-root <dir>] [--repo-root <dir>] [--orra-root <dir>] "
			   "[--lock <path>] [--orra-dag <path>] [--namespace <ns>] [--protected <path>]... [--once] [--out <dir>] [--json]\n";
		return 0;
	}
	std::string action = "check";
	size_t idx = 0u;
	if ( !args.empty() && !args[0].empty() && args[0][0] != '-' ) {
		action = args[0];
		idx = 1u;
	}

	engine::graph::GraphAuthoringServiceOptions opts{};
	opts.graphsRoot = ctx.orraRoot / "Engine" / "Graph" / "Graphs";
	opts.repoRoot = ctx.repoRoot;
	opts.orraRoot = ctx.orraRoot;
	opts.lockPath = ctx.repoRoot / ctx.config.defaultLockPath;
	opts.orraDagBinary = ctx.repoRoot / "Saved" / "OrraMetal" / "orra-dag";
	bool serveOnce = ( action == "once" );
	std::filesystem::path outDir;
	std::vector<std::string> positional;
	for ( size_t i = idx; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--graphs-root" && i + 1u < args.size() ) {
			opts.graphsRoot = args[++i];
		} else if ( a == "--resources-root" && i + 1u < args.size() ) {
			opts.resourcesRoot = args[++i];
		} else if ( a == "--repo-root" && i + 1u < args.size() ) {
			opts.repoRoot = args[++i];
		} else if ( a == "--orra-root" && i + 1u < args.size() ) {
			opts.orraRoot = args[++i];
		} else if ( a == "--lock" && i + 1u < args.size() ) {
			opts.lockPath = args[++i];
		} else if ( a == "--orra-dag" && i + 1u < args.size() ) {
			opts.orraDagBinary = args[++i];
		} else if ( a == "--namespace" && i + 1u < args.size() ) {
			opts.defaultNamespace = args[++i];
		} else if ( a == "--protected" && i + 1u < args.size() ) {
			opts.protectedPaths.insert( args[++i] );
		} else if ( a == "--once" ) {
			serveOnce = true;
		} else if ( a == "--no-compiled-trace" ) {
			opts.enableCompiledTrace = false;
		} else if ( a == "--out" && i + 1u < args.size() ) {
			outDir = args[++i];
		} else if ( !a.empty() && a[0] != '-' ) {
			positional.push_back( a );
		} else {
			return emitError( ctx, out, err, 2, "graph", "unknown option: " + a );
		}
	}

	engine::graph::GraphAuthoringService svc( opts );

	if ( action == "serve" || action == "once" ) {
		if ( ctx.stdinOverride.has_value() ) {
			std::istringstream iss( *ctx.stdinOverride );
			return svc.serveStreams( iss, out, serveOnce );
		}
		return svc.serveStreams( std::cin, out, serveOnce );
	}

	if ( action == "list" ) {
		const auto entries = svc.listGraphs();
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "graphs_root" );
			j.str( opts.graphsRoot.string() );
			j.ch( ',' );
			j.key( "count" );
			j.u64( entries.size() );
			j.ch( ',' );
			j.key( "graphs" );
			j.ch( '[' );
			for ( size_t i = 0u; i < entries.size(); ++i ) {
				if ( i > 0u ) {
					j.ch( ',' );
				}
				const auto& e = entries[i];
				j.ch( '{' );
				j.key( "name" );
				j.str( e.name );
				j.ch( ',' );
				j.key( "domain" );
				j.str( e.domain );
				j.ch( ',' );
				j.key( "uuid" );
				j.str( e.uuid );
				j.ch( ',' );
				j.key( "nodes" );
				j.u64( e.nodeCount );
				j.ch( ',' );
				j.key( "gpu" );
				j.boolean( e.gpuEnabled );
				j.ch( '}' );
			}
			j.raw( "]}" );
			out << j.take() << '\n';
		} else {
			out << "graph list (" << opts.graphsRoot.string() << "): " << entries.size() << " graphs\n";
			for ( const auto& e : entries ) {
				out << "  " << e.name << " [" << e.domain << "] nodes=" << e.nodeCount << '\n';
			}
		}
		return 0;
	}

	auto loadGraphJsonArg = [&]( size_t posIndex, std::string_view fallbackJson, std::string& jsonOut,
								 std::string& errOut ) -> bool {
		if ( posIndex >= positional.size() ) {
			jsonOut.assign( fallbackJson );
			return true;
		}
		const std::filesystem::path p( positional[posIndex] );
		std::error_code ec;
		if ( std::filesystem::is_regular_file( p, ec ) ) {
			return readTextFile( p, jsonOut, errOut );
		}
		auto opened = svc.openGraph( positional[posIndex] );
		if ( opened ) {
			jsonOut = std::move( opened.value().text );
			return true;
		}
		errOut = opened.error().message;
		return false;
	};

	if ( action == "check" || action == "inspect" ) {
		std::string jsonText;
		std::string ioErr;
		if ( !loadGraphJsonArg( 0u, kBuiltinSelfCheckGraphJson, jsonText, ioErr ) ) {
			return emitError( ctx, out, err, 1, "graph " + action, ioErr );
		}
		auto res = svc.checkGraph( jsonText );
		if ( !res ) {
			return emitError( ctx, out, err, 1, "graph " + action, res.error().message );
		}
		const auto& g = res.value();
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "name" );
			j.str( g.ast.name );
			j.ch( ',' );
			j.key( "domain" );
			j.str( engine::graph::graphDomainName( g.ast.domain ) );
			j.ch( ',' );
			j.key( "uuid" );
			j.str( g.ast.uuidString );
			j.ch( ',' );
			j.key( "digest" );
			j.str( g.ast.contentDigestSha256 );
			j.ch( ',' );
			j.key( "gpu" );
			j.boolean( g.ast.gpuEnabled );
			j.ch( ',' );
			j.key( "input_count" );
			j.u64( g.ast.inputs.size() );
			j.ch( ',' );
			j.key( "node_count" );
			j.u64( g.ast.nodes.size() );
			j.ch( ',' );
			j.key( "output_count" );
			j.u64( g.ast.outputs.size() );
			j.ch( ',' );
			j.key( "live_eval_nodes" );
			j.u64( g.ssa.stats.liveEvalNodes );
			j.ch( ',' );
			j.key( "order" );
			j.strArray( g.ast.topologicalOrder );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "graph " << action << " " << g.ast.name << " [" << engine::graph::graphDomainName( g.ast.domain )
				<< "]: OK (nodes=" << g.ast.nodes.size() << ", live=" << g.ssa.stats.liveEvalNodes << ")\n";
		}
		return 0;
	}

	if ( action == "compile" ) {
		std::string jsonText;
		std::string ioErr;
		if ( !loadGraphJsonArg( 0u, kBuiltinSelfCheckGraphJson, jsonText, ioErr ) ) {
			return emitError( ctx, out, err, 1, "graph compile", ioErr );
		}
		auto res = svc.compileGraph( jsonText, false, false );
		if ( !res ) {
			return emitError( ctx, out, err, 1, "graph compile", res.error().message );
		}
		const auto& g = res.value();
		if ( !outDir.empty() ) {
			if ( !writeTextFile( outDir / ( g.ast.name + ".hpp" ), g.codegen.cppHeader, ioErr ) ) {
				return emitError( ctx, out, err, 1, "graph compile", ioErr );
			}
			if ( !g.codegen.metalSource.empty() ) {
				if ( !writeTextFile( outDir / ( g.ast.name + ".metal" ), g.codegen.metalSource, ioErr ) ) {
					return emitError( ctx, out, err, 1, "graph compile", ioErr );
				}
			}
		}
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "name" );
			j.str( g.ast.name );
			j.ch( ',' );
			j.key( "digest" );
			j.str( g.ast.contentDigestSha256 );
			j.ch( ',' );
			j.key( "cpp_bytes" );
			j.u64( g.codegen.cppHeader.size() );
			j.ch( ',' );
			j.key( "metal_bytes" );
			j.u64( g.codegen.metalSource.size() );
			j.ch( ',' );
			j.key( "folded" );
			j.u64( g.ssa.stats.folded );
			j.ch( ',' );
			j.key( "cse_eliminated" );
			j.u64( g.ssa.stats.cseEliminated );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "graph compile " << g.ast.name << ": OK (cpp_bytes=" << g.codegen.cppHeader.size()
				<< ", metal_bytes=" << g.codegen.metalSource.size() << ")\n";
		}
		return 0;
	}

	if ( action == "interpret" ) {
		std::string jsonText;
		std::string ioErr;
		if ( !loadGraphJsonArg( 0u, kBuiltinSelfCheckGraphJson, jsonText, ioErr ) ) {
			return emitError( ctx, out, err, 1, "graph interpret", ioErr );
		}
		auto comp = svc.checkGraph( jsonText );
		if ( !comp ) {
			return emitError( ctx, out, err, 1, "graph interpret", comp.error().message );
		}
		engine::graph::TraceRequest treq{};
		auto tr = svc.traceCached( comp.value(), treq );
		if ( !tr ) {
			return emitError( ctx, out, err, 1, "graph interpret", tr.error().message );
		}
		const auto& res = tr.value();
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "name" );
			j.str( res.name );
			j.ch( ',' );
			j.key( "sample_count" );
			j.u64( res.sampleCount );
			j.ch( ',' );
			j.key( "hz" );
			j.u64( res.hz );
			j.ch( ',' );
			j.key( "cached" );
			j.boolean( res.cached );
			j.ch( ',' );
			j.key( "columns" );
			j.strArray( res.columnOrder );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "graph interpret " << res.name << ": OK (samples=" << res.sampleCount
				<< ", columns=" << res.columnOrder.size() << ")\n";
		}
		return 0;
	}

	if ( action == "shader-check" ) {
		std::string jsonText;
		std::string ioErr;
		if ( !loadGraphJsonArg( 0u, kBuiltinShaderSelfCheckGraphJson, jsonText, ioErr ) ) {
			return emitError( ctx, out, err, 1, "graph shader-check", ioErr );
		}
		auto comp = svc.compileGraph( jsonText );
		if ( !comp ) {
			return emitError( ctx, out, err, 1, "graph shader-check", comp.error().message );
		}
		auto sc = svc.shaderCheck( comp.value() );
		if ( !sc ) {
			return emitError( ctx, out, err, 1, "graph shader-check", sc.error().message );
		}
		const auto& rec = sc.value();
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( rec.ok );
			j.ch( ',' );
			j.key( "backend" );
			j.str( rec.backend );
			j.ch( ',' );
			j.key( "metal_version" );
			j.str( rec.metalVersion );
			j.ch( ',' );
			j.key( "source_sha256" );
			j.str( rec.sourceSha256 );
			j.ch( ',' );
			j.key( "elapsed_ms" );
			j.num( rec.elapsedMs );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "graph shader-check: " << ( rec.ok ? "PASS" : "FAIL" ) << " (backend=" << rec.backend
				<< ", metal=" << rec.metalVersion << ")\n";
		}
		return rec.ok ? 0 : 1;
	}

	if ( action == "publish" ) {
		if ( positional.empty() ) {
			return emitError( ctx, out, err, 2, "graph publish", "missing graph JSON file argument" );
		}
		std::string jsonText;
		std::string ioErr;
		if ( !readTextFile( positional[0], jsonText, ioErr ) ) {
			return emitError( ctx, out, err, 1, "graph publish", ioErr );
		}
		engine::graph::GraphPublishRequest req{};
		req.graphJsonText = std::move( jsonText );
		auto pub = svc.publishGraph( req );
		if ( !pub ) {
			return emitError( ctx, out, err, 1, "graph publish", pub.error().message );
		}
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "name" );
			j.str( pub.value().name );
			j.ch( ',' );
			j.key( "digest" );
			j.str( pub.value().digest );
			j.ch( ',' );
			j.key( "written_files" );
			j.strArray( pub.value().writtenFiles );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "graph publish " << pub.value().name << ": OK (written=" << pub.value().writtenFiles.size()
				<< ")\n";
		}
		return 0;
	}

	if ( action == "diff" ) {
		if ( positional.size() < 2u ) {
			return emitError( ctx, out, err, 2, "graph diff", "expected two graph files/names: <left> <right>" );
		}
		std::string leftText;
		std::string rightText;
		std::string ioErr;
		if ( !loadGraphJsonArg( 0u, {}, leftText, ioErr ) || !loadGraphJsonArg( 1u, {}, rightText, ioErr ) ) {
			return emitError( ctx, out, err, 1, "graph diff", ioErr );
		}
		auto compL = svc.checkGraph( leftText );
		auto compR = svc.checkGraph( rightText );
		if ( !compL ) {
			return emitError( ctx, out, err, 1, "graph diff", compL.error().message );
		}
		if ( !compR ) {
			return emitError( ctx, out, err, 1, "graph diff", compR.error().message );
		}
		const auto diff = engine::graph::GraphAuthoringService::diffGraphs( compL.value(), compR.value() );
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "identical_digest" );
			j.boolean( diff.identicalDigest );
			j.ch( ',' );
			j.key( "schema_changed" );
			j.boolean( diff.schemaChanged );
			j.ch( ',' );
			j.key( "live_node_delta" );
			j.i64( diff.liveNodeDelta );
			j.ch( ',' );
			j.key( "added_nodes" );
			j.strArray( diff.addedNodes );
			j.ch( ',' );
			j.key( "removed_nodes" );
			j.strArray( diff.removedNodes );
			j.ch( ',' );
			j.key( "changed_nodes" );
			j.strArray( diff.changedNodes );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "graph diff: identical=" << ( diff.identicalDigest ? "true" : "false" )
				<< ", schema_changed=" << ( diff.schemaChanged ? "true" : "false" )
				<< ", live_node_delta=" << diff.liveNodeDelta << '\n';
		}
		return 0;
	}

	return emitError( ctx, out, err, 2, "graph", "unknown graph subcommand: " + action );
}

// ============================================================================
// 11. Decima HTN AOT Compiler & Evaluator (`htn`)
// ============================================================================

inline constexpr std::string_view kBuiltinSelfCheckHtnJson = R"({
  "version": 1,
  "name": "OrraSelfCheck",
  "relations": [
    {"name": "Ready", "fields": ["agent"]}
  ],
  "primitives": [
    {"name": "Wait", "params": ["agent"]}
  ],
  "tasks": [
    {
      "name": "Root",
      "params": ["agent"],
      "methods": [
        {
          "name": "DoWait",
          "preconditions": [
            {"op": "query", "relation": "Ready", "args": ["$agent"]}
          ],
          "subtasks": [
            {"op": "task", "task": "Wait", "args": ["$agent"]}
          ]
        }
      ]
    }
  ],
  "entry_points": [
    {"name": "PlanRoot", "task": "Root", "tier": 1}
  ]
})";

inline int cmdHtn( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
				   std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra htn <compile|check|eval> [file.htn.json] [--domains-dir <dir>] [--out-dir <dir>] "
			   "[--out <file.hpp>] [--namespace <ns>] [--entry <name>] [--json]\n";
		return 0;
	}
	std::string action = "check";
	size_t idx = 0u;
	if ( !args.empty() && !args[0].empty() && args[0][0] != '-' ) {
		action = args[0];
		idx = 1u;
	}

	std::filesystem::path inputPath;
	std::filesystem::path domainsDir;
	std::filesystem::path outDir;
	std::filesystem::path outPath;
	std::optional<std::string> nsOverride;
	std::string entryName;
	for ( size_t i = idx; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--check" ) {
			action = "check";
		} else if ( a == "--out" && i + 1u < args.size() ) {
			outPath = args[++i];
		} else if ( a == "--domains-dir" && i + 1u < args.size() ) {
			domainsDir = args[++i];
		} else if ( a == "--out-dir" && i + 1u < args.size() ) {
			outDir = args[++i];
		} else if ( a == "--namespace" && i + 1u < args.size() ) {
			nsOverride = args[++i];
		} else if ( a == "--entry" && i + 1u < args.size() ) {
			entryName = args[++i];
		} else if ( !a.empty() && a[0] != '-' && inputPath.empty() ) {
			inputPath = args[i];
		} else {
			return emitError( ctx, out, err, 2, "htn", "unknown or unexpected argument: " + a );
		}
	}

	engine::ai::htn::HtnCompilerConfig cfg{};
	if ( auto loaded = engine::ai::htn::HtnCompilerConfig::loadEngineDefault( ctx.orraRoot ); loaded ) {
		cfg = loaded.value();
	}
	engine::ai::htn::HtnCompiler compiler( cfg );
	engine::ai::htn::HtnCompileOptions copts{};
	copts.namespaceOverride = nsOverride;

	// Directory batch mode (`--domains-dir <dir> [--out-dir <dir>]`) for check & compile.
	if ( !domainsDir.empty() && ( action == "check" || action == "compile" ) ) {
		std::error_code ec;
		if ( !std::filesystem::is_directory( domainsDir, ec ) || ec ) {
			return emitError( ctx, out, err, 1, "htn " + action,
							  "domains directory not found: " + domainsDir.string() );
		}
		std::vector<std::filesystem::path> domainFiles;
		for ( const auto& de : std::filesystem::directory_iterator( domainsDir, ec ) ) {
			if ( !ec && de.is_regular_file( ec ) && de.path().filename().string().ends_with( ".htn.json" ) ) {
				domainFiles.push_back( de.path() );
			}
		}
		std::sort( domainFiles.begin(), domainFiles.end() );
		copts.emitCpp = true;

		bool allOk = true;
		std::vector<std::string> checkedDomains;
		std::vector<std::string> problems;
		for ( const auto& domPath : domainFiles ) {
			auto comp = compiler.compileFile( domPath, copts );
			if ( !comp.ok ) {
				allOk = false;
				problems.push_back( domPath.filename().string() + ": " + comp.formatDiagnostics() );
				continue;
			}
			checkedDomains.push_back( comp.domain.name );
			if ( !outDir.empty() ) {
				const std::filesystem::path htnHdrPath = outDir / ( comp.domain.name + "Htn.hpp" );
				const std::filesystem::path shortHdrPath = outDir / ( comp.domain.name + ".hpp" );
				if ( action == "compile" ) {
					std::string ioErr;
					if ( !writeTextFile( htnHdrPath, comp.generatedCpp, ioErr ) ) {
						allOk = false;
						problems.push_back( htnHdrPath.string() + ": " + ioErr );
					}
				} else {
					const std::filesystem::path hdrPath =
						( std::filesystem::is_regular_file( htnHdrPath, ec ) && !ec )
							? htnHdrPath
							: ( ( std::filesystem::is_regular_file( shortHdrPath, ec ) && !ec ) ? shortHdrPath
																								: htnHdrPath );
					std::string existing;
					std::string ioErr;
					if ( !readTextFile( hdrPath, existing, ioErr ) ) {
						allOk = false;
						problems.push_back( "missing generated header " + hdrPath.filename().string() );
					} else if ( engine::graph::authoring_detail::stripLineCommentsForStepCheck( existing ) !=
								engine::graph::authoring_detail::stripLineCommentsForStepCheck( comp.generatedCpp ) ) {
						allOk = false;
						problems.push_back( "stale generated header " + hdrPath.filename().string() );
					}
				}
			}
		}
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( allOk );
			j.ch( ',' );
			j.key( "domains" );
			j.strArray( checkedDomains );
			j.ch( ',' );
			j.key( "problems" );
			j.strArray( problems );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			if ( allOk ) {
				out << "htn " << action << ": OK (" << checkedDomains.size() << " domains)\n";
			} else {
				for ( const auto& p : problems ) {
					err << "htn " << action << ": " << p << '\n';
				}
			}
		}
		return allOk ? 0 : 1;
	}

	copts.emitCpp = ( action == "compile" || ( action == "check" && !outPath.empty() ) );

	engine::ai::htn::HtnCompileResult comp =
		inputPath.empty() ? compiler.compileJson( kBuiltinSelfCheckHtnJson, copts )
						  : compiler.compileFile( inputPath, copts );

	if ( !comp.ok ) {
		return emitError( ctx, out, err, 1, "htn " + action, comp.formatDiagnostics() );
	}

	if ( action == "compile" ) {
		std::string writeStatusStr = "in_memory";
		if ( !outPath.empty() ) {
			std::string ioErr;
			if ( !writeTextFile( outPath, comp.generatedCpp, ioErr ) ) {
				return emitError( ctx, out, err, 1, "htn compile", ioErr );
			}
			writeStatusStr = "written";
		}
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "domain" );
			j.str( comp.domain.name );
			j.ch( ',' );
			j.key( "sha256" );
			j.str( comp.sha256Hex );
			j.ch( ',' );
			j.key( "generated_bytes" );
			j.u64( comp.generatedCpp.size() );
			j.ch( ',' );
			j.key( "write_status" );
			j.str( writeStatusStr );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "htn compile " << comp.domain.name << ": OK (sha256=" << comp.sha256Hex
				<< ", bytes=" << comp.generatedCpp.size() << ")\n";
		}
		return 0;
	}

	if ( action == "check" ) {
		bool fresh = true;
		if ( !outPath.empty() ) {
			std::string existing;
			std::string ioErr;
			if ( !readTextFile( outPath, existing, ioErr ) ||
				 engine::graph::authoring_detail::stripLineCommentsForStepCheck( existing ) !=
					 engine::graph::authoring_detail::stripLineCommentsForStepCheck( comp.generatedCpp ) ) {
				fresh = false;
			}
		}
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( fresh );
			j.ch( ',' );
			j.key( "domain" );
			j.str( comp.domain.name );
			j.ch( ',' );
			j.key( "sha256" );
			j.str( comp.sha256Hex );
			j.ch( ',' );
			j.key( "relations" );
			j.u64( comp.domain.stateVars.size() );
			j.ch( ',' );
			j.key( "primitives" );
			j.u64( comp.domain.primitives.size() );
			j.ch( ',' );
			j.key( "tasks" );
			j.u64( comp.domain.tasks.size() );
			j.ch( ',' );
			j.key( "entry_points" );
			j.u64( comp.domain.entryPoints.size() );
			j.ch( ',' );
			j.key( "header_fresh" );
			j.boolean( fresh );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "htn check " << comp.domain.name << ": " << ( fresh ? "OK" : "STALE" )
				<< " (tasks=" << comp.domain.tasks.size() << ", primitives=" << comp.domain.primitives.size()
				<< ")\n";
		}
		return fresh ? 0 : 1;
	}

	if ( action == "eval" ) {
		engine::ai::htn::HtnDomainEvaluator evaluator( comp.domain, cfg.maxEvaluatorSteps );
		engine::ai::htn::WorldState world{};
		if ( inputPath.empty() && !comp.domain.stateVars.empty() ) {
			const std::array<uint32_t, 1> fact = { 1u };
			(void)evaluator.assertFact( world, comp.domain.stateVars[0].name, fact );
		}
		const std::string chosenEntry =
			!entryName.empty()
				? entryName
				: ( !comp.domain.entryPoints.empty() ? comp.domain.entryPoints[0].name : std::string{} );
		if ( chosenEntry.empty() ) {
			return emitError( ctx, out, err, 1, "htn eval", "domain defines no entry_points" );
		}
		const std::array<uint32_t, 1> evalArgs = { 1u };
		engine::ai::htn::HtnEvalPlan plan{};
		const bool planned = evaluator.planEntry( chosenEntry, world, plan, evalArgs, nullptr, nullptr, true );
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( planned );
			j.ch( ',' );
			j.key( "domain" );
			j.str( comp.domain.name );
			j.ch( ',' );
			j.key( "entry_point" );
			j.str( chosenEntry );
			j.ch( ',' );
			j.key( "plan_steps" );
			j.u64( plan.steps.size() );
			j.ch( ',' );
			j.key( "executed_eval_steps" );
			j.u64( plan.executedEvalSteps );
			j.ch( ',' );
			j.key( "trace_events" );
			j.u64( plan.stepTrace.size() );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "htn eval " << comp.domain.name << "::" << chosenEntry << ": "
				<< ( planned ? "PLANNED" : "NO_PLAN" ) << " (steps=" << plan.steps.size() << ")\n";
		}
		return planned ? 0 : 1;
	}

	return emitError( ctx, out, err, 2, "htn", "unknown htn subcommand: " + action );
}

// ============================================================================
// 12. Asset Cooker, 18-Canary Validator & Static Resource Compiler
//     (`cook`, `validate`, `resources`)
// ============================================================================

inline int cmdCook( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
					std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra cook --input <dir> --out <bundle.orck> [--cache <dir>] [--manifest <file.json>] [--json]\n";
		return 0;
	}
	std::filesystem::path inputDir;
	std::filesystem::path outBundle;
	std::filesystem::path cacheDir;
	std::filesystem::path manifestPath;
	for ( size_t i = 0u; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--input" && i + 1u < args.size() ) {
			inputDir = args[++i];
		} else if ( a == "--out" && i + 1u < args.size() ) {
			outBundle = args[++i];
		} else if ( a == "--cache" && i + 1u < args.size() ) {
			cacheDir = args[++i];
		} else if ( a == "--manifest" && i + 1u < args.size() ) {
			manifestPath = args[++i];
		} else {
			return emitError( ctx, out, err, 2, "cook", "unknown or incomplete option: " + a );
		}
	}
	if ( inputDir.empty() || outBundle.empty() ) {
		return emitError( ctx, out, err, 2, "cook", "both --input <dir> and --out <bundle.orck> are required" );
	}

	engine::cooker::AssetCookerFrontendsConfig cfg{};
	auto res = engine::cooker::cookDirectory( inputDir, outBundle, cacheDir, manifestPath, cfg );
	if ( !res ) {
		return emitError( ctx, out, err, 1, "cook", res.error().format() );
	}
	const auto& rep = res.value();
	if ( ctx.jsonOutput ) {
		JsonBuilder j;
		j.ch( '{' );
		j.key( "schema_version" );
		j.u64( 1u );
		j.ch( ',' );
		j.key( "ok" );
		j.boolean( true );
		j.ch( ',' );
		j.key( "bundle_path" );
		j.str( rep.bundlePath.string() );
		j.ch( ',' );
		j.key( "total_bytes" );
		j.u64( rep.summary.totalBytes );
		j.ch( ',' );
		j.key( "assets" );
		j.u64( rep.summary.assets );
		j.ch( ',' );
		j.key( "meshes" );
		j.u64( rep.summary.meshes );
		j.ch( ',' );
		j.key( "meshlets" );
		j.u64( rep.summary.meshlets );
		j.ch( ',' );
		j.key( "textures" );
		j.u64( rep.summary.textures );
		j.ch( ',' );
		j.key( "materials" );
		j.u64( rep.summary.materials );
		j.ch( ',' );
		j.key( "cooked_count" );
		j.u64( rep.cookedCount );
		j.ch( ',' );
		j.key( "cache_hits" );
		j.u64( rep.cacheHits );
		j.ch( ',' );
		j.key( "elapsed_ms" );
		j.num( rep.elapsedMs );
		j.ch( '}' );
		out << j.take() << '\n';
	} else {
		out << "cook: OK (" << rep.bundlePath.string() << ", bytes=" << rep.summary.totalBytes
			<< ", meshes=" << rep.summary.meshes << ", textures=" << rep.summary.textures << ")\n";
	}
	return 0;
}

inline int cmdValidate( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
						std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra validate [--run-canaries] [--input <file.orck|file.json>] [--json]\n";
		return 0;
	}
	bool runCanaries = false;
	std::filesystem::path inputPath;
	for ( size_t i = 0u; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--run-canaries" ) {
			runCanaries = true;
		} else if ( a == "--input" && i + 1u < args.size() ) {
			inputPath = args[++i];
		} else if ( !a.empty() && a[0] != '-' && inputPath.empty() ) {
			inputPath = a;
		} else {
			return emitError( ctx, out, err, 2, "validate", "unknown option: " + a );
		}
	}
	if ( inputPath.empty() ) {
		runCanaries = true;
	}

	engine::cooker::CookCanaryValidator validator;
	if ( runCanaries ) {
		const auto suite = validator.runAll18Canaries();
		const bool ok = suite.baselineValid && ( suite.caughtCanaries == suite.totalCanaries ) &&
						( suite.totalCanaries == 18u );
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( ok );
			j.ch( ',' );
			j.key( "baseline_valid" );
			j.boolean( suite.baselineValid );
			j.ch( ',' );
			j.key( "total_canaries" );
			j.u64( suite.totalCanaries );
			j.ch( ',' );
			j.key( "caught_canaries" );
			j.u64( suite.caughtCanaries );
			j.ch( ',' );
			j.key( "results" );
			j.ch( '[' );
			for ( size_t i = 0u; i < suite.results.size(); ++i ) {
				if ( i > 0u ) {
					j.ch( ',' );
				}
				const auto& r = suite.results[i];
				j.ch( '{' );
				j.key( "name" );
				j.str( r.canaryName );
				j.ch( ',' );
				j.key( "caught" );
				j.boolean( r.caught );
				j.ch( ',' );
				j.key( "error_count" );
				j.u64( r.totalErrorsReported );
				j.ch( '}' );
			}
			j.raw( "]}" );
			out << j.take() << '\n';
		} else {
			out << "validate --run-canaries: " << ( ok ? "PASS" : "FAIL" ) << " (caught " << suite.caughtCanaries
				<< "/" << suite.totalCanaries << ")\n";
		}
		return ok ? 0 : 1;
	}

	engine::cooker::ValidationReport rep{};
	const std::string ext = toLowerAscii( inputPath.extension().string() );
	if ( ext == ".json" ) {
		std::string text;
		std::string ioErr;
		if ( !readTextFile( inputPath, text, ioErr ) ) {
			return emitError( ctx, out, err, 1, "validate", ioErr );
		}
		auto parsed = engine::core::parseConfigJson( text, inputPath.string() );
		if ( !parsed || !parsed.value().isObject() ) {
			return emitError( ctx, out, err, 1, "validate",
							  parsed ? "expected JSON object" : parsed.error().format() );
		}
		validator.validateInterchangeJson( parsed.value().asObject(), rep );
	} else {
		std::vector<uint8_t> bytes;
		std::string ioErr;
		if ( !readBinaryFile( inputPath, bytes, ioErr ) ) {
			return emitError( ctx, out, err, 1, "validate", ioErr );
		}
		validator.validateOrckBundle( bytes, rep );
	}
	if ( ctx.jsonOutput ) {
		JsonBuilder j;
		j.ch( '{' );
		j.key( "schema_version" );
		j.u64( 1u );
		j.ch( ',' );
		j.key( "ok" );
		j.boolean( rep.passed );
		j.ch( ',' );
		j.key( "input" );
		j.str( inputPath.string() );
		j.ch( ',' );
		j.key( "error_count" );
		j.u64( rep.errorCount );
		j.ch( ',' );
		j.key( "warning_count" );
		j.u64( rep.warningCount );
		j.ch( '}' );
		out << j.take() << '\n';
	} else {
		out << "validate " << inputPath.string() << ": " << ( rep.passed ? "PASS" : "FAIL" )
			<< " (errors=" << rep.errorCount << ", warnings=" << rep.warningCount << ")\n";
	}
	return rep.passed ? 0 : 1;
}

inline int cmdResources( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
						 std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra resources [<table.json>] [--out <dir>] [--json]\n";
		return 0;
	}
	std::filesystem::path inputPath;
	std::filesystem::path outDir;
	for ( size_t i = 0u; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--out" && i + 1u < args.size() ) {
			outDir = args[++i];
		} else if ( !a.empty() && a[0] != '-' && inputPath.empty() ) {
			inputPath = a;
		} else {
			return emitError( ctx, out, err, 2, "resources", "unknown option: " + a );
		}
	}

	std::string jsonText = R"({
  "version": 1,
  "name": "OrraSelfCheckResources",
  "fields": {"weight": "float", "flags": "uint"},
  "resources": [
    {"id": "DefaultEntry", "uuid": "11111111-2222-4333-8444-555555555555", "values": {"weight": 1.0, "flags": 1}}
  ]
})";
	std::string srcName = "<builtin_resource_table>";
	if ( !inputPath.empty() ) {
		std::string ioErr;
		if ( !readTextFile( inputPath, jsonText, ioErr ) ) {
			return emitError( ctx, out, err, 1, "resources", ioErr );
		}
		srcName = inputPath.string();
	}

	std::unordered_map<engine::cooker::Uuid, std::string, engine::core::UuidHash> usedUuids;
	auto comp = engine::cooker::StaticResourceCompiler::compileFromJson( jsonText, srcName, usedUuids );
	if ( !comp ) {
		return emitError( ctx, out, err, 1, "resources", comp.error().format() );
	}
	const auto& res = comp.value();
	if ( !outDir.empty() ) {
		std::string ioErr;
		if ( !writeBinaryFile( outDir / ( res.collectionName + ".orr" ), res.binaryOrr, ioErr ) ||
			 !writeTextFile( outDir / ( res.collectionName + ".hpp" ), res.generatedHeader, ioErr ) ) {
			return emitError( ctx, out, err, 1, "resources", ioErr );
		}
	}
	if ( ctx.jsonOutput ) {
		JsonBuilder j;
		j.ch( '{' );
		j.key( "schema_version" );
		j.u64( 1u );
		j.ch( ',' );
		j.key( "ok" );
		j.boolean( true );
		j.ch( ',' );
		j.key( "collection_name" );
		j.str( res.collectionName );
		j.ch( ',' );
		j.key( "record_count" );
		j.u64( res.recordCount );
		j.ch( ',' );
		j.key( "record_stride" );
		j.u64( res.recordStride );
		j.ch( ',' );
		j.key( "orr_bytes" );
		j.u64( res.binaryOrr.size() );
		j.ch( ',' );
		j.key( "header_bytes" );
		j.u64( res.generatedHeader.size() );
		j.ch( '}' );
		out << j.take() << '\n';
	} else {
		out << "resources " << res.collectionName << ": OK (records=" << res.recordCount
			<< ", orr_bytes=" << res.binaryOrr.size() << ")\n";
	}
	return 0;
}

// ============================================================================
// 13. Build Infrastructure (`lock`, `provenance`, `bind`, `package`)
// ============================================================================

inline int cmdLock( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
					std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra lock [--status] [--wait|--no-wait] [--class exclusive|shared] "
			   "[--backend flock|fcntl] [--lock <path>] [--socket <path>] [--timeout-ms <ms>] "
			   "[--] [<cmd...>] [--json]\n";
		return 0;
	}
	bool statusOnly = false;
	bool waitForLock = true;
	uint32_t timeoutMs = 0u; // 0 = unlimited (jobs run as long as needed while holding the lock)
	engine::build::MachineLockClass lockClass = engine::build::MachineLockClass::Exclusive;
	engine::build::MachineLockBackend backend = engine::build::MachineLockBackend::Flock;
	std::filesystem::path lockPath = ctx.repoRoot / ctx.config.defaultLockPath;
	std::filesystem::path brokerSocketPath = ctx.repoRoot / "Saved" / "OrraMetal" / "ResourceBroker.sock";
	{
		auto reg = cliRegistry( ctx.orraRoot );
		if ( auto bcfg = engine::build::broker::DeterministicResourceBrokerConfig::loadDefaultConfig( reg ); bcfg ) {
			brokerSocketPath = ctx.repoRoot / bcfg.value()->socketPath;
		}
	}
	std::vector<std::string> childCmd;

	for ( size_t i = 0u; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--" ) {
			for ( size_t k = i + 1u; k < args.size(); ++k ) {
				childCmd.push_back( args[k] );
			}
			break;
		}
		if ( !childCmd.empty() ) {
			childCmd.push_back( a );
			continue;
		}
		if ( a == "--status" ) {
			statusOnly = true;
		} else if ( a == "--wait" ) {
			waitForLock = true;
		} else if ( a == "--no-wait" ) {
			waitForLock = false;
		} else if ( a == "--class" && i + 1u < args.size() ) {
			const std::string c = toLowerAscii( args[++i] );
			if ( c == "exclusive" ) {
				lockClass = engine::build::MachineLockClass::Exclusive;
			} else if ( c == "shared" ) {
				lockClass = engine::build::MachineLockClass::Shared;
			} else {
				return emitError( ctx, out, err, 2, "lock", "expected --class exclusive|shared" );
			}
		} else if ( a == "--backend" && i + 1u < args.size() ) {
			const std::string b = toLowerAscii( args[++i] );
			if ( b == "flock" ) {
				backend = engine::build::MachineLockBackend::Flock;
			} else if ( b == "fcntl" ) {
				backend = engine::build::MachineLockBackend::Fcntl;
			} else {
				return emitError( ctx, out, err, 2, "lock", "expected --backend flock|fcntl" );
			}
		} else if ( a == "--lock" && i + 1u < args.size() ) {
			lockPath = args[++i];
		} else if ( a == "--socket" && i + 1u < args.size() ) {
			brokerSocketPath = args[++i];
		} else if ( a == "--timeout-ms" && i + 1u < args.size() ) {
			if ( !parseUint32Strict( args[++i], timeoutMs ) ) {
				return emitError( ctx, out, err, 2, "lock", "invalid --timeout-ms integer" );
			}
		} else if ( !a.empty() && a[0] != '-' ) {
			childCmd.push_back( a );
		} else {
			return emitError( ctx, out, err, 2, "lock", "unknown option: " + a );
		}
	}

	if ( statusOnly || childCmd.empty() ) {
		auto stRes = engine::build::MachineLock::probeLockState( lockPath, backend );
		if ( !stRes ) {
			return emitError( ctx, out, err, 1, "lock", stRes.error().format() );
		}
		auto memRes = engine::build::queryFreePhysicalMemoryGib();
		const double freeGib = memRes ? memRes.value() : 0.0;

		std::optional<engine::build::broker::BrokerDaemonStatus> brokerSt;
		if ( auto cliRes = engine::build::broker::BrokerClient::connect( brokerSocketPath, 150u ); cliRes ) {
			auto cli = std::move( cliRes ).value();
			if ( auto st = cli.status( 500u ); st ) {
				brokerSt = std::move( st ).value();
			}
		}

		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "lock_path" );
			j.str( lockPath.string() );
			j.ch( ',' );
			j.key( "state" );
			j.str( engine::build::machineLockStateName( stRes.value() ) );
			j.ch( ',' );
			j.key( "free_physical_gib" );
			j.num( freeGib );
			j.ch( ',' );
			j.key( "broker_connected" );
			j.boolean( brokerSt.has_value() );
			if ( brokerSt.has_value() ) {
				j.ch( ',' );
				j.key( "broker_active" );
				j.u64( brokerSt->activeCount );
				j.ch( ',' );
				j.key( "broker_waiting" );
				j.u64( brokerSt->waitCount );
				j.ch( ',' );
				j.key( "broker_used_gpu" );
				j.u64( brokerSt->usedGpuSlots );
				j.ch( ',' );
				j.key( "broker_used_cpu" );
				j.u64( brokerSt->usedCpuSlots );
			}
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "lock (" << lockPath.string() << "): state="
				<< engine::build::machineLockStateName( stRes.value() ) << ", free_ram_gib=" << freeGib;
			if ( brokerSt.has_value() ) {
				out << ", broker(active=" << brokerSt->activeCount << ", waiting=" << brokerSt->waitCount << ")";
			}
			out << '\n';
		}
		return 0;
	}

	// Coordinate with DeterministicResourceBroker daemon when active.
	std::optional<engine::build::broker::BrokerClient> brokerClient;
	uint64_t brokerLeaseId = 0u;
	if ( auto cliRes = engine::build::broker::BrokerClient::connect( brokerSocketPath, 150u ); cliRes ) {
		auto cli = std::move( cliRes ).value();
		engine::build::broker::ResourceRequest breq{};
		breq.jobClass = ( lockClass == engine::build::MachineLockClass::Exclusive )
							? engine::build::broker::JobClass::Exclusive
							: engine::build::broker::JobClass::Shared;
		breq.gpuSlots = ( lockClass == engine::build::MachineLockClass::Exclusive ) ? 1u : 0u;
		breq.cpuSlots = 1u;
		breq.pgid = static_cast<int32_t>( ::getpgrp() );
		breq.label = childCmd.front();
		auto leaseRes = waitForLock ? cli.acquireBlocking( breq, 3600000u ) : cli.submitAcquire( breq, 1000u );
		if ( !leaseRes ) {
			return emitError( ctx, out, err, 1, "lock", leaseRes.error().format() );
		}
		if ( leaseRes.value().status != engine::build::broker::BrokerStatus::Admitted ) {
			return emitError(
				ctx, out, err, 1, "lock",
				std::string( "resource broker refused lease: " ) +
					std::string( engine::build::broker::brokerStatusName( leaseRes.value().status ) ) +
					( leaseRes.value().detail.empty() ? "" : ( " (" + leaseRes.value().detail + ")" ) ) );
		}
		brokerLeaseId = leaseRes.value().leaseId;
		brokerClient.emplace( std::move( cli ) );
	}

	auto releaseBroker = [&]() noexcept {
		if ( brokerClient.has_value() && brokerLeaseId != 0u ) {
			(void)brokerClient->release( brokerLeaseId, 1000u );
			brokerLeaseId = 0u;
		}
	};

	engine::build::MachineLockOptions lopts{};
	lopts.backend = backend;
	lopts.lockClass = lockClass;
	lopts.makeInheritable = true;
	auto lockRes = waitForLock ? engine::build::MachineLock::acquire( lockPath, lopts )
							   : engine::build::MachineLock::tryAcquire( lockPath, lopts );
	if ( !lockRes ) {
		releaseBroker();
		return emitError( ctx, out, err, 1, "lock", lockRes.error().format() );
	}
	auto lock = std::move( lockRes ).value();
	const auto envGuard = lock.exportJobFdEnv();
	(void)envGuard;

	// Live CLI execution (non-JSON, non-captured, no explicit timeout): stream stdout/stderr
	// directly with zero pipe buffering and zero timeout so external JobStore callers see `[job] started`
	// immediately and `lockHolder()` / `lockWaiters()` distinguish waiting `orra lock` processes.
	if ( !ctx.jsonOutput && !ctx.captureOutput && timeoutMs == 0u ) {
		std::vector<char*> cArgv;
		cArgv.reserve( childCmd.size() + 1u );
		for ( const auto& a : childCmd ) {
			cArgv.push_back( const_cast<char*>( a.c_str() ) );
		}
		cArgv.push_back( nullptr );

		if ( !brokerClient.has_value() ) {
			// Replace process image directly while preserving the inheritable MachineLock fd.
			::execvp( childCmd[0].c_str(), cArgv.data() );
			err << "orra lock: execvp(" << childCmd[0] << ") failed: " << std::strerror( errno ) << '\n';
			return 127;
		}

		pid_t pid = -1;
		const int spawnRc = ::posix_spawnp( &pid, childCmd[0].c_str(), nullptr, nullptr, cArgv.data(), environ );
		if ( spawnRc != 0 ) {
			releaseBroker();
			err << "orra lock: posix_spawnp(" << childCmd[0] << ") failed: " << std::strerror( spawnRc ) << '\n';
			return 127;
		}
		int status = 0;
		while ( ::waitpid( pid, &status, 0 ) < 0 ) {
			if ( errno != EINTR ) {
				break;
			}
		}
		releaseBroker();
		if ( WIFEXITED( status ) ) {
			return WEXITSTATUS( status );
		}
		if ( WIFSIGNALED( status ) ) {
			return 128 + WTERMSIG( status );
		}
		return 1;
	}

	engine::build::SubprocessSpec sp{};
	sp.argv = std::move( childCmd );
	sp.workingDir = ctx.repoRoot;
	sp.inheritedLockFd = lock.rawFd();
	sp.timeoutMs = timeoutMs;
	sp.extraEnv.emplace_back( std::string( engine::build::kDefaultJobFdEnvVar ), std::to_string( lock.rawFd() ) );
	sp.extraEnv.emplace_back( std::string( engine::build::kDefaultJobClassEnvVar ),
							  std::string( engine::build::machineLockClassName( lockClass ) ) );
	auto runRes = engine::build::runSubprocess( sp );
	releaseBroker();
	if ( !runRes ) {
		return emitError( ctx, out, err, 1, "lock", runRes.error().format() );
	}
	const auto& sr = runRes.value();
	if ( ctx.jsonOutput ) {
		JsonBuilder j;
		j.ch( '{' );
		j.key( "schema_version" );
		j.u64( 1u );
		j.ch( ',' );
		j.key( "ok" );
		j.boolean( sr.succeeded() );
		j.ch( ',' );
		j.key( "exit_code" );
		j.i64( sr.exitCode );
		j.ch( ',' );
		j.key( "duration_ms" );
		j.u64( sr.durationMs );
		j.ch( ',' );
		j.key( "stdout" );
		j.str( sr.stdoutText );
		j.ch( ',' );
		j.key( "stderr" );
		j.str( sr.stderrText );
		j.ch( '}' );
		out << j.take() << '\n';
	} else {
		if ( !sr.stdoutText.empty() ) {
			out << sr.stdoutText;
		}
		if ( !sr.stderrText.empty() ) {
			err << sr.stderrText;
		}
	}
	return sr.succeeded() ? 0 : ( sr.exitCode != 0 ? sr.exitCode : 1 );
}

inline int cmdProvenance( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
						  std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra provenance <--id|--verify|--build|hash [file]|depfile <file.d>|snapshot ...> "
			   "[--builds-dir <dir>] [--json]\n";
		return 0;
	}
	std::string action = "hash";
	size_t idx = 0u;
	if ( !args.empty() && !args[0].empty() ) {
		if ( args[0] == "--id" || args[0] == "id" ) {
			action = "id";
			idx = 1u;
		} else if ( args[0] == "--verify" || args[0] == "verify" ) {
			action = "verify";
			idx = 1u;
		} else if ( args[0] == "--build" || args[0] == "build" ) {
			action = "build";
			idx = 1u;
		} else if ( args[0][0] != '-' ) {
			action = args[0];
			idx = 1u;
		}
	}

	engine::build::BuildProvenanceAndPackagerConfig bcfg{};
	engine::build::ProvenanceGuard guard( bcfg );

	if ( action == "id" || action == "verify" ) {
		std::filesystem::path buildsDir = ctx.repoRoot / "Saved" / "OrraMetal" / "Builds";
		for ( size_t i = idx; i < args.size(); ++i ) {
			if ( args[i] == "--builds-dir" && i + 1u < args.size() ) {
				buildsDir = args[++i];
			} else if ( args[i] == "--id" || args[i] == "--verify" ) {
				continue;
			} else {
				return emitError( ctx, out, err, 2, "provenance " + action, "unknown option: " + args[i] );
			}
		}

		auto emitRejected = [&]( std::string_view reason ) -> int {
			if ( ctx.jsonOutput ) {
				JsonBuilder j;
				j.ch( '{' );
				j.key( "schema_version" );
				j.u64( 1u );
				j.ch( ',' );
				j.key( "ok" );
				j.boolean( false );
				j.ch( ',' );
				j.key( "reason" );
				j.str( reason );
				j.ch( '}' );
				out << j.take() << '\n';
			} else {
				out << "build rejected — " << reason << '\n';
			}
			return 1;
		};

		std::error_code ec;
		if ( !std::filesystem::is_directory( buildsDir, ec ) || ec ) {
			return emitRejected( "unverified build, run OrraMetal/build.sh" );
		}
		std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> records;
		for ( const auto& de : std::filesystem::directory_iterator( buildsDir, ec ) ) {
			if ( !ec && de.is_regular_file( ec ) && de.path().extension() == ".json" ) {
				records.emplace_back( de.last_write_time( ec ), de.path() );
			}
		}
		if ( records.empty() ) {
			return emitRejected( "unverified build, run OrraMetal/build.sh" );
		}
		std::sort( records.begin(), records.end(), []( const auto& a, const auto& b ) {
			if ( a.first != b.first ) {
				return a.first > b.first;
			}
			return a.second.filename().string() > b.second.filename().string();
		} );

		const std::filesystem::path latestPath = records.front().second;
		auto parsed = engine::core::parseConfigFile( latestPath );
		if ( !parsed || !parsed.value().isObject() ) {
			return emitRejected( "unreadable input, malformed dependency or record failure" );
		}
		const auto& root = parsed.value().asObject();

		// Build reverse map input -> unit for clear "stale <product> after <input>" diagnostics.
		std::unordered_map<std::string, std::string> inputToUnit;
		if ( const auto* unitsVal = root.find( "units" ); unitsVal && unitsVal->isObject() ) {
			const auto& unitsObj = unitsVal->asObject();
			for ( size_t ui = 0u; ui < unitsObj.size(); ++ui ) {
				const auto& um = unitsObj.memberAt( ui );
				inputToUnit.emplace( um.key, um.key );
				if ( um.value.isArray() ) {
					for ( size_t di = 0u; di < um.value.asArray().size(); ++di ) {
						const auto& dep = um.value.asArray()[di];
						if ( dep.isString() ) {
							inputToUnit.emplace( dep.asString(), um.key );
						}
					}
				}
			}
		}

		std::vector<std::pair<std::string, std::string>> expectedHashes;
		std::string primaryProduct = "build";
		if ( const auto* shaVal = root.find( "sha256" ); shaVal && shaVal->isObject() ) {
			const auto& shaObj = shaVal->asObject();
			expectedHashes.reserve( shaObj.size() );
			for ( size_t si = 0u; si < shaObj.size(); ++si ) {
				const auto& sm = shaObj.memberAt( si );
				if ( sm.value.isString() ) {
					expectedHashes.emplace_back( sm.key, sm.value.asString() );
					if ( sm.key.starts_with( "Saved/" ) && !sm.key.ends_with( ".metal" ) &&
						 !sm.key.ends_with( ".metallib" ) ) {
						primaryProduct = sm.key;
					}
				}
			}
		} else {
			// Support v1 SignedBuildSnapshot schema (`output` + `inputs`).
			if ( const auto* outVal = root.find( "output" ); outVal && outVal->isObject() ) {
				const auto* pv = outVal->asObject().find( "path" );
				const auto* hv = outVal->asObject().find( "sha256" );
				if ( pv && pv->isString() && hv && hv->isString() ) {
					primaryProduct = pv->asString();
					expectedHashes.emplace_back( pv->asString(), hv->asString() );
				}
			}
			if ( const auto* insVal = root.find( "inputs" ); insVal && insVal->isArray() ) {
				for ( size_t ii = 0u; ii < insVal->asArray().size(); ++ii ) {
					const auto& item = insVal->asArray()[ii];
					if ( !item.isObject() ) {
						continue;
					}
					const auto* pv = item.asObject().find( "path" );
					const auto* hv = item.asObject().find( "sha256" );
					if ( pv && pv->isString() && hv && hv->isString() ) {
						expectedHashes.emplace_back( pv->asString(), hv->asString() );
					}
				}
			}
		}

		if ( expectedHashes.empty() ) {
			return emitRejected( "unreadable input, malformed dependency or record failure" );
		}

		for ( const auto& [relPath, expectedHex] : expectedHashes ) {
			const std::filesystem::path fullPath =
				std::filesystem::path( relPath ).is_absolute() ? std::filesystem::path( relPath )
															   : ( ctx.repoRoot / relPath );
			auto hRes = engine::build::ProvenanceGuard::hashFileVerified( fullPath, bcfg.maxTotalSnapshotBytes,
																		  bcfg.packagerRejectSymlinks, false );
			if ( !hRes ) {
				if ( hRes.error().status == engine::build::BuildGuardStatus::ConcurrentEditDetected ) {
					return emitRejected( "changed during read " + relPath );
				}
				if ( relPath.starts_with( "Saved/" ) ) {
					return emitRejected( "unverified " + relPath + ", run OrraMetal/build.sh" );
				}
				const auto it = inputToUnit.find( relPath );
				const std::string product = ( it != inputToUnit.end() ) ? it->second : primaryProduct;
				return emitRejected( "stale " + product + " after " + relPath );
			}
			if ( toLowerAscii( hRes.value().sha256.toHex() ) != toLowerAscii( expectedHex ) ) {
				if ( relPath.starts_with( "Saved/" ) ) {
					return emitRejected( "unverified " + relPath + ", run OrraMetal/build.sh" );
				}
				const auto it = inputToUnit.find( relPath );
				const std::string product = ( it != inputToUnit.end() ) ? it->second : primaryProduct;
				return emitRejected( "stale " + product + " after " + relPath );
			}
		}

		std::string buildId = latestPath.stem().string();
		if ( const auto* rd = root.find( "record_digest" ); rd && rd->isString() && !rd->asString().empty() ) {
			buildId = rd->asString();
		}

		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "id" );
			j.str( buildId );
			j.ch( ',' );
			j.key( "record_path" );
			j.str( latestPath.string() );
			j.ch( ',' );
			j.key( "verified_files" );
			j.u64( expectedHashes.size() );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << buildId << '\n';
		}
		return 0;
	}

	if ( action == "build" ) {
		engine::build::BuildSnapshotSpec spec{};
		spec.rootDir = ctx.repoRoot;
		spec.producer = "orra-cli";
		spec.targetName = "build";
		std::filesystem::path buildsDir = ctx.repoRoot / "Saved" / "OrraMetal" / "Builds";
		std::vector<std::filesystem::path> depFiles;
		for ( size_t i = idx; i < args.size(); ++i ) {
			const auto& a = args[i];
			if ( a == "--producer" && i + 1u < args.size() ) {
				spec.producer = args[++i];
			} else if ( a == "--target" && i + 1u < args.size() ) {
				spec.targetName = args[++i];
			} else if ( a == "--out" && i + 1u < args.size() ) {
				spec.outputPath = args[++i];
			} else if ( a == "--builds-dir" && i + 1u < args.size() ) {
				buildsDir = args[++i];
			} else if ( a == "--dep" && i + 1u < args.size() ) {
				depFiles.emplace_back( args[++i] );
			} else if ( !a.empty() && a[0] != '-' ) {
				spec.inputPaths.emplace_back( a );
			} else {
				return emitError( ctx, out, err, 2, "provenance build", "unknown option: " + a );
			}
		}
		for ( const auto& df : depFiles ) {
			std::string depText;
			std::string ioErr;
			if ( !readTextFile( df, depText, ioErr ) ) {
				return emitError( ctx, out, err, 1, "provenance build", ioErr );
			}
			auto parsedDep = engine::build::ProvenanceGuard::parseDepfile( depText );
			if ( !parsedDep ) {
				return emitError( ctx, out, err, 1, "provenance build", parsedDep.error().format() );
			}
			for ( const auto& d : parsedDep.value().dependencies ) {
				spec.inputPaths.emplace_back( d );
			}
		}
		if ( spec.outputPath.empty() ) {
			spec.outputPath = ctx.orraRoot / "Engine" / "Config" / "CLI" / "orra_cli_config.json";
		}
		auto snapRes = guard.createSignedBuildSnapshot( spec );
		if ( !snapRes ) {
			return emitError( ctx, out, err, 1, "provenance build", snapRes.error().format() );
		}
		auto wRes = guard.writeImmutableBuildRecord( buildsDir, snapRes.value() );
		if ( !wRes ) {
			return emitError( ctx, out, err, 1, "provenance build", wRes.error().format() );
		}
		const std::string digestHex = snapRes.value().recordDigest.toHex();
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "id" );
			j.str( digestHex );
			j.ch( ',' );
			j.key( "record_digest" );
			j.str( digestHex );
			j.ch( ',' );
			j.key( "inputs_tree_digest" );
			j.str( snapRes.value().inputsTreeDigest.toHex() );
			j.ch( ',' );
			j.key( "written_record_path" );
			j.str( wRes.value().string() );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << digestHex << '\n';
		}
		return 0;
	}

	if ( action == "hash" ) {
		const std::filesystem::path target =
			( idx < args.size() ) ? std::filesystem::path( args[idx] )
								  : ( ctx.orraRoot / "Engine" / "Config" / "CLI" / "orra_cli_config.json" );
		auto hRes = engine::build::ProvenanceGuard::hashFileVerified( target, bcfg.maxSingleInputBytes );
		if ( !hRes ) {
			return emitError( ctx, out, err, 1, "provenance hash", hRes.error().format() );
		}
		const auto& rec = hRes.value();
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "path" );
			j.str( rec.path );
			j.ch( ',' );
			j.key( "size_bytes" );
			j.u64( rec.stamp.sizeBytes );
			j.ch( ',' );
			j.key( "inode" );
			j.u64( rec.stamp.inode );
			j.ch( ',' );
			j.key( "sha256" );
			j.str( rec.sha256.toHex() );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << rec.sha256.toHex() << "  " << rec.path << '\n';
		}
		return 0;
	}

	if ( action == "depfile" ) {
		if ( idx >= args.size() ) {
			return emitError( ctx, out, err, 2, "provenance depfile", "missing depfile path" );
		}
		std::string depText;
		std::string ioErr;
		if ( !readTextFile( args[idx], depText, ioErr ) ) {
			return emitError( ctx, out, err, 1, "provenance depfile", ioErr );
		}
		auto parsed = engine::build::ProvenanceGuard::parseDepfile( depText );
		if ( !parsed ) {
			return emitError( ctx, out, err, 1, "provenance depfile", parsed.error().format() );
		}
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "target" );
			j.str( parsed.value().target );
			j.ch( ',' );
			j.key( "dependencies" );
			j.strArray( parsed.value().dependencies );
			j.ch( ',' );
			j.key( "phony_targets" );
			j.strArray( parsed.value().phonyTargets );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "provenance depfile: target=" << parsed.value().target
				<< ", deps=" << parsed.value().dependencies.size() << '\n';
		}
		return 0;
	}

	if ( action == "snapshot" ) {
		engine::build::BuildSnapshotSpec spec{};
		spec.rootDir = ctx.repoRoot;
		std::filesystem::path buildsDir;
		for ( size_t i = idx; i < args.size(); ++i ) {
			const auto& a = args[i];
			if ( a == "--producer" && i + 1u < args.size() ) {
				spec.producer = args[++i];
			} else if ( a == "--target" && i + 1u < args.size() ) {
				spec.targetName = args[++i];
			} else if ( a == "--out" && i + 1u < args.size() ) {
				spec.outputPath = args[++i];
			} else if ( a == "--builds-dir" && i + 1u < args.size() ) {
				buildsDir = args[++i];
			} else if ( !a.empty() && a[0] != '-' ) {
				spec.inputPaths.emplace_back( a );
			} else {
				return emitError( ctx, out, err, 2, "provenance snapshot", "unknown option: " + a );
			}
		}
		auto snapRes = guard.createSignedBuildSnapshot( spec );
		if ( !snapRes ) {
			return emitError( ctx, out, err, 1, "provenance snapshot", snapRes.error().format() );
		}
		std::filesystem::path writtenPath;
		if ( !buildsDir.empty() ) {
			auto wRes = guard.writeImmutableBuildRecord( buildsDir, snapRes.value() );
			if ( !wRes ) {
				return emitError( ctx, out, err, 1, "provenance snapshot", wRes.error().format() );
			}
			writtenPath = wRes.value();
		}
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "record_digest" );
			j.str( snapRes.value().recordDigest.toHex() );
			j.ch( ',' );
			j.key( "inputs_tree_digest" );
			j.str( snapRes.value().inputsTreeDigest.toHex() );
			j.ch( ',' );
			j.key( "written_record_path" );
			j.str( writtenPath.string() );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "provenance snapshot: " << snapRes.value().recordDigest.toHex() << '\n';
		}
		return 0;
	}

	return emitError( ctx, out, err, 2, "provenance", "unknown provenance action: " + action );
}

inline int cmdBind( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
					std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra bind [--source-dir <dir>] [--out-dir <dir>] [--jobs <n>] "
			   "[--build-dir <dir>] [--out <binary>] [--host-unit <name=src.cpp>]... [--unit <name=src.cpp>]... "
			   "[--isystem <dir>]... [--allow-partial] [--json]\n"
			   "In an explicit build the first --unit is the host unless --host-unit is supplied.\n";
		return 0;
	}
	engine::build::BuildProvenanceAndPackagerConfig bcfg{};
	{
		auto reg = cliRegistry( ctx.orraRoot );
		if ( auto loaded = engine::build::BuildProvenanceAndPackagerConfig::loadDefaultConfig( reg ); loaded ) {
			bcfg = *loaded.value();
		} else if ( loaded.error().code != engine::core::ConfigErrorCode::FileNotFound ) {
			return emitError( ctx, out, err, 1, "bind", loaded.error().format() );
		}
	}

	engine::build::BindingBuildSpec spec{};
	spec.rootDir = ctx.orraRoot;
	spec.buildDir = ctx.repoRoot / "Saved" / "OrraMetal" / "BindingsBuild";
	spec.includeDirs.push_back( ctx.orraRoot );
	spec.configKey = "orra-cli-bind";

	std::filesystem::path sourceDir;
	std::filesystem::path outDir;
	std::filesystem::path explicitBuildDir;
	std::filesystem::path explicitOutBinary;
	std::optional<uint32_t> jobsOpt;
	std::vector<std::filesystem::path> extraIsystemDirs;

	for ( size_t i = 0u; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--source-dir" && i + 1u < args.size() ) {
			sourceDir = args[++i];
		} else if ( a == "--out-dir" && i + 1u < args.size() ) {
			outDir = args[++i];
		} else if ( a == "--allow-partial" ) {
			spec.allowPartial = true;
		} else if ( a == "--jobs" && i + 1u < args.size() ) {
			uint32_t j = 0u;
			if ( !parseUint32Strict( args[++i], j ) || !j ) {
				return emitError( ctx, out, err, 2, "bind", "invalid --jobs integer" );
			}
			jobsOpt = j;
		} else if ( a == "--build-dir" && i + 1u < args.size() ) {
			explicitBuildDir = args[++i];
		} else if ( a == "--out" && i + 1u < args.size() ) {
			explicitOutBinary = args[++i];
		} else if ( a == "--isystem" && i + 1u < args.size() ) {
			extraIsystemDirs.emplace_back( args[++i] );
		} else if ( a == "-I" && i + 1u < args.size() ) {
			spec.includeDirs.emplace_back( args[++i] );
		} else if ( ( a == "--unit" || a == "--host-unit" ) && i + 1u < args.size() ) {
			const std::string item = args[++i];
			const size_t eq = item.find( '=' );
			if ( eq == std::string::npos || eq == 0u || eq + 1u >= item.size() ) {
				return emitError( ctx, out, err, 2, "bind", a + " expects <name=source_path>" );
			}
			engine::build::BindingUnitSpec u{};
			u.name = item.substr( 0u, eq );
			u.sourcePath = item.substr( eq + 1u );
			u.isHostUnit = a == "--host-unit";
			if ( u.sourcePath.is_relative() )
				u.sourcePath = ctx.repoRoot / u.sourcePath;
			for ( const auto& added : spec.units )
				if ( added.name == u.name )
					return emitError( ctx, out, err, 2, "bind", "duplicate unit name " + u.name );
			spec.units.push_back( std::move( u ) );
		} else {
			return emitError( ctx, out, err, 2, "bind", "unknown option: " + a );
		}
	}

	const uint32_t parallelJobs = jobsOpt.value_or( bcfg.bindingParallelJobs );
	bcfg.bindingParallelJobs = parallelJobs;

	if ( !spec.units.empty() ) {
		if ( !sourceDir.empty() )
			return emitError( ctx, out, err, 2, "bind", "choose --source-dir or explicit units" );
		if ( explicitOutBinary.empty() && outDir.empty() )
			return emitError( ctx, out, err, 2, "bind", "explicit units require --out or --out-dir" );
		// The engine localizes non-host objects. Keep the entry point and shared
		// registration symbols public while retaining module-local statics.
		if ( std::none_of( spec.units.begin(), spec.units.end(), []( const auto& u ) { return u.isHostUnit; } ) )
			spec.units.front().isHostUnit = true;
	}
	// Directory-discovery parallel incremental build (`--source-dir <dir> [--out-dir <dir>] [--jobs <n>]`).
	if ( !sourceDir.empty() ) {
		std::error_code ec;
		if ( !std::filesystem::is_directory( sourceDir, ec ) && !sourceDir.is_absolute() ) {
			sourceDir = ctx.repoRoot / sourceDir;
		}
		if ( !std::filesystem::is_directory( sourceDir, ec ) || ec ) {
			return emitError( ctx, out, err, 1, "bind", "source directory not found: " + sourceDir.string() );
		}
		if ( auto canon = std::filesystem::weakly_canonical( sourceDir, ec ); !ec ) {
			sourceDir = canon;
		}

		if ( !outDir.empty() && !outDir.is_absolute() ) {
			outDir = ctx.repoRoot / outDir;
		}
		std::filesystem::path buildDir =
			!explicitBuildDir.empty()
				? explicitBuildDir
				: ( !outDir.empty() ? ( outDir / "bindings" ) : ( ctx.repoRoot / "Saved" / "OrraMetal" / "BindingsBuild" ) );
		std::filesystem::path outputBinary =
			!explicitOutBinary.empty()
				? explicitOutBinary
				: ( !outDir.empty() ? ( outDir / "orra-bind" ) : ( buildDir / "orra-bind" ) );
		if ( !buildDir.is_absolute() ) {
			buildDir = ctx.repoRoot / buildDir;
		}
		if ( !outputBinary.is_absolute() ) {
			outputBinary = ctx.repoRoot / outputBinary;
		}

		std::filesystem::create_directories( buildDir, ec );
		if ( ec ) {
			return emitError( ctx, out, err, 1, "bind", "failed to create bindings build dir: " + ec.message() );
		}
		if ( outputBinary.has_parent_path() ) {
			std::filesystem::create_directories( outputBinary.parent_path(), ec );
		}

		struct SourceUnit {
			std::string name{};
			std::string filename{};
			std::filesystem::path sourcePath{};
			bool isHost = false;
		};
		std::vector<SourceUnit> units;
		const std::filesystem::path hostSrc = sourceDir / "bindings.cpp";
		if ( std::filesystem::is_regular_file( hostSrc, ec ) && !ec ) {
			units.push_back( SourceUnit{ "bindings", hostSrc.filename().string(), hostSrc, true } );
		}
		const std::filesystem::path bindingsDir = sourceDir / "Bindings";
		if ( std::filesystem::is_directory( bindingsDir, ec ) && !ec ) {
			std::vector<std::filesystem::path> bindingFiles;
			for ( const auto& de : std::filesystem::directory_iterator( bindingsDir, ec ) ) {
				if ( ec || !de.is_regular_file( ec ) ) {
					continue;
				}
				const std::string ext = de.path().extension().string();
				if ( ext == ".cpp" || ext == ".mm" ) {
					bindingFiles.push_back( de.path() );
				}
			}
			std::sort( bindingFiles.begin(), bindingFiles.end() );
			for ( const auto& bf : bindingFiles ) {
				units.push_back( SourceUnit{ bf.stem().string(), bf.filename().string(), bf, false } );
			}
		}
		// Each ordinal owns its .o and .d files, including during parallel builds.
		std::unordered_set<std::string> distinct;
		for ( const auto& unit : units )
			if ( !distinct.insert( unit.name ).second )
				return emitError( ctx, out, err, 2, "bind", "duplicate unit name " + unit.name );
		if ( units.empty() ) {
			return emitError( ctx, out, err, 1, "bind",
							  "no bindings.cpp or Bindings/*.{cpp,mm} units found in: " + sourceDir.string() );
		}

		// Detect enclosing namespace of `extern const char* const missingDomains;` from host source.
		std::optional<std::string> missingDomainsNs;
		if ( units.front().isHost ) {
			std::string hostText;
			std::string readErr;
			if ( readTextFile( units.front().sourcePath, hostText, readErr ) &&
				 hostText.find( "missingDomains" ) != std::string::npos ) {
				std::istringstream iss( hostText );
				std::string line;
				std::string currentNs;
				while ( std::getline( iss, line ) ) {
					std::string trimmed = engine::graph::authoring_detail::trimAscii( line );
					if ( trimmed.starts_with( "namespace " ) && trimmed.find( '{' ) != std::string::npos ) {
						const size_t bracePos = trimmed.find( '{' );
						const std::string candidate =
							engine::graph::authoring_detail::trimAscii( std::string_view( trimmed ).substr( 10u, bracePos - 10u ) );
						if ( !candidate.empty() ) {
							currentNs = candidate;
						}
					}
					if ( trimmed.find( "extern const char* const missingDomains" ) != std::string::npos ) {
						missingDomainsNs = currentNs;
						break;
					}
				}
			}
		}

		// The directory and explicit paths share module isolation, dependency
		// discovery, verified inputs and the compiler settings on the same spec.
		engine::build::BindingBuilder builder( bcfg );
		spec.rootDir = ctx.repoRoot;
		spec.buildDir = buildDir;
		spec.includeDirs = { sourceDir };
		auto systemInclude = [&]( const std::filesystem::path& dir ) {
			spec.commonFlags.push_back( "-isystem" );
			spec.commonFlags.push_back( dir.string() );
		};
		systemInclude( ctx.orraRoot / "Engine" / "Compat" );
		systemInclude( ctx.orraRoot );
		systemInclude( ctx.orraRoot / "Engine" / "Core" );
		for ( const auto& dir : extraIsystemDirs )
			systemInclude( dir );

		struct CompiledUnitOutcome {
			std::string name{};
			std::string filename{};
			std::filesystem::path sourcePath{};
			std::filesystem::path objectPath{};
			bool isHost = false;
			engine::build::BindingUnitStatus status = engine::build::BindingUnitStatus::UpToDate;
			std::vector<std::string> frameworks{};
			std::vector<std::string> libraries{};
			std::vector<std::string> boundHeaders{};
			std::string firstError{};
			std::string stderrText{};
		};

		auto compileOneTu = [&]( const SourceUnit& u ) -> CompiledUnitOutcome {
			CompiledUnitOutcome res{};
			res.name = u.name;
			res.filename = u.filename;
			res.sourcePath = u.sourcePath;
			res.isHost = u.isHost;
			auto built = builder.compileUnit( spec, { u.name, u.sourcePath, u.isHost, {} } );
			if ( !built ) {
				res.status = engine::build::BindingUnitStatus::CompileFailed;
				res.stderrText = res.firstError = built.error().format();
			} else {
				auto& unit = built.value();
				res.status = unit.status;
				res.objectPath = std::move( unit.objectPath );
				res.frameworks = std::move( unit.frameworks );
				res.libraries = std::move( unit.libraries );
				res.firstError = std::move( unit.firstError );
				res.stderrText = std::move( unit.stderrText );
			}
			if ( res.status == engine::build::BindingUnitStatus::CompileFailed ) {
				std::string text, readErr;
				if ( readTextFile( u.sourcePath, text, readErr ) )
					res.boundHeaders = engine::build::BindingBuilder::extractBoundHeaders( text );
			}
			return res;
		};

		engine::core::AllCoreRuntimeConfig policy;
		{
			auto reg = cliRegistry( ctx.orraRoot );
			auto configured = engine::core::AllCoreRuntimeConfig::loadDefaultConfig( reg );
			if ( configured )
				policy = *configured.value();
			else if ( configured.error().code != engine::core::ConfigErrorCode::FileNotFound )
				return emitError( ctx, out, err, 1, "bind", configured.error().format() );
		}
		std::vector<CompiledUnitOutcome> results( units.size() );
		// Limit concurrent compiler processes and keep the actual team grant visible.
		const uint32_t granted = engine::core::allCoreTeam( &policy ).parallelForRangesDynamic(
			units.size(), 1u,
			[&]( size_t begin, size_t end, uint32_t ) {
				for ( size_t i = begin; i < end; ++i )
					results[i] = compileOneTu( units[i] );
			},
			parallelJobs );

		uint32_t compiledUnits = 0u;
		uint32_t upToDateUnits = 0u;
		uint32_t failedCompileUnits = 0u;
		uint32_t failedLinkUnits = 0u;
		std::vector<size_t> hostIndices;
		std::vector<size_t> bindingIndices;
		for ( size_t i = 0u; i < results.size(); ++i ) {
			const auto st = results[i].status;
			if ( st == engine::build::BindingUnitStatus::Compiled ) {
				++compiledUnits;
			} else if ( st == engine::build::BindingUnitStatus::UpToDate ) {
				++upToDateUnits;
			} else {
				++failedCompileUnits;
			}
			if ( st == engine::build::BindingUnitStatus::Compiled ||
				 st == engine::build::BindingUnitStatus::UpToDate ) {
				if ( results[i].isHost ) {
					hostIndices.push_back( i );
				} else {
					bindingIndices.push_back( i );
				}
			}
		}

		if ( units.front().isHost && hostIndices.empty() ) {
			return emitError( ctx, out, err, 1, "bind",
							  "host unit failed to compile: " + results.front().firstError );
		}

		// Generate and compile `missing.cpp` defining `missingDomains` when required by the host unit.
		const std::filesystem::path missingCppPath = buildDir / "missing.cpp";
		std::optional<CompiledUnitOutcome> missingUnit;
		auto syncMissingUnit = [&]() -> bool {
			if ( !missingDomainsNs.has_value() ) {
				return true;
			}
			JsonBuilder mj;
			mj.ch( '[' );
			bool first = true;
			for ( const auto& r : results ) {
				if ( r.isHost ) {
					continue;
				}
				if ( r.status != engine::build::BindingUnitStatus::CompileFailed &&
					 r.status != engine::build::BindingUnitStatus::LinkFailed ) {
					continue;
				}
				if ( !first ) {
					mj.ch( ',' );
				}
				first = false;
				const size_t dot = r.filename.find( '.' );
				const std::string dom = ( dot == std::string::npos ) ? r.name : r.filename.substr( 0u, dot );
				mj.ch( '{' );
				mj.key( "domain" );
				mj.str( dom );
				mj.ch( ',' );
				mj.key( "file" );
				mj.str( r.filename );
				mj.ch( ',' );
				mj.key( "problem" );
				mj.str( r.firstError.empty() ? "build failed" : r.firstError );
				mj.ch( ',' );
				mj.key( "headers" );
				mj.strArray( r.boundHeaders );
				mj.ch( '}' );
			}
			mj.ch( ']' );
			const std::string missingJson = mj.take();

			std::string cpp;
			cpp.reserve( missingJson.size() + 256u );
			cpp.append( "// Auto-generated by orra bind.\n" );
			if ( !missingDomainsNs->empty() ) {
				cpp.append( "namespace " );
				cpp.append( *missingDomainsNs );
				cpp.append( " {\n" );
			}
			cpp.append( "extern const char* const missingDomains;\n" );
			cpp.append( "const char* const missingDomains = " );
			engine::core::detail::appendJsonEscapedString( cpp, missingJson );
			cpp.append( ";\n" );
			if ( !missingDomainsNs->empty() ) {
				cpp.append( "} // namespace " );
				cpp.append( *missingDomainsNs );
				cpp.push_back( '\n' );
			}

			std::string curText;
			std::string curErr;
			if ( !readTextFile( missingCppPath, curText, curErr ) || curText != cpp ) {
				if ( !engine::build::AtomicPackager::atomicWriteText( missingCppPath, cpp, 0644u,
																	  bcfg.packagerFullFsync ) ) {
					return false;
				}
			}
			missingUnit = compileOneTu( SourceUnit{ "missing", "missing.cpp", missingCppPath, true } );
			return missingUnit->status == engine::build::BindingUnitStatus::Compiled ||
				   missingUnit->status == engine::build::BindingUnitStatus::UpToDate;
		};

		if ( !syncMissingUnit() ) {
			return emitError( ctx, out, err, 1, "bind",
							  "failed to compile generated missing.cpp: " +
								  ( missingUnit ? missingUnit->firstError : std::string( "I/O error" ) ) );
		}

		auto collectLinkInputs = [&]( const std::vector<size_t>& indices,
									  std::vector<std::filesystem::path>& outObjs,
									  std::vector<std::string>& outFws,
									  std::vector<std::string>& outLibs ) {
			std::set<std::string> fwSet;
			std::set<std::string> libSet{ "objc" };
			outObjs.clear();
			for ( const size_t idx : indices ) {
				outObjs.push_back( results[idx].objectPath );
				fwSet.insert( results[idx].frameworks.begin(), results[idx].frameworks.end() );
				libSet.insert( results[idx].libraries.begin(), results[idx].libraries.end() );
			}
			if ( missingUnit.has_value() ) {
				outObjs.push_back( missingUnit->objectPath );
			}
			outFws.assign( fwSet.begin(), fwSet.end() );
			outLibs.assign( libSet.begin(), libSet.end() );
		};

		auto runLink = [&]( const std::vector<std::filesystem::path>& objs,
							const std::vector<std::string>& fws,
							const std::vector<std::string>& libs,
							const std::filesystem::path& targetBin ) {
			return builder.runLinkPass( spec, objs, fws, libs, targetBin );
		};

		std::vector<size_t> candidateIndices = hostIndices;
		candidateIndices.insert( candidateIndices.end(), bindingIndices.begin(), bindingIndices.end() );

		std::vector<std::filesystem::path> linkObjs;
		std::vector<std::string> linkFws;
		std::vector<std::string> linkLibs;
		collectLinkInputs( candidateIndices, linkObjs, linkFws, linkLibs );

		// Timestamp comparisons alone can resurrect a removed module or a
		// previously partial binary. Check the actual product and full link plan.
		engine::build::ProvenanceGuard guard( bcfg );
		const auto linkRecord = buildDir / ( outputBinary.filename().string() + ".link.json" );
		const std::string product = outputBinary.lexically_normal().string();
		auto linkKey = [&] {
			std::string plan;
			auto add = [&]( std::string_view s ) { plan.append( s ); plan.push_back( '\0' ); };
			add( engine::build::BindingBuilder::linkDiscoveryVersion );
			add( bcfg.bindingCompilerPath );
			add( bcfg.bindingCxxStd );
			add( bcfg.bindingOptFlag );
			add( bcfg.bindingStackSizeHex );
			add( spec.allowPartial ? "subset" : "complete" );
			for ( const auto& path : linkObjs ) add( path.string() );
			for ( const auto& fw : linkFws ) add( "-framework=" + fw );
			for ( const auto& lib : linkLibs ) add( "-l" + lib );
			return engine::build::BuildSha256::hashString( plan ).toHex();
		};
		const size_t expectedHosts = units.front().isHost ? 1u : 0u;
		const bool alreadyCurrent = bcfg.enabled && !failedCompileUnits && !compiledUnits &&
			guard.loadGuardRecord( linkRecord ) &&
			guard.isCurrent( product, linkKey(), outputBinary, linkObjs ).current;

		bool linked = alreadyCurrent;
		std::vector<size_t> survivingIndices = candidateIndices;
		std::string linkStderr;

		if ( !alreadyCurrent ) {
			const std::filesystem::path stagedBin =
				buildDir / ( outputBinary.filename().string() + ".staged." +
							 std::to_string( static_cast<long long>( ::getpid() ) ) );
			auto linkRes = runLink( linkObjs, linkFws, linkLibs, stagedBin );
			linked = linkRes && linkRes.value().succeeded();
			if ( !linked ) {
				linkStderr = linkRes ? linkRes.value().stderrText : linkRes.error().format();
			}

			// Link-level fault isolation: drop only failing binding units and relink the rest.
			if ( !linked && !bindingIndices.empty() ) {
				std::vector<size_t> goodBindings;
				for ( const size_t bIdx : bindingIndices ) {
					std::vector<size_t> probeIdx = hostIndices;
					probeIdx.push_back( bIdx );
					std::vector<std::filesystem::path> pObjs;
					std::vector<std::string> pFws;
					std::vector<std::string> pLibs;
					collectLinkInputs( probeIdx, pObjs, pFws, pLibs );
					const std::filesystem::path probeBin =
						buildDir / ( ".probe." + results[bIdx].name + "." +
									 std::to_string( static_cast<long long>( ::getpid() ) ) );
					auto probeRes = runLink( pObjs, pFws, pLibs, probeBin );
					(void)::unlink( probeBin.c_str() );
					if ( probeRes && probeRes.value().succeeded() ) {
						goodBindings.push_back( bIdx );
					} else {
						results[bIdx].status = engine::build::BindingUnitStatus::LinkFailed;
						results[bIdx].stderrText = probeRes ? probeRes.value().stderrText : probeRes.error().format();
						results[bIdx].firstError =
							engine::build::BindingBuilder::extractFirstCompilerError( results[bIdx].stderrText );
						std::string srcText;
						std::string srcErr;
						if ( readTextFile( results[bIdx].sourcePath, srcText, srcErr ) ) {
							results[bIdx].boundHeaders = engine::build::BindingBuilder::extractBoundHeaders( srcText );
						}
						++failedLinkUnits;
					}
				}
				survivingIndices = hostIndices;
				survivingIndices.insert( survivingIndices.end(), goodBindings.begin(), goodBindings.end() );
				if ( syncMissingUnit() && !survivingIndices.empty() && survivingIndices.size() < candidateIndices.size() ) {
					collectLinkInputs( survivingIndices, linkObjs, linkFws, linkLibs );
					linkRes = runLink( linkObjs, linkFws, linkLibs, stagedBin );
					linked = linkRes && linkRes.value().succeeded();
					if ( !linked ) {
						linkStderr = linkRes ? linkRes.value().stderrText : linkRes.error().format();
					}
				}
			}

			if ( linked && !spec.accepts( units.size(), survivingIndices.size(), expectedHosts, hostIndices.size() ) ) {
				linked = false;
				if ( linkStderr.empty() ) {
					linkStderr = "Incomplete binding catalog";
					for ( const auto& unit : results )
						if ( !unit.firstError.empty() )
							linkStderr += "\n" + unit.filename + ": " + unit.firstError;
				}
			}
			if ( linked ) {
				auto inst = engine::build::AtomicPackager::atomicInstallBinary( stagedBin, outputBinary,
																				bcfg.packagerFullFsync );
				(void)::unlink( stagedBin.c_str() );
				if ( !inst ) {
					return emitError( ctx, out, err, 1, "bind", inst.error().format() );
				}
				if ( bcfg.enabled && !failedCompileUnits && !failedLinkUnits ) {
					auto tracked = guard.recordProduct( product, linkKey(), outputBinary, linkObjs );
					if ( !tracked )
						return emitError( ctx, out, err, 1, "bind", tracked.error().format() );
					auto saved = guard.saveGuardRecord( linkRecord );
					if ( !saved )
						return emitError( ctx, out, err, 1, "bind", saved.error().format() );
				}
			} else {
				(void)::unlink( stagedBin.c_str() );
			}
		}

		std::vector<std::string> linkedNames;
		if ( linked ) {
			linkedNames.reserve( survivingIndices.size() );
			for ( const size_t idx : survivingIndices ) {
				linkedNames.push_back( results[idx].name );
			}
		}

		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( linked );
			j.ch( ',' );
			j.key( "linked" );
			j.boolean( linked );
			j.ch( ',' );
			j.key( "up_to_date_binary" );
			j.boolean( alreadyCurrent );
			j.ch( ',' );
			j.key( "output" );
			j.str( outputBinary.string() );
			j.ch( ',' );
			j.key( "jobs" );
			j.u64( parallelJobs );
			j.ch( ',' );
			j.key( "workers_granted" );
			j.u64( granted );
			j.ch( ',' );
			j.key( "compiled_units" );
			j.u64( compiledUnits );
			j.ch( ',' );
			j.key( "up_to_date_units" );
			j.u64( upToDateUnits );
			j.ch( ',' );
			j.key( "failed_compile_units" );
			j.u64( failedCompileUnits );
			j.ch( ',' );
			j.key( "failed_link_units" );
			j.u64( failedLinkUnits );
			j.ch( ',' );
			j.key( "linked_units" );
			j.strArray( linkedNames );
			if ( !linkStderr.empty() && !linked ) {
				j.ch( ',' );
				j.key( "link_error" );
				j.str( engine::build::BindingBuilder::extractFirstCompilerError( linkStderr ) );
			}
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "bind: " << ( linked ? ( alreadyCurrent ? "CURRENT" : "LINKED" ) : "FAILED" )
				<< " (compiled=" << compiledUnits << ", up_to_date=" << upToDateUnits
				<< ", failed_compile=" << failedCompileUnits << ", failed_link=" << failedLinkUnits
				<< ", jobs=" << parallelJobs << ")\n";
			if ( !linked && !linkStderr.empty() ) {
				err << linkStderr << ( linkStderr.ends_with( '\n' ) ? "" : "\n" );
			}
		}
		return linked ? 0 : 1;
	}

	if ( !explicitBuildDir.empty() ) {
		spec.buildDir = explicitBuildDir;
	} else if ( !outDir.empty() ) {
		spec.buildDir = outDir / "bindings";
	}
	if ( !explicitOutBinary.empty() ) {
		spec.outputBinaryPath = explicitOutBinary;
	} else if ( !outDir.empty() ) {
		spec.outputBinaryPath = outDir / "orra-bind";
	}
	if ( spec.buildDir.is_relative() )
		spec.buildDir = ctx.repoRoot / spec.buildDir;
	if ( !spec.outputBinaryPath.empty() && spec.outputBinaryPath.is_relative() )
		spec.outputBinaryPath = ctx.repoRoot / spec.outputBinaryPath;
	for ( const auto& extraInc : extraIsystemDirs ) {
		spec.commonFlags.push_back( "-isystem" );
		spec.commonFlags.push_back( extraInc.string() );
	}

	if ( spec.units.empty() && !spec.outputBinaryPath.empty() )
		return emitError( ctx, out, err, 2, "bind", "no units specified for the requested output" );
	if ( spec.units.empty() ) {
		// Status / readiness summary when invoked without explicit build units
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "mode" );
			j.str( "config_summary" );
			j.ch( ',' );
			j.key( "compiler" );
			j.str( bcfg.bindingCompilerPath );
			j.ch( ',' );
			j.key( "cxx_std" );
			j.str( bcfg.bindingCxxStd );
			j.ch( ',' );
			j.key( "parallel_jobs" );
			j.u64( bcfg.bindingParallelJobs );
			j.ch( ',' );
			j.key( "build_dir" );
			j.str( spec.buildDir.string() );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "bind: ready (compiler=" << bcfg.bindingCompilerPath << ", std=" << bcfg.bindingCxxStd
				<< ", jobs=" << bcfg.bindingParallelJobs << ")\n";
		}
		return 0;
	}

	engine::build::BindingBuilder builder( bcfg );
	auto res = builder.buildBindings( spec );
	if ( !res ) {
		return emitError( ctx, out, err, 1, "bind", res.error().format() );
	}
	const auto& rep = res.value();
	std::string linkError;
	if ( !rep.linked ) {
		for ( const auto& unit : rep.units ) {
			if ( !unit.firstError.empty() ) {
				linkError = unit.name + ": " + unit.firstError;
				break;
			}
		}
		if ( linkError.empty() )
			linkError = engine::build::BindingBuilder::extractFirstCompilerError( rep.linkStderr );
	}
	if ( ctx.jsonOutput ) {
		JsonBuilder j;
		j.ch( '{' );
		j.key( "schema_version" );
		j.u64( 1u );
		j.ch( ',' );
		j.key( "ok" );
		j.boolean( rep.linked );
		j.ch( ',' );
		j.key( "linked" );
		j.boolean( rep.linked );
		j.ch( ',' );
		j.key( "compiled_units" );
		j.u64( rep.compiledUnits );
		j.ch( ',' );
		j.key( "up_to_date_units" );
		j.u64( rep.upToDateUnits );
		j.ch( ',' );
		j.key( "failed_compile_units" );
		j.u64( rep.failedCompileUnits );
		j.ch( ',' );
		j.key( "failed_link_units" );
		j.u64( rep.failedLinkUnits );
		j.ch( ',' );
		j.key( "linked_units" );
		j.strArray( rep.linkedUnits );
		if ( !linkError.empty() ) {
			j.ch( ',' );
			j.key( "link_error" );
			j.str( linkError );
		}
		j.ch( '}' );
		out << j.take() << '\n';
	} else {
		if ( !linkError.empty() )
			err << linkError << '\n';
		out << "bind: " << ( rep.linked ? "LINKED" : "FAILED" ) << " (compiled=" << rep.compiledUnits
			<< ", up_to_date=" << rep.upToDateUnits << ")\n";
	}
	return rep.linked ? 0 : 1;
}

inline int cmdPackage( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
					   std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra package <publish|verify> [--dir <installDir>] [--package-id <id>] [--version-label <v>] "
			   "[--staging <dir>] [--artifact <rel=src>]... [--json]\n";
		return 0;
	}
	std::string action = "verify";
	size_t idx = 0u;
	if ( !args.empty() && !args[0].empty() && args[0][0] != '-' ) {
		action = args[0];
		idx = 1u;
	}

	engine::build::BuildProvenanceAndPackagerConfig bcfg{};
	engine::build::AtomicPackager packager( bcfg );

	if ( action == "verify" ) {
		std::filesystem::path dir;
		for ( size_t i = idx; i < args.size(); ++i ) {
			if ( args[i] == "--dir" && i + 1u < args.size() ) {
				dir = args[++i];
			} else if ( !args[i].empty() && args[i][0] != '-' && dir.empty() ) {
				dir = args[i];
			} else {
				return emitError( ctx, out, err, 2, "package verify", "unknown option: " + args[i] );
			}
		}
		if ( dir.empty() ) {
			return emitError( ctx, out, err, 2, "package verify", "missing --dir <installedDir>" );
		}
		auto res = packager.verifyPackage( dir );
		if ( !res ) {
			return emitError( ctx, out, err, 1, "package verify", res.error().format() );
		}
		const auto& rep = res.value();
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( rep.valid );
			j.ch( ',' );
			j.key( "verified_files" );
			j.u64( rep.verifiedFiles );
			j.ch( ',' );
			j.key( "verified_bytes" );
			j.u64( rep.verifiedBytes );
			j.ch( ',' );
			j.key( "failure_path" );
			j.str( rep.failurePath );
			j.ch( ',' );
			j.key( "failure_detail" );
			j.str( rep.failureDetail );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "package verify: " << ( rep.valid ? "PASS" : "FAIL" ) << " (files=" << rep.verifiedFiles
				<< ", bytes=" << rep.verifiedBytes << ")\n";
		}
		return rep.valid ? 0 : 1;
	}

	if ( action == "publish" ) {
		engine::build::PackagePublishSpec spec{};
		std::vector<std::pair<std::string, std::string>> districts;
		for ( size_t i = idx; i < args.size(); ++i ) {
			const auto& a = args[i];
			if ( a == "--package-id" && i + 1u < args.size() ) {
				spec.packageId = args[++i];
			} else if ( a == "--version-label" && i + 1u < args.size() ) {
				spec.versionLabel = args[++i];
			} else if ( a == "--staging" && i + 1u < args.size() ) {
				spec.stagingParentDir = args[++i];
			} else if ( a == "--dir" && i + 1u < args.size() ) {
				spec.installDir = args[++i];
			} else if ( a == "--district" && i + 2u < args.size() ) {
				const std::string dx = args[++i];
				const std::string dy = args[++i];
				districts.emplace_back( dx, dy );
			} else if ( a == "--artifact" && i + 1u < args.size() ) {
				const std::string item = args[++i];
				const size_t eq = item.find( '=' );
				if ( eq == std::string::npos || eq == 0u || eq + 1u >= item.size() ) {
					return emitError( ctx, out, err, 2, "package publish", "--artifact expects <rel=src>" );
				}
				const std::filesystem::path srcPath = item.substr( eq + 1u );
				struct stat st{};
				const bool isExec = ( ::stat( srcPath.c_str(), &st ) == 0 ) && ( ( st.st_mode & 0111 ) != 0 );
				spec.artifacts.push_back(
					engine::build::PackageArtifactSpec{ item.substr( 0u, eq ), srcPath, isExec } );
			} else {
				return emitError( ctx, out, err, 2, "package publish", "unknown option: " + a );
			}
		}
		if ( spec.packageId.empty() && !spec.installDir.empty() ) {
			spec.packageId = spec.installDir.filename().string();
		}
		if ( spec.versionLabel.empty() ) {
			spec.versionLabel = "1.0.0";
		}
		if ( spec.stagingParentDir.empty() ) {
			spec.stagingParentDir = ctx.repoRoot / "Saved" / "OrraMetal" / "PackageStaging";
		}
		(void)districts;
		auto res = packager.publishPackage( spec );
		if ( !res ) {
			return emitError( ctx, out, err, 1, "package publish", res.error().format() );
		}
		const auto& rec = res.value();
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "package_id" );
			j.str( rec.packageId );
			j.ch( ',' );
			j.key( "artifact_count" );
			j.u64( rec.artifactCount );
			j.ch( ',' );
			j.key( "total_bytes" );
			j.u64( rec.totalArtifactBytes );
			j.ch( ',' );
			j.key( "tree_digest" );
			j.str( rec.treeDigestSha256.toHex() );
			j.ch( ',' );
			j.key( "installed_dir" );
			j.str( rec.installedDir.string() );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "package publish " << rec.packageId << ": OK (artifacts=" << rec.artifactCount
				<< ", installed=" << rec.installedDir.string() << ")\n";
		}
		return 0;
	}

	return emitError( ctx, out, err, 2, "package", "unknown package action: " + action );
}

// ============================================================================
// 14. Native DCC Bridge & Live-Sync (`bridge`)
// ============================================================================

inline int cmdBridge( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
					  std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra bridge <import|cook|check-osl|live-sync|install> [target|file] [--dest <dir>] "
			   "[--dylib <path>] [--out <path>] [--endpoint <sock|dir>] [--json]\n";
		return 0;
	}
	if ( args.empty() ) {
		return emitError( ctx, out, err, 2, "bridge",
						  "missing bridge action: import|cook|check-osl|live-sync|install" );
	}
	const std::string action = args[0];
	engine::bridge::DccBridgeEngine bridge;

	if ( action == "install" ) {
		std::string targetName;
		std::filesystem::path destDir;
		std::string dylibOverride;
		for ( size_t i = 1u; i < args.size(); ++i ) {
			const auto& a = args[i];
			if ( a == "--dest" && i + 1u < args.size() ) {
				destDir = args[++i];
			} else if ( a == "--dylib" && i + 1u < args.size() ) {
				dylibOverride = args[++i];
			} else if ( !a.empty() && a[0] != '-' && targetName.empty() ) {
				targetName = toLowerAscii( a );
			} else {
				return emitError( ctx, out, err, 2, "bridge install", "unknown option: " + a );
			}
		}
		engine::bridge::BridgeHostTarget target = engine::bridge::BridgeHostTarget::BlenderPython;
		if ( targetName == "blender" ) {
			target = engine::bridge::BridgeHostTarget::BlenderPython;
		} else if ( targetName == "maya" ) {
			target = engine::bridge::BridgeHostTarget::MayaPython;
		} else if ( targetName == "maya-cpp" ) {
			target = engine::bridge::BridgeHostTarget::MayaCppPlugin;
		} else {
			return emitError( ctx, out, err, 2, "bridge install",
							  "expected target blender|maya|maya-cpp, got: " + targetName );
		}
		if ( destDir.empty() ) {
			return emitError( ctx, out, err, 2, "bridge install", "missing required --dest <dir>" );
		}
		const auto res = bridge.installHostShim( target, destDir, dylibOverride );
		if ( !res.ok ) {
			return emitError( ctx, out, err, 1, "bridge install", res.errorMessage );
		}
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( res.ok );
			j.ch( ',' );
			j.key( "target" );
			j.str( targetName );
			j.ch( ',' );
			j.key( "installed_path" );
			j.str( res.installedPath );
			j.ch( ',' );
			j.key( "content_sha256" );
			j.str( res.contentSha256 );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "bridge install " << targetName << ": OK (" << res.installedPath << ")\n";
		}
		return 0;
	}

	if ( action == "check-osl" ) {
		std::string jsonText =
			R"({"materials":[{"name":"DefaultMat","nodes":[{"name":"Principled","type":"ShaderNodeBsdfPrincipled"}]}]})";
		if ( args.size() >= 2u && !args[1].empty() && args[1][0] != '-' ) {
			std::string ioErr;
			if ( !readTextFile( args[1], jsonText, ioErr ) ) {
				return emitError( ctx, out, err, 1, "bridge check-osl", ioErr );
			}
		}
		const auto osl = engine::bridge::auditOslJson( jsonText );
		if ( ctx.jsonOutput ) {
			out << osl.toJson() << '\n';
		} else {
			out << "bridge check-osl: " << ( osl.passed ? "CLEAN" : "OSL_FORBIDDEN" )
				<< " (nodes=" << osl.nodesScanned << ", findings=" << osl.findings.size() << ")\n";
		}
		return osl.passed ? 0 : 1;
	}

	if ( action == "import" || action == "cook" ) {
		std::filesystem::path inFile;
		std::filesystem::path outFile;
		bool runCanaries = true;
		for ( size_t i = 1u; i < args.size(); ++i ) {
			const auto& a = args[i];
			if ( a == "--out" && i + 1u < args.size() ) {
				outFile = args[++i];
			} else if ( a == "--no-canaries" ) {
				runCanaries = false;
			} else if ( !a.empty() && a[0] != '-' && inFile.empty() ) {
				inFile = a;
			} else {
				return emitError( ctx, out, err, 2, "bridge " + action, "unknown option: " + a );
			}
		}
		if ( inFile.empty() ) {
			return emitError( ctx, out, err, 2, "bridge " + action, "missing input DCC file path" );
		}
		const auto imp = bridge.importFile( inFile );
		if ( !imp.ok ) {
			return emitError( ctx, out, err, 1, "bridge " + action, imp.errorMessage );
		}
		if ( action == "import" ) {
			if ( ctx.jsonOutput ) {
				JsonBuilder j;
				j.ch( '{' );
				j.key( "schema_version" );
				j.u64( 1u );
				j.ch( ',' );
				j.key( "ok" );
				j.boolean( true );
				j.ch( ',' );
				j.key( "asset_name" );
				j.str( imp.package.assetName );
				j.ch( ',' );
				j.key( "meshes" );
				j.u64( imp.package.meshes.size() );
				j.ch( ',' );
				j.key( "materials" );
				j.u64( imp.package.materials.size() );
				j.ch( ',' );
				j.key( "has_skeleton" );
				j.boolean( imp.package.hasSkeleton );
				j.ch( ',' );
				j.key( "osl_passed" );
				j.boolean( imp.oslAudit.passed );
				j.ch( '}' );
				out << j.take() << '\n';
			} else {
				out << "bridge import " << imp.package.assetName << ": OK (meshes=" << imp.package.meshes.size()
					<< ", materials=" << imp.package.materials.size() << ")\n";
			}
			return 0;
		}
		const auto cookRep = bridge.cookAndPack( imp.package, runCanaries );
		if ( !cookRep.ok ) {
			return emitError( ctx, out, err, 1, "bridge cook", cookRep.errorMessage );
		}
		if ( !outFile.empty() ) {
			std::string ioErr;
			if ( !writeBinaryFile( outFile, cookRep.orckBytes, ioErr ) ) {
				return emitError( ctx, out, err, 1, "bridge cook", ioErr );
			}
		}
		if ( ctx.jsonOutput ) {
			out << cookRep.toJson() << '\n';
		} else {
			out << "bridge cook: OK (orck_bytes=" << cookRep.orckByteSize
				<< ", meshlets=" << cookRep.meshletCount << ")\n";
		}
		return 0;
	}

	if ( action == "live-sync" ) {
		std::string endpoint;
		std::filesystem::path payloadPath;
		for ( size_t i = 1u; i < args.size(); ++i ) {
			if ( args[i] == "--endpoint" && i + 1u < args.size() ) {
				endpoint = args[++i];
			} else if ( args[i] == "--payload" && i + 1u < args.size() ) {
				payloadPath = args[++i];
			} else {
				return emitError( ctx, out, err, 2, "bridge live-sync", "unknown option: " + args[i] );
			}
		}
		if ( endpoint.empty() ) {
			return emitError( ctx, out, err, 2, "bridge live-sync", "missing required --endpoint <sock|dir>" );
		}
		std::string payload =
			R"({"schema_version":1,"abi_version":1,"sequence":1,"source_dcc":"orra_cli","asset_name":"Ping"})";
		if ( !payloadPath.empty() ) {
			std::string ioErr;
			if ( !readTextFile( payloadPath, payload, ioErr ) ) {
				return emitError( ctx, out, err, 1, "bridge live-sync", ioErr );
			}
		}
		engine::bridge::DccLiveSyncClient client;
		std::string pushErr;
		const bool pushed = client.pushUnified( endpoint, payload, pushErr );
		if ( !pushed ) {
			return emitError( ctx, out, err, 1, "bridge live-sync", pushErr );
		}
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "endpoint" );
			j.str( endpoint );
			j.ch( ',' );
			j.key( "payload_bytes" );
			j.u64( payload.size() );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "bridge live-sync: pushed " << payload.size() << " bytes to " << endpoint << '\n';
		}
		return 0;
	}

	return emitError( ctx, out, err, 2, "bridge", "unknown bridge action: " + action );
}

// ============================================================================
// 15a. Capture, Motion Audit, Proof, Light Survey & Procedural Bakes (`capture`)
// ============================================================================

inline int cmdCapture( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
					   std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra capture <cadence|audit-motion|verify-proof|survey|bake> [options] [--json]\n"
			<< "  verify-proof --mp4 <movie> | --receipt <note>   parse build, shot and take digests\n";
		return 0;
	}
	std::string action = "cadence";
	size_t idx = 0u;
	if ( !args.empty() && !args[0].empty() && args[0][0] != '-' ) {
		action = args[0];
		idx = 1u;
	}

	if ( action == "cadence" ) {
		uint32_t refFps = 24u;
		uint32_t targetFps = 60u;
		uint32_t refFrames = 24u;
		uint32_t outFrames = 60u;
		for ( size_t i = idx; i < args.size(); ++i ) {
			if ( args[i] == "--ref-fps" && i + 1u < args.size() ) {
				if ( !parseUint32Strict( args[++i], refFps ) || refFps == 0u ) {
					return emitError( ctx, out, err, 2, "capture cadence", "invalid --ref-fps" );
				}
			} else if ( args[i] == "--target-fps" && i + 1u < args.size() ) {
				if ( !parseUint32Strict( args[++i], targetFps ) || targetFps == 0u ) {
					return emitError( ctx, out, err, 2, "capture cadence", "invalid --target-fps" );
				}
			} else if ( args[i] == "--ref-frames" && i + 1u < args.size() ) {
				if ( !parseUint32Strict( args[++i], refFrames ) ) {
					return emitError( ctx, out, err, 2, "capture cadence", "invalid --ref-frames" );
				}
			} else if ( args[i] == "--out-frames" && i + 1u < args.size() ) {
				if ( !parseUint32Strict( args[++i], outFrames ) || outFrames == 0u ) {
					return emitError( ctx, out, err, 2, "capture cadence", "invalid --out-frames" );
				}
			} else {
				return emitError( ctx, out, err, 2, "capture cadence", "unknown option: " + args[i] );
			}
		}

		engine::diagnostics::capture::CaptureSessionController ctrl;
		const auto mapper = ctrl.makeCadenceMapper( refFps, targetFps, 0u, refFrames );
		double maxDrift = 0.0;
		const auto verifyRes = ctrl.verifyCadenceSchedule( mapper, outFrames, &maxDrift );
		const bool verified = static_cast<bool>( verifyRes );
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( verified );
			j.ch( ',' );
			j.key( "reference_fps" );
			j.u64( mapper.referenceFps );
			j.ch( ',' );
			j.key( "target_fps" );
			j.u64( mapper.targetFps );
			j.ch( ',' );
			j.key( "output_frames" );
			j.u64( outFrames );
			j.ch( ',' );
			j.key( "max_cycle_sync_drift_sec" );
			j.num( maxDrift );
			j.ch( ',' );
			j.key( "cadence_verified" );
			j.boolean( verified );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "capture cadence (" << refFps << " -> " << targetFps << " fps, " << outFrames
				<< " frames): " << ( verified ? "PASS" : "FAIL" ) << " (drift=" << maxDrift << " s)\n";
		}
		return verified ? 0 : 1;
	}

	if ( action == "audit-motion" ) {
		engine::diagnostics::capture::MotionAndContactAuditor auditor;
		std::vector<engine::diagnostics::capture::ContactSample> contacts;
		std::vector<engine::diagnostics::capture::JointChainSample> chains;
		std::vector<engine::diagnostics::capture::Vec3f> roots;
		constexpr uint32_t kFrames = 24u;
		contacts.reserve( kFrames );
		chains.reserve( kFrames );
		roots.reserve( kFrames );
		for ( uint32_t f = 0u; f < kFrames; ++f ) {
			const float y = static_cast<float>( f ) * 1.5f;
			roots.push_back( engine::diagnostics::capture::Vec3f{ 0.0f, y, 95.0f } );
			engine::diagnostics::capture::ContactSample cs{};
			cs.frameIndex = f;
			cs.effectorId = 1u;
			cs.worldPositionCm = engine::diagnostics::capture::Vec3f{ 10.0f, 0.0f, 0.0f };
			cs.supportSurfaceHeightCm = 0.0f;
			cs.inContact = ( f < 12u );
			contacts.push_back( cs );

			engine::diagnostics::capture::JointChainSample js{};
			js.frameIndex = f;
			js.chainId = 1u;
			js.role = engine::diagnostics::capture::LimbChainRole::LeftLeg;
			js.rootPositionCm = engine::diagnostics::capture::Vec3f{ 10.0f, y, 90.0f };
			js.midPositionCm = engine::diagnostics::capture::Vec3f{ 10.0f, y + 4.0f, 46.0f };
			js.tipPositionCm = engine::diagnostics::capture::Vec3f{ 10.0f, y, 2.0f };
			chains.push_back( js );
		}
		const auto rep = auditor.audit( chains, contacts, roots );
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( rep.passed );
			j.ch( ',' );
			j.key( "total_frames_audited" );
			j.u64( rep.totalFramesAudited );
			j.ch( ',' );
			j.key( "max_contact_slip_cm" );
			j.num( rep.maxContactSlipCm );
			j.ch( ',' );
			j.key( "max_floor_penetration_cm" );
			j.num( rep.maxFloorPenetrationCm );
			j.ch( ',' );
			j.key( "max_angular_velocity_deg_per_frame" );
			j.num( rep.maxAngularVelocityDegPerFrame );
			j.ch( ',' );
			j.key( "anomaly_count" );
			j.u64( rep.anomalies.size() );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "capture audit-motion: " << ( rep.passed ? "PASS" : "FAIL" )
				<< " (frames=" << rep.totalFramesAudited << ", anomalies=" << rep.anomalies.size() << ")\n";
		}
		return rep.passed ? 0 : 1;
	}

	if ( action == "verify-proof" ) {
		std::filesystem::path captureDir;
		std::string manifestPin;
		std::filesystem::path receiptsRoot;
		std::filesystem::path pngPath;
		uint32_t pngW = 0u;
		uint32_t pngH = 0u;
		std::string receiptNote;
		std::filesystem::path mp4Path;

		for ( size_t i = idx; i < args.size(); ++i ) {
			const auto& a = args[i];
			if ( a == "--capture-dir" && i + 1u < args.size() ) {
				captureDir = args[++i];
			} else if ( a == "--manifest-pin" && i + 1u < args.size() ) {
				manifestPin = args[++i];
			} else if ( a == "--receipts-root" && i + 1u < args.size() ) {
				receiptsRoot = args[++i];
			} else if ( a == "--png" && i + 1u < args.size() ) {
				pngPath = args[++i];
			} else if ( a == "--width" && i + 1u < args.size() ) {
				(void)parseUint32Strict( args[++i], pngW );
			} else if ( a == "--height" && i + 1u < args.size() ) {
				(void)parseUint32Strict( args[++i], pngH );
			} else if ( a == "--receipt" && i + 1u < args.size() && receiptNote.empty() ) {
				receiptNote = args[++i];
				if ( receiptNote.empty() )
					return emitError( ctx, out, err, 2, "capture verify-proof", "empty receipt" );
			} else if ( a == "--mp4" && i + 1u < args.size() && mp4Path.empty() ) {
				mp4Path = args[++i];
				if ( mp4Path.empty() )
					return emitError( ctx, out, err, 2, "capture verify-proof", "empty movie path" );
			} else {
				return emitError( ctx, out, err, 2, "capture verify-proof", "unknown option: " + a );
			}
		}

		auto registry = cliRegistry( ctx.orraRoot );
		auto config = engine::diagnostics::CaptureProofAndVisualRegressionConfig::loadDefaultConfig( registry );
		if ( !config )
			return emitError( ctx, out, err, 1, "capture verify-proof", config.error().format() );
		engine::diagnostics::CaptureProofVerifier verifier( *config.value() );
		if ( !mp4Path.empty() ) {
			if ( !receiptNote.empty() || !captureDir.empty() || !manifestPin.empty() || !receiptsRoot.empty() ||
				 !pngPath.empty() || pngW || pngH )
				return emitError( ctx, out, err, 2, "capture verify-proof", "choose a single proof source" );
			auto note = verifier.extractMp4DescriptionFromFile( mp4Path );
			if ( !note )
				return emitError( ctx, out, err, 1, "capture verify-proof", note.error().message );
			receiptNote = std::move( note ).value();
		}
		if ( !captureDir.empty() && !manifestPin.empty() && !receiptsRoot.empty() ) {
			auto res = verifier.verifyStillManifest( captureDir, manifestPin, receiptsRoot, {}, {} );
			if ( !res ) {
				return emitError( ctx, out, err, 1, "capture verify-proof", res.error().message );
			}
			if ( ctx.jsonOutput ) {
				JsonBuilder j;
				j.ch( '{' );
				j.key( "schema_version" );
				j.u64( 1u );
				j.ch( ',' );
				j.key( "ok" );
				j.boolean( true );
				j.ch( ',' );
				j.key( "verified_png_count" );
				j.u64( res.value().verifiedPngCount );
				j.ch( ',' );
				j.key( "width" );
				j.u64( res.value().width );
				j.ch( ',' );
				j.key( "height" );
				j.u64( res.value().height );
				j.ch( '}' );
				out << j.take() << '\n';
			} else {
				out << "capture verify-proof: PASS (pngs=" << res.value().verifiedPngCount << ")\n";
			}
			return 0;
		}
		if ( !receiptNote.empty() ) {
			auto rec = verifier.parseReceiptNote( receiptNote );
			if ( !rec ) {
				return emitError( ctx, out, err, 1, "capture verify-proof", rec.error().message );
			}
			if ( ctx.jsonOutput ) {
				JsonBuilder j;
				j.ch( '{' );
				j.key( "schema_version" );
				j.u64( 1u );
				j.ch( ',' );
				j.key( "ok" );
				j.boolean( true );
				j.ch( ',' );
				j.key( "build_digest" );
				j.str( rec.value().buildDigest.toHex() );
				j.ch( ',' );
				j.key( "shot_digest" );
				j.str( rec.value().shotDigest.toHex() );
				j.ch( ',' );
				j.key( "take_digest" );
				j.str( rec.value().takeDigest.toHex() );
				j.ch( '}' );
				out << j.take() << '\n';
			} else {
				out << "capture verify-proof receipt: PASS\n";
			}
			return 0;
		}
		if ( !pngPath.empty() ) {
			std::vector<uint8_t> bytes;
			std::string ioErr;
			if ( !readBinaryFile( pngPath, bytes, ioErr ) ) {
				return emitError( ctx, out, err, 1, "capture verify-proof", ioErr );
			}
			auto vr = verifier.verifyPngBytes( bytes, pngW, pngH, true );
			if ( !vr ) {
				return emitError( ctx, out, err, 1, "capture verify-proof", vr.error().message );
			}
			if ( ctx.jsonOutput ) {
				JsonBuilder j;
				j.ch( '{' );
				j.key( "schema_version" );
				j.u64( 1u );
				j.ch( ',' );
				j.key( "ok" );
				j.boolean( true );
				j.ch( ',' );
				j.key( "sha256" );
				j.str( vr.value().toHex() );
				j.ch( '}' );
				out << j.take() << '\n';
			} else {
				out << "capture verify-proof png: PASS (" << vr.value().toHex() << ")\n";
			}
			return 0;
		}

		// Built-in self-check: encode + verify a 4x4 RGBA8 PNG
		std::vector<uint8_t> rgba( 4u * 4u * 4u, 200u );
		const auto png = engine::diagnostics::CaptureProofVerifier::encodeStoredRgba8Png( 4u, 4u, rgba );
		const auto vr = verifier.verifyPngBytes( png, 4u, 4u, false );
		if ( !vr ) {
			return emitError( ctx, out, err, 1, "capture verify-proof", vr.error().message );
		}
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "mode" );
			j.str( "png_self_check" );
			j.ch( ',' );
			j.key( "png_bytes" );
			j.u64( png.size() );
			j.ch( ',' );
			j.key( "sha256" );
			j.str( vr.value().toHex() );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "capture verify-proof self-check: PASS (" << vr.value().toHex() << ")\n";
		}
		return 0;
	}

	if ( action == "survey" ) {
		std::filesystem::path surveyDir;
		for ( size_t i = idx; i < args.size(); ++i ) {
			if ( args[i] == "--dir" && i + 1u < args.size() ) {
				surveyDir = args[++i];
			} else if ( !args[i].empty() && args[i][0] != '-' && surveyDir.empty() ) {
				surveyDir = args[i];
			} else {
				return emitError( ctx, out, err, 2, "capture survey", "unknown option: " + args[i] );
			}
		}

		engine::lighting::LightSurveyReader reader;
		if ( surveyDir.empty() ) {
			if ( ctx.jsonOutput ) {
				JsonBuilder j;
				j.ch( '{' );
				j.key( "schema_version" );
				j.u64( 1u );
				j.ch( ',' );
				j.key( "ok" );
				j.boolean( true );
				j.ch( ',' );
				j.key( "mode" );
				j.str( "reader_ready" );
				j.ch( ',' );
				j.key( "vertex_bytes" );
				j.u64( engine::lighting::kSurveyVertexBytes );
				j.ch( ',' );
				j.key( "index_bytes" );
				j.u64( engine::lighting::kSurveyIndexBytes );
				j.ch( '}' );
				out << j.take() << '\n';
			} else {
				out << "capture survey: reader ready (vertex_bytes=" << engine::lighting::kSurveyVertexBytes << ")\n";
			}
			return 0;
		}
		auto loaded = reader.readSurveyDirectory( surveyDir );
		if ( !loaded ) {
			return emitError( ctx, out, err, 1, "capture survey", loaded.error().message );
		}
		const auto& s = loaded.value();
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( true );
			j.ch( ',' );
			j.key( "parcels" );
			j.u64( s.receipt.parcelCount );
			j.ch( ',' );
			j.key( "vertices" );
			j.u64( s.receipt.totalVertices );
			j.ch( ',' );
			j.key( "triangles" );
			j.u64( s.receipt.totalTriangles );
			j.ch( ',' );
			j.key( "companion_verified" );
			j.boolean( s.receipt.companionFrameVerified );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "capture survey: OK (parcels=" << s.receipt.parcelCount
				<< ", triangles=" << s.receipt.totalTriangles << ")\n";
		}
		return 0;
	}

	if ( action == "bake" ) {
		std::string kindStr = "micro-pore";
		uint32_t width = 32u;
		uint32_t height = 32u;
		for ( size_t i = idx; i < args.size(); ++i ) {
			if ( args[i] == "--kind" && i + 1u < args.size() ) {
				kindStr = toLowerAscii( args[++i] );
			} else if ( args[i] == "--width" && i + 1u < args.size() ) {
				if ( !parseUint32Strict( args[++i], width ) || width == 0u ) {
					return emitError( ctx, out, err, 2, "capture bake", "invalid --width" );
				}
			} else if ( args[i] == "--height" && i + 1u < args.size() ) {
				if ( !parseUint32Strict( args[++i], height ) || height == 0u ) {
					return emitError( ctx, out, err, 2, "capture bake", "invalid --height" );
				}
			} else {
				return emitError( ctx, out, err, 2, "capture bake", "unknown option: " + args[i] );
			}
		}

		engine::procedural::ProceduralBakeKind kind = engine::procedural::BakeKindMicroPoreCellularGrain;
		if ( kindStr == "micro-pore" || kindStr == "pore" ) {
			kind = engine::procedural::BakeKindMicroPoreCellularGrain;
		} else if ( kindStr == "striae" ) {
			kind = engine::procedural::BakeKindAnisotropicLinearStriae;
		} else if ( kindStr == "weave" ) {
			kind = engine::procedural::BakeKindWovenTextileMicroWeave;
		} else if ( kindStr == "blue-noise" || kindStr == "flow" ) {
			kind = engine::procedural::BakeKindBlueNoiseScatterFlow;
		} else if ( kindStr == "thermal" ) {
			kind = engine::procedural::BakeKindPlanckianThermalLut;
		} else {
			return emitError( ctx, out, err, 2, "capture bake",
							  "unknown --kind (micro-pore|striae|weave|blue-noise|thermal): " + kindStr );
		}

		engine::procedural::ProceduralSurfaceBakesConfig bcfg{};
		engine::procedural::ProceduralSurfaceBaker baker( bcfg );
		const auto params = bcfg.makeParams( kind, width, height );
		const auto baked = baker.bakeCpu( params );
		const bool finiteOk = baked.allFinite();
		const auto seam = baker.measureSeamContinuity( baked );
		const bool ok = finiteOk && ( kind == engine::procedural::BakeKindPlanckianThermalLut || seam.passed );
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( 1u );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( ok );
			j.ch( ',' );
			j.key( "kind" );
			j.str( engine::procedural::proceduralBakeKindName( kind ) );
			j.ch( ',' );
			j.key( "width" );
			j.u64( baked.width );
			j.ch( ',' );
			j.key( "height" );
			j.u64( baked.height );
			j.ch( ',' );
			j.key( "texel_count" );
			j.u64( baked.texelCount() );
			j.ch( ',' );
			j.key( "all_finite" );
			j.boolean( finiteOk );
			j.ch( ',' );
			j.key( "seam_passed" );
			j.boolean( seam.passed );
			j.ch( ',' );
			j.key( "digest_sha256" );
			j.str( baked.digestSha256Hex );
			j.ch( ',' );
			j.key( "elapsed_ms" );
			j.num( baked.elapsedMs );
			j.ch( '}' );
			out << j.take() << '\n';
		} else {
			out << "capture bake " << engine::procedural::proceduralBakeKindName( kind ) << ": "
				<< ( ok ? "PASS" : "FAIL" ) << " (" << baked.width << "x" << baked.height
				<< ", sha256=" << baked.digestSha256Hex << ")\n";
		}
		return ok ? 0 : 1;
	}

	return emitError( ctx, out, err, 2, "capture", "unknown capture subcommand: " + action );
}

// ============================================================================
// 15b. Native Test Runner & Contract Suites (`test`)
// ============================================================================

inline int cmdTest( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
					std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage: orra test <run|mcp|bench|stage|bind|cli> [--binary <path>] [--filter <regex>] "
			   "[--junit <file.xml>] [--json]\n";
		return 0;
	}
	std::string action = "run";
	size_t idx = 0u;
	if ( !args.empty() && !args[0].empty() && args[0][0] != '-' ) {
		action = args[0];
		idx = 1u;
	}

	std::vector<std::filesystem::path> binaries;
	std::filesystem::path junitPath;
	std::string filterRegex;
	for ( size_t i = idx; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--binary" && i + 1u < args.size() ) {
			binaries.emplace_back( args[++i] );
		} else if ( a == "--junit" && i + 1u < args.size() ) {
			junitPath = args[++i];
		} else if ( a == "--filter" && i + 1u < args.size() ) {
			filterRegex = args[++i];
		} else {
			return emitError( ctx, out, err, 2, "test", "unknown option: " + a );
		}
	}

	auto settings = cliRegistry( ctx.orraRoot );
	engine::testing::OrraTestRunnerConfig tcfg{};
	if ( auto loaded = engine::testing::OrraTestRunnerConfig::loadDefaultConfig( settings ); loaded ) {
		tcfg = *loaded.value();
	} else if ( loaded.error().code != engine::core::ConfigErrorCode::FileNotFound ) {
		return emitError( ctx, out, err, 1, "test", loaded.error().format() );
	}
	engine::testing::OrraTestRunner runner( tcfg );
	engine::testing::TestSuiteReport report{};

	if ( action == "run" ) {
		if ( binaries.empty() ) {
			runner.addInlineTest(
				"orra_cli_runner_smoke", "OrraNativeSmoke",
				[]( engine::testing::InlineCheckContext& check ) {
					check.expect( true, "native OrraTestRunner inline execution works" );
				},
				engine::testing::TestExecutionClass::SharedCpuOnly );
		} else {
			for ( const auto& b : binaries ) {
				runner.addNativeBinaryTest( b.stem().string(), "NativeBinaries", { b.string() },
											engine::testing::TestExecutionClass::SharedCpuOnly );
			}
		}
		engine::testing::RunFilter rf{};
		rf.includeRegex = filterRegex;
		report = runner.runAll( rf, "OrraTestSuite" );
	} else if ( action == "mcp" ) {
		engine::testing::McpContractSpec spec{};
		spec.workingDir = ctx.repoRoot;
		spec.binaryPath = binaries.empty() ? ( ctx.repoRoot / tcfg.mcpContract.binaryPath ) : binaries[0];
		spec.expectedServerName = tcfg.mcpContract.expectedServerName;
		report = engine::testing::ContractSuiteLibrary::runMcpContractSuite( spec );
	} else if ( action == "bench" ) {
		engine::testing::UnixRpcContractSpec spec{};
		spec.suiteName = "BenchContract";
		spec.workingDir = ctx.repoRoot;
		spec.binaryPath = binaries.empty() ? ( ctx.repoRoot / tcfg.benchContract.binaryPath ) : binaries[0];
		spec.expectedServerTag = tcfg.benchContract.expectedServerTag;
		spec.minCatalogCount = tcfg.benchContract.minLabCount;
		report = engine::testing::ContractSuiteLibrary::runUnixRpcBenchContractSuite( spec );
	} else if ( action == "stage" ) {
		engine::testing::UnixRpcContractSpec spec{};
		spec.suiteName = "StageContract";
		spec.workingDir = ctx.repoRoot;
		spec.binaryPath = binaries.empty() ? ( ctx.repoRoot / tcfg.stageContract.binaryPath ) : binaries[0];
		spec.expectedServerTag = tcfg.stageContract.expectedServerTag;
		spec.minCatalogCount = tcfg.stageContract.minKindCount;
		spec.minParamCount = tcfg.stageContract.minShowParamCount;
		report = engine::testing::ContractSuiteLibrary::runUnixRpcStageContractSuite( spec );
	} else if ( action == "bind" ) {
		auto spec = tcfg.makeBindContractSpec();
		spec.suiteName = "BindContract";
		spec.workingDir = ctx.repoRoot;
		spec.binaryPath = binaries.empty() ? ( ctx.repoRoot / spec.binaryPath ) : binaries[0];
		report = engine::testing::ContractSuiteLibrary::runUnixRpcBindContractSuite( spec );
	} else if ( action == "cli" ) {
		engine::testing::CliContractSpec spec{};
		spec.workingDir = ctx.repoRoot;
		spec.executablePath = binaries.empty() ? ( ctx.repoRoot / tcfg.cliContract.executablePath ) : binaries[0];
		spec.maxSubcommandLatencyMs = tcfg.cliContract.maxSubcommandLatencyMs;
		spec.verifyStrictJson = tcfg.cliContract.verifyStrictJson;
		spec.verifyNegativeErrorPaths = tcfg.cliContract.verifyNegativeErrorPaths;
		report = engine::testing::ContractSuiteLibrary::runCliContractSuite( spec );
	} else {
		return emitError( ctx, out, err, 2, "test", "unknown test subcommand: " + action );
	}

	if ( !junitPath.empty() ) {
		std::string ioErr;
		if ( !writeTextFile( junitPath, report.toJunitXml(), ioErr ) ) {
			return emitError( ctx, out, err, 1, "test " + action, ioErr );
		}
	}

	if ( ctx.jsonOutput ) {
		out << report.toJson();
	} else {
		out << report.formatConsoleSummary();
	}
	return report.allPassed() ? 0 : 1;
}

// ============================================================================
// Wave 1 Subsystem Native CLI Commands:
//   - `orra import <file>`                (StandardAssetImporters)
//   - `orra material-compile <graph.json>`(MaterialGraphCompiler)
//   - `orra script-compile <file.os>`     (OrraScriptCompiler)
//   - `orra font-inspect <font.ttf>`      (FontAndTextEngine)
// ============================================================================

[[nodiscard]] inline std::filesystem::path resolveCliInputPath( const CliDispatchContext& ctx,
																std::string_view raw ) {
	std::filesystem::path p( raw );
	std::error_code ec;
	if ( p.is_absolute() || std::filesystem::exists( p, ec ) ) {
		return p;
	}
	const std::filesystem::path underRepo = ctx.repoRoot / p;
	if ( std::filesystem::exists( underRepo, ec ) ) {
		return underRepo;
	}
	return p;
}

[[nodiscard]] inline std::string_view fontErrorCodeName( engine::ui::FontErrorCode code ) noexcept {
	using engine::ui::FontErrorCode;
	switch ( code ) {
		case FontErrorCode::None:
			return "None";
		case FontErrorCode::FileNotFound:
			return "FileNotFound";
		case FontErrorCode::FileTooSmall:
			return "FileTooSmall";
		case FontErrorCode::ReadFailure:
			return "ReadFailure";
		case FontErrorCode::InvalidSignature:
			return "InvalidSignature";
		case FontErrorCode::InvalidTtcFaceIndex:
			return "InvalidTtcFaceIndex";
		case FontErrorCode::CorruptHeader:
			return "CorruptHeader";
		case FontErrorCode::MissingRequiredTable:
			return "MissingRequiredTable";
		case FontErrorCode::CorruptTableBounds:
			return "CorruptTableBounds";
		case FontErrorCode::CorruptChecksum:
			return "CorruptChecksum";
		case FontErrorCode::UnsupportedCmap:
			return "UnsupportedCmap";
		case FontErrorCode::InvalidFontId:
			return "InvalidFontId";
		case FontErrorCode::NoActiveFont:
			return "NoActiveFont";
		case FontErrorCode::EventDispatchFailed:
			return "EventDispatchFailed";
		case FontErrorCode::GpuEncodeFailed:
			return "GpuEncodeFailed";
		case FontErrorCode::GpuExecutionFailed:
			return "GpuExecutionFailed";
	}
	return "Unknown";
}

inline int cmdImport( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
					  std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage:\n"
			<< "  orra import <file> [--json]\n\n"
			<< "Inspects and validates a glTF/GLB/USD/USDA/USDC/USDZ/FBX/Alembic asset via\n"
			<< "engine::importers::StandardAssetImporter, reporting meshes, primitive ranges,\n"
			<< "materials, skins, animations, embedded images, and SHA-256 provenance.\n";
		return 0;
	}

	std::string rawPath;
	for ( size_t i = 0u; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--file" && i + 1u < args.size() ) {
			rawPath = args[++i];
		} else if ( !a.empty() && a[0] != '-' && rawPath.empty() ) {
			rawPath = a;
		} else {
			return emitError( ctx, out, err, 2, "import", "unexpected option or argument: " + a );
		}
	}
	if ( rawPath.empty() ) {
		return emitError( ctx, out, err, 2, "import", "missing required asset file path" );
	}

	engine::importers::StandardAssetImportersConfig cfg{};
	{
		auto reg = cliRegistry( ctx.orraRoot );
		if ( auto cfgRes = engine::importers::StandardAssetImportersConfig::loadDefaultConfig( reg ); cfgRes ) {
			cfg = *cfgRes.value();
		}
	}

	const std::filesystem::path resolvedPath = resolveCliInputPath( ctx, rawPath );
	engine::importers::StandardAssetImporter importer( cfg );
	auto res = importer.importFile( resolvedPath );
	if ( !res ) {
		const auto& e = res.error();
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( kOrraCliSchemaVersion );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( false );
			j.ch( ',' );
			j.key( "command" );
			j.str( "import" );
			j.ch( ',' );
			j.key( "path" );
			j.str( resolvedPath.string() );
			j.ch( ',' );
			j.key( "error_code" );
			j.str( engine::importers::importErrorCodeName( e.code ) );
			j.ch( ',' );
			j.key( "format" );
			j.str( engine::importers::importFormatName( e.format ) );
			j.ch( ',' );
			j.key( "byte_offset" );
			j.u64( static_cast<uint64_t>( e.byteOffset ) );
			j.ch( ',' );
			j.key( "context" );
			j.str( e.context );
			j.ch( ',' );
			j.key( "error" );
			j.str( e.formatError() );
			j.ch( '}' );
			out << j.take() << '\n';
		}
		err << "orra import: error: " << e.formatError() << '\n';
		return 1;
	}

	const auto& scene = res.value();
	uint64_t totalPrimitiveRanges = 0u;
	uint64_t totalVertices = 0u;
	uint64_t totalIndices = 0u;
	for ( const auto& m : scene.meshes ) {
		totalPrimitiveRanges += static_cast<uint64_t>( m.primitiveRanges.size() );
		totalVertices += static_cast<uint64_t>( m.positions.size() );
		totalIndices += static_cast<uint64_t>( m.indices.size() );
	}

	if ( ctx.jsonOutput ) {
		JsonBuilder j;
		j.ch( '{' );
		j.key( "schema_version" );
		j.u64( kOrraCliSchemaVersion );
		j.ch( ',' );
		j.key( "ok" );
		j.boolean( true );
		j.ch( ',' );
		j.key( "command" );
		j.str( "import" );
		j.ch( ',' );
		j.key( "path" );
		j.str( resolvedPath.string() );
		j.ch( ',' );
		j.key( "provenance" );
		j.ch( '{' );
		j.key( "format" );
		j.str( engine::importers::importFormatName( scene.provenance.format ) );
		j.ch( ',' );
		j.key( "format_version" );
		j.str( scene.provenance.formatVersion );
		j.ch( ',' );
		j.key( "generator" );
		j.str( scene.provenance.generator );
		j.ch( ',' );
		j.key( "source_byte_size" );
		j.u64( scene.provenance.sourceByteSize );
		j.ch( ',' );
		j.key( "sha256" );
		j.str( scene.provenance.sha256Hex );
		j.ch( ',' );
		j.key( "combined_dependency_sha256" );
		j.str( scene.provenance.combinedDependencySha256Hex );
		j.ch( ',' );
		j.key( "dependency_count" );
		j.u64( static_cast<uint64_t>( scene.provenance.dependencies.size() ) );
		j.ch( ',' );
		j.key( "dependencies" );
		j.ch( '[' );
		for ( size_t i = 0u; i < scene.provenance.dependencies.size(); ++i ) {
			if ( i > 0u )
				j.ch( ',' );
			const auto& dep = scene.provenance.dependencies[i];
			j.ch( '{' );
			j.key( "path_or_uri" );
			j.str( dep.pathOrUri );
			j.ch( ',' );
			j.key( "role" );
			j.str( dep.role );
			j.ch( ',' );
			j.key( "byte_size" );
			j.u64( dep.byteSize );
			j.ch( ',' );
			j.key( "sha256" );
			j.str( dep.sha256Hex );
			j.ch( ',' );
			j.key( "embedded" );
			j.boolean( dep.embedded );
			j.ch( '}' );
		}
		j.raw( "]}" );
		j.ch( ',' );
		j.key( "counts" );
		j.ch( '{' );
		j.key( "meshes" );
		j.u64( static_cast<uint64_t>( scene.meshes.size() ) );
		j.ch( ',' );
		j.key( "primitive_ranges" );
		j.u64( totalPrimitiveRanges );
		j.ch( ',' );
		j.key( "vertices" );
		j.u64( totalVertices );
		j.ch( ',' );
		j.key( "indices" );
		j.u64( totalIndices );
		j.ch( ',' );
		j.key( "materials" );
		j.u64( static_cast<uint64_t>( scene.materials.size() ) );
		j.ch( ',' );
		j.key( "nodes" );
		j.u64( static_cast<uint64_t>( scene.nodes.size() ) );
		j.ch( ',' );
		j.key( "skeletons" );
		j.u64( static_cast<uint64_t>( scene.skeletons.size() ) );
		j.ch( ',' );
		j.key( "animations" );
		j.u64( static_cast<uint64_t>( scene.animations.size() ) );
		j.ch( ',' );
		j.key( "hair_grooms" );
		j.u64( static_cast<uint64_t>( scene.hairGrooms.size() ) );
		j.ch( ',' );
		j.key( "embedded_images" );
		j.u64( static_cast<uint64_t>( scene.images.size() ) );
		j.ch( '}' );
		j.ch( ',' );
		j.key( "meshes" );
		j.ch( '[' );
		for ( size_t i = 0u; i < scene.meshes.size(); ++i ) {
			if ( i > 0u )
				j.ch( ',' );
			const auto& m = scene.meshes[i];
			j.ch( '{' );
			j.key( "name" );
			j.str( m.name );
			j.ch( ',' );
			j.key( "material_index" );
			j.i64( m.materialIndex );
			j.ch( ',' );
			j.key( "vertex_count" );
			j.u64( static_cast<uint64_t>( m.positions.size() ) );
			j.ch( ',' );
			j.key( "index_count" );
			j.u64( static_cast<uint64_t>( m.indices.size() ) );
			j.ch( ',' );
			j.key( "normal_count" );
			j.u64( static_cast<uint64_t>( m.normals.size() ) );
			j.ch( ',' );
			j.key( "tangent_count" );
			j.u64( static_cast<uint64_t>( m.tangents.size() ) );
			j.ch( ',' );
			j.key( "uv0_count" );
			j.u64( static_cast<uint64_t>( m.uv0.size() ) );
			j.ch( ',' );
			j.key( "skin_weight_count" );
			j.u64( static_cast<uint64_t>( m.skinWeights.size() ) );
			j.ch( ',' );
			j.key( "morph_target_count" );
			j.u64( static_cast<uint64_t>( m.morphTargets.size() ) );
			j.ch( ',' );
			j.key( "primitive_ranges" );
			j.ch( '[' );
			for ( size_t r = 0u; r < m.primitiveRanges.size(); ++r ) {
				if ( r > 0u )
					j.ch( ',' );
				const auto& pr = m.primitiveRanges[r];
				j.ch( '{' );
				j.key( "name" );
				j.str( pr.name );
				j.ch( ',' );
				j.key( "first_index" );
				j.u64( pr.firstIndex );
				j.ch( ',' );
				j.key( "index_count" );
				j.u64( pr.indexCount );
				j.ch( ',' );
				j.key( "first_vertex" );
				j.u64( pr.firstVertex );
				j.ch( ',' );
				j.key( "vertex_count" );
				j.u64( pr.vertexCount );
				j.ch( ',' );
				j.key( "material_index" );
				j.i64( pr.materialIndex );
				j.ch( ',' );
				j.key( "topology_mode" );
				j.u64( pr.topologyMode );
				j.ch( '}' );
			}
			j.raw( "]}" );
		}
		j.ch( ']' );
		j.ch( ',' );
		j.key( "materials" );
		j.ch( '[' );
		for ( size_t i = 0u; i < scene.materials.size(); ++i ) {
			if ( i > 0u )
				j.ch( ',' );
			const auto& mat = scene.materials[i];
			j.ch( '{' );
			j.key( "name" );
			j.str( mat.name );
			j.ch( ',' );
			j.key( "metallic" );
			j.num( mat.metallicFactor );
			j.ch( ',' );
			j.key( "roughness" );
			j.num( mat.roughnessFactor );
			j.ch( ',' );
			j.key( "clearcoat" );
			j.num( mat.clearcoatFactor );
			j.ch( ',' );
			j.key( "transmission" );
			j.num( mat.transmissionFactor );
			j.ch( ',' );
			j.key( "ior" );
			j.num( mat.ior );
			j.ch( ',' );
			j.key( "alpha_mode" );
			j.str( mat.alphaMode );
			j.ch( ',' );
			j.key( "double_sided" );
			j.boolean( mat.doubleSided );
			j.ch( '}' );
		}
		j.ch( ']' );
		j.ch( ',' );
		j.key( "skeletons" );
		j.ch( '[' );
		for ( size_t i = 0u; i < scene.skeletons.size(); ++i ) {
			if ( i > 0u )
				j.ch( ',' );
			const auto& sk = scene.skeletons[i];
			j.ch( '{' );
			j.key( "name" );
			j.str( sk.name );
			j.ch( ',' );
			j.key( "root_node_index" );
			j.i64( sk.rootNodeIndex );
			j.ch( ',' );
			j.key( "joint_count" );
			j.u64( static_cast<uint64_t>( sk.jointNodeIndices.size() ) );
			j.ch( '}' );
		}
		j.ch( ']' );
		j.ch( ',' );
		j.key( "animations" );
		j.ch( '[' );
		for ( size_t i = 0u; i < scene.animations.size(); ++i ) {
			if ( i > 0u )
				j.ch( ',' );
			const auto& anim = scene.animations[i];
			j.ch( '{' );
			j.key( "name" );
			j.str( anim.name );
			j.ch( ',' );
			j.key( "duration_sec" );
			j.num( anim.durationSec );
			j.ch( ',' );
			j.key( "channel_count" );
			j.u64( static_cast<uint64_t>( anim.channels.size() ) );
			j.ch( '}' );
		}
		j.ch( ']' );
		j.ch( ',' );
		j.key( "embedded_images" );
		j.ch( '[' );
		for ( size_t i = 0u; i < scene.images.size(); ++i ) {
			if ( i > 0u )
				j.ch( ',' );
			const auto& img = scene.images[i];
			j.ch( '{' );
			j.key( "name" );
			j.str( img.name );
			j.ch( ',' );
			j.key( "uri" );
			j.str( img.uri );
			j.ch( ',' );
			j.key( "mime_type" );
			j.str( img.mimeType );
			j.ch( ',' );
			j.key( "byte_size" );
			j.u64( static_cast<uint64_t>( img.bytes.size() ) );
			j.ch( ',' );
			j.key( "sha256" );
			j.str( img.contentSha256Hex );
			j.ch( '}' );
		}
		j.raw( "]}" );
		out << j.take() << '\n';
	} else {
		out << "Import OK: " << resolvedPath.string() << " ("
			<< engine::importers::importFormatName( scene.provenance.format ) << ", "
			<< scene.provenance.sourceByteSize << " B, sha256=" << scene.provenance.sha256Hex << ")\n"
			<< "  meshes=" << scene.meshes.size() << " (primitive_ranges=" << totalPrimitiveRanges
			<< ", verts=" << totalVertices << ", indices=" << totalIndices
			<< "), materials=" << scene.materials.size() << ", skins=" << scene.skeletons.size()
			<< ", animations=" << scene.animations.size() << ", embedded_images=" << scene.images.size() << '\n';
	}
	return 0;
}

inline int cmdMaterialCompile( const CliDispatchContext& ctx, const std::vector<std::string>& args,
							   std::ostream& out, std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage:\n"
			<< "  orra material-compile <graph.json> [--out <file.metal>] [--no-source] [--json]\n\n"
			<< "Validates a material graph JSON via engine::materials::graph::MaterialGraphCompiler,\n"
			<< "enforcing recursive OSL script rejection, type/cycle validation, White-Furnace energy\n"
			<< "conservation audit, and native Metal 3.1 source generation.\n";
		return 0;
	}

	std::string rawPath;
	std::filesystem::path outMetalPath;
	bool includeSource = true;
	for ( size_t i = 0u; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--out" && i + 1u < args.size() ) {
			outMetalPath = args[++i];
		} else if ( a == "--no-source" ) {
			includeSource = false;
		} else if ( a == "--include-source" ) {
			includeSource = true;
		} else if ( !a.empty() && a[0] != '-' && rawPath.empty() ) {
			rawPath = a;
		} else {
			return emitError( ctx, out, err, 2, "material-compile", "unexpected option or argument: " + a );
		}
	}
	if ( rawPath.empty() ) {
		return emitError( ctx, out, err, 2, "material-compile", "missing required material graph JSON file path" );
	}

	const std::filesystem::path resolvedPath = resolveCliInputPath( ctx, rawPath );
	std::string jsonText;
	std::string ioErr;
	if ( !readTextFile( resolvedPath, jsonText, ioErr ) ) {
		return emitError( ctx, out, err, 1, "material-compile", ioErr );
	}

	engine::materials::graph::MaterialGraphCompilerConfig cfg{};
	{
		auto reg = cliRegistry( ctx.orraRoot );
		auto cfgRes = engine::materials::graph::MaterialGraphCompilerConfig::loadDefaultConfig( reg );
		if ( !cfgRes ) {
			return emitError( ctx, out, err, 1, "material-compile",
							  "failed to load MaterialGraphCompiler config: " + cfgRes.error().format() );
		}
		cfg = *cfgRes.value();
	}

	auto res = engine::materials::graph::MaterialGraphCompiler::compileJson( jsonText, cfg, resolvedPath.string() );
	if ( !res ) {
		const auto& d = res.error();
		const bool oslRejected = ( d.code == engine::materials::graph::GraphErrorCode::ForbiddenOslNode );
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( kOrraCliSchemaVersion );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( false );
			j.ch( ',' );
			j.key( "command" );
			j.str( "material-compile" );
			j.ch( ',' );
			j.key( "path" );
			j.str( resolvedPath.string() );
			j.ch( ',' );
			j.key( "error_code" );
			j.str( engine::materials::graph::graphErrorCodeName( d.code ) );
			j.ch( ',' );
			j.key( "node_path" );
			j.str( d.nodePath );
			j.ch( ',' );
			j.key( "osl_rejected" );
			j.boolean( oslRejected );
			j.ch( ',' );
			j.key( "error" );
			j.str( d.format() );
			j.ch( '}' );
			out << j.take() << '\n';
		}
		err << "orra material-compile: error: " << d.format() << '\n';
		return 1;
	}

	const auto& compiled = res.value();
	if ( !outMetalPath.empty() ) {
		if ( !writeTextFile( outMetalPath, compiled.metalSource, ioErr ) ) {
			return emitError( ctx, out, err, 1, "material-compile", ioErr );
		}
	}

	if ( ctx.jsonOutput ) {
		JsonBuilder j;
		j.ch( '{' );
		j.key( "schema_version" );
		j.u64( kOrraCliSchemaVersion );
		j.ch( ',' );
		j.key( "ok" );
		j.boolean( true );
		j.ch( ',' );
		j.key( "command" );
		j.str( "material-compile" );
		j.ch( ',' );
		j.key( "path" );
		j.str( resolvedPath.string() );
		j.ch( ',' );
		j.key( "graph_name" );
		j.str( compiled.graphName );
		j.ch( ',' );
		j.key( "sanitized_name" );
		j.str( compiled.sanitizedName );
		j.ch( ',' );
		j.key( "content_sha256" );
		j.str( compiled.contentSha256Hex );
		j.ch( ',' );
		j.key( "content_hash64" );
		j.u64( compiled.contentHash64 );
		j.ch( ',' );
		j.key( "osl_check_passed" );
		j.boolean( true );
		j.ch( ',' );
		j.key( "entry_points" );
		j.ch( '{' );
		j.key( "eval_function" );
		j.str( compiled.evalFunctionName );
		j.ch( ',' );
		j.key( "tile_kernel" );
		j.str( compiled.kernelFunctionName );
		j.ch( ',' );
		j.key( "vis_primary_kernel" );
		j.str( compiled.visPrimaryKernelName );
		j.ch( ',' );
		j.key( "vis_overflow_kernel" );
		j.str( compiled.visOverflowKernelName );
		j.ch( '}' );
		j.ch( ',' );
		j.key( "stats" );
		j.ch( '{' );
		j.key( "total_node_count" );
		j.u64( compiled.totalNodeCount );
		j.ch( ',' );
		j.key( "live_node_count" );
		j.u64( compiled.liveNodeCount );
		j.ch( ',' );
		j.key( "texture_slot_count" );
		j.u64( compiled.textureSlotCount );
		j.ch( ',' );
		j.key( "uses_textures" );
		j.boolean( compiled.usesTextures );
		j.ch( ',' );
		j.key( "metal_source_bytes" );
		j.u64( static_cast<uint64_t>( compiled.metalSource.size() ) );
		j.ch( ',' );
		j.key( "metal_source_lines" );
		j.u64( static_cast<uint64_t>( countLines( compiled.metalSource ) ) );
		j.ch( '}' );
		j.ch( ',' );
		j.key( "required_texture_slots" );
		j.ch( '[' );
		for ( size_t i = 0u; i < compiled.requiredTextureSlots.size(); ++i ) {
			if ( i > 0u )
				j.ch( ',' );
			j.u64( compiled.requiredTextureSlots[i] );
		}
		j.ch( ']' );
		j.ch( ',' );
		j.key( "white_furnace" );
		j.ch( '{' );
		j.key( "passed" );
		j.boolean( compiled.whiteFurnace.passed );
		j.ch( ',' );
		j.key( "evaluated_probes" );
		j.u64( compiled.whiteFurnace.evaluatedProbes );
		j.ch( ',' );
		j.key( "evaluated_angles" );
		j.u64( compiled.whiteFurnace.evaluatedAngles );
		j.ch( ',' );
		j.key( "hemisphere_samples_per_angle" );
		j.u64( compiled.whiteFurnace.hemisphereSamplesPerAngle );
		j.ch( ',' );
		j.key( "max_analytical_albedo" );
		j.num( compiled.whiteFurnace.maxAnalyticalAlbedo );
		j.ch( ',' );
		j.key( "max_numerical_albedo" );
		j.num( compiled.whiteFurnace.maxNumericalAlbedo );
		j.ch( ',' );
		j.key( "max_energy_budget_sum" );
		j.num( compiled.whiteFurnace.maxEnergyBudgetSum );
		j.ch( ',' );
		j.key( "min_observed_radiance" );
		j.num( compiled.whiteFurnace.minObservedRadiance );
		j.ch( ',' );
		j.key( "diagnostic" );
		j.str( compiled.whiteFurnace.diagnostic );
		j.ch( '}' );
		if ( !outMetalPath.empty() ) {
			j.ch( ',' );
			j.key( "written_metal_path" );
			j.str( outMetalPath.string() );
		}
		if ( includeSource ) {
			j.ch( ',' );
			j.key( "metal_source" );
			j.str( compiled.metalSource );
		}
		j.ch( '}' );
		out << j.take() << '\n';
	} else {
		out << "MaterialGraph OK: " << compiled.graphName << " (" << compiled.evalFunctionName
			<< ", nodes=" << compiled.liveNodeCount << "/" << compiled.totalNodeCount
			<< ", white_furnace=" << ( compiled.whiteFurnace.passed ? "PASS" : "FAIL" )
			<< ", maxEnergy=" << compiled.whiteFurnace.maxEnergyBudgetSum
			<< ", sha256=" << compiled.contentSha256Hex << ")\n";
	}
	return 0;
}

inline int cmdScriptCompile( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
							 std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage:\n"
			<< "  orra script-compile <file.os> [--json]\n\n"
			<< "Compiles an OrraScript (.os) source file through engine::scripting::OrraScriptCompiler\n"
			<< "(lex, parse, static typecheck, optimization, and VM bytecode lowering) with exact\n"
			<< "file:line:col diagnostics.\n";
		return 0;
	}

	std::string rawPath;
	for ( size_t i = 0u; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--file" && i + 1u < args.size() ) {
			rawPath = args[++i];
		} else if ( !a.empty() && a[0] != '-' && rawPath.empty() ) {
			rawPath = a;
		} else {
			return emitError( ctx, out, err, 2, "script-compile", "unexpected option or argument: " + a );
		}
	}
	if ( rawPath.empty() ) {
		return emitError( ctx, out, err, 2, "script-compile", "missing required OrraScript (.os) file path" );
	}

	const std::filesystem::path resolvedPath = resolveCliInputPath( ctx, rawPath );
	std::string sourceText;
	std::string ioErr;
	if ( !readTextFile( resolvedPath, sourceText, ioErr ) ) {
		return emitError( ctx, out, err, 1, "script-compile", ioErr );
	}

	engine::scripting::OrraScriptCompilerConfig cfg{};
	{
		auto reg = cliRegistry( ctx.orraRoot );
		auto cfgRes = engine::scripting::OrraScriptCompilerConfig::loadDefaultConfig( reg );
		if ( !cfgRes ) {
			return emitError( ctx, out, err, 1, "script-compile",
							  "failed to load OrraScriptCompiler config: " + cfgRes.error().format() );
		}
		cfg = *cfgRes.value();
	}

	engine::scripting::OrraScriptCompiler compiler( cfg );
	const auto compiled = compiler.compile( sourceText, resolvedPath.string() );

	if ( ctx.jsonOutput ) {
		JsonBuilder j;
		j.ch( '{' );
		j.key( "schema_version" );
		j.u64( kOrraCliSchemaVersion );
		j.ch( ',' );
		j.key( "ok" );
		j.boolean( compiled.ok );
		j.ch( ',' );
		j.key( "command" );
		j.str( "script-compile" );
		j.ch( ',' );
		j.key( "path" );
		j.str( resolvedPath.string() );
		j.ch( ',' );
		j.key( "diagnostic_count" );
		j.u64( static_cast<uint64_t>( compiled.diagnostics.size() ) );
		j.ch( ',' );
		j.key( "diagnostics" );
		j.ch( '[' );
		for ( size_t i = 0u; i < compiled.diagnostics.size(); ++i ) {
			if ( i > 0u )
				j.ch( ',' );
			const auto& d = compiled.diagnostics[i];
			j.ch( '{' );
			j.key( "file" );
			j.str( d.file );
			j.ch( ',' );
			j.key( "line" );
			j.u64( d.line );
			j.ch( ',' );
			j.key( "col" );
			j.u64( d.col );
			j.ch( ',' );
			j.key( "code" );
			j.str( engine::scripting::diagnosticCodeName( d.code ) );
			j.ch( ',' );
			j.key( "message" );
			j.str( d.message );
			j.ch( ',' );
			j.key( "formatted" );
			j.str( d.format() );
			j.ch( '}' );
		}
		j.ch( ']' );
		if ( compiled.ok ) {
			const auto& mod = compiled.module;
			j.ch( ',' );
			j.key( "counts" );
			j.ch( '{' );
			j.key( "instructions" );
			j.u64( static_cast<uint64_t>( mod.code.size() ) );
			j.ch( ',' );
			j.key( "vm_bytecode_ops" );
			j.u64( static_cast<uint64_t>( mod.vmProgram.code.size() ) );
			j.ch( ',' );
			j.key( "functions" );
			j.u64( static_cast<uint64_t>( mod.functions.size() ) );
			j.ch( ',' );
			j.key( "globals" );
			j.u64( static_cast<uint64_t>( mod.globals.size() ) );
			j.ch( ',' );
			j.key( "structs" );
			j.u64( static_cast<uint64_t>( mod.structs.size() ) );
			j.ch( ',' );
			j.key( "string_pool_entries" );
			j.u64( static_cast<uint64_t>( mod.stringPool.size() ) );
			j.ch( ',' );
			j.key( "required_memory_bytes" );
			j.u64( mod.vmRequiredMemoryBytes );
			j.ch( '}' );
			j.ch( ',' );
			j.key( "optimizer" );
			j.ch( '{' );
			j.key( "constants_folded" );
			j.u64( mod.optStats.constantsFolded );
			j.ch( ',' );
			j.key( "jumps_threaded" );
			j.u64( mod.optStats.jumpsThreaded );
			j.ch( ',' );
			j.key( "dead_jumps_eliminated" );
			j.u64( mod.optStats.deadJumpsEliminated );
			j.ch( ',' );
			j.key( "instructions_before_opt" );
			j.u64( mod.optStats.instructionsBeforeOpt );
			j.ch( ',' );
			j.key( "instructions_after_opt" );
			j.u64( mod.optStats.instructionsAfterOpt );
			j.ch( '}' );
			j.ch( ',' );
			j.key( "functions" );
			j.ch( '[' );
			for ( size_t i = 0u; i < mod.functions.size(); ++i ) {
				if ( i > 0u )
					j.ch( ',' );
				const auto& fn = mod.functions[i];
				j.ch( '{' );
				j.key( "name" );
				j.str( fn.name );
				j.ch( ',' );
				j.key( "fn_index" );
				j.u64( fn.fnIndex );
				j.ch( ',' );
				j.key( "entry_pc" );
				j.u64( fn.entryPc );
				j.ch( ',' );
				j.key( "param_count" );
				j.u64( fn.paramCount );
				j.ch( ',' );
				j.key( "local_slot_count" );
				j.u64( fn.localSlotCount );
				j.ch( ',' );
				j.key( "exported" );
				j.boolean( fn.isExported );
				j.ch( '}' );
			}
			j.ch( ']' );
			j.ch( ',' );
			j.key( "globals" );
			j.ch( '[' );
			for ( size_t i = 0u; i < mod.globals.size(); ++i ) {
				if ( i > 0u )
					j.ch( ',' );
				const auto& g = mod.globals[i];
				j.ch( '{' );
				j.key( "name" );
				j.str( g.name );
				j.ch( ',' );
				j.key( "slot" );
				j.u64( g.slot );
				j.ch( ',' );
				j.key( "is_mutable" );
				j.boolean( g.isMutable );
				j.ch( ',' );
				j.key( "is_const" );
				j.boolean( g.isConst );
				j.ch( ',' );
				j.key( "exported" );
				j.boolean( g.isExported );
				j.ch( '}' );
			}
			j.ch( ']' );
			j.ch( ',' );
			j.key( "structs" );
			j.ch( '[' );
			for ( size_t i = 0u; i < mod.structs.size(); ++i ) {
				if ( i > 0u )
					j.ch( ',' );
				const auto& st = mod.structs[i];
				j.ch( '{' );
				j.key( "name" );
				j.str( st.name );
				j.ch( ',' );
				j.key( "type_id" );
				j.u64( st.typeId );
				j.ch( ',' );
				j.key( "field_count" );
				j.u64( static_cast<uint64_t>( st.fields.size() ) );
				j.ch( '}' );
			}
			j.ch( ']' );
		} else {
			j.ch( ',' );
			j.key( "error" );
			j.str( compiled.diagnostics.empty() ? "script compilation failed" : compiled.diagnostics[0].format() );
		}
		j.ch( '}' );
		out << j.take() << '\n';
	} else if ( compiled.ok ) {
		const auto& mod = compiled.module;
		out << "OrraScript OK: " << resolvedPath.string() << " (functions=" << mod.functions.size()
			<< ", globals=" << mod.globals.size() << ", structs=" << mod.structs.size()
			<< ", ir_ops=" << mod.code.size() << ", vm_ops=" << mod.vmProgram.code.size() << ")\n";
	} else {
		for ( const auto& d : compiled.diagnostics ) {
			err << d.format() << '\n';
		}
	}
	return compiled.ok ? 0 : 1;
}

inline int cmdFontInspect( const CliDispatchContext& ctx, const std::vector<std::string>& args, std::ostream& out,
						   std::ostream& err ) {
	if ( hasHelpFlag( args ) ) {
		out << "Usage:\n"
			<< "  orra font-inspect <font.ttf|.otf|.ttc> [--face <index>] [--text <utf8>] [--size-px <px>] "
			   "[--strict-checksums] [--json]\n\n"
			<< "Inspects OpenType/TrueType SFNT tables, checksums, metrics, and Unicode shaping/layout\n"
			<< "metrics via engine::ui::SfntFontFace and engine::ui::TextShaperAndLayoutEngine.\n";
		return 0;
	}

	std::string rawPath;
	uint32_t faceIndex = 0u;
	std::string sampleText = "AV To fi fl 0123 \xE2\x80\x94 OrraMetal";
	double fontSizePx = 24.0;
	bool strictChecksums = false;

	for ( size_t i = 0u; i < args.size(); ++i ) {
		const auto& a = args[i];
		if ( a == "--face" && i + 1u < args.size() ) {
			if ( !parseUint32Strict( args[++i], faceIndex ) ) {
				return emitError( ctx, out, err, 2, "font-inspect", "invalid --face index" );
			}
		} else if ( a == "--text" && i + 1u < args.size() ) {
			sampleText = args[++i];
		} else if ( a == "--size-px" && i + 1u < args.size() ) {
			if ( !parseDoubleStrict( args[++i], fontSizePx ) || fontSizePx <= 0.0 || fontSizePx > 1024.0 ) {
				return emitError( ctx, out, err, 2, "font-inspect", "invalid --size-px value (expected (0, 1024])" );
			}
		} else if ( a == "--strict-checksums" ) {
			strictChecksums = true;
		} else if ( !a.empty() && a[0] != '-' && rawPath.empty() ) {
			rawPath = a;
		} else {
			return emitError( ctx, out, err, 2, "font-inspect", "unexpected option or argument: " + a );
		}
	}
	if ( rawPath.empty() ) {
		return emitError( ctx, out, err, 2, "font-inspect", "missing required font file path" );
	}

	engine::ui::FontAndTextEngineConfig cfg{};
	{
		auto reg = cliRegistry( ctx.orraRoot );
		auto cfgRes = engine::ui::FontAndTextEngineConfig::loadDefaultConfig( reg );
		if ( !cfgRes ) {
			return emitError( ctx, out, err, 1, "font-inspect",
							  "failed to load FontAndTextEngine config: " + cfgRes.error().format() );
		}
		cfg = *cfgRes.value();
	}

	const std::filesystem::path resolvedPath = resolveCliInputPath( ctx, rawPath );
	engine::ui::SfntFontFace face{};
	auto loadRes = face.loadFromFileResult( resolvedPath, faceIndex, cfg.enableCoreTextFallback, strictChecksums );
	if ( !loadRes ) {
		const auto& e = loadRes.error();
		if ( ctx.jsonOutput ) {
			JsonBuilder j;
			j.ch( '{' );
			j.key( "schema_version" );
			j.u64( kOrraCliSchemaVersion );
			j.ch( ',' );
			j.key( "ok" );
			j.boolean( false );
			j.ch( ',' );
			j.key( "command" );
			j.str( "font-inspect" );
			j.ch( ',' );
			j.key( "path" );
			j.str( resolvedPath.string() );
			j.ch( ',' );
			j.key( "error_code" );
			j.str( fontErrorCodeName( e.code ) );
			j.ch( ',' );
			j.key( "error" );
			j.str( e.message );
			j.ch( '}' );
			out << j.take() << '\n';
		}
		err << "orra font-inspect: error: [" << fontErrorCodeName( e.code ) << "] " << e.message << '\n';
		return 1;
	}

	static constexpr std::array<std::pair<const char*, uint32_t>, 15> kStandardSfntTags = { {
		{ "head", engine::ui::ft_detail::makeTag( 'h', 'e', 'a', 'd' ) },
		{ "hhea", engine::ui::ft_detail::makeTag( 'h', 'h', 'e', 'a' ) },
		{ "maxp", engine::ui::ft_detail::makeTag( 'm', 'a', 'x', 'p' ) },
		{ "hmtx", engine::ui::ft_detail::makeTag( 'h', 'm', 't', 'x' ) },
		{ "cmap", engine::ui::ft_detail::makeTag( 'c', 'm', 'a', 'p' ) },
		{ "loca", engine::ui::ft_detail::makeTag( 'l', 'o', 'c', 'a' ) },
		{ "glyf", engine::ui::ft_detail::makeTag( 'g', 'l', 'y', 'f' ) },
		{ "CFF ", engine::ui::ft_detail::makeTag( 'C', 'F', 'F', ' ' ) },
		{ "CFF2", engine::ui::ft_detail::makeTag( 'C', 'F', 'F', '2' ) },
		{ "OS/2", engine::ui::ft_detail::makeTag( 'O', 'S', '/', '2' ) },
		{ "name", engine::ui::ft_detail::makeTag( 'n', 'a', 'm', 'e' ) },
		{ "post", engine::ui::ft_detail::makeTag( 'p', 'o', 's', 't' ) },
		{ "kern", engine::ui::ft_detail::makeTag( 'k', 'e', 'r', 'n' ) },
		{ "GPOS", engine::ui::ft_detail::makeTag( 'G', 'P', 'O', 'S' ) },
		{ "GSUB", engine::ui::ft_detail::makeTag( 'G', 'S', 'U', 'B' ) },
	} };

	std::vector<std::string> tablesPresent;
	for ( const auto& [name, tag] : kStandardSfntTags ) {
		if ( face.findTable( tag ) != nullptr ) {
			tablesPresent.emplace_back( name );
		}
	}

	engine::ui::TextShaperAndLayoutEngine shaper( cfg );
	engine::ui::TextLayoutStyle style{};
	style.fontSizePx = static_cast<float>( fontSizePx );
	style.lineHeightScale = cfg.defaultLineHeightScale;
	style.enableKerning = cfg.enableKerning;
	style.enableLigatures = cfg.enableLigatures;
	style.enableBidi = cfg.enableBidi;
	style.tabStopSpaces = cfg.tabStopSpaces;

	engine::ui::TextLayoutBuffer layoutBuf{};
	shaper.layoutTextUtf8( face, sampleText, style, layoutBuf );

	uint64_t ligatureClusters = 0u;
	uint64_t kernedGlyphs = 0u;
	uint64_t missingGlyphs = 0u;
	for ( const auto& g : layoutBuf.glyphs ) {
		if ( g.clusterLen > 1u )
			++ligatureClusters;
		if ( std::fabs( g.kerningPx ) > 1e-5f )
			++kernedGlyphs;
		if ( !g.isWhitespace && g.glyphId == 0u )
			++missingGlyphs;
	}

	const uint32_t corruptChecksums = face.countCorruptTableChecksums();
	const auto& m = face.metrics();

	if ( ctx.jsonOutput ) {
		JsonBuilder j;
		j.ch( '{' );
		j.key( "schema_version" );
		j.u64( kOrraCliSchemaVersion );
		j.ch( ',' );
		j.key( "ok" );
		j.boolean( true );
		j.ch( ',' );
		j.key( "command" );
		j.str( "font-inspect" );
		j.ch( ',' );
		j.key( "path" );
		j.str( resolvedPath.string() );
		j.ch( ',' );
		j.key( "face_index" );
		j.u64( face.faceIndex() );
		j.ch( ',' );
		j.key( "ttc_face_count" );
		j.u64( face.ttcFaceCount() );
		j.ch( ',' );
		j.key( "raw_data_bytes" );
		j.u64( static_cast<uint64_t>( face.rawDataBytes() ) );
		j.ch( ',' );
		j.key( "sfnt" );
		j.ch( '{' );
		j.key( "table_count" );
		j.u64( static_cast<uint64_t>( face.tableCount() ) );
		j.ch( ',' );
		j.key( "checksums_valid" );
		j.boolean( corruptChecksums == 0u );
		j.ch( ',' );
		j.key( "corrupt_checksum_count" );
		j.u64( corruptChecksums );
		j.ch( ',' );
		j.key( "has_cmap_format4" );
		j.boolean( face.hasCmapFormat4() );
		j.ch( ',' );
		j.key( "has_cmap_format12" );
		j.boolean( face.hasCmapFormat12() );
		j.ch( ',' );
		j.key( "has_glyf" );
		j.boolean( m.hasGlyf );
		j.ch( ',' );
		j.key( "has_cff" );
		j.boolean( m.hasCff );
		j.ch( ',' );
		j.key( "has_os2" );
		j.boolean( m.hasOs2 );
		j.ch( ',' );
		j.key( "kern_pair_count" );
		j.u64( static_cast<uint64_t>( face.kernPairCount() ) );
		j.ch( ',' );
		j.key( "gpos_class_subtable_count" );
		j.u64( static_cast<uint64_t>( face.gposClassSubtableCount() ) );
		j.ch( ',' );
		j.key( "ligature_rule_count" );
		j.u64( static_cast<uint64_t>( face.ligatureRuleCount() ) );
		j.ch( ',' );
		j.key( "tables_present" );
		j.strArray( tablesPresent );
		j.ch( '}' );
		j.ch( ',' );
		j.key( "metrics" );
		j.ch( '{' );
		j.key( "units_per_em" );
		j.u64( m.unitsPerEm );
		j.ch( ',' );
		j.key( "ascent" );
		j.i64( m.ascent );
		j.ch( ',' );
		j.key( "descent" );
		j.i64( m.descent );
		j.ch( ',' );
		j.key( "line_gap" );
		j.i64( m.lineGap );
		j.ch( ',' );
		j.key( "x_min" );
		j.i64( m.xMin );
		j.ch( ',' );
		j.key( "y_min" );
		j.i64( m.yMin );
		j.ch( ',' );
		j.key( "x_max" );
		j.i64( m.xMax );
		j.ch( ',' );
		j.key( "y_max" );
		j.i64( m.yMax );
		j.ch( ',' );
		j.key( "num_glyphs" );
		j.u64( m.numGlyphs );
		j.ch( ',' );
		j.key( "num_hmetrics" );
		j.u64( m.numHMetrics );
		j.ch( ',' );
		j.key( "weight_class" );
		j.u64( m.weightClass );
		j.ch( ',' );
		j.key( "width_class" );
		j.u64( m.widthClass );
		j.ch( ',' );
		j.key( "x_height" );
		j.i64( m.xHeight );
		j.ch( ',' );
		j.key( "cap_height" );
		j.i64( m.capHeight );
		j.ch( ',' );
		j.key( "is_bold" );
		j.boolean( m.isBold );
		j.ch( ',' );
		j.key( "is_italic" );
		j.boolean( m.isItalic );
		j.ch( '}' );
		j.ch( ',' );
		j.key( "shaping" );
		j.ch( '{' );
		j.key( "sample_text" );
		j.str( sampleText );
		j.ch( ',' );
		j.key( "font_size_px" );
		j.num( fontSizePx );
		j.ch( ',' );
		j.key( "total_codepoints" );
		j.u64( layoutBuf.totalCodepoints );
		j.ch( ',' );
		j.key( "glyph_count" );
		j.u64( static_cast<uint64_t>( layoutBuf.glyphs.size() ) );
		j.ch( ',' );
		j.key( "line_count" );
		j.u64( static_cast<uint64_t>( layoutBuf.lines.size() ) );
		j.ch( ',' );
		j.key( "total_width_px" );
		j.num( layoutBuf.totalWidthPx );
		j.ch( ',' );
		j.key( "total_height_px" );
		j.num( layoutBuf.totalHeightPx );
		j.ch( ',' );
		j.key( "ascent_px" );
		j.num( layoutBuf.ascentPx );
		j.ch( ',' );
		j.key( "descent_px" );
		j.num( layoutBuf.descentPx );
		j.ch( ',' );
		j.key( "line_height_px" );
		j.num( layoutBuf.lineHeightPx );
		j.ch( ',' );
		j.key( "paragraph_level" );
		j.u64( layoutBuf.paragraphLevel );
		j.ch( ',' );
		j.key( "ligature_cluster_count" );
		j.u64( ligatureClusters );
		j.ch( ',' );
		j.key( "kerned_glyph_count" );
		j.u64( kernedGlyphs );
		j.ch( ',' );
		j.key( "missing_glyph_count" );
		j.u64( missingGlyphs );
		j.ch( '}' );
		j.ch( '}' );
		out << j.take() << '\n';
	} else {
		out << "Font OK: " << resolvedPath.string() << " (tables=" << face.tableCount()
			<< ", glyphs=" << m.numGlyphs << ", upem=" << m.unitsPerEm
			<< ", checksums=" << ( corruptChecksums == 0u ? "valid" : "corrupt" )
			<< ", shaped_width_px=" << layoutBuf.totalWidthPx << ", shaped_glyphs=" << layoutBuf.glyphs.size()
			<< ")\n";
	}
	return 0;
}

// ============================================================================
// Unified Argument Parser & Dispatcher
// ============================================================================

inline int dispatchOrraCli( int argc, const char* const* argv, std::optional<std::string> stdinOverride,
							CliCommandResult* capture ) {
	std::ostringstream outBuf;
	std::ostringstream errBuf;
	std::ostream& out = ( capture != nullptr ) ? static_cast<std::ostream&>( outBuf ) : std::cout;
	std::ostream& err = ( capture != nullptr ) ? static_cast<std::ostream&>( errBuf ) : std::cerr;

	bool explicitJsonFlag = false;
	bool explicitTextFlag = false;
	bool sawHelp = false;
	bool sawVersion = false;
	std::filesystem::path explicitRoot;
	std::string command;
	std::vector<std::string> subArgs;

	auto parseFormatOption = [&]( std::string_view fmt ) -> bool {
		if ( fmt == "json" ) {
			explicitJsonFlag = true;
			explicitTextFlag = false;
			return true;
		}
		if ( fmt == "text" || fmt == "human" ) {
			explicitTextFlag = true;
			explicitJsonFlag = false;
			return true;
		}
		return false;
	};

	bool passthroughAfterDashDash = false;
	for ( int i = 1; i < argc; ++i ) {
		const std::string arg = ( argv != nullptr && argv[i] != nullptr ) ? std::string( argv[i] ) : std::string{};
		if ( passthroughAfterDashDash ) {
			subArgs.push_back( arg );
			continue;
		}
		if ( command.empty() ) {
			if ( arg == "--json" ) {
				explicitJsonFlag = true;
				explicitTextFlag = false;
			} else if ( arg.starts_with( "--format=" ) && parseFormatOption( std::string_view( arg ).substr( 9u ) ) ) {
				// handled
			} else if ( arg == "--format" && i + 1 < argc && argv[i + 1] != nullptr &&
						parseFormatOption( argv[i + 1] ) ) {
				++i;
			} else if ( arg == "--root" && i + 1 < argc && argv[i + 1] != nullptr ) {
				explicitRoot = argv[++i];
			} else if ( arg == "--version" || arg == "-v" ) {
				sawVersion = true;
			} else if ( arg == "--help" || arg == "-h" ) {
				sawHelp = true;
			} else if ( !arg.empty() && arg[0] != '-' ) {
				command = arg;
			} else {
				for ( int k = i + 1; k < argc; ++k ) {
					if ( argv != nullptr && argv[k] != nullptr &&
						 ( std::string_view( argv[k] ) == "--json" ||
						   std::string_view( argv[k] ) == "--format=json" ) ) {
						explicitJsonFlag = true;
						break;
					}
				}
				CliDispatchContext errCtx{};
				errCtx.jsonOutput = explicitJsonFlag;
				const int code = emitError( errCtx, out, err, 2, "orra", "unknown global option: " + arg );
				if ( capture != nullptr ) {
					capture->exitCode = code;
					capture->stdoutText = outBuf.str();
					capture->stderrText = errBuf.str();
				}
				return code;
			}
		} else {
			if ( arg == "--" ) {
				passthroughAfterDashDash = true;
				subArgs.push_back( arg );
			} else if ( arg == "--json" && command != "lock" ) {
				explicitJsonFlag = true;
				explicitTextFlag = false;
			} else if ( command != "lock" && arg.starts_with( "--format=" ) &&
						parseFormatOption( std::string_view( arg ).substr( 9u ) ) ) {
				// handled
			} else if ( command != "lock" && arg == "--format" && i + 1 < argc && argv[i + 1] != nullptr &&
						parseFormatOption( argv[i + 1] ) ) {
				++i;
			} else if ( arg == "--root" && command != "lock" && i + 1 < argc && argv[i + 1] != nullptr ) {
				explicitRoot = argv[++i];
			} else {
				subArgs.push_back( arg );
			}
		}
	}

	// For `lock`, extract `--json` / `--format=...` / `--root` ONLY before `--` or the first child command token.
	if ( command == "lock" ) {
		std::vector<std::string> filtered;
		filtered.reserve( subArgs.size() );
		bool childStarted = false;
		for ( size_t i = 0u; i < subArgs.size(); ++i ) {
			const auto& a = subArgs[i];
			if ( childStarted ) {
				filtered.push_back( a );
				continue;
			}
			if ( a == "--" ) {
				childStarted = true;
				filtered.push_back( a );
				continue;
			}
			if ( a == "--json" ) {
				explicitJsonFlag = true;
				explicitTextFlag = false;
				continue;
			}
			if ( a.starts_with( "--format=" ) && parseFormatOption( std::string_view( a ).substr( 9u ) ) ) {
				continue;
			}
			if ( a == "--format" && i + 1u < subArgs.size() && parseFormatOption( subArgs[i + 1u] ) ) {
				++i;
				continue;
			}
			if ( a == "--root" && i + 1u < subArgs.size() ) {
				explicitRoot = subArgs[++i];
				continue;
			}
			if ( ( a == "--class" || a == "--backend" || a == "--lock" || a == "--socket" || a == "--timeout-ms" ) &&
				 i + 1u < subArgs.size() ) {
				filtered.push_back( a );
				filtered.push_back( subArgs[++i] );
				continue;
			}
			if ( !a.empty() && a[0] != '-' ) {
				childStarted = true;
			}
			filtered.push_back( a );
		}
		subArgs = std::move( filtered );
	}

	CliDispatchContext ctx{};
	resolveWorkspaceRoots( explicitRoot, ctx.repoRoot, ctx.orraRoot );
	auto cliSettings = cliRegistry( ctx.orraRoot );
	const auto cfgRes = OrraCliConfig::loadDefaultConfig( cliSettings );
	if ( cfgRes )
		ctx.config = *cfgRes.value();
	ctx.jsonOutput = explicitTextFlag ? false : ( explicitJsonFlag || ( ctx.config.defaultOutputFormat == "json" ) );
	ctx.captureOutput = ( capture != nullptr );
	ctx.stdinOverride = std::move( stdinOverride );

	int exitCode = 0;
	// A missing standalone registry permits built-in defaults. Invalid
	// project settings must never start a job under a different lock.
	if ( !cfgRes && cfgRes.error().code != engine::core::ConfigErrorCode::FileNotFound ) {
		exitCode = emitError( ctx, out, err, 1, "orra", cfgRes.error().format() );
	} else if ( sawVersion && command.empty() ) {
		exitCode = emitVersion( ctx, out );
	} else if ( sawHelp || command.empty() ) {
		exitCode = emitTopLevelHelp( ctx, out );
	} else if ( command == "lint" ) {
		exitCode = cmdLint( ctx, subArgs, out, err );
	} else if ( command == "mirror" || command == "boundaries" ) {
		exitCode = cmdMirrorOrBoundaries( ctx, command, subArgs, out, err );
	} else if ( command == "schema" ) {
		exitCode = cmdSchema( ctx, subArgs, out, err );
	} else if ( command == "index" ) {
		exitCode = cmdIndex( ctx, subArgs, out, err );
	} else if ( command == "explain" ) {
		exitCode = cmdExplain( ctx, subArgs, out, err );
	} else if ( command == "scaffold" ) {
		exitCode = cmdScaffold( ctx, subArgs, out, err );
	} else if ( command == "doctor" ) {
		exitCode = cmdDoctor( ctx, subArgs, out, err );
	} else if ( command == "adoption" ) {
		exitCode = cmdAdoption( ctx, subArgs, out, err );
	} else if ( command == "presets" ) {
		exitCode = cmdPresets( ctx, subArgs, out, err );
	} else if ( command == "shader" ) {
		exitCode = cmdShader( ctx, subArgs, out, err );
	} else if ( command == "graph" ) {
		exitCode = cmdGraph( ctx, subArgs, out, err );
	} else if ( command == "htn" ) {
		exitCode = cmdHtn( ctx, subArgs, out, err );
	} else if ( command == "cook" ) {
		exitCode = cmdCook( ctx, subArgs, out, err );
	} else if ( command == "validate" ) {
		exitCode = cmdValidate( ctx, subArgs, out, err );
	} else if ( command == "resources" ) {
		exitCode = cmdResources( ctx, subArgs, out, err );
	} else if ( command == "lock" ) {
		exitCode = cmdLock( ctx, subArgs, out, err );
	} else if ( command == "provenance" ) {
		exitCode = cmdProvenance( ctx, subArgs, out, err );
	} else if ( command == "bind" ) {
		exitCode = cmdBind( ctx, subArgs, out, err );
	} else if ( command == "package" ) {
		exitCode = cmdPackage( ctx, subArgs, out, err );
	} else if ( command == "bridge" ) {
		exitCode = cmdBridge( ctx, subArgs, out, err );
	} else if ( command == "capture" ) {
		exitCode = cmdCapture( ctx, subArgs, out, err );
	} else if ( command == "test" ) {
		exitCode = cmdTest( ctx, subArgs, out, err );
	} else if ( command == "import" ) {
		exitCode = cmdImport( ctx, subArgs, out, err );
	} else if ( command == "material-compile" ) {
		exitCode = cmdMaterialCompile( ctx, subArgs, out, err );
	} else if ( command == "script-compile" ) {
		exitCode = cmdScriptCompile( ctx, subArgs, out, err );
	} else if ( command == "font-inspect" ) {
		exitCode = cmdFontInspect( ctx, subArgs, out, err );
	} else {
		exitCode = emitError( ctx, out, err, 2, command,
							  "unknown subcommand '" + command + "'; run `orra --help` for available commands" );
	}

	if ( capture != nullptr ) {
		capture->exitCode = exitCode;
		capture->stdoutText = outBuf.str();
		capture->stderrText = errBuf.str();
	}
	return exitCode;
}

} // namespace cli_detail

int runOrraCli( int argc, const char* const* argv, CliCommandResult* capture ) {
	return cli_detail::dispatchOrraCli( argc, argv, std::nullopt, capture );
}

int runOrraCliWithInput( int argc, const char* const* argv, std::string_view stdinText, CliCommandResult* capture ) {
	return cli_detail::dispatchOrraCli( argc, argv, std::string( stdinText ), capture );
}

} // namespace engine::cli

#ifndef ORRA_CLI_LIBRARY_MODE
int main( int argc, char** argv ) {
#ifdef __OBJC__
	@autoreleasepool {
		return engine::cli::runOrraCli( argc, argv, nullptr );
	}
#else
	return engine::cli::runOrraCli( argc, argv, nullptr );
#endif
}
#endif
