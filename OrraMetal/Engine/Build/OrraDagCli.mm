// Standalone native C++20/ObjC++ CLI (`orra-dag`) for OrraMetal's incremental
// Merkle DAG build, shader, cook, bake, validation, versioning, and A/B engine.

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Build/OrraDag.hpp"
#include "Engine/Build/ShaderDraft.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {

using namespace engine::build;

void printUsage() {
	std::cout
		<< "orra-dag — OrraMetal Native C++20 Incremental Build, Shader, Cook, Bake, Version & A/B DAG "
		   "Engine\n\n"
		<< "Usage:\n"
		<< "  orra-dag [--root <repo_root>] [--overrides-root <dir>] <command> [options]\n\n"
		<< "Commands:\n"
		<< "  plan [--changed] [--files a,b]          Scan repo via getattrlistbulk+SHA256 & plan DAG waves\n"
		<< "  build [--target <id>]                   Build planned Engine DAG with CAS & early cutoff\n"
		<< "  shaders (--manifest <module> | --files a.metal,b.metal) [--out <metallib>]\n"
		<< "          [--archive <path>] [--no-prewarm]   Incremental .air, metallib and MTLBinaryArchive\n"
		<< "  shaders --manifest <module> (--list | --explain <name> | --json | --inputs | --bindings)\n"
		<< "                                          Inspect a project recipe without compiling it\n"
		<< "  shaders --manifest <module> --draft <source.metal> < draft.metal\n"
		<< "                                          Compile an unsaved graph with its consumers\n"
		<< "  cook [--out <bundle.orck>] [--pak <out.orrapak>] [--meshes N] [--materials M]\n"
		<< "                                          In-process CookBundleBuilder + AssetValidator + "
		   ".orrapak\n"
		<< "  bake [--out <tile.orst>] [--tile X,Y] [--lod L]\n"
		<< "                                          In-process StaticTileCooker QBVH4 bake & validate\n"
		<< "  validate                                Strict RFC 8259 Engine/Config + PresetLibrary audit\n"
		<< "  test [--changed | --all] [--filter S] [--plan-only]\n"
		<< "                                          Build & run memoized affected or full Engine test DAG\n"
		<< "  version [--major M --minor m --patch p --pre TAG] [--emit-header <OrraBuildInfo.h>]\n"
		<< "                                          Compute cryptographic build version & Merkle identity\n"
		<< "  tag <name> [--artifact <path>]... | tag --list | tag --diff <tagA> <tagB>\n"
		<< "                                          Pin immutable named CAS build snapshots & diff "
		   "manifests\n"
		<< "  checkout-artifact <tag> <dst_dir>       Zero-copy APFS clonefile restore of any tagged build\n"
		<< "  ab --label-a A --cmd-a <cmd> --label-b B --cmd-b <cmd>\n"
		<< "     [--tag-a T1 --tag-b T2] [--artifact-a P1 --artifact-b P2] [--no-verify-output]\n"
		<< "     [--warmup N] [--trials N] [--max-regression PCT] [--json]\n"
		<< "                                          Interleaved ABABAB statistical A/B harness & regression "
		   "gate\n"
		<< "  bench [--iterations N]                  Live M5 Max stat-cache benchmark\n"
		<< "  gc [--max-gib G]                        Locked LRU CAS garbage collection protecting pinned "
		   "versions\n"
		<< "  graph [--out <dag.dot>]                 Emit Graphviz DOT representation of the build DAG\n";
}

std::filesystem::path discoverRepoRoot( const std::filesystem::path& explicitRoot ) {
	if ( !explicitRoot.empty() )
		return std::filesystem::weakly_canonical( explicitRoot );
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::is_directory( cur / "OrraMetal" / "Engine" / "Config", ec ) )
			return cur;
		if ( !cur.has_parent_path() || cur.parent_path() == cur )
			break;
		cur = cur.parent_path();
	}
	return std::filesystem::current_path( ec );
}

std::vector<std::string> splitCommaList( std::string_view text ) {
	std::vector<std::string> out;
	size_t pos = 0u;
	while ( pos < text.size() ) {
		const size_t sep = text.find( ',', pos );
		const std::string_view tok =
			( sep == std::string_view::npos ) ? text.substr( pos ) : text.substr( pos, sep - pos );
		if ( !tok.empty() )
			out.emplace_back( tok );
		if ( sep == std::string_view::npos )
			break;
		pos = sep + 1u;
	}
	return out;
}

std::vector<std::string> splitWhitespaceCommand( std::string_view cmd ) {
	std::vector<std::string> args;
	std::string cur;
	bool inSingle = false;
	bool inDouble = false;
	for ( size_t i = 0u; i < cmd.size(); ++i ) {
		const char ch = cmd[i];
		if ( ch == '\'' && !inDouble ) {
			inSingle = !inSingle;
			continue;
		}
		if ( ch == '"' && !inSingle ) {
			inDouble = !inDouble;
			continue;
		}
		if ( !inSingle && !inDouble && ( ch == ' ' || ch == '\t' ) ) {
			if ( !cur.empty() ) {
				args.push_back( std::move( cur ) );
				cur.clear();
			}
			continue;
		}
		cur.push_back( ch );
	}
	if ( !cur.empty() )
		args.push_back( std::move( cur ) );
	return args;
}

std::optional<double> parseStrictFiniteDouble( const std::string& raw ) noexcept {
	if ( raw.empty() )
		return std::nullopt;
	errno = 0;
	char* endPtr = nullptr;
	const double val = std::strtod( raw.c_str(), &endPtr );
	if ( errno == ERANGE || endPtr != raw.c_str() + raw.size() || !std::isfinite( val ) )
		return std::nullopt;
	return val;
}

std::optional<uint32_t> parseStrictUint32( const std::string& raw ) noexcept {
	if ( raw.empty() || raw.front() < '0' || raw.front() > '9' )
		return std::nullopt;
	errno = 0;
	char* endPtr = nullptr;
	const unsigned long val = std::strtoul( raw.c_str(), &endPtr, 10 );
	if ( errno == ERANGE || endPtr != raw.c_str() + raw.size() || val > std::numeric_limits<uint32_t>::max() )
		return std::nullopt;
	return static_cast<uint32_t>( val );
}

std::optional<int32_t> parseStrictInt32( const std::string& raw ) noexcept {
	if ( raw.empty() )
		return std::nullopt;
	const bool neg = ( raw.front() == '-' );
	if ( neg && raw.size() == 1u )
		return std::nullopt;
	if ( !neg && ( raw.front() < '0' || raw.front() > '9' ) )
		return std::nullopt;
	if ( neg && ( raw[1] < '0' || raw[1] > '9' ) )
		return std::nullopt;
	errno = 0;
	char* endPtr = nullptr;
	const long val = std::strtol( raw.c_str(), &endPtr, 10 );
	if ( errno == ERANGE || endPtr != raw.c_str() + raw.size() || val < std::numeric_limits<int32_t>::min() ||
		 val > std::numeric_limits<int32_t>::max() )
		return std::nullopt;
	return static_cast<int32_t>( val );
}

struct DiscoveredEngineTest {
	std::filesystem::path sourcePath{};
	std::vector<std::string> extraLinkFlags{};
};

std::string_view trimAsciiWhitespace( std::string_view sv ) noexcept {
	while ( !sv.empty() &&
			( sv.front() == ' ' || sv.front() == '\t' || sv.front() == '\r' || sv.front() == '\n' ) )
		sv.remove_prefix( 1u );
	while ( !sv.empty() && ( sv.back() == ' ' || sv.back() == '\t' || sv.back() == '\r' || sv.back() == '\n' ) )
		sv.remove_suffix( 1u );
	return sv;
}

std::vector<std::string> splitWhitespaceTokens( std::string_view text ) {
	std::vector<std::string> out;
	size_t i = 0u;
	while ( i < text.size() ) {
		while ( i < text.size() && ( text[i] == ' ' || text[i] == '\t' || text[i] == '\r' || text[i] == '\n' ) )
			++i;
		const size_t start = i;
		while ( i < text.size() && text[i] != ' ' && text[i] != '\t' && text[i] != '\r' && text[i] != '\n' )
			++i;
		if ( i > start )
			out.emplace_back( text.substr( start, i - start ) );
	}
	return out;
}

// Verifies a test translation unit is self-contained against pure Engine headers
// (ignoring quoted includes embedded inside multiline C++ raw string literals).
bool isStandaloneEngineTestFile( const std::filesystem::path& filePath, const std::filesystem::path& orraRoot,
								 const std::filesystem::path& testsDir ) {
	std::ifstream ifs( filePath );
	if ( !ifs )
		return false;

	bool hasEngineInclude = false;
	bool inRawString = false;
	std::string rawEndMarker;
	std::string line;
	std::error_code ec;

	while ( std::getline( ifs, line ) ) {
		if ( inRawString ) {
			if ( line.find( rawEndMarker ) != std::string::npos )
				inRawString = false;
			continue;
		}

		const std::string_view trimmed = trimAsciiWhitespace( line );
		if ( !trimmed.empty() && trimmed.front() == '#' ) {
			const std::string_view rest = trimAsciiWhitespace( trimmed.substr( 1u ) );
			std::string_view tail;
			bool isDirective = false;
			if ( rest.starts_with( "include" ) && rest.size() > 7u &&
				 ( rest[7] == ' ' || rest[7] == '\t' || rest[7] == '"' ) ) {
				tail = trimAsciiWhitespace( rest.substr( 7u ) );
				isDirective = true;
			} else if ( rest.starts_with( "import" ) && rest.size() > 6u &&
						( rest[6] == ' ' || rest[6] == '\t' || rest[6] == '"' ) ) {
				tail = trimAsciiWhitespace( rest.substr( 6u ) );
				isDirective = true;
			}
			if ( isDirective && !tail.empty() && tail.front() == '"' ) {
				const size_t closeQuote = tail.find( '"', 1u );
				if ( closeQuote != std::string_view::npos && closeQuote > 1u ) {
					const std::string_view inc = tail.substr( 1u, closeQuote - 1u );
					if ( inc.starts_with( "Engine/" ) ||
						 std::filesystem::is_regular_file( orraRoot / "Engine" / "Core" / inc, ec ) ||
						 std::filesystem::is_regular_file( orraRoot / "Engine" / "Compat" / inc, ec ) ) {
						hasEngineInclude = true;
					} else if ( std::filesystem::is_regular_file( testsDir / inc, ec ) ) {
						// Local pure-Engine helper header under OrraMetal/tests/.
					} else {
						return false;
					}
					ec.clear();
				}
			}
		}

		const size_t commentPos = line.find( "//" );
		const std::string_view code = ( commentPos == std::string::npos )
										  ? std::string_view( line )
										  : std::string_view( line ).substr( 0u, commentPos );
		size_t searchPos = 0u;
		while ( searchPos < code.size() ) {
			const size_t rPos = code.find( "R\"", searchPos );
			if ( rPos == std::string_view::npos )
				break;
			if ( rPos > 0u ) {
				const unsigned char prev = static_cast<unsigned char>( code[rPos - 1u] );
				if ( std::isalnum( prev ) || prev == '_' ) {
					searchPos = rPos + 2u;
					continue;
				}
			}
			const size_t openParen = code.find( '(', rPos + 2u );
			if ( openParen == std::string_view::npos || openParen - ( rPos + 2u ) > 16u ) {
				searchPos = rPos + 2u;
				continue;
			}
			const std::string_view delim = code.substr( rPos + 2u, openParen - ( rPos + 2u ) );
			bool validDelim = true;
			for ( const char ch : delim ) {
				if ( ch == ' ' || ch == '\t' || ch == ')' || ch == '\\' || ch == '"' ) {
					validDelim = false;
					break;
				}
			}
			if ( !validDelim ) {
				searchPos = rPos + 2u;
				continue;
			}
			std::string endTok;
			endTok.reserve( delim.size() + 2u );
			endTok.push_back( ')' );
			endTok.append( delim );
			endTok.push_back( '"' );
			const size_t closePos = code.find( endTok, openParen + 1u );
			if ( closePos == std::string_view::npos ) {
				inRawString = true;
				rawEndMarker = std::move( endTok );
				break;
			}
			searchPos = closePos + endTok.size();
		}
	}

	return hasEngineInclude;
}

std::vector<std::string> readLogicalMakefileLines( const std::filesystem::path& makefilePath ) {
	std::ifstream ifs( makefilePath );
	if ( !ifs )
		return {};
	std::vector<std::string> lines;
	std::string accum;
	std::string raw;
	while ( std::getline( ifs, raw ) ) {
		if ( !raw.empty() && raw.back() == '\r' )
			raw.pop_back();
		const bool continued = !raw.empty() && raw.back() == '\\';
		if ( continued ) {
			raw.pop_back();
			accum.append( raw );
			accum.push_back( ' ' );
			continue;
		}
		accum.append( raw );
		lines.push_back( std::move( accum ) );
		accum.clear();
	}
	if ( !accum.empty() )
		lines.push_back( std::move( accum ) );
	return lines;
}

std::optional<std::pair<bool, std::string_view>> extractMakeVarAssignment( std::string_view line,
																		   std::string_view varName ) noexcept {
	const std::string_view trimmed = trimAsciiWhitespace( line );
	if ( !trimmed.starts_with( varName ) )
		return std::nullopt;
	std::string_view rest = trimAsciiWhitespace( trimmed.substr( varName.size() ) );
	if ( rest.starts_with( ":=" ) )
		return std::make_pair( false, trimAsciiWhitespace( rest.substr( 2u ) ) );
	if ( rest.starts_with( "+=" ) )
		return std::make_pair( true, trimAsciiWhitespace( rest.substr( 2u ) ) );
	if ( rest.starts_with( "=" ) )
		return std::make_pair( false, trimAsciiWhitespace( rest.substr( 1u ) ) );
	return std::nullopt;
}

std::vector<std::string> parseMakeListValue( std::string_view rhs ) {
	constexpr std::string_view kAddPrefix = "$(addprefix";
	if ( const size_t pos = rhs.find( kAddPrefix ); pos != std::string_view::npos ) {
		uint32_t depth = 1u;
		size_t topComma = std::string_view::npos;
		size_t matchClose = std::string_view::npos;
		for ( size_t i = pos + kAddPrefix.size(); i < rhs.size(); ++i ) {
			if ( rhs[i] == '(' ) {
				++depth;
			} else if ( rhs[i] == ')' ) {
				if ( depth == 1u ) {
					matchClose = i;
					break;
				}
				--depth;
			} else if ( rhs[i] == ',' && depth == 1u && topComma == std::string_view::npos ) {
				topComma = i;
			}
		}
		if ( topComma != std::string_view::npos && matchClose != std::string_view::npos &&
			 matchClose > topComma + 1u )
			return splitWhitespaceTokens( rhs.substr( topComma + 1u, matchClose - topComma - 1u ) );
	}
	return splitWhitespaceTokens( rhs );
}

// Primary discovery reads Engine suite registrations & per-target link flags directly from
// OrraMetal/Makefile (single source of truth for ENGINE_MM_TEST_NAMES, ENGINE_CPP_TEST_NAMES,
// pure-Engine ENGINE_LEGACY_SUITE_BINS, and ENGINE_MM_EXTRA_FRAMEWORKS). When Makefile is
// absent (e.g. isolated fixtures), falls back to scanning standalone Engine *Test.{mm,cpp}.
std::vector<DiscoveredEngineTest> discoverStandaloneEngineTests( const std::filesystem::path& repoRoot,
																 const std::filesystem::path& testsDir ) {
	const std::filesystem::path orraRoot = repoRoot / "OrraMetal";
	const std::filesystem::path makefilePath = orraRoot / "Makefile";
	std::vector<DiscoveredEngineTest> discovered;
	std::unordered_set<std::string> seenStems;
	std::error_code ec;

	const auto lines = readLogicalMakefileLines( makefilePath );
	if ( !lines.empty() ) {
		std::vector<std::string> mmNames;
		std::vector<std::string> cppNames;
		std::vector<std::string> legacyNames;
		std::unordered_map<std::string, std::vector<std::string>> extraFlagsByStem;

		for ( const std::string& line : lines ) {
			if ( !line.empty() && line.front() == '\t' )
				continue;
			const std::string_view trimmed = trimAsciiWhitespace( line );
			if ( trimmed.empty() || trimmed.front() == '#' )
				continue;

			if ( auto assign = extractMakeVarAssignment( trimmed, "ENGINE_MM_TEST_NAMES" ); assign ) {
				if ( !assign->first )
					mmNames.clear();
				for ( auto& tok : parseMakeListValue( assign->second ) )
					mmNames.push_back( std::move( tok ) );
				continue;
			}
			if ( auto assign = extractMakeVarAssignment( trimmed, "ENGINE_CPP_TEST_NAMES" ); assign ) {
				if ( !assign->first )
					cppNames.clear();
				for ( auto& tok : parseMakeListValue( assign->second ) )
					cppNames.push_back( std::move( tok ) );
				continue;
			}
			if ( auto assign = extractMakeVarAssignment( trimmed, "ENGINE_LEGACY_SUITE_BINS" ); assign ) {
				if ( !assign->first )
					legacyNames.clear();
				for ( auto& tok : parseMakeListValue( assign->second ) )
					legacyNames.push_back( std::move( tok ) );
				continue;
			}

			// Target-specific extra link frameworks:
			//   $(OUT)/<Stem>: ENGINE_MM_EXTRA_FRAMEWORKS := -framework ...
			if ( trimmed.starts_with( "$(OUT)/" ) ) {
				const size_t colon = trimmed.find( ':' );
				if ( colon != std::string_view::npos && colon + 1u < trimmed.size() &&
					 trimmed[colon + 1u] != '=' ) {
					const std::string_view lhs = trimmed.substr( 0u, colon );
					const std::string_view rhs = trimmed.substr( colon + 1u );
					if ( auto assign = extractMakeVarAssignment( rhs, "ENGINE_MM_EXTRA_FRAMEWORKS" ); assign ) {
						const auto flags = splitWhitespaceTokens( assign->second );
						for ( const std::string& target : splitWhitespaceTokens( lhs ) ) {
							constexpr std::string_view kOutPrefix = "$(OUT)/";
							if ( !target.starts_with( kOutPrefix ) )
								continue;
							const std::string stem = target.substr( kOutPrefix.size() );
							if ( stem.empty() )
								continue;
							auto& dest = extraFlagsByStem[stem];
							if ( !assign->first )
								dest = flags;
							else
								dest.insert( dest.end(), flags.begin(), flags.end() );
						}
					}
				}
			}
		}

		auto addDiscovered = [&]( const std::string& stem, const std::filesystem::path& candidate,
								  bool requireStandaloneScan ) {
			ec.clear();
			if ( !std::filesystem::is_regular_file( candidate, ec ) || ec )
				return;
			if ( requireStandaloneScan && !isStandaloneEngineTestFile( candidate, orraRoot, testsDir ) )
				return;
			if ( !seenStems.insert( stem ).second )
				return;
			DiscoveredEngineTest item{};
			item.sourcePath = candidate;
			if ( const auto it = extraFlagsByStem.find( stem ); it != extraFlagsByStem.end() )
				item.extraLinkFlags = it->second;
			discovered.push_back( std::move( item ) );
		};

		for ( const std::string& name : mmNames )
			addDiscovered( name, testsDir / ( name + ".mm" ), false );
		for ( const std::string& name : cppNames )
			addDiscovered( name, testsDir / ( name + ".cpp" ), false );
		for ( const std::string& name : legacyNames ) {
			const std::filesystem::path mmPath = testsDir / ( name + ".mm" );
			ec.clear();
			if ( std::filesystem::is_regular_file( mmPath, ec ) && !ec )
				addDiscovered( name, mmPath, true );
			else
				addDiscovered( name, testsDir / ( name + ".cpp" ), true );
		}
	}

	if ( discovered.empty() ) {
		ec.clear();
		for ( const auto& entry : std::filesystem::directory_iterator( testsDir, ec ) ) {
			std::error_code entryEc;
			if ( !entry.is_regular_file( entryEc ) || entryEc )
				continue;
			const auto ext = entry.path().extension();
			if ( ext != ".cpp" && ext != ".mm" )
				continue;
			const std::string stem = entry.path().stem().string();
			if ( !stem.ends_with( "Test" ) )
				continue;
			if ( !isStandaloneEngineTestFile( entry.path(), orraRoot, testsDir ) )
				continue;
			if ( !seenStems.insert( stem ).second )
				continue;
			discovered.push_back( DiscoveredEngineTest{ entry.path(), {} } );
		}
	}

	std::sort( discovered.begin(), discovered.end(),
			   []( const DiscoveredEngineTest& a, const DiscoveredEngineTest& b ) {
				   return a.sourcePath < b.sourcePath;
			   } );
	return discovered;
}

void populateDefaultEngineGraph( OrraDagEngine& dag, const std::filesystem::path& repoRoot ) {
	dag.clearGraph();
	std::error_code ec;

	const std::filesystem::path cfgDir = repoRoot / "OrraMetal" / "Engine" / "Config";
	const std::filesystem::path presetsDir = repoRoot / "OrraMetal" / "Engine" / "Presets";
	const bool hasEngineConfigs = std::filesystem::is_directory( cfgDir, ec );

	if ( hasEngineConfigs ) {
		// Node 1: Strict Engine/Config + Engine/Presets validation in-process.
		DagNodeSpec validateNode{};
		const std::filesystem::path stampOut =
			repoRoot / "Saved" / "OrraDag" / "artifacts" / "config_preset_stamp.txt";
		validateNode.id = "validate:configs_and_presets";
		validateNode.kind = NodeKind::ValidateAsset;
		validateNode.outputFiles = { stampOut };
		validateNode.allowEarlyCutoff = false;
		validateNode.toolFingerprint = "orra-inproc-config-preset-validator-v3";
		for ( std::filesystem::recursive_directory_iterator it( cfgDir, ec );
			  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
			if ( it->is_regular_file( ec ) && !ec && it->path().extension() == ".json" )
				validateNode.inputFiles.push_back( it->path() );
		}
		ec.clear();
		if ( std::filesystem::is_directory( presetsDir, ec ) ) {
			for ( std::filesystem::recursive_directory_iterator it( presetsDir, ec );
				  !ec && it != std::filesystem::recursive_directory_iterator(); it.increment( ec ) ) {
				if ( it->is_regular_file( ec ) && !ec && it->path().extension() == ".json" )
					validateNode.inputFiles.push_back( it->path() );
			}
		}
		std::sort( validateNode.inputFiles.begin(), validateNode.inputFiles.end() );
		validateNode.inProcessFn = [&dag,
									stampOut]( const DagExecutionContext& ) -> DagResult<engine::fx::Unit> {
			auto res = dag.validateConfigsAndPresetsInProcess( true );
			if ( !res )
				return dagErr<engine::fx::Unit>( std::move( res ).error() );
			return detail::atomicWriteText( stampOut, res.value().toHex() + "\n", 0644u );
		};
		(void)dag.addNode( std::move( validateNode ) );
	}

	const std::vector<std::string> baseDeps = hasEngineConfigs
												  ? std::vector<std::string>{ "validate:configs_and_presets" }
												  : std::vector<std::string>{};

	// Node 2: In-process ORCK asset bundle cook & validation.
	const std::filesystem::path cookedOut =
		repoRoot / "Saved" / "OrraDag" / "artifacts" / "engine_default.orck";
	DagNodeSpec cookNode{};
	cookNode.id = "cook:engine_bundle";
	cookNode.kind = NodeKind::CookAsset;
	cookNode.deps = baseDeps;
	cookNode.outputFiles = { cookedOut };
	cookNode.toolFingerprint = "orra-inproc-cooker-v1";
	cookNode.inProcessFn = [&dag, cookedOut]( const DagExecutionContext& ) -> DagResult<engine::fx::Unit> {
		auto res = dag.cookAndValidateBundleInProcess( cookedOut, 4u, 2u );
		if ( !res )
			return dagErr<engine::fx::Unit>( std::move( res ).error() );
		return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
	};
	(void)dag.addNode( std::move( cookNode ) );

	// Node 3: In-process StaticTileBlob QBVH4 bake & validation.
	const std::filesystem::path tileOut = repoRoot / "Saved" / "OrraDag" / "artifacts" / "tile_0_0_lod0.orst";
	DagNodeSpec bakeNode{};
	bakeNode.id = "bake:static_tile_0_0";
	bakeNode.kind = NodeKind::BakeTile;
	bakeNode.deps = baseDeps;
	bakeNode.outputFiles = { tileOut };
	bakeNode.toolFingerprint = "orra-inproc-tile-baker-v1";
	bakeNode.inProcessFn = [&dag, tileOut]( const DagExecutionContext& ) -> DagResult<engine::fx::Unit> {
		auto res = dag.bakeStaticTileInProcess( 0, 0, 0u, tileOut );
		if ( !res )
			return dagErr<engine::fx::Unit>( std::move( res ).error() );
		return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
	};
	(void)dag.addNode( std::move( bakeNode ) );

	// Node 4: In-process zero-copy .orrapak packaging.
	const std::filesystem::path pakOut = repoRoot / "Saved" / "OrraDag" / "artifacts" / "engine_bundle.orrapak";
	DagNodeSpec pakNode{};
	pakNode.id = "pack:engine_orrapak";
	pakNode.kind = NodeKind::CookAsset;
	pakNode.deps = { "cook:engine_bundle", "bake:static_tile_0_0" };
	pakNode.outputFiles = { pakOut };
	pakNode.toolFingerprint = "orra-inproc-orrapak-v1";
	pakNode.inProcessFn = [&dag, pakOut, cookedOut,
						   tileOut]( const DagExecutionContext& ) -> DagResult<engine::fx::Unit> {
		auto res = dag.packOrraPakInProcess( pakOut, { cookedOut, tileOut } );
		if ( !res )
			return dagErr<engine::fx::Unit>( std::move( res ).error() );
		return dagOk<engine::fx::Unit>( engine::fx::Unit{} );
	};
	(void)dag.addNode( std::move( pakNode ) );

	// Discover standalone pure-Engine tests and register REAL build + execute DAG nodes.
	const std::filesystem::path testsDir = repoRoot / "OrraMetal" / "tests";
	ec.clear();
	if ( std::filesystem::is_directory( testsDir, ec ) ) {
		const std::vector<DiscoveredEngineTest> discoveredTests =
			discoverStandaloneEngineTests( repoRoot, testsDir );

		const auto baseClang = dag.clangxxBaseArgv();
		std::filesystem::path modCacheDir;
		if ( dag.config().enableClangModulesVolume ) {
			if ( auto mv = dag.volumes().ensureVolume( CacheVolumeKind::ClangModules ); mv )
				modCacheDir = mv.value();
		}
		const std::filesystem::path testBinRoot = repoRoot / "Saved" / "OrraDag" / "tests";

		for ( const auto& testSpec : discoveredTests ) {
			const std::filesystem::path& tf = testSpec.sourcePath;
			const std::string stem = tf.stem().string();
			const bool isObjCxx = ( tf.extension() == ".mm" );
			const std::filesystem::path binPath = testBinRoot / stem;
			const std::filesystem::path depPath = testBinRoot / ( stem + ".d" );

			DagNodeSpec buildNode{};
			buildNode.id = "build_test:" + stem;
			buildNode.kind = NodeKind::CxxCompile;
			buildNode.inputFiles = { tf };
			buildNode.outputFiles = { binPath };
			buildNode.depfilePath = depPath;
			buildNode.workingDir = repoRoot;
			buildNode.requiresGpuOrCompileLock = true;
			buildNode.toolFingerprint = std::string( "orra-test-build-v3|" ) + dag.config().defaultCxxStd +
										"|" + dag.config().defaultOptFlag;
			for ( const std::string& fl : testSpec.extraLinkFlags ) {
				buildNode.toolFingerprint.push_back( '|' );
				buildNode.toolFingerprint.append( fl );
			}
			buildNode.argv = baseClang;
			buildNode.argv.insert( buildNode.argv.end(),
								   { "-std=" + dag.config().defaultCxxStd, dag.config().defaultOptFlag, "-Wall",
									 "-Wextra", "-Werror",
									 "-I" + ( repoRoot / "OrraMetal" / "Engine" / "Compat" ).string(),
									 "-I" + ( repoRoot / "OrraMetal" ).string(),
									 "-I" + ( repoRoot / "OrraMetal" / "Engine" / "Core" ).string(), "-MMD",
									 "-MF", depPath.string() } );
			if ( isObjCxx )
				buildNode.argv.push_back( "-fobjc-arc" );
			if ( !modCacheDir.empty() )
				buildNode.argv.push_back( "-fmodules-cache-path=" + modCacheDir.string() );
			buildNode.argv.push_back( tf.string() );
			buildNode.argv.push_back( "-o" );
			buildNode.argv.push_back( binPath.string() );
			if ( isObjCxx ) {
				buildNode.argv.insert( buildNode.argv.end(),
									   { "-framework", "Foundation", "-framework", "Metal" } );
			}
			buildNode.argv.insert( buildNode.argv.end(),
								   { "-framework", "Accelerate", "-lz", "-lcompression" } );
			if ( !testSpec.extraLinkFlags.empty() ) {
				buildNode.argv.insert( buildNode.argv.end(), testSpec.extraLinkFlags.begin(),
									   testSpec.extraLinkFlags.end() );
			}

			DagNodeSpec runNode{};
			runNode.id = "test:" + stem;
			runNode.kind = NodeKind::Test;
			runNode.deps = baseDeps;
			runNode.deps.push_back( buildNode.id );
			runNode.inputFiles = { binPath };
			runNode.workingDir = repoRoot;
			runNode.requiresGpuOrCompileLock = isObjCxx;
			runNode.toolFingerprint = "orra-test-exec-v2";
			runNode.argv = { binPath.string() };

			(void)dag.addNode( std::move( buildNode ) );
			(void)dag.addNode( std::move( runNode ) );
		}
	}
}

std::vector<std::string> detectGitChangedFiles( const std::filesystem::path& repoRoot ) {
	auto proc = ProcessRunner::run(
		{ "/usr/bin/git", "-c", "core.quotePath=false", "status", "--porcelain", "-z" }, repoRoot, {}, 10000u );
	if ( !proc || proc.value().exitCode != 0 )
		return {};
	const std::string& raw = proc.value().stdoutText;
	std::vector<std::string> out;
	size_t pos = 0u;
	while ( pos < raw.size() ) {
		const size_t nul = raw.find( '\0', pos );
		const size_t end = ( nul == std::string::npos ) ? raw.size() : nul;
		const std::string_view entry( raw.data() + pos, end - pos );
		pos = ( nul == std::string::npos ) ? raw.size() : ( nul + 1u );
		if ( entry.size() < 4u )
			continue;
		const char x = entry[0];
		const char y = entry[1];
		std::string path1( entry.substr( 3u ) );
		if ( !path1.empty() )
			out.push_back( std::move( path1 ) );
		// In porcelain v1 -z mode, renames and copies emit a second NUL-terminated original path.
		if ( x == 'R' || x == 'C' || y == 'R' || y == 'C' ) {
			if ( pos < raw.size() ) {
				const size_t nul2 = raw.find( '\0', pos );
				const size_t end2 = ( nul2 == std::string::npos ) ? raw.size() : nul2;
				std::string path2( raw.data() + pos, end2 - pos );
				pos = ( nul2 == std::string::npos ) ? raw.size() : ( nul2 + 1u );
				if ( !path2.empty() )
					out.push_back( std::move( path2 ) );
			}
		}
	}
	return out;
}

} // namespace

int main( int argc, char** argv ) {
	@autoreleasepool {
		std::vector<std::string> args;
		args.reserve( static_cast<size_t>( std::max( 0, argc - 1 ) ) );
		for ( int i = 1; i < argc; ++i )
			args.emplace_back( argv[i] );

		if ( args.empty() || args[0] == "--help" || args[0] == "-h" || args[0] == "help" ) {
			printUsage();
			return 0;
		}

		std::filesystem::path explicitRoot;
		std::filesystem::path explicitOverridesRoot;
		size_t cmdIdx = 0u;
		while ( cmdIdx < args.size() ) {
			if ( args[cmdIdx] == "--root" ) {
				if ( cmdIdx + 1u >= args.size() ) {
					std::cerr << "orra-dag: --root requires a directory path\n";
					return 1;
				}
				explicitRoot = args[cmdIdx + 1u];
				cmdIdx += 2u;
			} else if ( args[cmdIdx] == "--overrides-root" ) {
				if ( cmdIdx + 1u >= args.size() ) {
					std::cerr << "orra-dag: --overrides-root requires a directory path\n";
					return 1;
				}
				explicitOverridesRoot = args[cmdIdx + 1u];
				cmdIdx += 2u;
			} else {
				break;
			}
		}
		if ( cmdIdx >= args.size() ) {
			printUsage();
			return 1;
		}

		const std::string cmd = args[cmdIdx];
		if ( cmd == "--help" || cmd == "-h" ) {
			printUsage();
			return 0;
		}

		const std::filesystem::path repoRoot = discoverRepoRoot( explicitRoot );
		const std::filesystem::path orraRoot = repoRoot / "OrraMetal";
		const std::filesystem::path expectedCfgPath =
			orraRoot / "Engine" / "Config" / "Build" / "orra_dag_config.json";
		std::error_code cfgEc;
		const bool configFileExists = std::filesystem::exists( expectedCfgPath, cfgEc );
		if ( cfgEc ) {
			std::cerr << "orra-dag config stat error (" << expectedCfgPath.string() << "): " << cfgEc.message()
					  << "\n";
			return 1;
		}
		if ( !configFileExists ) {
			std::cerr << "orra-dag config error (" << expectedCfgPath.string()
					  << "): missing required build config file\n";
			return 1;
		}

		std::filesystem::path overridesRoot;
		if ( !explicitOverridesRoot.empty() ) {
			std::error_code ovEc;
			std::filesystem::path candidate = explicitOverridesRoot;
			if ( !candidate.is_absolute() ) {
				if ( std::filesystem::is_directory( orraRoot / candidate, ovEc ) && !ovEc ) {
					candidate = orraRoot / candidate;
				} else {
					ovEc.clear();
					candidate = repoRoot / explicitOverridesRoot;
				}
			}
			if ( !std::filesystem::is_directory( candidate, ovEc ) || ovEc ) {
				std::cerr << "orra-dag config error (" << explicitOverridesRoot.string()
						  << "): explicit --overrides-root directory does not exist"
						  << ( ovEc ? ( ": " + ovEc.message() ) : "" ) << "\n";
				return 1;
			}
			overridesRoot = std::filesystem::weakly_canonical( candidate, ovEc );
			if ( ovEc || overridesRoot.empty() )
				overridesRoot = candidate;
		}

		OrraDagEngine dag;
		engine::core::ConfigRegistry registry( orraRoot, nullptr, overridesRoot );
		auto initRes = dag.initializeFromConfig( repoRoot, registry );
		if ( !initRes ) {
			std::cerr << "orra-dag config error (" << expectedCfgPath.string()
					  << "): " << initRes.error().format() << "\n";
			return 1;
		}

		if ( cmd == "plan" ) {
			bool onlyChanged = false;
			bool hasExplicitFiles = false;
			std::vector<std::string> explicitFiles;
			for ( size_t i = cmdIdx + 1u; i < args.size(); ++i ) {
				if ( args[i] == "--changed" ) {
					onlyChanged = true;
				} else if ( args[i] == "--files" && i + 1u < args.size() ) {
					hasExplicitFiles = true;
					explicitFiles = splitCommaList( args[++i] );
				}
			}

			auto scanRes = dag.scanRepository( "OrraMetal" );
			if ( !scanRes ) {
				std::cerr << "scan failed: " << scanRes.error().format() << "\n";
				return 1;
			}
			const auto& scanStats = scanRes.value().second;

			populateDefaultEngineGraph( dag, repoRoot );
			std::vector<std::string> changed = explicitFiles;
			if ( onlyChanged && changed.empty() )
				changed = detectGitChangedFiles( repoRoot );

			auto planRes = dag.plan( changed, onlyChanged || hasExplicitFiles );
			if ( !planRes ) {
				std::cerr << "plan failed: " << planRes.error().format() << "\n";
				return 1;
			}
			const auto& pl = planRes.value();
			std::cout << std::fixed << std::setprecision( 2 ) << "OrraDag Plan (" << repoRoot.string() << ")\n"
					  << "  Scanned:        " << scanStats.filesScanned << " files (" << scanStats.dirsScanned
					  << " dirs) in " << scanStats.elapsedMs << " ms (" << scanStats.statCacheHits
					  << " stat-cache hits, " << scanStats.sha256HashedFiles << " hashed)\n"
					  << "  Tree Merkle:    " << scanStats.treeMerkleDigest.shortHex( 24u ) << "\n"
					  << "  Graph Merkle:   " << pl.graphMerkleDigest.shortHex( 24u ) << "\n"
					  << "  Nodes / Waves:  " << pl.topoOrder.size() << " nodes across "
					  << pl.executionWaves.size() << " parallel waves\n"
					  << "  Changed Files:  " << pl.changedFiles.size() << "\n"
					  << "  Affected Nodes: " << pl.affectedNodes.size() << "\n";
			for ( size_t w = 0u; w < pl.executionWaves.size(); ++w ) {
				std::cout << "    Wave " << w << ":";
				for ( const auto& id : pl.executionWaves[w] )
					std::cout << " " << id;
				std::cout << "\n";
			}
			return 0;
		}

		if ( cmd == "build" ) {
			std::vector<std::string> targets;
			for ( size_t i = cmdIdx + 1u; i < args.size(); ++i ) {
				if ( args[i] == "--target" && i + 1u < args.size() )
					targets.push_back( args[++i] );
			}
			populateDefaultEngineGraph( dag, repoRoot );
			if ( targets.empty() )
				targets = { "pack:engine_orrapak" };
			auto res = dag.execute( targets );
			if ( !res ) {
				std::cerr << "build failed: " << res.error().format() << "\n";
				return 1;
			}
			const auto& st = res.value();
			std::cout << std::fixed << std::setprecision( 2 ) << "OrraDag Build OK: total=" << st.totalNodes
					  << " executed=" << st.executedNodes << " casHits=" << st.casHits
					  << " earlyCutoff=" << st.earlyCutoffSkips << " clonefileRestores=" << st.clonefileRestores
					  << " totalMs=" << st.totalMs << " lockAcquired=" << ( st.lockAcquired ? "yes" : "no" )
					  << "\n";
			return 0;
		}

		if ( cmd == "shaders" ) {
			std::vector<std::filesystem::path> sources;
			std::filesystem::path outLib = repoRoot / "Saved" / "OrraDag" / "artifacts" / "Engine.metallib";
			std::filesystem::path outArchive;
			bool prewarm = true;
			std::vector<std::filesystem::path> incDirs = {
				repoRoot / "OrraMetal",
				repoRoot / "OrraMetal" / "Engine" / "Compat",
				repoRoot / "OrraMetal" / "Engine" / "Core",
			};
			ShaderPrewarmStats st{};
			try {
				std::string config, query, subject;
				bool output = false;
				auto once = []( bool used, const std::string& flag ) {
					if ( used )
						throw std::invalid_argument( "Conflicting or repeated option " + flag );
				};
				for ( size_t i = cmdIdx + 1; i < args.size(); ++i ) {
					const auto& arg = args[i];
					auto next = [&]() -> const std::string& {
						if ( i + 1 >= args.size() || args[i + 1].empty() || args[i + 1].starts_with( "--" ) )
							throw std::invalid_argument( "Expected value after " + arg );
						return args[++i];
					};
					if ( arg == "--manifest" ) {
						once( !config.empty(), arg );
						config = next();
					} else if ( arg == "--files" ) {
						const auto list = splitCommaList( next() );
						if ( list.empty() )
							throw std::invalid_argument( "Expected source list after " + arg );
						for ( const auto& f : list )
							sources.emplace_back( f );
					} else if ( arg == "--out" ) {
						once( output, arg );
						outLib = next();
						output = true;
					} else if ( arg == "--archive" ) {
						once( !outArchive.empty(), arg );
						outArchive = next();
					} else if ( arg == "--no-prewarm" ) {
						once( !prewarm, arg );
						prewarm = false;
					} else if ( arg == "--list" || arg == "--explain" || arg == "--inputs" || arg == "--json" ||
								arg == "--bindings" || arg == "--draft" ) {
						once( !query.empty(), arg );
						query = arg;
						if ( query == "--explain" || query == "--draft" )
							subject = next();
					} else
						throw std::invalid_argument( "Unknown option " + arg );
				}
				if ( config.empty() == sources.empty() )
					throw std::invalid_argument( "Select --manifest <module> or --files <sources>" );
				if ( !prewarm && !outArchive.empty() )
					throw std::invalid_argument( "--archive needs prewarming" );
				if ( !query.empty() && ( config.empty() || !prewarm || output || !outArchive.empty() ) )
					throw std::invalid_argument( query + " requires --manifest without build flags" );
				if ( !config.empty() ) {
					if ( query == "--draft" ) {
						shaders::preview( dag, registry, config, subject, std::cin, std::cout );
						return 0;
					}
					const auto plan = shaders::prepare( registry, repoRoot, config );
					if ( !query.empty() ) {
						if ( query == "--json" )
							std::cout << shaders::report( plan );
						else if ( query == "--inputs" )
							std::cout << shaders::inputs( plan );
						else if ( query == "--bindings" )
							std::cout << shaders::bindingHeader( plan );
						else
							std::cout << shaders::description( plan, subject );
						return 0;
					}
					const auto files = shaders::recipeFiles( dag, plan );
					shaders::prepareFiles( plan, files, shaders::Preparation::Write );
					st = shaders::compile( dag, plan, files, outLib, outArchive, prewarm );
				} else {
					auto res =
						dag.buildIncrementalShaderPipeline( sources, incDirs, outLib, outArchive, prewarm );
					if ( !res )
						throw std::runtime_error( res.error().format() );
					st = std::move( res ).value();
				}
			} catch ( const std::exception& e ) {
				std::cerr << "shaders: " << e.what() << "\n";
				return 1;
			}
			std::cout << std::fixed << std::setprecision( 2 )
					  << "OrraDag Shaders OK: compiled=" << st.shadersCompiled << " cached=" << st.shadersCached
					  << " kernelsPrewarmed=" << st.kernelsPrewarmed << " metallibBytes=" << st.metallibBytes
					  << " archiveBytes=" << st.archiveBytes << " compileMs=" << st.compileAirMs
					  << " linkMs=" << st.linkMetallibMs << " archiveMs=" << st.archivePrewarmMs
					  << " verifyHitUs=" << st.verifyArchiveHitUs << "\n";
			return 0;
		}

		if ( cmd == "cook" ) {
			std::filesystem::path outBundle = repoRoot / "Saved" / "OrraDag" / "artifacts" / "cooked.orck";
			std::filesystem::path outPak;
			uint32_t meshes = 4u;
			uint32_t materials = 2u;
			for ( size_t i = cmdIdx + 1u; i < args.size(); ++i ) {
				if ( args[i] == "--out" && i + 1u < args.size() ) {
					outBundle = args[++i];
				} else if ( args[i] == "--pak" && i + 1u < args.size() ) {
					outPak = args[++i];
				} else if ( args[i] == "--meshes" ) {
					if ( i + 1u >= args.size() ) {
						std::cerr << "cook: --meshes requires a uint32 value\n";
						return 1;
					}
					auto v = parseStrictUint32( args[++i] );
					if ( !v ) {
						std::cerr << "cook: invalid --meshes value\n";
						return 1;
					}
					meshes = *v;
				} else if ( args[i] == "--materials" ) {
					if ( i + 1u >= args.size() ) {
						std::cerr << "cook: --materials requires a uint32 value\n";
						return 1;
					}
					auto v = parseStrictUint32( args[++i] );
					if ( !v ) {
						std::cerr << "cook: invalid --materials value\n";
						return 1;
					}
					materials = *v;
				}
			}
			auto res = dag.cookAndValidateBundleInProcess( outBundle, meshes, materials );
			if ( !res ) {
				std::cerr << "cook failed: " << res.error().format() << "\n";
				return 1;
			}
			std::cout << "OrraDag Cook OK: " << res.value().relPath << " (" << res.value().sizeBytes
					  << " B, sha256=" << res.value().blobDigest.shortHex( 16u ) << ")\n";
			if ( !outPak.empty() ) {
				auto pakRes = dag.packOrraPakInProcess( outPak, { outBundle } );
				if ( !pakRes ) {
					std::cerr << "pack failed: " << pakRes.error().format() << "\n";
					return 1;
				}
				std::cout << "OrraDag Pack OK: " << pakRes.value().relPath << " (" << pakRes.value().sizeBytes
						  << " B, sha256=" << pakRes.value().blobDigest.shortHex( 16u ) << ")\n";
			}
			return 0;
		}

		if ( cmd == "bake" ) {
			std::filesystem::path outTile = repoRoot / "Saved" / "OrraDag" / "artifacts" / "tile_0_0.orst";
			int32_t tx = 0;
			int32_t ty = 0;
			uint32_t lod = 0u;
			for ( size_t i = cmdIdx + 1u; i < args.size(); ++i ) {
				if ( args[i] == "--out" && i + 1u < args.size() ) {
					outTile = args[++i];
				} else if ( args[i] == "--tile" ) {
					if ( i + 1u >= args.size() ) {
						std::cerr << "bake: --tile requires X,Y integer coordinates\n";
						return 1;
					}
					const auto parts = splitCommaList( args[++i] );
					if ( parts.size() != 2u ) {
						std::cerr << "bake: invalid --tile format (expected X,Y)\n";
						return 1;
					}
					auto px = parseStrictInt32( parts[0] );
					auto py = parseStrictInt32( parts[1] );
					if ( !px || !py ) {
						std::cerr << "bake: invalid --tile integer coordinates\n";
						return 1;
					}
					tx = *px;
					ty = *py;
				} else if ( args[i] == "--lod" ) {
					if ( i + 1u >= args.size() ) {
						std::cerr << "bake: --lod requires a uint32 value\n";
						return 1;
					}
					auto v = parseStrictUint32( args[++i] );
					if ( !v ) {
						std::cerr << "bake: invalid --lod value\n";
						return 1;
					}
					lod = *v;
				}
			}
			auto res = dag.bakeStaticTileInProcess( tx, ty, lod, outTile );
			if ( !res ) {
				std::cerr << "bake failed: " << res.error().format() << "\n";
				return 1;
			}
			std::cout << "OrraDag Bake OK: " << res.value().relPath << " (" << res.value().sizeBytes
					  << " B, sha256=" << res.value().blobDigest.shortHex( 16u ) << ")\n";
			return 0;
		}

		if ( cmd == "validate" ) {
			auto res = dag.validateConfigsAndPresetsInProcess();
			if ( !res ) {
				std::cerr << "validate failed: " << res.error().format() << "\n";
				return 1;
			}
			std::cout << "OrraDag Validate OK: config_schema_digest=" << res.value().toHex() << "\n";
			return 0;
		}

		if ( cmd == "test" ) {
			bool changedOnly = false;
			bool planOnly = false;
			std::string filter;
			for ( size_t i = cmdIdx + 1u; i < args.size(); ++i ) {
				if ( args[i] == "--changed" )
					changedOnly = true;
				else if ( args[i] == "--all" )
					changedOnly = false;
				else if ( args[i] == "--plan-only" )
					planOnly = true;
				else if ( args[i] == "--filter" && i + 1u < args.size() )
					filter = args[++i];
			}
			populateDefaultEngineGraph( dag, repoRoot );
			std::vector<std::string> changed;
			if ( changedOnly )
				changed = detectGitChangedFiles( repoRoot );
			auto planRes = dag.plan( changed, changedOnly );
			if ( !planRes ) {
				std::cerr << "test plan failed: " << planRes.error().format() << "\n";
				return 1;
			}
			std::vector<std::string> selectedTests;
			for ( const auto& nid : planRes.value().affectedNodes ) {
				if ( nid.starts_with( "test:" ) &&
					 ( filter.empty() || nid.find( filter ) != std::string::npos ) )
					selectedTests.push_back( nid );
			}
			if ( ( !filter.empty() || !changedOnly ) && selectedTests.empty() ) {
				std::cerr << "test failed: no runnable test targets selected"
						  << ( filter.empty() ? "" : ( " for filter '" + filter + "'" ) ) << "\n";
				return 1;
			}
			std::cout << "OrraDag Test (" << ( changedOnly ? "changed" : "all" )
					  << ( planOnly ? ", plan-only" : ", execute" ) << "): selected=" << selectedTests.size()
					  << "\n";
			for ( const auto& t : selectedTests )
				std::cout << "  - " << t << "\n";
			if ( planOnly || selectedTests.empty() )
				return 0;

			auto execRes = dag.execute( selectedTests );
			if ( !execRes ) {
				std::cerr << "OrraDag Test FAILED: " << execRes.error().format() << "\n";
				return execRes.error().exitCode != 0 ? execRes.error().exitCode : 1;
			}
			const auto& st = execRes.value();
			std::cout << std::fixed << std::setprecision( 2 )
					  << "OrraDag Test PASS: selected=" << selectedTests.size()
					  << " executed=" << st.executedNodes << " casHits=" << st.casHits
					  << " earlyCutoff=" << st.earlyCutoffSkips << " totalMs=" << st.totalMs << "\n";
			return 0;
		}

		if ( cmd == "version" ) {
			uint32_t major = 1u;
			uint32_t minor = 0u;
			uint32_t patch = 0u;
			std::string prerelease;
			std::filesystem::path emitHeader;
			for ( size_t i = cmdIdx + 1u; i < args.size(); ++i ) {
				if ( args[i] == "--major" && i + 1u < args.size() ) {
					auto v = parseStrictUint32( args[++i] );
					if ( !v ) {
						std::cerr << "version: invalid --major value\n";
						return 1;
					}
					major = *v;
				} else if ( args[i] == "--minor" && i + 1u < args.size() ) {
					auto v = parseStrictUint32( args[++i] );
					if ( !v ) {
						std::cerr << "version: invalid --minor value\n";
						return 1;
					}
					minor = *v;
				} else if ( args[i] == "--patch" && i + 1u < args.size() ) {
					auto v = parseStrictUint32( args[++i] );
					if ( !v ) {
						std::cerr << "version: invalid --patch value\n";
						return 1;
					}
					patch = *v;
				} else if ( args[i] == "--pre" && i + 1u < args.size() ) {
					prerelease = args[++i];
				} else if ( args[i] == "--emit-header" && i + 1u < args.size() ) {
					emitHeader = args[++i];
				}
			}
			std::error_code ec;
			const std::filesystem::path scanSub = std::filesystem::is_directory( repoRoot / "OrraMetal", ec )
													  ? std::filesystem::path( "OrraMetal" )
													  : std::filesystem::path{};
			auto scanRes = dag.scanRepository( scanSub );
			if ( !scanRes ) {
				std::cerr << "version scan failed: " << scanRes.error().format() << "\n";
				return 1;
			}
			Digest256 cfgDigest{};
			if ( std::filesystem::is_directory( repoRoot / "OrraMetal" / "Engine" / "Config", ec ) ) {
				auto cfgDigestRes = dag.validateConfigsAndPresetsInProcess( true );
				if ( !cfgDigestRes ) {
					std::cerr << "version config validation failed: " << cfgDigestRes.error().format() << "\n";
					return 1;
				}
				cfgDigest = cfgDigestRes.value();
			}
			const auto ver = dag.versions().makeVersionSpec(
				major, minor, patch, prerelease, scanRes.value().second.treeMerkleDigest, Digest256{},
				dag.config().shaderAbiVersion, cfgDigest );
			std::cout << "semver=" << ver.semverString() << " git=" << ver.gitCommit
					  << " tree=" << ver.dirtyTreeMerkle.shortHex( 16u )
					  << " config=" << ver.configSchemaDigest.shortHex( 16u )
					  << " shader_abi=" << ver.shaderAbiVersion << " host=\"" << ver.hostPlatformId << "\"\n";
			if ( !emitHeader.empty() ) {
				BuildManifest tmp{};
				tmp.tag = ver.semverString();
				tmp.version = ver;
				auto written = BuildVersionManager::emitBuildInfoHeader( tmp, emitHeader );
				if ( !written ) {
					std::cerr << "emit-header failed: " << written.error().format() << "\n";
					return 1;
				}
				std::cout << "header=" << emitHeader.string()
						  << ( written.value() ? " (updated)\n" : " (unchanged - early cutoff)\n" );
			}
			return 0;
		}

		if ( cmd == "tag" ) {
			if ( cmdIdx + 1u < args.size() && args[cmdIdx + 1u] == "--list" ) {
				const auto tags = dag.versions().listVersions();
				for ( const auto& t : tags )
					std::cout << t << "\n";
				return 0;
			}
			if ( cmdIdx + 3u < args.size() && args[cmdIdx + 1u] == "--diff" ) {
				auto diffRes = dag.versions().diffManifests( args[cmdIdx + 2u], args[cmdIdx + 3u] );
				if ( !diffRes ) {
					std::cerr << "diff failed: " << diffRes.error().format() << "\n";
					return 1;
				}
				std::cout << diffRes.value().formatSummary() << "\n";
				return 0;
			}
			if ( cmdIdx + 1u >= args.size() ) {
				std::cerr << "tag: expected <tag_name>, --list, or --diff <tagA> <tagB>\n";
				return 1;
			}
			const std::string tagName = args[cmdIdx + 1u];
			std::vector<std::pair<std::filesystem::path, std::string>> artifactInputs;
			for ( size_t i = cmdIdx + 2u; i < args.size(); ++i ) {
				if ( args[i] == "--artifact" && i + 1u < args.size() ) {
					const std::filesystem::path artPath = args[++i];
					const std::filesystem::path absP =
						( artPath.is_absolute() ? artPath : ( repoRoot / artPath ) ).lexically_normal();
					std::string relName;
					if ( !artPath.is_absolute() ) {
						relName = artPath.lexically_normal().generic_string();
					} else {
						const std::filesystem::path relToRoot =
							absP.lexically_relative( repoRoot.lexically_normal() );
						const std::string rs = relToRoot.generic_string();
						if ( !rs.empty() && rs != "." && !rs.starts_with( ".." ) )
							relName = rs;
						else
							relName = artPath.filename().string();
					}
					if ( !detail::isSafeRelativeArtifactPath( relName ) ) {
						std::cerr << "tag artifact failed: unsafe artifact relative path '" << relName << "'\n";
						return 1;
					}
					artifactInputs.emplace_back( absP, std::move( relName ) );
				}
			}
			std::error_code ec;
			const std::filesystem::path scanSub = std::filesystem::is_directory( repoRoot / "OrraMetal", ec )
													  ? std::filesystem::path( "OrraMetal" )
													  : std::filesystem::path{};
			auto scanRes = dag.scanRepository( scanSub );
			if ( !scanRes ) {
				std::cerr << "tag scan failed: " << scanRes.error().format() << "\n";
				return 1;
			}
			// Guard --artifact CAS staging + manifest commit atomically under the CAS store lock so
			// concurrent `orra-dag gc` cannot evict newly staged blobs before the manifest pins them.
			auto casLock = dag.cas().acquireExclusiveLock();
			if ( !casLock ) {
				std::cerr << "tag lock failed: " << casLock.error().format() << "\n";
				return 1;
			}
			std::vector<ManifestArtifactEntry> artifacts;
			artifacts.reserve( artifactInputs.size() );
			for ( const auto& [absP, relName] : artifactInputs ) {
				auto putRes = dag.cas().putFile( absP, relName );
				if ( !putRes ) {
					std::cerr << "tag artifact failed: " << putRes.error().format() << "\n";
					return 1;
				}
				artifacts.push_back( { putRes.value().relPath, putRes.value().blobDigest,
									   putRes.value().sizeBytes, putRes.value().modeBits, "cli" } );
			}
			auto ver =
				dag.versions().makeVersionSpec( 1u, 0u, 0u, {}, scanRes.value().second.treeMerkleDigest,
												Digest256{}, dag.config().shaderAbiVersion, Digest256{} );
			auto tagRes = dag.versions().tagVersion( tagName, ver, std::move( artifacts ) );
			if ( !tagRes ) {
				std::cerr << "tag failed: " << tagRes.error().format() << "\n";
				return 1;
			}
			std::cout << "Tagged " << tagRes.value().tag
					  << " digest=" << tagRes.value().manifestDigest.shortHex( 16u )
					  << " artifacts=" << tagRes.value().artifacts.size()
					  << " bytes=" << tagRes.value().totalBytes << "\n";
			return 0;
		}

		if ( cmd == "checkout-artifact" ) {
			if ( cmdIdx + 2u >= args.size() ) {
				std::cerr << "checkout-artifact: expected <tag> <dst_dir>\n";
				return 1;
			}
			uint32_t clones = 0u;
			auto res = dag.versions().materializeVersion( args[cmdIdx + 1u], args[cmdIdx + 2u], &clones );
			if ( !res ) {
				std::cerr << "checkout-artifact failed: " << res.error().format() << "\n";
				return 1;
			}
			std::cout << "Restored " << res.value() << " artifacts (" << clones << " via APFS clonefile) -> "
					  << args[cmdIdx + 2u] << "\n";
			return 0;
		}

		if ( cmd == "ab" ) {
			AbVariantSpec varA{};
			AbVariantSpec varB{};
			varA.label = "A";
			varB.label = "B";
			AbBenchConfig abCfg{};
			abCfg.warmupTrials = dag.config().abWarmupTrials;
			abCfg.measuredTrials = dag.config().abMeasuredTrials;
			abCfg.maxRegressionPct = dag.config().abMaxRegressionPct;
			abCfg.significanceAlpha = dag.config().abSignificanceAlpha;
			abCfg.workRoot = repoRoot / dag.config().abWorkRootRelPath;
			bool emitJson = false;

			for ( size_t i = cmdIdx + 1u; i < args.size(); ++i ) {
				if ( args[i] == "--label-a" && i + 1u < args.size() ) {
					varA.label = args[++i];
				} else if ( args[i] == "--label-b" && i + 1u < args.size() ) {
					varB.label = args[++i];
				} else if ( args[i] == "--cmd-a" && i + 1u < args.size() ) {
					varA.commandArgv = splitWhitespaceCommand( args[++i] );
				} else if ( args[i] == "--cmd-b" && i + 1u < args.size() ) {
					varB.commandArgv = splitWhitespaceCommand( args[++i] );
				} else if ( args[i] == "--tag-a" && i + 1u < args.size() ) {
					varA.versionTag = args[++i];
				} else if ( args[i] == "--tag-b" && i + 1u < args.size() ) {
					varB.versionTag = args[++i];
				} else if ( args[i] == "--artifact-a" && i + 1u < args.size() ) {
					varA.outputArtifactPath = args[++i];
				} else if ( args[i] == "--artifact-b" && i + 1u < args.size() ) {
					varB.outputArtifactPath = args[++i];
				} else if ( args[i] == "--no-verify-output" ) {
					abCfg.verifyOutputEquivalence = false;
				} else if ( args[i] == "--randomize-order" ) {
					abCfg.randomizeOrderPerPair = true;
				} else if ( args[i] == "--no-randomize-order" ) {
					abCfg.randomizeOrderPerPair = false;
				} else if ( args[i] == "--warmup" && i + 1u < args.size() ) {
					auto v = parseStrictUint32( args[++i] );
					if ( !v ) {
						std::cerr << "ab: invalid --warmup value\n";
						return 1;
					}
					abCfg.warmupTrials = *v;
				} else if ( args[i] == "--trials" && i + 1u < args.size() ) {
					auto v = parseStrictUint32( args[++i] );
					if ( !v ) {
						std::cerr << "ab: invalid --trials value\n";
						return 1;
					}
					abCfg.measuredTrials = *v;
				} else if ( args[i] == "--max-regression" && i + 1u < args.size() ) {
					auto v = parseStrictFiniteDouble( args[++i] );
					if ( !v || *v < 0.0 ) {
						std::cerr << "ab: invalid --max-regression value\n";
						return 1;
					}
					abCfg.maxRegressionPct = *v;
				} else if ( args[i] == "--json" ) {
					emitJson = true;
				}
			}
			auto res = dag.abComparator().compare( varA, varB, abCfg );
			if ( !res ) {
				std::cerr << "ab failed: " << res.error().format() << "\n";
				return 1;
			}
			std::cout << ( emitJson ? res.value().toJson() : res.value().toMarkdownScorecard() );
			if ( res.value().outputEquivalenceViolation )
				return 3;
			return res.value().regressionDetected ? 2 : 0;
		}

		if ( cmd == "bench" ) {
			uint32_t iters = 5u;
			for ( size_t i = cmdIdx + 1u; i < args.size(); ++i ) {
				if ( args[i] == "--iterations" && i + 1u < args.size() ) {
					auto v = parseStrictUint32( args[++i] );
					if ( !v || *v == 0u ) {
						std::cerr << "bench: invalid --iterations value\n";
						return 1;
					}
					iters = *v;
				}
			}
			std::error_code ec;
			const std::filesystem::path scanSub = std::filesystem::is_directory( repoRoot / "OrraMetal", ec )
													  ? std::filesystem::path( "OrraMetal" )
													  : std::filesystem::path{};
			auto coldScan = dag.scanRepository( scanSub );
			if ( !coldScan ) {
				std::cerr << "bench scan failed: " << coldScan.error().format() << "\n";
				return 1;
			}
			std::vector<double> warmSamples;
			warmSamples.reserve( iters );
			for ( uint32_t k = 0u; k < iters; ++k ) {
				auto warm = dag.scanRepository( scanSub );
				if ( !warm ) {
					std::cerr << "bench warm scan failed: " << warm.error().format() << "\n";
					return 1;
				}
				warmSamples.push_back( warm.value().second.elapsedMs );
			}
			const auto summary = detail::summarizeSamples( warmSamples, 0u, 0u );
			std::cout << std::fixed << std::setprecision( 3 ) << "OrraDag Bench ("
					  << coldScan.value().second.filesScanned
					  << " files): cold_scan_ms=" << coldScan.value().second.elapsedMs
					  << " warm_p50_ms=" << summary.p50Ms << " warm_min_ms=" << summary.minMs
					  << " warm_max_ms=" << summary.maxMs << "\n";
			return 0;
		}

		if ( cmd == "gc" ) {
			uint64_t budgetBytes = dag.config().maxCasBytes();
			for ( size_t i = cmdIdx + 1u; i < args.size(); ++i ) {
				if ( args[i] == "--max-gib" ) {
					if ( i + 1u >= args.size() ) {
						std::cerr << "gc: --max-gib requires a non-negative finite number\n";
						return 1;
					}
					const std::string rawGib = args[++i];
					auto parsedGib = parseStrictFiniteDouble( rawGib );
					if ( !parsedGib || *parsedGib < 0.0 || *parsedGib > 1048576.0 ) {
						std::cerr << "gc: invalid --max-gib value '" << rawGib
								  << "' (expected finite value in [0, 1048576])\n";
						return 1;
					}
					budgetBytes = static_cast<uint64_t>( *parsedGib * 1024.0 * 1024.0 * 1024.0 );
				} else {
					std::cerr << "gc: unknown option '" << args[i] << "'\n";
					return 1;
				}
			}
			auto gcRes = dag.garbageCollect( budgetBytes );
			if ( !gcRes ) {
				std::cerr << "gc failed: " << gcRes.error().format() << "\n";
				return 1;
			}
			const auto& st = gcRes.value();
			std::cout << "OrraDag GC OK: scanned=" << st.blobsScanned << " evicted=" << st.blobsEvicted
					  << " pinned=" << st.pinnedProtected << " freedBytes=" << st.bytesFreed
					  << " remainingBytes=" << st.bytesRemaining << "\n";
			return 0;
		}

		if ( cmd == "graph" ) {
			std::filesystem::path outPath;
			for ( size_t i = cmdIdx + 1u; i < args.size(); ++i ) {
				if ( args[i] == "--out" && i + 1u < args.size() )
					outPath = args[++i];
			}
			populateDefaultEngineGraph( dag, repoRoot );
			const std::string dot = dag.exportGraphDot();
			if ( !outPath.empty() ) {
				auto wr = detail::atomicWriteText( outPath, dot );
				if ( !wr ) {
					std::cerr << "graph write failed: " << wr.error().format() << "\n";
					return 1;
				}
				std::cout << "Wrote DOT graph -> " << outPath.string() << "\n";
			} else {
				std::cout << dot;
			}
			return 0;
		}

		std::cerr << "Unknown command: " << cmd << "\n";
		printUsage();
		return 1;
	}
}
