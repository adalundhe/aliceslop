#pragma once

#include "CoreTools.hpp"
#include "Json.hpp"
#include "PromptsAndResources.hpp"
#include "Wire.hpp"
#include "Workspace.hpp"

#include "Engine/Import/StandardAssetImporters.hpp"
#include "Engine/Materials/MaterialGraphCompiler.hpp"
#include "Engine/Scripting/OrraScriptCompiler.hpp"
#include "Engine/UI/FontAndTextEngine.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace orra::mcp {

// ============================================================================
// Lane 1B In-Process Hook Seam
// Once DX Lanes 1-6 stabilize, Lane 1B may register direct in-process C++20
// handlers here without changing schemas, dispatch, or CLI fallback behavior.
// ============================================================================
struct EngineDXHooks {
	using HookFn = std::function<std::optional<CallOutcome>( CoreServices&, const CallContext& )>;

	HookFn shaders;
	HookFn lint;
	HookFn doctor;
	HookFn presets;
	HookFn recipe;
	HookFn configExplain;
	HookFn wiring;
	HookFn assets;
	HookFn repro;
	HookFn scaffold;
	HookFn dag;
	HookFn suite;
	HookFn importAsset;
	HookFn compileMaterialGraph;
	HookFn compileScript;
	HookFn inspectFont;

	static EngineDXHooks& global() noexcept {
		static EngineDXHooks instance{};
		return instance;
	}
};

// ============================================================================
// 16 Engine DX MCP Tools (Pure C++20 Native + CLI-Backed + Hook Seam)
// ============================================================================
class EngineDXTools {
	static std::filesystem::path resolveInputPath( const Workspace& ws, std::string_view raw ) {
		std::filesystem::path p( raw );
		if ( p.is_absolute() ) {
			return p;
		}
		std::error_code ec;
		std::filesystem::path underWs( ws.path( std::string( raw ) ) );
		if ( std::filesystem::exists( underWs, ec ) ) {
			return underWs;
		}
		if ( std::filesystem::exists( p, ec ) ) {
			return p;
		}
		return underWs;
	}

	static std::string_view fontErrorCodeName( engine::ui::FontErrorCode code ) noexcept {
		using engine::ui::FontErrorCode;
		switch ( code ) {
			case FontErrorCode::None: return "None";
			case FontErrorCode::FileNotFound: return "FileNotFound";
			case FontErrorCode::FileTooSmall: return "FileTooSmall";
			case FontErrorCode::ReadFailure: return "ReadFailure";
			case FontErrorCode::InvalidSignature: return "InvalidSignature";
			case FontErrorCode::InvalidTtcFaceIndex: return "InvalidTtcFaceIndex";
			case FontErrorCode::CorruptHeader: return "CorruptHeader";
			case FontErrorCode::MissingRequiredTable: return "MissingRequiredTable";
			case FontErrorCode::CorruptTableBounds: return "CorruptTableBounds";
			case FontErrorCode::CorruptChecksum: return "CorruptChecksum";
			case FontErrorCode::UnsupportedCmap: return "UnsupportedCmap";
			case FontErrorCode::InvalidFontId: return "InvalidFontId";
			case FontErrorCode::NoActiveFont: return "NoActiveFont";
			case FontErrorCode::EventDispatchFailed: return "EventDispatchFailed";
			case FontErrorCode::GpuEncodeFailed: return "GpuEncodeFailed";
			case FontErrorCode::GpuExecutionFailed: return "GpuExecutionFailed";
		}
		return "Unknown";
	}

	static std::string formatHex64( uint64_t v ) {
		char buf[32]{};
		std::snprintf( buf, sizeof( buf ), "0x%016llx", static_cast<unsigned long long>( v ) );
		return std::string( buf );
	}

	static int64_t countTextLines( std::string_view text ) noexcept {
		if ( text.empty() ) return 0;
		int64_t lines = 1;
		for ( size_t i = 0; i < text.size(); ++i ) {
			if ( text[i] == '\n' && i + 1 < text.size() ) ++lines;
		}
		return lines;
	}

	static std::optional<Json> tryRunOrraCli( const Workspace& ws, const std::vector<std::string>& subArgs, double timeoutSec = 30.0 ) {
		auto tryCli = [&]( const std::string& bin ) -> std::optional<Json> {
			if ( ::access( bin.c_str(), X_OK ) != 0 ) return std::nullopt;
			std::vector<std::string> args = subArgs;
			args.push_back( "--format=json" );
			auto res = Shell::run( bin, args, ws.root(), std::nullopt, timeoutSec, std::nullopt, false );
			if ( auto parsed = Json::tryParse( trim( res.output ) ) ) {
				if ( !res.succeeded() && parsed->isObject() &&
					 parsed->objectPtr()->contains( "error" ) &&
					 !parsed->objectPtr()->contains( "ok" ) ) {
					return std::nullopt;
				}
				return parsed;
			}
			return std::nullopt;
		};
		if ( auto native = tryCli( ws.orraBinary() ) ) return native;
		return tryCli( ws.path( "Tools/orra" ) );
	}

	static bool isSafeIdentifier( std::string_view s ) noexcept {
		if ( s.empty() || s.size() > 80 ) return false;
		if ( !std::isalpha( static_cast<unsigned char>( s.front() ) ) ) return false;
		for ( unsigned char c : s ) {
			if ( !( std::isalnum( c ) || c == '_' ) ) return false;
		}
		return true;
	}

	static bool fuzzyMatchScore( std::string_view haystack, std::string_view needle, int& outScore ) {
		std::string h = toLower( haystack );
		std::string n = toLower( needle );
		if ( n.empty() ) { outScore = 1; return true; }
		if ( h == n ) { outScore = 100; return true; }
		if ( startsWith( h, n ) ) { outScore = 80; return true; }
		if ( h.find( n ) != std::string::npos ) { outScore = 60; return true; }
		// Subsequence match
		size_t j = 0;
		for ( size_t i = 0; i < h.size() && j < n.size(); ++i ) {
			if ( h[i] == n[j] ) ++j;
		}
		if ( j == n.size() ) { outScore = 25; return true; }
		return false;
	}

public:
	// 1. shaders
	static CallOutcome runShaders( CoreServices& svc, const CallContext& ctx ) {
		if ( auto& h = EngineDXHooks::global().shaders ) {
			if ( auto r = h( svc, ctx ) ) return std::move( *r );
		}
		std::string action = ctx.arguments["action"].stringValue().value_or( "list" );
		auto target = ctx.arguments["target"].stringValue();
		if ( action != "list" && action != "check" && action != "cartridges" ) {
			return CallOutcome::fromResult( ToolResult::error(
				"Fallback shaders handler only supports action=list, check, or cartridges when in-process "
				"EngineDXHooks::global().shaders is not configured (requested action='" + action + "')." ) );
		}
		if ( action == "check" ) {
			std::vector<std::string> cliArgs = { "shaders", "check" };
			if ( target ) { cliArgs.push_back( "--target" ); cliArgs.push_back( *target ); }
			if ( auto cliJson = tryRunOrraCli( svc.workspace, cliArgs, 60.0 ) ) {
				return CallOutcome::fromResult( ToolResult::value( *cliJson ) );
			}
		}

		namespace fs = std::filesystem;
		std::vector<Json> files;
		std::vector<Json> findings;
		std::string targetLow = target ? toLower( *target ) : "";
		auto activeShaders = UsageCatalog::shaders( svc.workspace );

		for ( const char* rootRel : { "OrraMetal/Engine", "OrraMetal/Game", "AliceSlop/Shaders/Private" } ) {
			std::error_code ec;
			std::string base = svc.workspace.path( rootRel );
			if ( !fs::is_directory( base, ec ) ) continue;
			for ( fs::recursive_directory_iterator it( base, ec ), end; !ec && it != end; it.increment( ec ) ) {
				if ( !it->is_regular_file( ec ) ) continue;
				std::string ext = toLower( it->path().extension().string() );
				if ( ext != ".metal" && ext != ".ush" && ext != ".usf" ) continue;
				std::string rel = fs::relative( it->path(), svc.workspace.root(), ec ).generic_string();
				if ( !targetLow.empty() && toLower( rel ).find( targetLow ) == std::string::npos ) continue;
				auto txt = readTextFile( it->path().string() );
				int lines = txt ? static_cast<int>( std::count( txt->begin(), txt->end(), '\n' ) ) : 0;
				bool inMetallib = activeShaders.count( rel ) > 0;
				bool isEngine = startsWith( rel, "OrraMetal/Engine/" );
				if ( action == "check" && txt ) {
					if ( txt->find( "ShaderNodeScript" ) != std::string::npos ) {
						findings.push_back( Json::pairs( {
							{ "severity", "error" }, { "file", rel }, { "rule", "no-osl-script-node" },
							{ "message", "Forbidden OSL ShaderNodeScript reference detected." },
						} ) );
					}
					if ( isEngine && ( txt->find( "Game/" ) != std::string::npos || txt->find( "AliceSlop/" ) != std::string::npos ) ) {
						findings.push_back( Json::pairs( {
							{ "severity", "error" }, { "file", rel }, { "rule", "engine-shader-boundary" },
							{ "message", "Engine shader references Game/ or AliceSlop/ path." },
						} ) );
					}
					if ( txt->find( "#include \"../" ) != std::string::npos ) {
						findings.push_back( Json::pairs( {
							{ "severity", "warning" }, { "file", rel }, { "rule", "relative-parent-include" },
							{ "message", "Relative ../ include in shader source." },
						} ) );
					}
				}
				files.push_back( Json::pairs( {
					{ "path", rel },
					{ "lines", Json::integer( lines ) },
					{ "inMetallib", inMetallib },
					{ "layer", isEngine ? "Engine" : ( startsWith( rel, "OrraMetal/Game/" ) ? "Game" : "Unreal" ) },
				} ) );
			}
		}

		std::sort( files.begin(), files.end(), []( const Json& a, const Json& b ) {
			return a["path"].stringValue().value_or( "" ) < b["path"].stringValue().value_or( "" );
		} );

		JsonObject out;
		out.set( "action", action );
		out.set( "count", Json::integer( static_cast<int64_t>( files.size() ) ) );
		out.set( "metallibExists", fileMtimeSeconds( svc.workspace.path( "Saved/OrraMetal/Glass.metallib" ) ).has_value() );
		out.set( "featureShaderGraphPresent", fileMtimeSeconds( svc.workspace.path( "OrraMetal/Engine/Build/FeatureShaderGraph.h" ) ).has_value() );
		if ( action == "check" ) {
			out.set( "findings", Json::array( std::move( findings ) ) );
			out.set( "ok", out.atOrNull( "findings" ).arrayPtr()->empty() );
		}
		if ( action == "cartridges" ) {
			std::vector<Json> buildHeaders;
			std::error_code ec;
			std::string bdir = svc.workspace.path( "OrraMetal/Engine/Build" );
			if ( fs::is_directory( bdir, ec ) ) {
				for ( const auto& e : fs::directory_iterator( bdir, ec ) ) {
					std::string fn = e.path().filename().string();
					if ( fn.find( "Shader" ) != std::string::npos ) buildHeaders.push_back( Json::string( "OrraMetal/Engine/Build/" + fn ) );
				}
			}
			out.set( "shaderBuildHeaders", Json::array( std::move( buildHeaders ) ) );
		}
		out.set( "shaders", Json::array( std::move( files ) ) );
		return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
	}

	// 2. lint
	static CallOutcome runLint( CoreServices& svc, const CallContext& ctx ) {
		if ( auto& h = EngineDXHooks::global().lint ) {
			if ( auto r = h( svc, ctx ) ) return std::move( *r );
		}
		std::string mode = ctx.arguments["mode"].stringValue().value_or( "all" );
		if ( mode != "all" && mode != "mirror" && mode != "boundaries" && mode != "constants" ) {
			return CallOutcome::fromResult( ToolResult::error( "mode must be all, mirror, boundaries, or constants." ) );
		}

		std::vector<std::string> cliArgs;
		if ( mode == "mirror" ) {
			cliArgs = { "mirror", "--mirror-only" };
		} else if ( mode == "boundaries" ) {
			cliArgs = { "boundaries", "--boundaries-only" };
		} else if ( mode == "constants" ) {
			cliArgs = { "lint", "--config-drift" };
		} else {
			cliArgs = { "lint", "--include-boundaries" };
		}

		if ( auto cliJson = tryRunOrraCli( svc.workspace, cliArgs, 60.0 ) ) {
			ToolResult tr = ToolResult::value( *cliJson );
			tr.isError = !( *cliJson )["ok"].boolValue().value_or( true );
			return CallOutcome::fromResult( std::move( tr ) );
		}

		std::string launcher = svc.workspace.orraLauncher();
		cliArgs.push_back( "--format=json" );
		auto res = Shell::run( launcher, cliArgs, svc.workspace.root(), std::nullopt, 60.0, std::nullopt, true );
		if ( auto parsed = Json::tryParse( trim( res.output ) ) ) {
			ToolResult tr = ToolResult::value( *parsed );
			tr.isError = !res.succeeded();
			return CallOutcome::fromResult( std::move( tr ) );
		}
		std::vector<std::string> lines = splitChar( res.output, '\n' );
		std::vector<Json> tail;
		size_t start = lines.size() > 80 ? ( lines.size() - 80 ) : 0;
		for ( size_t i = start; i < lines.size(); ++i ) tail.push_back( Json::string( lines[i] ) );

		JsonObject out;
		out.set( "mode", mode );
		out.set( "ok", res.succeeded() );
		out.set( "exitCode", Json::integer( res.status ) );
		out.set( "lineCount", Json::integer( static_cast<int64_t>( lines.size() ) ) );
		out.set( "output", Json::array( std::move( tail ) ) );
		ToolResult tr = ToolResult::value( Json::object( std::move( out ) ) );
		tr.isError = !res.succeeded();
		return CallOutcome::fromResult( std::move( tr ) );
	}

	// 3. doctor
	static CallOutcome runDoctor( CoreServices& svc, const CallContext& ctx ) {
		if ( auto& h = EngineDXHooks::global().doctor ) {
			if ( auto r = h( svc, ctx ) ) return std::move( *r );
		}
		if ( auto cliJson = tryRunOrraCli( svc.workspace, { "doctor" }, 30.0 ) ) {
			if ( const auto* obj = cliJson->objectPtr() ) {
				JsonObject merged = *obj;
				if ( !merged.contains( "serverVersion" ) ) {
					merged.set( "serverVersion", Wire::kServerVersion );
				}
				return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( merged ) ) ) );
			}
			return CallOutcome::fromResult( ToolResult::value( *cliJson ) );
		}

		auto checkBin = [&]( const std::string& rel ) -> Json {
			std::string full = svc.workspace.path( rel );
			bool exec = ( ::access( full.c_str(), X_OK ) == 0 );
			bool exists = fileMtimeSeconds( full ).has_value();
			JsonObject obj;
			obj.set( "path", rel );
			obj.set( "exists", exists );
			obj.set( "executable", exec );
			if ( auto mt = fileMtimeSeconds( full ) ) obj.set( "modifiedAt", iso8601Utc( *mt ) );
			return Json::object( std::move( obj ) );
		};

		std::vector<Json> checks;
		auto addCheck = [&]( const std::string& name, bool ok, const std::string& detail, const std::string& fix = "" ) {
			JsonObject c;
			c.set( "name", name );
			c.set( "ok", ok );
			c.set( "detail", detail );
			if ( !fix.empty() ) c.set( "fixHint", fix );
			checks.push_back( Json::object( std::move( c ) ) );
		};

		auto skillProbs = svc.skills.problems();
		addCheck( "skills", skillProbs.empty(),
				  std::to_string( svc.skills.skills().size() ) + " skills served, " + std::to_string( skillProbs.size() ) + " left out.",
				  skillProbs.empty() ? "" : "Fix frontmatter or file limits on skipped skills." );

		std::string lock = svc.workspace.lockState();
		int waiters = svc.workspace.lockWaiters();
		addCheck( "machine_lock", lock != "unknown",
				  "lock=" + lock + ", waiting=" + std::to_string( waiters ) );

		bool hasClang = ( ::access( "/usr/bin/clang++", X_OK ) == 0 );
		bool hasOrra = svc.workspace.hasNativeOrra() || ( ::access( svc.workspace.path( "Tools/orra" ).c_str(), X_OK ) == 0 );
		addCheck( "toolchain", hasClang && hasOrra,
				  std::string( "clang++=" ) + ( hasClang ? "ok" : "missing" ) + ", orra=" + ( hasOrra ? "ok" : "missing" ) );

		ProjectSettings ps( svc.workspace );
		bool presetStackOk = true;
		std::string presetDetail;
		try {
			auto st = ps.readStack();
			presetDetail = std::to_string( st.size() ) + " active preset(s), library=" + ps.presetRoot().value_or( "(missing)" );
		} catch ( const std::exception& e ) {
			presetStackOk = false;
			presetDetail = e.what();
		}
		addCheck( "preset_stack", presetStackOk, presetDetail, presetStackOk ? "" : "Inspect Game/Config/Runtime/studio_profiles_config.json." );

		bool gameBuilt = fileMtimeSeconds( svc.workspace.gameBinary() ).has_value();
		auto current = svc.workspace.gameIsCurrent();
		addCheck( "game_binary", gameBuilt,
				  gameBuilt ? ( current == std::optional<bool>( true ) ? "Built and up to date" : "Built (sources newer or unchecked)" )
							: "Not built yet",
				  gameBuilt ? "" : "Run the build or launch tool." );

		bool allOk = true;
		for ( const auto& c : checks ) {
			if ( !c["ok"].boolValue().value_or( false ) ) { allOk = false; break; }
		}

		JsonObject out;
		out.set( "ok", allOk );
		out.set( "workspace", svc.workspace.root() );
		out.set( "serverVersion", Wire::kServerVersion );
		out.set( "binaries", Json::pairs( {
			{ "game", checkBin( "Saved/OrraMetal/SaintOrra" ) },
			{ "metallib", checkBin( "Saved/OrraMetal/Glass.metallib" ) },
			{ "mcp", checkBin( "Saved/OrraMetal/Studio/orra-mcp" ) },
			{ "bench", checkBin( "Saved/OrraMetal/Studio/orra-bench" ) },
			{ "stage", checkBin( "Saved/OrraMetal/Studio/orra-stage" ) },
			{ "orra", checkBin( "Saved/OrraMetal/orra" ) },
			{ "orraDag", checkBin( "Saved/OrraMetal/orra-dag" ) },
		} ) );
		out.set( "checks", Json::array( std::move( checks ) ) );
		return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
	}

	// 4. presets
	static CallOutcome runPresets( CoreServices& svc, const CallContext& ctx ) {
		if ( auto& h = EngineDXHooks::global().presets ) {
			if ( auto r = h( svc, ctx ) ) return std::move( *r );
		}
		std::string action = ctx.arguments["action"].stringValue().value_or( "list" );
		if ( action != "list" && action != "search" && action != "inspect" && action != "diff" &&
			 action != "stack" && action != "stats" && action != "validate" ) {
			return CallOutcome::fromResult( ToolResult::error( "action must be list, search, inspect, diff, stack, stats, or validate." ) );
		}

		if ( action == "validate" ) {
			std::vector<std::string> args = { "presets", "validate" };
			if ( auto p = ctx.arguments["path"].stringValue(); p && !p->empty() ) {
				args.push_back( "--path" );
				args.push_back( *p );
			}
			if ( auto cliJson = tryRunOrraCli( svc.workspace, args, 60.0 ) ) {
				ToolResult tr = ToolResult::value( *cliJson );
				tr.isError = !( *cliJson )["ok"].boolValue().value_or( true );
				return CallOutcome::fromResult( std::move( tr ) );
			}
			args.push_back( "--format=json" );
			auto res = Shell::run( svc.workspace.orraLauncher(), args, svc.workspace.root(), std::nullopt, 60.0, std::nullopt, false );
			if ( auto parsed = Json::tryParse( trim( res.output ) ) ) {
				ToolResult tr = ToolResult::value( *parsed );
				tr.isError = !res.succeeded();
				return CallOutcome::fromResult( std::move( tr ) );
			}
			return CallOutcome::fromResult( ToolResult::error( "Preset validation failed: " + ( res.stderrOutput.empty() ? res.output : res.stderrOutput ) ) );
		}

		ProjectSettings ps( svc.workspace );
		auto all = ps.scanPresets();
		auto activeVec = ps.stack();
		std::unordered_set<std::string> activeSet( activeVec.begin(), activeVec.end() );
		std::string root = ps.presetRoot().value_or( "" );

		auto presetSummary = [&]( const Preset& p ) {
			JsonObject e;
			e.set( "id", p.id );
			e.set( "title", p.title );
			e.set( "category", p.category );
			if ( !p.domain.empty() ) e.set( "domain", p.domain );
			e.set( "summary", p.summary );
			e.set( "layer", Json::integer( p.layer ) );
			e.set( "moduleCount", Json::integer( static_cast<int64_t>( p.modules.size() ) ) );
			e.set( "on", activeSet.count( p.id ) > 0 );
			if ( !p.tags.empty() ) e.set( "tags", Json::stringArray( p.tags ) );
			if ( auto why = p.refusal( root ) ) e.set( "refused", *why );
			return Json::object( std::move( e ) );
		};

		if ( action == "stats" ) {
			std::map<std::string, int> byCat, byDom;
			int catalogCount = 0, dirCount = 0;
			for ( const auto& p : all ) {
				byCat[p.category] += 1;
				if ( !p.domain.empty() ) byDom[p.domain] += 1;
				if ( p.catalogOverrides ) ++catalogCount; else ++dirCount;
			}
			JsonObject cats, doms;
			for ( const auto& [k, v] : byCat ) cats.set( k, Json::integer( v ) );
			for ( const auto& [k, v] : byDom ) doms.set( k, Json::integer( v ) );
			return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
				{ "total", Json::integer( static_cast<int64_t>( all.size() ) ) },
				{ "directoryPresets", Json::integer( dirCount ) },
				{ "catalogPresets", Json::integer( catalogCount ) },
				{ "activeStack", Json::stringArray( activeVec ) },
				{ "byCategory", Json::object( std::move( cats ) ) },
				{ "byDomain", Json::object( std::move( doms ) ) },
			} ) ) );
		}

		if ( action == "inspect" ) {
			auto id = ctx.arguments["id"].stringValue();
			if ( !id || id->empty() ) return CallOutcome::fromResult( ToolResult::error( "inspect requires id." ) );
			for ( const auto& p : all ) {
				if ( p.id == *id ) {
					JsonObject out;
					out.set( "id", p.id );
					out.set( "title", p.title );
					out.set( "category", p.category );
					out.set( "domain", p.domain );
					out.set( "summary", p.summary );
					out.set( "layer", Json::integer( p.layer ) );
					out.set( "path", p.path );
					out.set( "manifest", p.manifest );
					out.set( "on", activeSet.count( p.id ) > 0 );
					out.set( "tags", Json::stringArray( p.tags ) );
					out.set( "modules", Json::stringArray( p.modules ) );
					if ( !p.tradeoffs.empty() ) out.set( "tradeoffs", Json::object( p.tradeoffs ) );
					if ( auto why = p.refusal( root ) ) out.set( "refused", *why );
					if ( p.catalogOverrides ) out.set( "overrides", Json::object( *p.catalogOverrides ) );
					return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
				}
			}
			return CallOutcome::fromResult( ToolResult::error( "Preset not found: " + *id ) );
		}

		if ( action == "diff" ) {
			auto idA = ctx.arguments["id"].stringValue();
			auto idB = ctx.arguments["other_id"].stringValue();
			if ( !idA || !idB ) return CallOutcome::fromResult( ToolResult::error( "diff requires id and other_id." ) );
			const Preset *a = nullptr, *b = nullptr;
			for ( const auto& p : all ) {
				if ( p.id == *idA ) a = &p;
				if ( p.id == *idB ) b = &p;
			}
			if ( !a ) return CallOutcome::fromResult( ToolResult::error( "Preset not found: " + *idA ) );
			if ( !b ) return CallOutcome::fromResult( ToolResult::error( "Preset not found: " + *idB ) );
			std::set<std::string> mods( a->modules.begin(), a->modules.end() );
			mods.insert( b->modules.begin(), b->modules.end() );
			std::vector<Json> diffs;
			for ( const auto& mod : mods ) {
				std::string cfg = "OrraMetal/Engine/Config/" + mod;
				Json pa = ps.patchOf( *a, cfg ).value_or( Json::object() );
				Json pb = ps.patchOf( *b, cfg ).value_or( Json::object() );
				if ( pa != pb ) {
					diffs.push_back( Json::pairs( { { "module", mod }, { "a", pa }, { "b", pb } } ) );
				}
			}
			return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
				{ "a", *idA }, { "b", *idB },
				{ "differentModules", Json::integer( static_cast<int64_t>( diffs.size() ) ) },
				{ "diffs", Json::array( std::move( diffs ) ) },
			} ) ) );
		}

		if ( action == "stack" ) {
			std::vector<std::string> ids;
			if ( const auto* arr = ctx.arguments["ids"].arrayPtr() ) {
				for ( const auto& it : *arr ) if ( auto s = it.stringValue() ) ids.push_back( *s );
			} else {
				ids = activeVec;
			}
			std::vector<Preset> chosen;
			std::vector<std::string> missing;
			for ( const auto& id : ids ) {
				bool found = false;
				for ( const auto& p : all ) if ( p.id == id ) { chosen.push_back( p ); found = true; break; }
				if ( !found ) missing.push_back( id );
			}
			if ( !missing.empty() ) return CallOutcome::fromResult( ToolResult::error( "Unknown preset id: " + missing.front() ) );
			std::vector<Json> conflicts;
			for ( const auto& ov : ps.overlaps( chosen ) ) {
				if ( !ov.differs() ) continue;
				std::string key;
				for ( size_t i = 0; i < ov.path.size(); ++i ) { if ( i ) key.push_back( '.' ); key += ov.path[i]; }
				std::vector<Json> claims;
				for ( const auto& c : ov.claims ) claims.push_back( Json::pairs( { { "by", c.preset.value_or( "project" ) }, { "value", c.value } } ) );
				conflicts.push_back( Json::pairs( { { "config", ov.config }, { "key", key }, { "claims", Json::array( std::move( claims ) ) } } ) );
			}
			return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
				{ "stack", Json::stringArray( ids ) },
				{ "conflicts", Json::array( std::move( conflicts ) ) },
			} ) ) );
		}

		// list / search
		std::string query = ctx.arguments["query"].stringValue().value_or( "" );
		std::string catFilter = toLower( ctx.arguments["category"].stringValue().value_or( "" ) );
		std::string domFilter = toLower( ctx.arguments["domain"].stringValue().value_or( "" ) );
		int limit = std::min( 100, std::max( 1, static_cast<int>( ctx.arguments["limit"].intValue().value_or( 32 ) ) ) );

		struct Scored { int score; const Preset* p; };
		std::vector<Scored> matches;
		for ( const auto& p : all ) {
			if ( !catFilter.empty() && toLower( p.category ) != catFilter ) continue;
			if ( !domFilter.empty() && toLower( p.domain ) != domFilter ) continue;
			if ( query.empty() ) {
				matches.push_back( Scored{ 1, &p } );
				continue;
			}
			int best = 0;
			int sc = 0;
			if ( fuzzyMatchScore( p.id, query, sc ) ) best = std::max( best, sc + 20 );
			if ( fuzzyMatchScore( p.title, query, sc ) ) best = std::max( best, sc + 15 );
			if ( fuzzyMatchScore( p.summary, query, sc ) ) best = std::max( best, sc );
			if ( fuzzyMatchScore( p.domain, query, sc ) ) best = std::max( best, sc + 5 );
			for ( const auto& t : p.tags ) {
				if ( fuzzyMatchScore( t, query, sc ) ) best = std::max( best, sc + 10 );
			}
			if ( best > 0 ) matches.push_back( Scored{ best, &p } );
		}
		std::stable_sort( matches.begin(), matches.end(), []( const Scored& a, const Scored& b ) { return a.score > b.score; } );
		std::vector<Json> arr;
		for ( size_t i = 0; i < matches.size() && static_cast<int>( i ) < limit; ++i ) {
			arr.push_back( presetSummary( *matches[i].p ) );
		}
		return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
			{ "action", action },
			{ "totalMatched", Json::integer( static_cast<int64_t>( matches.size() ) ) },
			{ "returned", Json::integer( static_cast<int64_t>( arr.size() ) ) },
			{ "presets", Json::array( std::move( arr ) ) },
		} ) ) );
	}

	// 5. recipe
	static CallOutcome runRecipe( CoreServices& svc, const CallContext& ctx ) {
		if ( auto& h = EngineDXHooks::global().recipe ) {
			if ( auto r = h( svc, ctx ) ) return std::move( *r );
		}
		std::string action = ctx.arguments["action"].stringValue().value_or( "validate" );
		if ( action != "validate" && action != "compose" && action != "explain" ) {
			return CallOutcome::fromResult( ToolResult::error( "action must be validate, compose, or explain." ) );
		}

		if ( action == "compose" ) {
			std::vector<std::string> args = { "presets", "compose" };
			for ( const char* opt : { "perf", "genre", "camera", "color", "lighting", "world", "authoring" } ) {
				if ( auto v = ctx.arguments[opt].stringValue(); v && !v->empty() ) {
					args.push_back( std::string( "--" ) + opt );
					args.push_back( *v );
				}
			}
			if ( auto cnt = ctx.arguments["count"].intValue() ) {
				args.push_back( "--count" );
				args.push_back( std::to_string( std::min<int64_t>( 20, std::max<int64_t>( 1, *cnt ) ) ) );
			}
			if ( auto cliJson = tryRunOrraCli( svc.workspace, args, 60.0 ) ) {
				return CallOutcome::fromResult( ToolResult::value( *cliJson ) );
			}
			args.push_back( "--format=json" );
			auto res = Shell::run( svc.workspace.orraLauncher(), args, svc.workspace.root(), std::nullopt, 60.0, std::nullopt, false );
			if ( auto parsed = Json::tryParse( trim( res.output ) ) ) {
				return CallOutcome::fromResult( ToolResult::value( *parsed ) );
			}
			return CallOutcome::fromResult( ToolResult::error( "Recipe compose failed: " + ( res.stderrOutput.empty() ? res.output : res.stderrOutput ) ) );
		}

		// validate / explain a SceneRecipe JSON object
		Json rec = ctx.arguments["recipe"];
		if ( rec.isNull() ) {
			// Default: synthesize summary of the current project recipe (active stack + studios)
			ProjectSettings ps( svc.workspace );
			return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
				{ "action", action },
				{ "ok", true },
				{ "dslHeader", "OrraMetal/Engine/API/SceneRecipeDslAndPresetExplorer.hpp" },
				{ "activePresets", Json::stringArray( ps.stack() ) },
				{ "featurePresets", Json::stringArray( { "configDefaults", "headlessServer", "playableGame", "openWorldSandbox", "cinematicProduction", "fullStudio" } ) },
			} ) ) );
		}
		if ( !rec.isObject() ) return CallOutcome::fromResult( ToolResult::error( "recipe must be a JSON object." ) );

		ProjectSettings ps( svc.workspace );
		auto allPresets = ps.scanPresets();
		std::unordered_set<std::string> validPresetIds;
		for ( const auto& p : allPresets ) validPresetIds.insert( p.id );

		std::vector<Json> errors;
		if ( auto sv = rec["schema_version"].intValue(); sv && *sv != 1 ) {
			errors.push_back( Json::string( "schema_version must be 1." ) );
		}
		if ( const auto* presetsArr = rec["presets"].arrayPtr() ) {
			for ( const auto& p : *presetsArr ) {
				if ( auto id = p.stringValue() ) {
					if ( validPresetIds.count( *id ) == 0 ) errors.push_back( Json::string( "Unknown preset id: " + *id ) );
				} else {
					errors.push_back( Json::string( "Every entry in recipe.presets must be a string." ) );
				}
			}
		}
		if ( auto vram = rec["vram_budget_mib"].doubleValue() ) {
			if ( !std::isfinite( *vram ) || *vram <= 0.0 ) errors.push_back( Json::string( "vram_budget_mib must be positive and finite." ) );
		}

		JsonObject out;
		out.set( "action", action );
		out.set( "ok", errors.empty() );
		out.set( "errors", Json::array( std::move( errors ) ) );
		out.set( "recipeName", rec["name"].stringValue().value_or( "unnamed" ) );
		ToolResult tr = ToolResult::value( Json::object( std::move( out ) ) );
		tr.isError = !out.atOrNull( "ok" ).boolValue().value_or( true );
		return CallOutcome::fromResult( std::move( tr ) );
	}

	// 6. config_explain (6-layer provenance tracer)
	static CallOutcome runConfigExplain( CoreServices& svc, const CallContext& ctx ) {
		if ( auto& h = EngineDXHooks::global().configExplain ) {
			if ( auto r = h( svc, ctx ) ) return std::move( *r );
		}
		auto mod = ctx.arguments["module"].stringValue();
		if ( !mod || mod->empty() ) {
			return CallOutcome::fromResult( ToolResult::error( "module is required (e.g. InputActionSystem or Physics/Rigid/parallel_solver)." ) );
		}
		auto resolved = CoreTools::resolveConfigModule( svc.workspace, *mod );
		if ( !resolved ) {
			return CallOutcome::fromResult( ToolResult::error( "No config file found for module " + *mod + "." ) );
		}
		const auto& [configPath, sources] = *resolved;
		auto cfgText = readTextFile( svc.workspace.path( configPath ) );
		auto standard = cfgText ? Json::tryParse( *cfgText ) : std::nullopt;
		if ( !standard || !standard->isObject() ) {
			return CallOutcome::fromResult( ToolResult::error( configPath + " could not be parsed." ) );
		}

		ProjectSettings ps( svc.workspace );
		auto presets = ps.scanPresets();
		auto chosen = ps.applied( presets );
		auto usage = UsageCatalog::read( svc.workspace );
		Json effective = ps.resolvedValues( configPath, *standard, presets );
		auto origins = ps.sources( configPath, *standard, presets );

		std::string srcConcat;
		for ( const auto& s : sources ) if ( auto t = readTextFile( svc.workspace.path( s ) ) ) { srcConcat += *t; srcConcat.push_back( '\n' ); }
		auto rules = SettingsCatalog::rules( srcConcat );
		auto fixed = SettingsCatalog::fixed( srcConcat );

		auto wantedKey = ctx.arguments["key"].stringValue();
		std::vector<Json> keysOut;
		for ( const auto& leaf : ProjectSettings::leaves( effective ) ) {
			std::string dotKey, slashKey;
			for ( size_t i = 0; i < leaf.path.size(); ++i ) {
				if ( i ) { dotKey.push_back( '.' ); slashKey.push_back( '/' ); }
				dotKey += leaf.path[i];
				slashKey += leaf.path[i];
			}
			if ( wantedKey && dotKey != *wantedKey && !startsWith( dotKey, *wantedKey + "." ) ) continue;

			const Json* baseVal = &( *standard );
			for ( const auto& step : leaf.path ) baseVal = &( *baseVal )[step];

			std::vector<Json> layersTrace;
			layersTrace.push_back( Json::pairs( {
				{ "layer", "EngineBase" }, { "rank", Json::integer( 0 ) }, { "source", configPath }, { "value", *baseVal },
			} ) );
			for ( const auto& p : chosen ) {
				if ( auto patch = ps.patchOf( p, configPath ) ) {
					const Json* pv = &( *patch );
					for ( const auto& step : leaf.path ) pv = &( *pv )[step];
					if ( !pv->isNull() ) {
						layersTrace.push_back( Json::pairs( {
							{ "layer", "PresetStack" }, { "rank", Json::integer( 1 ) }, { "source", p.id }, { "value", *pv },
						} ) );
					}
				}
			}
			Json mine = ps.overrideFor( configPath );
			const Json* mv = &mine;
			for ( const auto& step : leaf.path ) mv = &( *mv )[step];
			if ( !mv->isNull() ) {
				layersTrace.push_back( Json::pairs( {
					{ "layer", "GameSparseOverride" }, { "rank", Json::integer( 4 ) },
					{ "source", ps.overridePath( configPath ).value_or( ProjectSettings::kRoot ) }, { "value", *mv },
				} ) );
			}

			std::string last = leaf.path.empty() ? "" : leaf.path.back();
			JsonObject kObj;
			kObj.set( "key", dotKey );
			kObj.set( "effectiveValue", leaf.value );
			kObj.set( "winner", origins.count( slashKey ) ? origins[slashKey].displayName() : "default" );
			kObj.set( "layers", Json::array( std::move( layersTrace ) ) );
			if ( auto rit = rules.find( last ); rit != rules.end() ) {
				if ( rit->second.least ) kObj.set( "least", Json::number( *rit->second.least ) );
				if ( rit->second.most ) kObj.set( "most", Json::number( *rit->second.most ) );
			}
			if ( auto fit = fixed.find( last ); fit != fixed.end() ) kObj.set( "fixedAtCompile", fit->second );
			keysOut.push_back( Json::object( std::move( kObj ) ) );
		}

		const char* envOv = std::getenv( "ORRA_CONFIG_OVERRIDES" );
		JsonObject out;
		out.set( "config", configPath );
		out.set( "sources", Json::stringArray( sources ) );
		out.set( "readByTheGame", usage.reads( configPath ).has_value() ? Json::boolean( *usage.reads( configPath ) ) : Json::null() );
		out.set( "precedenceOrder", Json::stringArray( {
			"EngineBase", "PresetStack", "Environment", "RegisteredSearchRoot", "GameSparseOverride", "ProgrammaticRuntimeOverride",
		} ) );
		out.set( "environmentOverrides", envOv ? std::string( envOv ) : "" );
		out.set( "keys", Json::array( std::move( keysOut ) ) );
		return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
	}

	// 7. wiring
	static CallOutcome runWiring( CoreServices& svc, const CallContext& ctx ) {
		if ( auto& h = EngineDXHooks::global().wiring ) {
			if ( auto r = h( svc, ctx ) ) return std::move( *r );
		}
		std::string format = ctx.arguments["format"].stringValue().value_or( "json" );
		if ( format != "json" && format != "mermaid" ) {
			return CallOutcome::fromResult( ToolResult::error( "format must be json or mermaid." ) );
		}
		std::string mermaid = PromptsAndResources::buildWiringMermaid( svc );
		if ( format == "mermaid" ) {
			return CallOutcome::fromResult( ToolResult::value( Json::pairs( { { "format", "mermaid" }, { "diagram", mermaid } } ) ) );
		}

		auto repo = CoreTools::repositoryCatalog( svc );
		auto usage = UsageCatalog::read( svc.workspace );
		std::vector<Json> unwiredConfigs;
		if ( usage.sessions > 0 ) {
			for ( const auto& c : svc.workspace.configFiles() ) {
				if ( c.layer == "Game" && usage.configs.count( c.path ) == 0 ) {
					unwiredConfigs.push_back( Json::string( c.path ) );
				}
			}
		}
		return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
			{ "format", "json" },
			{ "studios", repo.atOrNull( "studios" ) },
			{ "physicalFieldBusChannels", Json::stringArray( {
				"pfb.velocity_pressure", "pfb.surface_liquid", "pfb.thermal_phase",
				"pfb.porous_substrate", "pfb.geometry_sdf", "pfb.spectral_illuminants",
			} ) },
			{ "unwiredGameConfigs", Json::array( std::move( unwiredConfigs ) ) },
			{ "mermaidUri", "orra://wiring/mermaid" },
			{ "mermaid", mermaid },
		} ) ) );
	}

	// 8. assets
	static CallOutcome runAssets( CoreServices& svc, const CallContext& ctx ) {
		if ( auto& h = EngineDXHooks::global().assets ) {
			if ( auto r = h( svc, ctx ) ) return std::move( *r );
		}
		std::string action = ctx.arguments["action"].stringValue().value_or( "list" );
		auto query = ctx.arguments["query"].stringValue();
		std::string qLow = query ? toLower( *query ) : "";

		if ( action != "list" && action != "audit" && action != "table" ) {
			return CallOutcome::fromResult( ToolResult::error( "action must be list, audit, or table." ) );
		}
		if ( action == "table" ) {
			if ( !query || query->empty() ) return CallOutcome::fromResult( ToolResult::error( "table requires query (resource table name)." ) );
			for ( const auto& t : svc.workspace.resourceTables() ) {
				if ( toLower( t.name ) == qLow || toLower( t.path ).find( qLow ) != std::string::npos ) {
					auto txt = readTextFile( svc.workspace.path( t.path ) );
					auto doc = txt ? Json::tryParse( *txt ) : std::nullopt;
					return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
						{ "name", t.name }, { "path", t.path }, { "fields", Json::stringArray( t.fields ) },
						{ "records", Json::integer( t.records ) },
						{ "sha256", txt ? Json::string( Sha256::hex( *txt ) ) : Json::null() },
						{ "preview", doc ? ( *doc )["resources"][0] : Json::null() },
					} ) ) );
				}
			}
			return CallOutcome::fromResult( ToolResult::error( "Resource table not found: " + *query ) );
		}

		std::vector<Json> tables;
		for ( const auto& t : svc.workspace.resourceTables() ) {
			if ( !qLow.empty() && toLower( t.name ).find( qLow ) == std::string::npos && toLower( t.path ).find( qLow ) == std::string::npos ) continue;
			JsonObject obj;
			obj.set( "name", t.name );
			obj.set( "path", t.path );
			obj.set( "records", Json::integer( t.records ) );
			obj.set( "fields", Json::stringArray( t.fields ) );
			if ( action == "audit" ) {
				if ( auto txt = readTextFile( svc.workspace.path( t.path ) ) ) obj.set( "sha256", Sha256::hex( *txt ) );
			}
			tables.push_back( Json::object( std::move( obj ) ) );
		}

		std::vector<Json> graphs;
		for ( const auto& g : svc.workspace.graphFiles() ) {
			if ( !qLow.empty() && toLower( g.name ).find( qLow ) == std::string::npos ) continue;
			JsonObject obj;
			obj.set( "name", g.name );
			obj.set( "domain", g.domain );
			obj.set( "nodes", Json::integer( g.nodes ) );
			obj.set( "path", g.path );
			if ( action == "audit" ) {
				if ( auto txt = readTextFile( svc.workspace.path( g.path ) ) ) obj.set( "sha256", Sha256::hex( *txt ) );
			}
			graphs.push_back( Json::object( std::move( obj ) ) );
		}

		return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
			{ "action", action },
			{ "resourceTableCount", Json::integer( static_cast<int64_t>( tables.size() ) ) },
			{ "graphCount", Json::integer( static_cast<int64_t>( graphs.size() ) ) },
			{ "resourceTables", Json::array( std::move( tables ) ) },
			{ "graphs", Json::array( std::move( graphs ) ) },
		} ) ) );
	}

	// 9. repro
	static CallOutcome runRepro( CoreServices& svc, const CallContext& ctx ) {
		if ( auto& h = EngineDXHooks::global().repro ) {
			if ( auto r = h( svc, ctx ) ) return std::move( *r );
		}
		std::string action = ctx.arguments["action"].stringValue().value_or( "list" );
		if ( action != "list" && action != "inspect" && action != "create" ) {
			return CallOutcome::fromResult( ToolResult::error( "action must be list, inspect, or create." ) );
		}
		namespace fs = std::filesystem;
		std::string reproDir = svc.workspace.path( "Saved/OrraMetal/Repros" );

		if ( action == "list" ) {
			std::vector<Json> items;
			std::error_code ec;
			if ( fs::is_directory( reproDir, ec ) ) {
				for ( const auto& e : fs::directory_iterator( reproDir, ec ) ) {
					if ( !endsWith( e.path().filename().string(), ".json" ) ) continue;
					items.push_back( Json::pairs( {
						{ "name", e.path().stem().string() },
						{ "path", "Saved/OrraMetal/Repros/" + e.path().filename().string() },
						{ "uri", "orra://repro/" + e.path().stem().string() },
					} ) );
				}
			}
			return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
				{ "directory", "Saved/OrraMetal/Repros" },
				{ "repros", Json::array( std::move( items ) ) },
			} ) ) );
		}

		auto name = ctx.arguments["name"].stringValue();
		if ( !name || name->empty() || name->find( '/' ) != std::string::npos || name->find( ".." ) != std::string::npos ) {
			return CallOutcome::fromResult( ToolResult::error( "name must be a plain repro bundle identifier (no slashes or '..')." ) );
		}
		std::string filePath = reproDir + "/" + *name + ".json";

		if ( action == "inspect" ) {
			auto txt = readTextFile( filePath );
			if ( !txt ) return CallOutcome::fromResult( ToolResult::error( "Repro bundle not found: " + *name ) );
			auto parsed = Json::tryParse( *txt );
			if ( !parsed ) return CallOutcome::fromResult( ToolResult::error( "Repro bundle is not valid JSON: " + *name ) );
			return CallOutcome::fromResult( ToolResult::value( *parsed ) );
		}

		// create
		ProjectSettings ps( svc.workspace );
		JsonObject bundle;
		bundle.set( "schema_version", Json::integer( 1 ) );
		bundle.set( "name", *name );
		bundle.set( "createdAt", iso8601Utc( unixSecondsNow() ) );
		bundle.set( "summary", ctx.arguments["summary"].stringValue().value_or( "" ) );
		bundle.set( "presets", Json::stringArray( ps.stack() ) );
		if ( auto test = ctx.arguments["test"].stringValue() ) bundle.set( "test", *test );
		if ( auto stage = ctx.arguments["stage"].stringValue() ) bundle.set( "stage", *stage );
		if ( ctx.arguments["launch"].isObject() ) bundle.set( "launch", ctx.arguments["launch"] );
		if ( !writeFileAtomic( filePath, Json::object( bundle ).pretty() + "\n" ) ) {
			return CallOutcome::fromResult( ToolResult::error( "Failed to write repro bundle to " + filePath ) );
		}
		bundle.set( "path", "Saved/OrraMetal/Repros/" + *name + ".json" );
		bundle.set( "uri", "orra://repro/" + *name );
		return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( bundle ) ) ) );
	}

	// 10. scaffold (dry_run defaults to true!)
	static CallOutcome runScaffold( CoreServices& svc, const CallContext& ctx ) {
		if ( auto& h = EngineDXHooks::global().scaffold ) {
			if ( auto r = h( svc, ctx ) ) return std::move( *r );
		}
		auto domain = ctx.arguments["domain"].stringValue();
		auto name = ctx.arguments["name"].stringValue();
		bool dryRun = ctx.arguments["dry_run"].boolValue().value_or( true );
		bool withTest = ctx.arguments["with_test"].boolValue().value_or( true );

		if ( !domain || !isSafeIdentifier( *domain ) ) {
			return CallOutcome::fromResult( ToolResult::error( "domain must be a valid Engine domain identifier (e.g. Core, Physics, Render, Audio, AI)." ) );
		}
		if ( !name || !isSafeIdentifier( *name ) || !std::isupper( static_cast<unsigned char>( ( *name )[0] ) ) ) {
			return CallOutcome::fromResult( ToolResult::error( "name must be a PascalCase C++ module identifier (e.g. ContactCache)." ) );
		}
		if ( *domain == "Game" || *domain == "Config" || *domain == "Compat" || *domain == "Docs" ) {
			return CallOutcome::fromResult( ToolResult::error( "scaffold creates engine-only modules under OrraMetal/Engine/<domain>; '" + *domain + "' is reserved." ) );
		}

		std::string snakeName = SystemsCatalog::snake( *name );
		std::string nsDomain = toLower( *domain );
		std::string headerRel = "OrraMetal/Engine/" + *domain + "/" + *name + ".hpp";
		std::string configRel = "OrraMetal/Engine/Config/" + *domain + "/" + snakeName + "_config.json";
		std::string testRel = "OrraMetal/tests/" + *name + "Test.cpp";

		std::string headerContent =
			"#pragma once\n\n"
			"#include \"Engine/Core/Config.hpp\"\n\n"
			"#include <cstdint>\n"
			"#include <string_view>\n\n"
			"namespace engine::" + nsDomain + " {\n\n"
			"// " + *name + " — Engine-generic module scaffolded with mirrored config.\n"
			"struct " + *name + "Config {\n"
			"\tuint32_t schemaVersion = 1u;\n"
			"\tbool enabled = true;\n\n"
			"\t[[nodiscard]] static engine::core::ConfigResult<" + *name + "Config>\n"
			"\tfromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {\n"
			"\t\tengine::core::ConfigReader r( obj, filePath );\n"
			"\t\t" + *name + "Config cfg{};\n"
			"\t\tcfg.schemaVersion = r.requireSchemaVersion( 1u );\n"
			"\t\tcfg.enabled = r.requireBool( \"enabled\" );\n"
			"\t\tif ( auto st = r.finishStrict(); !st ) return engine::core::configErr<" + *name + "Config>( std::move( st ).error() );\n"
			"\t\treturn engine::core::configOk<" + *name + "Config>( cfg );\n"
			"\t}\n"
			"};\n\n"
			"} // namespace engine::" + nsDomain + "\n";

		std::string configContent =
			"{\n"
			"  \"schema_version\": 1,\n"
			"  \"enabled\": true\n"
			"}\n";

		std::string testContent =
			"#include \"Engine/" + *domain + "/" + *name + ".hpp\"\n"
			"#include <cstdio>\n\n"
			"int main() {\n"
			"\tengine::" + nsDomain + "::" + *name + "Config cfg{};\n"
			"\tif ( cfg.schemaVersion != 1u || !cfg.enabled ) return 1;\n"
			"\tstd::printf( \"" + *name + "Test: ALL PASSED\\n\" );\n"
			"\treturn 0;\n"
			"}\n";

		std::vector<std::pair<std::string, std::string>> planned = {
			{ headerRel, headerContent },
			{ configRel, configContent },
		};
		if ( withTest ) planned.emplace_back( testRel, testContent );

		std::error_code ec;
		std::vector<std::string> collisions;
		for ( const auto& item : planned ) {
			if ( std::filesystem::exists( svc.workspace.path( item.first ), ec ) ) collisions.push_back( item.first );
		}
		if ( !collisions.empty() ) {
			return CallOutcome::fromResult( ToolResult::error( "Refusing to overwrite existing file: " + collisions.front() ) );
		}

		std::vector<Json> filesOut;
		for ( const auto& [rel, content] : planned ) {
			if ( !dryRun ) {
				if ( !writeFileAtomic( svc.workspace.path( rel ), content ) ) {
					return CallOutcome::fromResult( ToolResult::error( "Failed writing " + rel ) );
				}
			}
			filesOut.push_back( Json::pairs( {
				{ "path", rel },
				{ "bytes", Json::integer( static_cast<int64_t>( content.size() ) ) },
				{ "written", !dryRun },
				{ "preview", content },
			} ) );
		}
		if ( !dryRun ) svc.invalidateRepositoryCache();

		return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
			{ "dry_run", dryRun },
			{ "domain", *domain },
			{ "name", *name },
			{ "files", Json::array( std::move( filesOut ) ) },
			{ "nextStep", dryRun ? "Pass dry_run: false to create these files, then register the test in ENGINE_CPP_TEST_NAMES."
								 : "Add " + *name + "Test to ENGINE_CPP_TEST_NAMES in OrraMetal/Makefile and run lint." },
		} ) ) );
	}

	// 11. dag
	static CallOutcome runDag( CoreServices& svc, const CallContext& ctx ) {
		if ( auto& h = EngineDXHooks::global().dag ) {
			if ( auto r = h( svc, ctx ) ) return std::move( *r );
		}
		std::string action = ctx.arguments["action"].stringValue().value_or( "status" );
		if ( action != "status" && action != "builds" && action != "diff" ) {
			return CallOutcome::fromResult( ToolResult::error( "action must be status, builds, or diff." ) );
		}
		namespace fs = std::filesystem;
		auto countDir = [&]( const std::string& rel ) -> std::pair<int64_t, int64_t> {
			int64_t files = 0, bytes = 0;
			std::error_code ec;
			std::string full = svc.workspace.path( rel );
			if ( !fs::is_directory( full, ec ) ) return { 0, 0 };
			for ( fs::recursive_directory_iterator it( full, ec ), end; !ec && it != end; it.increment( ec ) ) {
				if ( !it->is_regular_file( ec ) ) continue;
				++files;
				bytes += static_cast<int64_t>( it->file_size( ec ) );
				if ( files >= 200000 ) break;
			}
			return { files, bytes };
		};

		auto listBuilds = [&]() -> std::vector<std::pair<std::string, double>> {
			std::vector<std::pair<std::string, double>> out;
			std::error_code ec;
			std::string dir = svc.workspace.path( "Saved/OrraMetal/Builds" );
			if ( !fs::is_directory( dir, ec ) ) return out;
			for ( const auto& e : fs::directory_iterator( dir, ec ) ) {
				std::string fn = e.path().filename().string();
				if ( !endsWith( fn, ".json" ) ) continue;
				out.emplace_back( fn.substr( 0, fn.size() - 5 ), fileMtimeSeconds( e.path().string() ).value_or( 0.0 ) );
			}
			std::sort( out.begin(), out.end(), []( const auto& a, const auto& b ) { return a.second > b.second; } );
			return out;
		};

		if ( action == "status" ) {
			auto [storeFiles, storeBytes] = countDir( "Saved/OrraDag" );
			int64_t blobs = countDir( "Saved/OrraDag/cas/blobs" ).first;
			int64_t versions = countDir( "Saved/OrraDag/versions" ).first;
			auto builds = listBuilds();
			std::string bin = svc.workspace.path( "Saved/OrraMetal/orra-dag" );
			JsonObject out;
			out.set( "orraDagBuilt", ::access( bin.c_str(), X_OK ) == 0 );
			if ( auto mt = fileMtimeSeconds( bin ) ) out.set( "orraDagBuiltAt", iso8601Utc( *mt ) );
			out.set( "storeFiles", Json::integer( storeFiles ) );
			out.set( "storeBytes", Json::integer( storeBytes ) );
			out.set( "casBlobs", Json::integer( blobs ) );
			out.set( "versions", Json::integer( versions ) );
			out.set( "buildRecords", Json::integer( static_cast<int64_t>( builds.size() ) ) );
			if ( !builds.empty() ) out.set( "latestBuildId", builds.front().first );
			return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
		}

		auto builds = listBuilds();
		if ( action == "builds" ) {
			std::vector<Json> arr;
			for ( size_t i = 0; i < builds.size() && i < 20; ++i ) {
				arr.push_back( Json::pairs( { { "id", builds[i].first }, { "date", iso8601Utc( builds[i].second ) } } ) );
			}
			return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
				{ "count", Json::integer( static_cast<int64_t>( builds.size() ) ) },
				{ "builds", Json::array( std::move( arr ) ) },
			} ) ) );
		}

		// diff two builds (or latest vs second-latest)
		std::string idA = ctx.arguments["from"].stringValue().value_or( builds.size() >= 2 ? builds[1].first : "" );
		std::string idB = ctx.arguments["to"].stringValue().value_or( builds.size() >= 1 ? builds[0].first : "" );
		if ( idA.empty() || idB.empty() ) {
			return CallOutcome::fromResult( ToolResult::error( "Need at least two build records (or explicit from/to ids) under Saved/OrraMetal/Builds." ) );
		}
		auto loadBuild = [&]( const std::string& id ) -> std::optional<Json> {
			auto txt = readTextFile( svc.workspace.path( "Saved/OrraMetal/Builds/" + id + ".json" ) );
			return txt ? Json::tryParse( *txt ) : std::nullopt;
		};
		auto ba = loadBuild( idA ), bb = loadBuild( idB );
		if ( !ba || !bb ) return CallOutcome::fromResult( ToolResult::error( "Could not read build record(s)." ) );
		const auto* da = ( *ba )["sha256"].objectPtr();
		const auto* db = ( *bb )["sha256"].objectPtr();
		std::vector<std::string> changed, added, removed;
		if ( da && db ) {
			for ( const auto& m : db->members() ) {
				const Json* old = da->findPtr( m.key );
				if ( !old ) added.push_back( m.key );
				else if ( *old != m.value() ) changed.push_back( m.key );
			}
			for ( const auto& m : da->members() ) {
				if ( !db->contains( m.key ) ) removed.push_back( m.key );
			}
		}
		std::sort( changed.begin(), changed.end() );
		std::sort( added.begin(), added.end() );
		std::sort( removed.begin(), removed.end() );
		return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
			{ "from", idA }, { "to", idB },
			{ "changed", Json::stringArray( changed ) },
			{ "added", Json::stringArray( added ) },
			{ "removed", Json::stringArray( removed ) },
			{ "compilerChanged", ( *ba )["compile_sha256"] != ( *bb )["compile_sha256"] },
		} ) ) );
	}

	// 12. suite (always serialized via JobStore + Tools/orra lock)
	static CallOutcome runSuite( CoreServices& svc, const CallContext& ctx ) {
		if ( auto& h = EngineDXHooks::global().suite ) {
			if ( auto r = h( svc, ctx ) ) return std::move( *r );
		}
		std::string action = ctx.arguments["action"].stringValue().value_or( "list" );
		if ( action != "list" && action != "run" ) {
			return CallOutcome::fromResult( ToolResult::error( "action must be list or run." ) );
		}

		// Parse Makefile test groups (ENGINE_CPP_TEST_NAMES, ENGINE_MM_TEST_NAMES, TEST_NAMES).
		auto parseMakeVar = [&]( const std::string& varName ) -> std::vector<std::string> {
			std::vector<std::string> out;
			auto txt = readTextFile( svc.workspace.path( "OrraMetal/Makefile" ) );
			if ( !txt ) return out;
			for ( const auto& line : splitChar( *txt, '\n' ) ) {
				std::string t = trim( line );
				if ( !startsWith( t, varName ) ) continue;
				size_t eq = t.find( '=' );
				if ( eq == std::string::npos ) continue;
				for ( const auto& tok : splitChar( t.substr( eq + 1 ), ' ' ) ) {
					if ( Workspace::isValidTestName( tok ) ) out.push_back( tok );
				}
			}
			std::sort( out.begin(), out.end() );
			out.erase( std::unique( out.begin(), out.end() ), out.end() );
			return out;
		};

		auto engineCpp = parseMakeVar( "ENGINE_CPP_TEST_NAMES" );
		auto engineMm = parseMakeVar( "ENGINE_MM_TEST_NAMES" );
		auto gameTests = parseMakeVar( "TEST_NAMES" );

		if ( action == "list" ) {
			return CallOutcome::fromResult( ToolResult::value( Json::pairs( {
				{ "suites", Json::pairs( {
					{ "engine_cpp", Json::pairs( { { "count", Json::integer( static_cast<int64_t>( engineCpp.size() ) ) }, { "sample", Json::stringArray( std::vector<std::string>( engineCpp.begin(), engineCpp.begin() + std::min<size_t>( 8, engineCpp.size() ) ) ) } } ) },
					{ "engine_mm", Json::pairs( { { "count", Json::integer( static_cast<int64_t>( engineMm.size() ) ) }, { "sample", Json::stringArray( std::vector<std::string>( engineMm.begin(), engineMm.begin() + std::min<size_t>( 8, engineMm.size() ) ) ) } } ) },
					{ "game", Json::pairs( { { "count", Json::integer( static_cast<int64_t>( gameTests.size() ) ) }, { "sample", Json::stringArray( std::vector<std::string>( gameTests.begin(), gameTests.begin() + std::min<size_t>( 8, gameTests.size() ) ) ) } } ) },
					{ "smoke", Json::pairs( { { "count", Json::integer( 2 ) }, { "tests", Json::stringArray( { "RemoteProtocolTest", "ConfigSystemTest" } ) } } ) },
				} ) },
			} ) ) );
		}

		// run: serialized through JobStore + Tools/orra lock
		auto seconds = CoreTools::waitSeconds( ctx, 60 );
		if ( !seconds ) return CallOutcome::fromResult( ToolResult::error( "wait_seconds must be 0 to 600." ) );
		if ( auto blocked = CoreTools::blockedByGame( svc, ctx, "a test suite" ) ) {
			return CallOutcome::fromResult( ToolResult::error( *blocked ) );
		}

		std::vector<std::string> selected;
		if ( const auto* namesArr = ctx.arguments["names"].arrayPtr() ) {
			for ( const auto& item : *namesArr ) {
				if ( auto s = item.stringValue() ) selected.push_back( *s );
			}
		} else {
			std::string group = ctx.arguments["suite"].stringValue().value_or( "smoke" );
			if ( group == "smoke" ) selected = { "RemoteProtocolTest", "ConfigSystemTest" };
			else if ( group == "engine_cpp" ) selected = engineCpp;
			else if ( group == "engine_mm" ) selected = engineMm;
			else if ( group == "game" ) selected = gameTests;
			else return CallOutcome::fromResult( ToolResult::error( "Unknown suite '" + group + "'. Choose smoke, engine_cpp, engine_mm, game, or pass explicit names." ) );
		}
		if ( auto filter = ctx.arguments["filter"].stringValue(); filter && !filter->empty() ) {
			std::string low = toLower( *filter );
			std::vector<std::string> filtered;
			for ( const auto& n : selected ) if ( toLower( n ).find( low ) != std::string::npos ) filtered.push_back( n );
			selected = std::move( filtered );
		}
		if ( selected.empty() ) return CallOutcome::fromResult( ToolResult::error( "No tests matched the requested suite/filter." ) );
		if ( selected.size() > 32 ) {
			return CallOutcome::fromResult( ToolResult::error( "Refusing to run " + std::to_string( selected.size() ) +
															   " tests in one suite call (max 32). Narrow with filter or explicit names." ) );
		}

		auto known = svc.workspace.testNames();
		auto rules = svc.workspace.testsWithRules();
		for ( const auto& n : selected ) {
			if ( std::find( known.begin(), known.end(), n ) == known.end() ) {
				return CallOutcome::fromResult( ToolResult::error( "Unknown test program: " + n ) );
			}
			if ( !rules.empty() && rules.count( n ) == 0 ) {
				return CallOutcome::fromResult( ToolResult::error( n + " has no Makefile rule in ENGINE_MM_TEST_NAMES / ENGINE_CPP_TEST_NAMES / TEST_NAMES." ) );
			}
		}

		std::string script;
		for ( size_t i = 0; i < selected.size(); ++i ) {
			if ( i > 0 ) script += " && \\\n";
			script += "echo " + shellQuote( "[job] " + selected[i] ) + " && " + svc.workspace.testScript( selected[i] );
		}
		try {
			std::string title = "Suite (" + std::to_string( selected.size() ) + " tests)";
			Job j = svc.jobs.start( "suite", title, script, {}, svc.workspace.testJobClass( selected ) );
			if ( ctx.supportsTasks ) return CallOutcome::fromTask( j );
			Job latest = CoreTools::waitForJob( svc, j, *seconds, ctx, []( const Job& cur ) { return cur.isFinished(); } );
			if ( latest.isFinished() ) return CallOutcome::fromResult( CoreTools::reportJob( svc, latest ) );
			return CallOutcome::fromResult( CoreTools::jobHandle( svc, latest, "The test suite is still running under the shared job lock. Check it with the job tool." ) );
		} catch ( const std::exception& e ) {
			return CallOutcome::fromResult( ToolResult::error( e.what() ) );
		}
	}

	// 13. import_asset (Native engine::importers::StandardAssetImporter)
	static CallOutcome runImportAsset( CoreServices& svc, const CallContext& ctx ) {
		if ( auto& h = EngineDXHooks::global().importAsset ) {
			if ( auto r = h( svc, ctx ) ) return std::move( *r );
		}
		auto rawPath = ctx.arguments["path"].stringValue();
		if ( !rawPath || rawPath->empty() ) {
			JsonObject errObj;
			errObj.set( "ok", false );
			errObj.set( "tool", "import_asset" );
			errObj.set( "error_code", "InvalidArgument" );
			errObj.set( "error", "path is required (path to glTF, GLB, USD/USDA/USDC/USDZ, FBX, or Alembic asset)." );
			ToolResult tr = ToolResult::value( Json::object( std::move( errObj ) ) );
			tr.isError = true;
			return CallOutcome::fromResult( std::move( tr ) );
		}

		engine::importers::StandardAssetImportersConfig cfg{};
		{
			engine::core::ConfigRegistry reg( std::filesystem::path( svc.workspace.path( "OrraMetal" ) ) );
			if ( auto cfgRes = engine::importers::StandardAssetImportersConfig::loadDefaultConfig( reg ); cfgRes ) {
				cfg = *cfgRes.value();
			} else if ( cfgRes.error().code != engine::core::ConfigErrorCode::FileNotFound ) {
				JsonObject errObj;
				errObj.set( "ok", false );
				errObj.set( "tool", "import_asset" );
				errObj.set( "error_code", "ConfigError" );
				errObj.set( "error", cfgRes.error().format() );
				ToolResult tr = ToolResult::value( Json::object( std::move( errObj ) ) );
				tr.isError = true;
				return CallOutcome::fromResult( std::move( tr ) );
			}
		}

		const std::filesystem::path resolvedPath = resolveInputPath( svc.workspace, *rawPath );
		engine::importers::StandardAssetImporter importer( cfg );
		auto res = importer.importFile( resolvedPath );
		if ( !res ) {
			const auto& e = res.error();
			JsonObject errObj;
			errObj.set( "ok", false );
			errObj.set( "tool", "import_asset" );
			errObj.set( "path", resolvedPath.string() );
			errObj.set( "error_code", std::string( engine::importers::importErrorCodeName( e.code ) ) );
			errObj.set( "format", std::string( engine::importers::importFormatName( e.format ) ) );
			errObj.set( "byte_offset", Json::integer( static_cast<int64_t>( e.byteOffset ) ) );
			errObj.set( "context", e.context );
			errObj.set( "error", e.formatError() );
			ToolResult tr = ToolResult::value( Json::object( std::move( errObj ) ) );
			tr.isError = true;
			return CallOutcome::fromResult( std::move( tr ) );
		}

		const auto& scene = res.value();
		int64_t totalPrimitiveRanges = 0;
		int64_t totalVertices = 0;
		int64_t totalIndices = 0;

		std::vector<Json> meshesJson;
		meshesJson.reserve( scene.meshes.size() );
		for ( const auto& m : scene.meshes ) {
			totalPrimitiveRanges += static_cast<int64_t>( m.primitiveRanges.size() );
			totalVertices += static_cast<int64_t>( m.positions.size() );
			totalIndices += static_cast<int64_t>( m.indices.size() );

			std::vector<Json> rangesJson;
			rangesJson.reserve( m.primitiveRanges.size() );
			for ( const auto& pr : m.primitiveRanges ) {
				JsonObject rObj;
				rObj.set( "name", pr.name );
				rObj.set( "first_index", Json::integer( static_cast<int64_t>( pr.firstIndex ) ) );
				rObj.set( "index_count", Json::integer( static_cast<int64_t>( pr.indexCount ) ) );
				rObj.set( "first_vertex", Json::integer( static_cast<int64_t>( pr.firstVertex ) ) );
				rObj.set( "vertex_count", Json::integer( static_cast<int64_t>( pr.vertexCount ) ) );
				rObj.set( "material_index", Json::integer( static_cast<int64_t>( pr.materialIndex ) ) );
				rObj.set( "topology_mode", Json::integer( static_cast<int64_t>( pr.topologyMode ) ) );
				rangesJson.push_back( Json::object( std::move( rObj ) ) );
			}

			JsonObject mObj;
			mObj.set( "name", m.name );
			mObj.set( "material_index", Json::integer( static_cast<int64_t>( m.materialIndex ) ) );
			mObj.set( "vertex_count", Json::integer( static_cast<int64_t>( m.positions.size() ) ) );
			mObj.set( "index_count", Json::integer( static_cast<int64_t>( m.indices.size() ) ) );
			mObj.set( "normal_count", Json::integer( static_cast<int64_t>( m.normals.size() ) ) );
			mObj.set( "tangent_count", Json::integer( static_cast<int64_t>( m.tangents.size() ) ) );
			mObj.set( "uv0_count", Json::integer( static_cast<int64_t>( m.uv0.size() ) ) );
			mObj.set( "skin_weight_count", Json::integer( static_cast<int64_t>( m.skinWeights.size() ) ) );
			mObj.set( "morph_target_count", Json::integer( static_cast<int64_t>( m.morphTargets.size() ) ) );
			mObj.set( "primitive_ranges", Json::array( std::move( rangesJson ) ) );
			meshesJson.push_back( Json::object( std::move( mObj ) ) );
		}

		std::vector<Json> depsJson;
		depsJson.reserve( scene.provenance.dependencies.size() );
		for ( const auto& dep : scene.provenance.dependencies ) {
			JsonObject dObj;
			dObj.set( "path_or_uri", dep.pathOrUri );
			dObj.set( "role", dep.role );
			dObj.set( "byte_size", Json::integer( static_cast<int64_t>( dep.byteSize ) ) );
			dObj.set( "sha256", dep.sha256Hex );
			dObj.set( "embedded", Json::boolean( dep.embedded ) );
			depsJson.push_back( Json::object( std::move( dObj ) ) );
		}

		std::vector<Json> matsJson;
		matsJson.reserve( scene.materials.size() );
		for ( const auto& mat : scene.materials ) {
			JsonObject matObj;
			matObj.set( "name", mat.name );
			matObj.set( "metallic", Json::number( static_cast<double>( mat.metallicFactor ) ) );
			matObj.set( "roughness", Json::number( static_cast<double>( mat.roughnessFactor ) ) );
			matObj.set( "clearcoat", Json::number( static_cast<double>( mat.clearcoatFactor ) ) );
			matObj.set( "transmission", Json::number( static_cast<double>( mat.transmissionFactor ) ) );
			matObj.set( "ior", Json::number( static_cast<double>( mat.ior ) ) );
			matObj.set( "alpha_mode", mat.alphaMode );
			matObj.set( "double_sided", Json::boolean( mat.doubleSided ) );
			matsJson.push_back( Json::object( std::move( matObj ) ) );
		}

		std::vector<Json> skelsJson;
		skelsJson.reserve( scene.skeletons.size() );
		for ( const auto& sk : scene.skeletons ) {
			JsonObject sObj;
			sObj.set( "name", sk.name );
			sObj.set( "root_node_index", Json::integer( static_cast<int64_t>( sk.rootNodeIndex ) ) );
			sObj.set( "joint_count", Json::integer( static_cast<int64_t>( sk.jointNodeIndices.size() ) ) );
			skelsJson.push_back( Json::object( std::move( sObj ) ) );
		}

		std::vector<Json> animsJson;
		animsJson.reserve( scene.animations.size() );
		for ( const auto& anim : scene.animations ) {
			JsonObject aObj;
			aObj.set( "name", anim.name );
			aObj.set( "duration_sec", Json::number( static_cast<double>( anim.durationSec ) ) );
			aObj.set( "channel_count", Json::integer( static_cast<int64_t>( anim.channels.size() ) ) );
			animsJson.push_back( Json::object( std::move( aObj ) ) );
		}

		std::vector<Json> imgsJson;
		imgsJson.reserve( scene.images.size() );
		for ( const auto& img : scene.images ) {
			JsonObject iObj;
			iObj.set( "name", img.name );
			iObj.set( "uri", img.uri );
			iObj.set( "mime_type", img.mimeType );
			iObj.set( "byte_size", Json::integer( static_cast<int64_t>( img.bytes.size() ) ) );
			iObj.set( "sha256", img.contentSha256Hex );
			imgsJson.push_back( Json::object( std::move( iObj ) ) );
		}

		JsonObject provObj;
		provObj.set( "format", std::string( engine::importers::importFormatName( scene.provenance.format ) ) );
		provObj.set( "format_version", scene.provenance.formatVersion );
		provObj.set( "generator", scene.provenance.generator );
		provObj.set( "source_byte_size", Json::integer( static_cast<int64_t>( scene.provenance.sourceByteSize ) ) );
		provObj.set( "sha256", scene.provenance.sha256Hex );
		provObj.set( "combined_dependency_sha256", scene.provenance.combinedDependencySha256Hex );
		provObj.set( "dependency_count", Json::integer( static_cast<int64_t>( scene.provenance.dependencies.size() ) ) );
		provObj.set( "dependencies", Json::array( std::move( depsJson ) ) );

		JsonObject countsObj;
		countsObj.set( "meshes", Json::integer( static_cast<int64_t>( scene.meshes.size() ) ) );
		countsObj.set( "primitive_ranges", Json::integer( totalPrimitiveRanges ) );
		countsObj.set( "vertices", Json::integer( totalVertices ) );
		countsObj.set( "indices", Json::integer( totalIndices ) );
		countsObj.set( "materials", Json::integer( static_cast<int64_t>( scene.materials.size() ) ) );
		countsObj.set( "nodes", Json::integer( static_cast<int64_t>( scene.nodes.size() ) ) );
		countsObj.set( "skeletons", Json::integer( static_cast<int64_t>( scene.skeletons.size() ) ) );
		countsObj.set( "animations", Json::integer( static_cast<int64_t>( scene.animations.size() ) ) );
		countsObj.set( "hair_grooms", Json::integer( static_cast<int64_t>( scene.hairGrooms.size() ) ) );
		countsObj.set( "embedded_images", Json::integer( static_cast<int64_t>( scene.images.size() ) ) );

		JsonObject out;
		out.set( "ok", true );
		out.set( "tool", "import_asset" );
		out.set( "path", resolvedPath.string() );
		out.set( "provenance", Json::object( std::move( provObj ) ) );
		out.set( "counts", Json::object( std::move( countsObj ) ) );
		out.set( "meshes", Json::array( std::move( meshesJson ) ) );
		out.set( "materials", Json::array( std::move( matsJson ) ) );
		out.set( "skeletons", Json::array( std::move( skelsJson ) ) );
		out.set( "animations", Json::array( std::move( animsJson ) ) );
		out.set( "embedded_images", Json::array( std::move( imgsJson ) ) );
		return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
	}

	// 14. compile_material_graph (Native engine::materials::graph::MaterialGraphCompiler)
	static CallOutcome runCompileMaterialGraph( CoreServices& svc, const CallContext& ctx ) {
		if ( auto& h = EngineDXHooks::global().compileMaterialGraph ) {
			if ( auto r = h( svc, ctx ) ) return std::move( *r );
		}
		auto pathArg = ctx.arguments["path"].stringValue();
		auto jsonArg = ctx.arguments["graph_json"].stringValue();
		const bool includeSource = ctx.arguments["include_source"].boolValue().value_or( true );

		std::string jsonText;
		std::string sourceLabel;
		if ( jsonArg && !jsonArg->empty() ) {
			jsonText = *jsonArg;
			sourceLabel = ( pathArg && !pathArg->empty() ) ? *pathArg : std::string( "<inline_graph.json>" );
		} else if ( pathArg && !pathArg->empty() ) {
			const std::filesystem::path resolvedPath = resolveInputPath( svc.workspace, *pathArg );
			sourceLabel = resolvedPath.string();
			auto txt = readTextFile( sourceLabel );
			if ( !txt ) {
				JsonObject errObj;
				errObj.set( "ok", false );
				errObj.set( "tool", "compile_material_graph" );
				errObj.set( "source", sourceLabel );
				errObj.set( "error_code", "IoError" );
				errObj.set( "osl_rejected", false );
				errObj.set( "error", "Failed to read material graph JSON file: " + sourceLabel );
				ToolResult tr = ToolResult::value( Json::object( std::move( errObj ) ) );
				tr.isError = true;
				return CallOutcome::fromResult( std::move( tr ) );
			}
			jsonText = std::move( *txt );
		} else {
			JsonObject errObj;
			errObj.set( "ok", false );
			errObj.set( "tool", "compile_material_graph" );
			errObj.set( "error_code", "InvalidArgument" );
			errObj.set( "osl_rejected", false );
			errObj.set( "error", "Provide either 'path' (material graph JSON file) or 'graph_json' (inline JSON text)." );
			ToolResult tr = ToolResult::value( Json::object( std::move( errObj ) ) );
			tr.isError = true;
			return CallOutcome::fromResult( std::move( tr ) );
		}

		engine::materials::graph::MaterialGraphCompilerConfig cfg{};
		{
			engine::core::ConfigRegistry reg( std::filesystem::path( svc.workspace.path( "OrraMetal" ) ) );
			if ( auto cfgRes = engine::materials::graph::MaterialGraphCompilerConfig::loadDefaultConfig( reg ); cfgRes ) {
				cfg = *cfgRes.value();
			} else if ( cfgRes.error().code != engine::core::ConfigErrorCode::FileNotFound ) {
				JsonObject errObj;
				errObj.set( "ok", false );
				errObj.set( "tool", "compile_material_graph" );
				errObj.set( "source", sourceLabel );
				errObj.set( "error_code", "ConfigError" );
				errObj.set( "osl_rejected", false );
				errObj.set( "error", cfgRes.error().format() );
				ToolResult tr = ToolResult::value( Json::object( std::move( errObj ) ) );
				tr.isError = true;
				return CallOutcome::fromResult( std::move( tr ) );
			}
		}

		auto res = engine::materials::graph::MaterialGraphCompiler::compileJson( jsonText, cfg, sourceLabel );
		if ( !res ) {
			const auto& d = res.error();
			const bool oslRejected = ( d.code == engine::materials::graph::GraphErrorCode::ForbiddenOslNode );
			JsonObject errObj;
			errObj.set( "ok", false );
			errObj.set( "tool", "compile_material_graph" );
			errObj.set( "source", sourceLabel );
			errObj.set( "error_code", std::string( engine::materials::graph::graphErrorCodeName( d.code ) ) );
			errObj.set( "node_path", d.nodePath );
			errObj.set( "osl_rejected", Json::boolean( oslRejected ) );
			errObj.set( "error", d.format() );
			ToolResult tr = ToolResult::value( Json::object( std::move( errObj ) ) );
			tr.isError = true;
			return CallOutcome::fromResult( std::move( tr ) );
		}

		const auto& compiled = res.value();
		JsonObject entriesObj;
		entriesObj.set( "eval_function", compiled.evalFunctionName );
		entriesObj.set( "tile_kernel", compiled.kernelFunctionName );
		entriesObj.set( "vis_primary_kernel", compiled.visPrimaryKernelName );
		entriesObj.set( "vis_overflow_kernel", compiled.visOverflowKernelName );

		JsonObject statsObj;
		statsObj.set( "total_node_count", Json::integer( static_cast<int64_t>( compiled.totalNodeCount ) ) );
		statsObj.set( "live_node_count", Json::integer( static_cast<int64_t>( compiled.liveNodeCount ) ) );
		statsObj.set( "texture_slot_count", Json::integer( static_cast<int64_t>( compiled.textureSlotCount ) ) );
		statsObj.set( "uses_textures", Json::boolean( compiled.usesTextures ) );
		statsObj.set( "metal_source_bytes", Json::integer( static_cast<int64_t>( compiled.metalSource.size() ) ) );
		statsObj.set( "metal_source_lines", Json::integer( countTextLines( compiled.metalSource ) ) );

		std::vector<Json> slotsJson;
		slotsJson.reserve( compiled.requiredTextureSlots.size() );
		for ( uint32_t slot : compiled.requiredTextureSlots ) {
			slotsJson.push_back( Json::integer( static_cast<int64_t>( slot ) ) );
		}

		JsonObject wfObj;
		wfObj.set( "passed", Json::boolean( compiled.whiteFurnace.passed ) );
		wfObj.set( "evaluated_probes", Json::integer( static_cast<int64_t>( compiled.whiteFurnace.evaluatedProbes ) ) );
		wfObj.set( "evaluated_angles", Json::integer( static_cast<int64_t>( compiled.whiteFurnace.evaluatedAngles ) ) );
		wfObj.set( "hemisphere_samples_per_angle", Json::integer( static_cast<int64_t>( compiled.whiteFurnace.hemisphereSamplesPerAngle ) ) );
		wfObj.set( "max_analytical_albedo", Json::number( static_cast<double>( compiled.whiteFurnace.maxAnalyticalAlbedo ) ) );
		wfObj.set( "max_numerical_albedo", Json::number( static_cast<double>( compiled.whiteFurnace.maxNumericalAlbedo ) ) );
		wfObj.set( "max_energy_budget_sum", Json::number( static_cast<double>( compiled.whiteFurnace.maxEnergyBudgetSum ) ) );
		wfObj.set( "min_observed_radiance", Json::number( static_cast<double>( compiled.whiteFurnace.minObservedRadiance ) ) );
		wfObj.set( "diagnostic", compiled.whiteFurnace.diagnostic );

		JsonObject out;
		out.set( "ok", true );
		out.set( "tool", "compile_material_graph" );
		out.set( "source", sourceLabel );
		out.set( "graph_name", compiled.graphName );
		out.set( "sanitized_name", compiled.sanitizedName );
		out.set( "content_sha256", compiled.contentSha256Hex );
		out.set( "content_hash64_hex", formatHex64( compiled.contentHash64 ) );
		out.set( "osl_check_passed", true );
		out.set( "entry_points", Json::object( std::move( entriesObj ) ) );
		out.set( "stats", Json::object( std::move( statsObj ) ) );
		out.set( "required_texture_slots", Json::array( std::move( slotsJson ) ) );
		out.set( "white_furnace", Json::object( std::move( wfObj ) ) );
		if ( includeSource ) {
			out.set( "metal_source", compiled.metalSource );
		}
		return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
	}

	// 15. compile_script (Native engine::scripting::OrraScriptCompiler)
	static CallOutcome runCompileScript( CoreServices& svc, const CallContext& ctx ) {
		if ( auto& h = EngineDXHooks::global().compileScript ) {
			if ( auto r = h( svc, ctx ) ) return std::move( *r );
		}
		auto pathArg = ctx.arguments["path"].stringValue();
		auto srcArg = ctx.arguments["source"].stringValue();
		auto fileNameArg = ctx.arguments["file_name"].stringValue();

		std::string sourceText;
		std::string fileLabel;
		if ( srcArg.has_value() ) {
			sourceText = *srcArg;
			if ( fileNameArg && !fileNameArg->empty() ) {
				fileLabel = *fileNameArg;
			} else if ( pathArg && !pathArg->empty() ) {
				fileLabel = *pathArg;
			} else {
				fileLabel = "<inline>.os";
			}
		} else if ( pathArg && !pathArg->empty() ) {
			const std::filesystem::path resolvedPath = resolveInputPath( svc.workspace, *pathArg );
			fileLabel = ( fileNameArg && !fileNameArg->empty() ) ? *fileNameArg : resolvedPath.string();
			auto txt = readTextFile( resolvedPath.string() );
			if ( !txt ) {
				JsonObject errObj;
				errObj.set( "ok", false );
				errObj.set( "tool", "compile_script" );
				errObj.set( "file", resolvedPath.string() );
				errObj.set( "error_code", "IoError" );
				errObj.set( "diagnostic_count", Json::integer( 0 ) );
				errObj.set( "diagnostics", Json::array() );
				errObj.set( "error", "Failed to read OrraScript source file: " + resolvedPath.string() );
				ToolResult tr = ToolResult::value( Json::object( std::move( errObj ) ) );
				tr.isError = true;
				return CallOutcome::fromResult( std::move( tr ) );
			}
			sourceText = std::move( *txt );
		} else {
			JsonObject errObj;
			errObj.set( "ok", false );
			errObj.set( "tool", "compile_script" );
			errObj.set( "error_code", "InvalidArgument" );
			errObj.set( "diagnostic_count", Json::integer( 0 ) );
			errObj.set( "diagnostics", Json::array() );
			errObj.set( "error", "Provide either 'path' (OrraScript .os file) or 'source' (inline OrraScript code)." );
			ToolResult tr = ToolResult::value( Json::object( std::move( errObj ) ) );
			tr.isError = true;
			return CallOutcome::fromResult( std::move( tr ) );
		}

		engine::scripting::OrraScriptCompilerConfig cfg{};
		{
			engine::core::ConfigRegistry reg( std::filesystem::path( svc.workspace.path( "OrraMetal" ) ) );
			if ( auto cfgRes = engine::scripting::OrraScriptCompilerConfig::loadDefaultConfig( reg ); cfgRes ) {
				cfg = *cfgRes.value();
			} else if ( cfgRes.error().code != engine::core::ConfigErrorCode::FileNotFound ) {
				JsonObject errObj;
				errObj.set( "ok", false );
				errObj.set( "tool", "compile_script" );
				errObj.set( "file", fileLabel );
				errObj.set( "error_code", "ConfigError" );
				errObj.set( "diagnostic_count", Json::integer( 0 ) );
				errObj.set( "diagnostics", Json::array() );
				errObj.set( "error", cfgRes.error().format() );
				ToolResult tr = ToolResult::value( Json::object( std::move( errObj ) ) );
				tr.isError = true;
				return CallOutcome::fromResult( std::move( tr ) );
			}
		}

		engine::scripting::OrraScriptCompiler compiler( cfg );
		const auto compiled = compiler.compile( sourceText, fileLabel );

		std::vector<Json> diagsJson;
		diagsJson.reserve( compiled.diagnostics.size() );
		for ( const auto& d : compiled.diagnostics ) {
			JsonObject dObj;
			dObj.set( "file", d.file );
			dObj.set( "line", Json::integer( static_cast<int64_t>( d.line ) ) );
			dObj.set( "col", Json::integer( static_cast<int64_t>( d.col ) ) );
			dObj.set( "code", std::string( engine::scripting::diagnosticCodeName( d.code ) ) );
			dObj.set( "message", d.message );
			dObj.set( "formatted", d.format() );
			diagsJson.push_back( Json::object( std::move( dObj ) ) );
		}

		JsonObject out;
		out.set( "ok", Json::boolean( compiled.ok ) );
		out.set( "tool", "compile_script" );
		out.set( "file", fileLabel );
		out.set( "diagnostic_count", Json::integer( static_cast<int64_t>( compiled.diagnostics.size() ) ) );
		out.set( "diagnostics", Json::array( std::move( diagsJson ) ) );

		if ( compiled.ok ) {
			const auto& mod = compiled.module;
			JsonObject countsObj;
			countsObj.set( "instructions", Json::integer( static_cast<int64_t>( mod.code.size() ) ) );
			countsObj.set( "vm_bytecode_ops", Json::integer( static_cast<int64_t>( mod.vmProgram.code.size() ) ) );
			countsObj.set( "functions", Json::integer( static_cast<int64_t>( mod.functions.size() ) ) );
			countsObj.set( "globals", Json::integer( static_cast<int64_t>( mod.globals.size() ) ) );
			countsObj.set( "structs", Json::integer( static_cast<int64_t>( mod.structs.size() ) ) );
			countsObj.set( "string_pool_entries", Json::integer( static_cast<int64_t>( mod.stringPool.size() ) ) );
			countsObj.set( "required_memory_bytes", Json::integer( static_cast<int64_t>( mod.vmRequiredMemoryBytes ) ) );

			JsonObject optObj;
			optObj.set( "constants_folded", Json::integer( static_cast<int64_t>( mod.optStats.constantsFolded ) ) );
			optObj.set( "jumps_threaded", Json::integer( static_cast<int64_t>( mod.optStats.jumpsThreaded ) ) );
			optObj.set( "dead_jumps_eliminated", Json::integer( static_cast<int64_t>( mod.optStats.deadJumpsEliminated ) ) );
			optObj.set( "instructions_before_opt", Json::integer( static_cast<int64_t>( mod.optStats.instructionsBeforeOpt ) ) );
			optObj.set( "instructions_after_opt", Json::integer( static_cast<int64_t>( mod.optStats.instructionsAfterOpt ) ) );

			std::vector<Json> fnsJson;
			fnsJson.reserve( mod.functions.size() );
			for ( const auto& fn : mod.functions ) {
				JsonObject fObj;
				fObj.set( "name", fn.name );
				fObj.set( "fn_index", Json::integer( static_cast<int64_t>( fn.fnIndex ) ) );
				fObj.set( "entry_pc", Json::integer( static_cast<int64_t>( fn.entryPc ) ) );
				fObj.set( "param_count", Json::integer( static_cast<int64_t>( fn.paramCount ) ) );
				fObj.set( "local_slot_count", Json::integer( static_cast<int64_t>( fn.localSlotCount ) ) );
				fObj.set( "exported", Json::boolean( fn.isExported ) );
				fnsJson.push_back( Json::object( std::move( fObj ) ) );
			}

			std::vector<Json> globalsJson;
			globalsJson.reserve( mod.globals.size() );
			for ( const auto& g : mod.globals ) {
				JsonObject gObj;
				gObj.set( "name", g.name );
				gObj.set( "slot", Json::integer( static_cast<int64_t>( g.slot ) ) );
				gObj.set( "is_mutable", Json::boolean( g.isMutable ) );
				gObj.set( "is_const", Json::boolean( g.isConst ) );
				gObj.set( "exported", Json::boolean( g.isExported ) );
				globalsJson.push_back( Json::object( std::move( gObj ) ) );
			}

			std::vector<Json> structsJson;
			structsJson.reserve( mod.structs.size() );
			for ( const auto& st : mod.structs ) {
				JsonObject sObj;
				sObj.set( "name", st.name );
				sObj.set( "type_id", Json::integer( static_cast<int64_t>( st.typeId ) ) );
				sObj.set( "field_count", Json::integer( static_cast<int64_t>( st.fields.size() ) ) );
				structsJson.push_back( Json::object( std::move( sObj ) ) );
			}

			out.set( "counts", Json::object( std::move( countsObj ) ) );
			out.set( "optimizer", Json::object( std::move( optObj ) ) );
			out.set( "functions", Json::array( std::move( fnsJson ) ) );
			out.set( "globals", Json::array( std::move( globalsJson ) ) );
			out.set( "structs", Json::array( std::move( structsJson ) ) );
			return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
		}

		out.set( "error", compiled.diagnostics.empty() ? std::string( "script compilation failed" )
													   : compiled.diagnostics[0].format() );
		ToolResult tr = ToolResult::value( Json::object( std::move( out ) ) );
		tr.isError = true;
		return CallOutcome::fromResult( std::move( tr ) );
	}

	// 16. inspect_font (Native engine::ui::SfntFontFace + TextShaperAndLayoutEngine)
	static CallOutcome runInspectFont( CoreServices& svc, const CallContext& ctx ) {
		if ( auto& h = EngineDXHooks::global().inspectFont ) {
			if ( auto r = h( svc, ctx ) ) return std::move( *r );
		}
		auto rawPath = ctx.arguments["path"].stringValue();
		if ( !rawPath || rawPath->empty() ) {
			JsonObject errObj;
			errObj.set( "ok", false );
			errObj.set( "tool", "inspect_font" );
			errObj.set( "error_code", "InvalidArgument" );
			errObj.set( "error", "path is required (path to .ttf, .otf, or .ttc font file)." );
			ToolResult tr = ToolResult::value( Json::object( std::move( errObj ) ) );
			tr.isError = true;
			return CallOutcome::fromResult( std::move( tr ) );
		}

		const int64_t faceIdxInt = ctx.arguments["face_index"].intValue().value_or( 0 );
		if ( faceIdxInt < 0 || faceIdxInt > 1024 ) {
			JsonObject errObj;
			errObj.set( "ok", false );
			errObj.set( "tool", "inspect_font" );
			errObj.set( "error_code", "InvalidArgument" );
			errObj.set( "error", "face_index must be in [0, 1024]." );
			ToolResult tr = ToolResult::value( Json::object( std::move( errObj ) ) );
			tr.isError = true;
			return CallOutcome::fromResult( std::move( tr ) );
		}
		const double fontSizePx = ctx.arguments["font_size_px"].doubleValue().value_or( 24.0 );
		if ( !std::isfinite( fontSizePx ) || fontSizePx <= 0.0 || fontSizePx > 1024.0 ) {
			JsonObject errObj;
			errObj.set( "ok", false );
			errObj.set( "tool", "inspect_font" );
			errObj.set( "error_code", "InvalidArgument" );
			errObj.set( "error", "font_size_px must be finite and in (0, 1024]." );
			ToolResult tr = ToolResult::value( Json::object( std::move( errObj ) ) );
			tr.isError = true;
			return CallOutcome::fromResult( std::move( tr ) );
		}
		const std::string sampleText =
			ctx.arguments["sample_text"].stringValue().value_or( "AV To fi fl 0123 \xE2\x80\x94 OrraMetal" );
		const bool strictChecksums = ctx.arguments["strict_checksums"].boolValue().value_or( false );

		engine::ui::FontAndTextEngineConfig cfg{};
		{
			engine::core::ConfigRegistry reg( std::filesystem::path( svc.workspace.path( "OrraMetal" ) ) );
			if ( auto cfgRes = engine::ui::FontAndTextEngineConfig::loadDefaultConfig( reg ); cfgRes ) {
				cfg = *cfgRes.value();
			} else if ( cfgRes.error().code != engine::core::ConfigErrorCode::FileNotFound ) {
				JsonObject errObj;
				errObj.set( "ok", false );
				errObj.set( "tool", "inspect_font" );
				errObj.set( "error_code", "ConfigError" );
				errObj.set( "error", cfgRes.error().format() );
				ToolResult tr = ToolResult::value( Json::object( std::move( errObj ) ) );
				tr.isError = true;
				return CallOutcome::fromResult( std::move( tr ) );
			}
		}

		const std::filesystem::path resolvedPath = resolveInputPath( svc.workspace, *rawPath );
		engine::ui::SfntFontFace face{};
		auto loadRes = face.loadFromFileResult(
			resolvedPath, static_cast<uint32_t>( faceIdxInt ), cfg.enableCoreTextFallback, strictChecksums );
		if ( !loadRes ) {
			const auto& e = loadRes.error();
			JsonObject errObj;
			errObj.set( "ok", false );
			errObj.set( "tool", "inspect_font" );
			errObj.set( "path", resolvedPath.string() );
			errObj.set( "error_code", std::string( fontErrorCodeName( e.code ) ) );
			errObj.set( "error", e.message );
			ToolResult tr = ToolResult::value( Json::object( std::move( errObj ) ) );
			tr.isError = true;
			return CallOutcome::fromResult( std::move( tr ) );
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

		int64_t ligatureClusters = 0;
		int64_t kernedGlyphs = 0;
		int64_t missingGlyphs = 0;
		for ( const auto& g : layoutBuf.glyphs ) {
			if ( g.clusterLen > 1u ) ++ligatureClusters;
			if ( std::fabs( g.kerningPx ) > 1e-5f ) ++kernedGlyphs;
			if ( !g.isWhitespace && g.glyphId == 0u ) ++missingGlyphs;
		}

		const uint32_t corruptChecksums = face.countCorruptTableChecksums();
		const auto& m = face.metrics();

		JsonObject sfntObj;
		sfntObj.set( "table_count", Json::integer( static_cast<int64_t>( face.tableCount() ) ) );
		sfntObj.set( "checksums_valid", Json::boolean( corruptChecksums == 0u ) );
		sfntObj.set( "corrupt_checksum_count", Json::integer( static_cast<int64_t>( corruptChecksums ) ) );
		sfntObj.set( "has_cmap_format4", Json::boolean( face.hasCmapFormat4() ) );
		sfntObj.set( "has_cmap_format12", Json::boolean( face.hasCmapFormat12() ) );
		sfntObj.set( "has_glyf", Json::boolean( m.hasGlyf ) );
		sfntObj.set( "has_cff", Json::boolean( m.hasCff ) );
		sfntObj.set( "has_os2", Json::boolean( m.hasOs2 ) );
		sfntObj.set( "kern_pair_count", Json::integer( static_cast<int64_t>( face.kernPairCount() ) ) );
		sfntObj.set( "gpos_class_subtable_count", Json::integer( static_cast<int64_t>( face.gposClassSubtableCount() ) ) );
		sfntObj.set( "ligature_rule_count", Json::integer( static_cast<int64_t>( face.ligatureRuleCount() ) ) );
		sfntObj.set( "tables_present", Json::stringArray( tablesPresent ) );

		JsonObject metricsObj;
		metricsObj.set( "units_per_em", Json::integer( static_cast<int64_t>( m.unitsPerEm ) ) );
		metricsObj.set( "ascent", Json::integer( static_cast<int64_t>( m.ascent ) ) );
		metricsObj.set( "descent", Json::integer( static_cast<int64_t>( m.descent ) ) );
		metricsObj.set( "line_gap", Json::integer( static_cast<int64_t>( m.lineGap ) ) );
		metricsObj.set( "x_min", Json::integer( static_cast<int64_t>( m.xMin ) ) );
		metricsObj.set( "y_min", Json::integer( static_cast<int64_t>( m.yMin ) ) );
		metricsObj.set( "x_max", Json::integer( static_cast<int64_t>( m.xMax ) ) );
		metricsObj.set( "y_max", Json::integer( static_cast<int64_t>( m.yMax ) ) );
		metricsObj.set( "num_glyphs", Json::integer( static_cast<int64_t>( m.numGlyphs ) ) );
		metricsObj.set( "num_hmetrics", Json::integer( static_cast<int64_t>( m.numHMetrics ) ) );
		metricsObj.set( "weight_class", Json::integer( static_cast<int64_t>( m.weightClass ) ) );
		metricsObj.set( "width_class", Json::integer( static_cast<int64_t>( m.widthClass ) ) );
		metricsObj.set( "x_height", Json::integer( static_cast<int64_t>( m.xHeight ) ) );
		metricsObj.set( "cap_height", Json::integer( static_cast<int64_t>( m.capHeight ) ) );
		metricsObj.set( "is_bold", Json::boolean( m.isBold ) );
		metricsObj.set( "is_italic", Json::boolean( m.isItalic ) );

		JsonObject shapingObj;
		shapingObj.set( "sample_text", sampleText );
		shapingObj.set( "font_size_px", Json::number( fontSizePx ) );
		shapingObj.set( "total_codepoints", Json::integer( static_cast<int64_t>( layoutBuf.totalCodepoints ) ) );
		shapingObj.set( "glyph_count", Json::integer( static_cast<int64_t>( layoutBuf.glyphs.size() ) ) );
		shapingObj.set( "line_count", Json::integer( static_cast<int64_t>( layoutBuf.lines.size() ) ) );
		shapingObj.set( "total_width_px", Json::number( static_cast<double>( layoutBuf.totalWidthPx ) ) );
		shapingObj.set( "total_height_px", Json::number( static_cast<double>( layoutBuf.totalHeightPx ) ) );
		shapingObj.set( "ascent_px", Json::number( static_cast<double>( layoutBuf.ascentPx ) ) );
		shapingObj.set( "descent_px", Json::number( static_cast<double>( layoutBuf.descentPx ) ) );
		shapingObj.set( "line_height_px", Json::number( static_cast<double>( layoutBuf.lineHeightPx ) ) );
		shapingObj.set( "paragraph_level", Json::integer( static_cast<int64_t>( layoutBuf.paragraphLevel ) ) );
		shapingObj.set( "ligature_cluster_count", Json::integer( ligatureClusters ) );
		shapingObj.set( "kerned_glyph_count", Json::integer( kernedGlyphs ) );
		shapingObj.set( "missing_glyph_count", Json::integer( missingGlyphs ) );

		JsonObject out;
		out.set( "ok", true );
		out.set( "tool", "inspect_font" );
		out.set( "path", resolvedPath.string() );
		out.set( "face_index", Json::integer( static_cast<int64_t>( face.faceIndex() ) ) );
		out.set( "ttc_face_count", Json::integer( static_cast<int64_t>( face.ttcFaceCount() ) ) );
		out.set( "raw_data_bytes", Json::integer( static_cast<int64_t>( face.rawDataBytes() ) ) );
		out.set( "sfnt", Json::object( std::move( sfntObj ) ) );
		out.set( "metrics", Json::object( std::move( metricsObj ) ) );
		out.set( "shaping", Json::object( std::move( shapingObj ) ) );
		return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
	}

	// ---- Registration of All 16 Engine DX Tools ----
	static std::vector<StaticTool> all() {
		Json waitSchema = Schema::integer(
			0, 600, "How long to wait for the suite before returning the job id. Clients declaring tasks get a task immediately." );

		return {
			StaticTool{
				"shaders",
				Schema::defineTool(
					"shaders", "Shaders, OrraShader IR, exchange, composer and checker",
					"Lists Metal and Unreal shader sources, resolves FeatureShaderGraph cartridges and diagnostic remaps, "
					"checks shader hygiene and 7-gate static/CPU physics invariants (zero OSL ShaderNodeScript nodes, "
					"white-furnace energy conservation, Helmholtz reciprocity, NaN traps, TBDR budgets), lists and inspects "
					"all 64 canonical OrraShader cartridges, composes 5-layer OrraMaterialComposer stacks, and imports or "
					"exports lossless Blender Metal Cycles, Autodesk Maya .ma/OpenPBR/LookdevX, MaterialX, USD, glTF, and "
					"Metal 3.1 shaders natively in-process at < 1 ms.",
					Schema::object( {
						{ "action", Schema::choice(
							{ "list", "check", "cartridges", "resolve", "remap", "canaries",
							  "canonical_list", "canonical_inspect", "exchange_import", "exchange_export",
							  "compose", "check_source" },
							"Shader operation: list, check, cartridges, resolve, remap, canaries, canonical_list, "
							"canonical_inspect, exchange_import, exchange_export, compose, or check_source. Defaults to list." ) },
						{ "target", Schema::string( "Optional substring filter matching shader path, feature id, or canonical cartridge key." ) },
						{ "features", Schema::stringArray( "FeatureShaderGraph cartridge ids for resolve, remap, or check_source.", 64 ) },
						{ "query", Schema::string( "Optional case-insensitive search query for canonical_list matching key, display name, or DCC mapping." ) },
						{ "family", Schema::string( "Optional canonical cartridge family filter (0-4 or family name) for canonical_list." ) },
						{ "category", Schema::string( "Alias for family filter when listing canonical cartridges." ) },
						{ "cartridge", Schema::string( "Canonical cartridge uniqueKey or numeric id (0..63) for canonical_inspect, exchange_export, compose, or check_source." ) },
						{ "id", Schema::string( "Alias for cartridge uniqueKey or numeric id (0..63)." ) },
						{ "format", Schema::choice(
							{ "auto", "blender_cycles", "maya_ma", "maya_openpbr", "materialx", "usd_preview", "gltf_pbr", "metal31", "ue5_hlsl" },
							"Input shader format for exchange_import, exchange_export source parsing, or check_source. Defaults to auto." ) },
						{ "target_format", Schema::choice(
							{ "metal31", "blender_cycles", "maya_openpbr", "maya_ma", "materialx", "usd_preview", "gltf_pbr", "ue5_hlsl" },
							"Target export format for exchange_export. Defaults to metal31." ) },
						{ "source", Schema::string( "Inline shader source text (Blender JSON, Maya .ma ASCII, Maya JSON, MaterialX XML, USD Shade, glTF PBR JSON, or Metal 3.1 MSL)." ) },
						{ "path", Schema::string( "Optional workspace-relative shader file path read in-process when source is omitted." ) },
						{ "preset", Schema::string( "Material preset seed for compose (default or full_five_layer)." ) },
						{ "layers", Json::pairs( {
							{ "type", "object" },
							{ "description", "Optional material layer overrides for compose or check_source (baseColor, roughness, metallic, ior, coatWeight, thinFilmNm, sheenWeight, decaySeverity01, liquidCoverage01, activeLayerMask)." },
						} ) },
						{ "raw_output", Schema::string( "Raw Metal compiler output string to remap back to authored cartridge lines for action=remap." ) },
						{ "limit", Schema::integer( 1, 64, "Maximum canonical cartridges returned by canonical_list. Defaults to 64." ) },
					} ),
					true, false, false ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runShaders( svc, ctx ); },
			},
			StaticTool{
				"lint",
				Schema::defineTool(
					"lint", "Repository lint and boundary checks",
					"Runs OrraMetal's mirror, boundary, and config-drift lint checks via native Tools/orra "
					"(orra lint / orra mirror / orra boundaries). Verifies strict *_config.json mirrors, schema_version == 1, "
					"zero Engine/ leaks into Game/ or AliceSlop/, and collaborator hands-off paths.",
					Schema::object( {
						{ "mode", Schema::choice( { "all", "mirror", "boundaries", "constants" }, "Which checks to run. Defaults to all (mirror + boundaries)." ) },
					} ),
					true, false, false ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runLint( svc, ctx ); },
			},
			StaticTool{
				"doctor",
				Schema::defineTool(
					"doctor", "Environment and build health doctor",
					"Audits workspace health in one fast read-only call: checks built binaries (SaintOrra, Glass.metallib, "
					"orra-mcp, orra-bench, orra-stage, orra-dag), machine job lock state, toolchain availability, "
					"preset stack validity, and skillsLeftOut status with actionable fix hints.",
					Schema::object( {} ),
					true, false, false ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runDoctor( svc, ctx ); },
			},
			StaticTool{
				"presets",
				Schema::defineTool(
					"presets", "Engine preset explorer",
					"Explores, searches, inspects, diffs, simulates stack conflicts, summarizes stats, and validates "
					"all directory and compact catalog engine presets under OrraMetal/Engine/Presets against live base "
					"config schemas without mutating project files.",
					Schema::object( {
						{ "action", Schema::choice( { "list", "search", "inspect", "diff", "stack", "preview_stack", "stats", "validate" }, "Preset explorer action. Defaults to list." ) },
						{ "query", Schema::string( "Fuzzy search query matching preset id, title, summary, domain, or tags." ) },
						{ "id", Schema::string( "Preset id for inspect or first operand of diff." ) },
						{ "other_id", Schema::string( "Second preset id for diff." ) },
						{ "ids", Schema::stringArray( "Ordered preset ids to simulate conflicts for action=stack or preview_stack.", 32 ) },
						{ "category", Schema::string( "Filter by preset category (e.g. Subsystems, Genres, Performance)." ) },
						{ "domain", Schema::string( "Filter by engine domain (e.g. Physics, Render, Camera, Audio)." ) },
						{ "module", Schema::string( "Filter presets touching a config module substring." ) },
						{ "max_vram_mib", Schema::number( "Filter presets whose estimated VRAM budget is <= max_vram_mib." ) },
						{ "layer", Schema::integer( 0, 100, "Filter presets by composition layer (0..100)." ) },
						{ "tags", Schema::stringArray( "Filter presets matching all specified tags.", 32 ) },
						{ "path", Schema::string( "Optional subdirectory or catalog path for action=validate." ) },
						{ "limit", Schema::integer( 1, 100, "Maximum presets to return for list or search. Defaults to 32." ) },
					} ),
					true, false, false ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runPresets( svc, ctx ); },
			},
			StaticTool{
				"recipe",
				Schema::defineTool(
					"recipe", "SceneRecipe DSL validator and composer",
					"Validates or compiles a declarative SceneRecipe JSON payload against OrraEngineFeatures and the shipped "
					"PresetLibrary, explains active studio recipes, or composes multi-axis preset recipes across "
					"performance, genre, camera, color, lighting, and world axes.",
					Schema::object( {
						{ "action", Schema::choice( { "validate", "compile", "compose", "explain" }, "What to do: validate, compile, compose, or explain. Defaults to validate." ) },
						{ "recipe", Json::pairs( { { "type", "object" }, { "description", "SceneRecipe JSON object to validate, compile, or explain." } } ) },
						{ "perf", Schema::string( "Performance axis filter for compose." ) },
						{ "genre", Schema::string( "Genre axis filter for compose." ) },
						{ "camera", Schema::string( "Camera axis filter for compose." ) },
						{ "color", Schema::string( "Color/film axis filter for compose." ) },
						{ "lighting", Schema::string( "Lighting axis filter for compose." ) },
						{ "world", Schema::string( "World/weather axis filter for compose." ) },
						{ "authoring", Schema::string( "Authoring/director axis filter for compose." ) },
						{ "count", Schema::integer( 1, 20, "Maximum composed recipes to return." ) },
					} ),
					true, false, false ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runRecipe( svc, ctx ); },
			},
			StaticTool{
				"config_explain",
				Schema::defineTool(
					"config_explain", "Explain 6-layer config provenance",
					"Traces effective configuration values for an engine or game module across OrraMetal's 6 precedence "
					"layers (EngineBase, PresetStack, Environment, RegisteredSearchRoot, GameSparseOverride, "
					"ProgrammaticRuntimeOverride), showing winners, bounds, compile-fixed keys, and game usage.",
					Schema::object( {
						{ "module", Schema::string( "Module name or config path (e.g. InputActionSystem or Physics/Rigid/parallel_solver)." ) },
						{ "key", Schema::string( "Optional dotted key path to narrow the provenance trace." ) },
						{ "runtime_override", Json::pairs( { { "type", "object" }, { "description", "Optional sparse programmatic runtime override JSON object simulated at layer 6." } } ) },
					}, { "module" } ),
					true, false, false ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runConfigExplain( svc, ctx ); },
			},
			StaticTool{
				"wiring",
				Schema::defineTool(
					"wiring", "Audit engine studios and bus wiring",
					"Audits OrraEngine's 10 domain studios, canonical PhysicalFieldBus channels, and unused game config "
					"files, returning structured JSON topology, Mermaid flowchart, or GraphViz DOT output with optional "
					"deterministic live wiring violation canaries.",
					Schema::object( {
						{ "format", Schema::choice( { "json", "mermaid", "dot", "graphviz" }, "Output representation: json, mermaid, dot, or graphviz. Defaults to json." ) },
						{ "canaries", Schema::boolean( "Include deterministic live wiring violation canaries in the audit output. Defaults to false." ) },
					} ),
					true, false, false ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runWiring( svc, ctx ); },
			},
			StaticTool{
				"assets",
				Schema::defineTool(
					"assets", "Inspect and audit authored assets",
					"Lists and audits OrraMetal typed resource tables (OrraMetal/Resources/*.json) and authored node "
					"graphs (OrraMetal/Game/Graphs/*.json) with record counts, field schemas, SHA-256 content digests, "
					"and provenance omission canaries.",
					Schema::object( {
						{ "action", Schema::choice( { "list", "audit", "table", "canaries" }, "Action: list, audit (adds SHA-256), table (inspect one table), or canaries. Defaults to list." ) },
						{ "query", Schema::string( "Optional name or path filter (required for action=table)." ) },
					} ),
					true, false, false ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runAssets( svc, ctx ); },
			},
			StaticTool{
				"repro",
				Schema::defineTool(
					"repro", "Manage deterministic repro bundles",
					"Lists, inspects, verifies, self-tests, or creates deterministic JSON and binary .orrarepro "
					"reproduction bundles under Saved/OrraMetal/Repros capturing active preset stacks, test or stage "
					"references, launch options, RNG seed, and bug summaries.",
					Schema::object( {
						{ "action", Schema::choice( { "list", "inspect", "verify", "create", "self_test", "canaries" }, "Action: list, inspect, verify, create, self_test, or canaries. Defaults to list." ) },
						{ "name", Schema::string( "Repro bundle name (required for inspect/verify without path, and create)." ) },
						{ "path", Schema::string( "Optional workspace-relative path to a .json or .orrarepro bundle for inspect or verify." ) },
						{ "format", Schema::choice( { "json", "orrarepro" }, "Output bundle format for create: json or orrarepro. Defaults to json." ) },
						{ "binary", Schema::boolean( "Shortcut to write a binary .orrarepro TimeTravelReproCapsule bundle. Defaults to false." ) },
						{ "seed", Schema::integer( 0, 9007199254740991LL, "Optional deterministic RNG seed for binary .orrarepro bundle creation. Defaults to 1337." ) },
						{ "summary", Schema::string( "Human-readable description of the reproduction for create." ) },
						{ "test", Schema::string( "Optional test program name associated with the repro." ) },
						{ "stage", Schema::string( "Optional stage name associated with the repro." ) },
						{ "launch", Json::pairs( { { "type", "object" }, { "description", "Optional launch options object captured in the bundle." } } ) },
					} ) ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runRepro( svc, ctx ); },
			},
			StaticTool{
				"scaffold",
				Schema::defineTool(
					"scaffold", "Scaffold an engine-only module",
					"Generates an engine-generic C++20 header under OrraMetal/Engine/<domain>/<Name>.hpp, its strict "
					"mirrored config JSON under OrraMetal/Engine/Config/<domain>/<snake>_config.json, and an optional "
					"C++20 test file. dry_run defaults to true so nothing is written until confirmed; never overwrites existing files.",
					Schema::object( {
						{ "domain", Schema::string( "Target Engine domain folder (e.g. Core, Physics, Render, Audio, AI, Camera, World)." ) },
						{ "name", Schema::string( "PascalCase module name (e.g. ContactCache)." ) },
						{ "dry_run", Schema::boolean( "Preview planned files without writing to disk. Defaults to true." ) },
						{ "with_test", Schema::boolean( "Include a starter unit test under OrraMetal/tests/. Defaults to true." ) },
					}, { "domain", "name" } ) ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runScaffold( svc, ctx ); },
			},
			StaticTool{
				"dag",
				Schema::defineTool(
					"dag", "OrraDag build store and provenance",
					"Inspects the OrraDag CAS store (Saved/OrraDag), lists verified build provenance records under "
					"Saved/OrraMetal/Builds, and diffs changed, added, or removed inputs and compiler flags between "
					"two builds.",
					Schema::object( {
						{ "action", Schema::choice( { "status", "builds", "diff" }, "Action: status, builds, or diff. Defaults to status." ) },
						{ "from", Schema::string( "Earlier build id for action=diff (defaults to second-newest build)." ) },
						{ "to", Schema::string( "Newer build id for action=diff (defaults to newest build)." ) },
					} ),
					true, false, false ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runDag( svc, ctx ); },
			},
			StaticTool{
				"suite",
				Schema::defineTool(
					"suite", "Run a serialized test suite",
					"Lists Makefile test groups (smoke, engine_cpp, engine_mm, game) or executes up to 32 tests "
					"strictly serialized under Tools/orra lock via JobStore so heavy builds never run in "
					"parallel. Returns an MCP task immediately when the client declares tasks.",
					Schema::object( {
						{ "action", Schema::choice( { "list", "run" }, "Action: list or run. Defaults to list." ) },
						{ "suite", Schema::choice( { "smoke", "engine_cpp", "engine_mm", "game" }, "Named Makefile suite for action=run. Defaults to smoke." ) },
						{ "names", Schema::stringArray( "Explicit list of test program names to run sequentially.", 32 ) },
						{ "filter", Schema::string( "Optional case-insensitive substring filter narrowing the selected suite." ) },
						{ "queue", Schema::boolean( "Queue behind a running game instead of refusing. Defaults to false." ) },
						{ "wait_seconds", waitSchema },
					} ) ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runSuite( svc, ctx ); },
			},
			StaticTool{
				"import_asset",
				Schema::defineTool(
					"import_asset", "Import and inspect standard 3D assets",
					"Inspects and validates a standard 3D asset file (glTF 2.0, GLB, OpenUSD USDA/USDC/USDZ, FBX, or "
					"Alembic .abc) natively in-process via engine::importers::StandardAssetImporter, returning meshes, "
					"primitive ranges, materials, skeletons, animations, embedded images, and SHA-256 provenance.",
					Schema::object( {
						{ "path", Schema::string( "Absolute or workspace-relative path to the glTF, GLB, USD, FBX, or Alembic asset file." ) },
					}, { "path" } ),
					true, false, false ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runImportAsset( svc, ctx ); },
			},
			StaticTool{
				"compile_material_graph",
				Schema::defineTool(
					"compile_material_graph", "Validate and compile MaterialGraph JSON to Metal 3.1",
					"Validates and compiles a MaterialGraph JSON document natively in-process via "
					"engine::materials::graph::MaterialGraphCompiler, enforcing recursive OSL script node rejection, "
					"cycle/type checks, White-Furnace energy conservation audit, and deterministic Metal 3.1 source generation.",
					Schema::object( {
						{ "path", Schema::string( "Optional absolute or workspace-relative path to a MaterialGraph JSON file." ) },
						{ "graph_json", Schema::string( "Optional inline RFC 8259 JSON MaterialGraph document text (takes precedence over path)." ) },
						{ "include_source", Schema::boolean( "Include generated Metal 3.1 shader source string in the JSON response. Defaults to true." ) },
					} ),
					true, false, false ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runCompileMaterialGraph( svc, ctx ); },
			},
			StaticTool{
				"compile_script",
				Schema::defineTool(
					"compile_script", "Compile OrraScript source with exact diagnostics",
					"Compiles an OrraScript (.os) source file or inline snippet natively in-process via "
					"engine::scripting::OrraScriptCompiler (lexing, parsing, static typechecking, constant folding, "
					"and VM bytecode lowering), returning module metadata or exact file:line:col structured diagnostics.",
					Schema::object( {
						{ "path", Schema::string( "Optional absolute or workspace-relative path to an OrraScript (.os) source file." ) },
						{ "source", Schema::string( "Optional inline OrraScript source text (takes precedence over path)." ) },
						{ "file_name", Schema::string( "Optional diagnostic filename label reported in file:line:col diagnostics." ) },
					} ),
					true, false, false ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runCompileScript( svc, ctx ); },
			},
			StaticTool{
				"inspect_font",
				Schema::defineTool(
					"inspect_font", "Inspect SFNT font tables and Unicode shaping",
					"Inspects a TrueType/OpenType/TTC font file natively in-process via engine::ui::SfntFontFace and "
					"engine::ui::TextShaperAndLayoutEngine, reporting SFNT table directory, table checksum validity, "
					"cmap/kern/GPOS/GSUB counts, typographic metrics, and Unicode shaping layout metrics.",
					Schema::object( {
						{ "path", Schema::string( "Absolute or workspace-relative path to a .ttf, .otf, or .ttc font file." ) },
						{ "face_index", Schema::integer( 0, 1024, "Zero-based face index inside a TrueType Collection (.ttc). Defaults to 0." ) },
						{ "sample_text", Schema::string( "Optional UTF-8 sample string shaped through TextShaperAndLayoutEngine for layout metrics." ) },
						{ "font_size_px", Schema::number( "Font size in pixels used for sample shaping metrics (0, 1024]. Defaults to 24.0." ) },
						{ "strict_checksums", Schema::boolean( "Fail font load if any SFNT table directory checksum is invalid. Defaults to false." ) },
					}, { "path" } ),
					true, false, false ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runInspectFont( svc, ctx ); },
			},
		};
	}
};

} // namespace orra::mcp
