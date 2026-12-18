#pragma once

#include "CoreTools.hpp"
#include "Json.hpp"
#include "Skills.hpp"
#include "Wire.hpp"
#include "Workspace.hpp"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace orra::mcp {

class PromptsAndResources {
public:
	static constexpr size_t kMaxCompletions = 50;

	struct PromptArg {
		std::string name;
		std::string description;
		bool required = false;
	};

	struct PromptDef {
		std::string name;
		std::string title;
		std::string description;
		std::vector<PromptArg> arguments;
	};

	static const std::vector<PromptDef>& promptDefinitions() {
		static const std::vector<PromptDef> kPrompts = {
			PromptDef{
				"debug-shader-failure",
				"Debug Shader Failure",
				"Step-by-step triage for a Metal shader compilation, feature-cartridge linkage, or visual artifact failure.",
				{
					{ "shader", "Shader file path or feature cartridge name (e.g. Water, Sky, Glass).", false },
					{ "error", "Compiler diagnostic or observed visual symptom.", false },
				},
			},
			PromptDef{
				"compose-cinematic-shot",
				"Compose Cinematic Shot",
				"Guided workflow to stage, light, rehearse, and verify a cinematic shot using Stage, Presets, and Capture.",
				{
					{ "stage", "Existing stage name (e.g. Courtyard, Archway) or new stage title.", false },
					{ "mood", "Lighting/weather/camera mood or preset family.", false },
				},
			},
			PromptDef{
				"audit-asset-provenance",
				"Audit Asset Provenance",
				"Verify build provenance, config mirrors, cooked asset digests, and hands-off boundary compliance.",
				{
					{ "asset", "Asset path, resource table, or build ID to audit.", false },
				},
			},
			PromptDef{
				"triage-perf-or-vram",
				"Triage Performance or VRAM",
				"Isolate CPU vs GPU frame-time bottlenecks, shader/pass cost, and VRAM residency pressure.",
				{
					{ "budget_ms", "Target frame budget in milliseconds (default 16.7).", false },
					{ "vram_mib", "Target VRAM budget in MiB.", false },
				},
			},
			PromptDef{
				"scaffold-engine-module",
				"Scaffold Engine Module",
				"Generate a clean engine-only C++20 module with mirrored Engine/Config JSON, unit test, and documentation.",
				{
					{ "domain", "Engine domain folder (e.g. Physics, Render, Audio, AI, Core, Camera, World).", true },
					{ "name", "PascalCase module name (e.g. ContactCache).", true },
				},
			},
			PromptDef{
				"bisect-regression",
				"Bisect Regression",
				"Systematic bisection plan for a build, test, visual, or physics regression using reproducible runs and OrraDag.",
				{
					{ "symptom", "Observed failure or regression to bisect.", true },
					{ "test", "Reproducing test name or repro bundle id.", false },
				},
			},
		};
		return kPrompts;
	}

	// ---- prompts/list ----
	static JsonObject promptsList() {
		std::vector<Json> arr;
		for ( const auto& p : promptDefinitions() ) {
			std::vector<Json> argsArr;
			for ( const auto& a : p.arguments ) {
				argsArr.push_back( Json::pairs( {
					{ "name", a.name },
					{ "description", a.description },
					{ "required", a.required },
				} ) );
			}
			arr.push_back( Json::pairs( {
				{ "name", p.name },
				{ "title", p.title },
				{ "description", p.description },
				{ "arguments", Json::array( std::move( argsArr ) ) },
			} ) );
		}
		JsonObject out;
		out.set( "prompts", Json::array( std::move( arr ) ) );
		return out;
	}

	// ---- prompts/get ----
	static JsonObject promptsGet( CoreServices& svc, const Json& params ) {
		auto name = params["name"].stringValue();
		if ( !name || name->empty() ) throw Failure::invalidParams( "prompts/get requires a prompt name." );

		const PromptDef* found = nullptr;
		for ( const auto& p : promptDefinitions() ) {
			if ( p.name == *name ) { found = &p; break; }
		}
		if ( !found ) throw Failure::invalidParams( "Unknown prompt: " + *name );

		const Json& args = params["arguments"];
		if ( !args.isNull() && !args.isObject() ) {
			throw Failure::invalidParams( "prompts/get arguments must be an object." );
		}
		for ( const auto& a : found->arguments ) {
			if ( a.required ) {
				auto v = args[a.name].stringValue();
				if ( !v || trim( *v ).empty() ) {
					throw Failure::invalidParams( "Prompt " + found->name + " requires argument '" + a.name + "'." );
				}
			}
		}

		auto argStr = [&]( const std::string& k, const std::string& fallback ) -> std::string {
			auto v = args[k].stringValue();
			return ( v && !trim( *v ).empty() ) ? *v : fallback;
		};

		std::string body;
		if ( found->name == "debug-shader-failure" ) {
			std::string shader = argStr( "shader", "<unspecified shader>" );
			std::string err = argStr( "error", "<inspect latest shader compile/lint diagnostics>" );
			body =
				"Triage Metal shader failure for `" + shader + "`.\n"
				"Reported error/symptom: " + err + "\n\n"
				"Recommended Orra MCP workflow:\n"
				"1. Call `shaders` with `{ action: \"list\" }` or `{ action: \"check\", target: \"" + shader + "\" }` to inspect feature cartridges, slot bindings, and Metal diagnostics.\n"
				"2. Call `lint` with `{ mode: \"boundaries\" }` to verify zero OSL nodes, zero Game/ leaks in Engine shaders, and clean header hygiene.\n"
				"3. If a build failed, inspect `job` logs for compiler line remapping and call `doctor` to verify toolchain/metallib health.\n"
				"4. After fixing, validate numerical outputs and inspect real Metal pixels via `capture` (or `Tools/check-nell-shaders-mac.sh` for Nell looks).";
		} else if ( found->name == "compose-cinematic-shot" ) {
			std::string stage = argStr( "stage", "Courtyard" );
			std::string mood = argStr( "mood", "cinematic moody twilight" );
			body =
				"Compose and verify a cinematic shot on stage `" + stage + "` with mood `" + mood + "`.\n\n"
				"Recommended Orra MCP workflow:\n"
				"1. Read `orra://stage/" + stage + "` and call `stage` with `{ stage: \"" + stage + "\" }` to inspect cameras, lights, actors, and faults.\n"
				"2. Call `presets` with `{ action: \"search\", query: \"" + mood + "\" }` and `recipe` with `{ action: \"validate\" }` to explore lighting/camera/color presets.\n"
				"3. Iterate with typed `stage` edits (`add`, `set`, `sample`) until `wrong` is empty and key curves hit target timing.\n"
				"4. When driving the live game, call `execute` with `orra.camera.set` + `orra.frame.capture` + `orra.attach` to review multi-angle frames.";
		} else if ( found->name == "audit-asset-provenance" ) {
			std::string asset = argStr( "asset", "all active project assets" );
			body =
				"Audit build, config, and asset provenance for `" + asset + "`.\n\n"
				"Recommended Orra MCP workflow:\n"
				"1. Call `assets` with `{ action: \"audit\", query: \"" + asset + "\" }` to inspect resource tables, cooked blobs, and digests.\n"
				"2. Call `lint` with `{ mode: \"all\" }` to verify strict config mirrors, schema_version == 1, boundary rules, and hands-off files.\n"
				"3. Call `config_explain` on relevant modules to verify 6-layer precedence and check `dag` status for build provenance records.\n"
				"4. Confirm `status` shows `skillsLeftOut == []` and zero unverified/stale build inputs.";
		} else if ( found->name == "triage-perf-or-vram" ) {
			std::string budget = argStr( "budget_ms", "16.7" );
			std::string vram = argStr( "vram_mib", "auto" );
			body =
				"Triage performance (target " + budget + " ms/frame) and VRAM budget (" + vram + " MiB).\n\n"
				"Recommended Orra MCP workflow:\n"
				"1. Read skill `skill://performance-triage/SKILL.md` and run `doctor` to inspect lock state, build freshness, and saved receipts.\n"
				"2. While the game runs, call `execute` to sample `orra.frame.stats()` and `orra.profiler.scopes({ limit: 16 })` to separate CPU vs GPU bound work.\n"
				"3. Call `presets` with `{ action: \"search\", query: \"perf\" }` and `wiring` to audit active subsystems and dead-wire overhead.\n"
				"4. Verify changes on both live play and deterministic recordings without adding blur passes or disabling quality invariants silently.";
		} else if ( found->name == "scaffold-engine-module" ) {
			std::string domain = argStr( "domain", "Core" );
			std::string modName = argStr( "name", "NewModule" );
			body =
				"Scaffold engine-only module `" + domain + "/" + modName + "`.\n\n"
				"Recommended Orra MCP workflow:\n"
				"1. Preview first (safe dry-run): call `scaffold` with `{ domain: \"" + domain + "\", name: \"" + modName + "\", dry_run: true }`.\n"
				"2. Review the generated Engine-only header path, mirrored `OrraMetal/Engine/Config/" + domain + "/..._config.json`, and `OrraMetal/tests/` harness.\n"
				"3. Check `orra://studios` and `wiring` to see which Studio/PhysicalFieldBus seam owns the module.\n"
				"4. After writing, run `lint` (`mirror` + `boundaries`) and add the test to `ENGINE_CPP_TEST_NAMES` or `ENGINE_MM_TEST_NAMES` in `OrraMetal/Makefile`.";
		} else if ( found->name == "bisect-regression" ) {
			std::string symptom = argStr( "symptom", "unexpected regression" );
			std::string testName = argStr( "test", "RemoteProtocolTest" );
			body =
				"Bisect regression: " + symptom + " (reproducer: `" + testName + "`).\n\n"
				"Recommended Orra MCP workflow:\n"
				"1. Call `repro` with `{ action: \"list\" }` (or capture a fresh repro bundle) and inspect `dag` with `{ action: \"status\" }`.\n"
				"2. Confirm deterministic failure with `test` (`{ name: \"" + testName + "\" }`) or `suite` (serialized via `Tools/orra lock`).\n"
				"3. Compare recent build records under `Saved/OrraMetal/Builds/` using `dag` (`{ action: \"builds\" }`) to isolate changed compilation units and shaders.\n"
				"4. Once minimized, record root cause and add a regression check that deliberately breaks when the fix is reverted.";
		}

		(void)svc;
		JsonObject out;
		out.set( "description", found->description );
		out.set( "messages", Json::array( {
			Json::pairs( {
				{ "role", "user" },
				{ "content", Json::pairs( { { "type", "text" }, { "text", body } } ) },
			} ),
		} ) );
		return out;
	}

	// ---- resources/list & resources/templates/list ----
	static JsonObject resourcesList( CoreServices& svc ) {
		std::vector<Json> arr;
		for ( const auto& skill : svc.skills.skills() ) {
			JsonObject entry;
			entry.set( "uri", skill.uri() );
			entry.set( "name", skill.name );
			entry.set( "title", "Skill: " + skill.name );
			entry.set( "description", skill.description );
			entry.set( "mimeType", "text/markdown" );
			for ( const auto& f : skill.files ) {
				if ( f.uri == skill.uri() ) {
					entry.set( "size", Json::integer( f.size ) );
					break;
				}
			}
			arr.push_back( Json::object( std::move( entry ) ) );
		}
		// Static orra:// resources
		arr.push_back( Json::pairs( {
			{ "uri", "orra://index" }, { "name", "orra-index" }, { "title", "Orra Engine Index" },
			{ "description", "Machine-readable index of OrraMetal studios, modules, configs, presets, guides, and tests." },
			{ "mimeType", "application/json" },
		} ) );
		arr.push_back( Json::pairs( {
			{ "uri", "orra://studios" }, { "name", "orra-studios" }, { "title", "Orra Engine Studios" },
			{ "description", "Catalog of all Engine/API domain studios and OrraEngine composition facades." },
			{ "mimeType", "application/json" },
		} ) );
		arr.push_back( Json::pairs( {
			{ "uri", "orra://wiring/mermaid" }, { "name", "orra-wiring-mermaid" }, { "title", "Orra Engine Wiring Diagram (Mermaid)" },
			{ "description", "Mermaid flowchart of OrraEngine studios, PhysicalFieldBus channels, and config/graph topology." },
			{ "mimeType", "text/plain" },
		} ) );
		JsonObject out;
		out.set( "resources", Json::array( std::move( arr ) ) );
		return out;
	}

	static JsonObject resourceTemplatesList() {
		std::vector<Json> templates = {
			Json::pairs( {
				{ "uriTemplate", "orra://config/{module}" },
				{ "name", "orra-config" },
				{ "title", "Resolved Module Configuration" },
				{ "description", "Effective configuration values, defaults, and provenance for an engine or game module." },
				{ "mimeType", "application/json" },
			} ),
			Json::pairs( {
				{ "uriTemplate", "orra://preset/{id}" },
				{ "name", "orra-preset" },
				{ "title", "Engine Preset Manifest & Overrides" },
				{ "description", "Metadata, touched modules, tradeoffs, and override payload for one engine preset." },
				{ "mimeType", "application/json" },
			} ),
			Json::pairs( {
				{ "uriTemplate", "orra://guide/{path}" },
				{ "name", "orra-guide" },
				{ "title", "Engine Manual Guide" },
				{ "description", "Full Markdown text of an OrraMetal manual guide or project architecture note." },
				{ "mimeType", "text/markdown" },
			} ),
			Json::pairs( {
				{ "uriTemplate", "orra://stage/{name}" },
				{ "name", "orra-stage" },
				{ "title", "Stage Document" },
				{ "description", "JSON source of a stage under OrraMetal/Game/Stages or OrraMetal/Studio/Stage/Stages." },
				{ "mimeType", "application/json" },
			} ),
			Json::pairs( {
				{ "uriTemplate", "orra://repro/{name}" },
				{ "name", "orra-repro" },
				{ "title", "Repro Bundle" },
				{ "description", "JSON manifest or deterministic reproduction bundle under Saved/OrraMetal/Repros." },
				{ "mimeType", "application/json" },
			} ),
			Json::pairs( {
				{ "uriTemplate", "orra://job/{id}/log" },
				{ "name", "orra-job-log" },
				{ "title", "Job Log" },
				{ "description", "Tail of a background build, test, suite, or launch job log." },
				{ "mimeType", "text/plain" },
			} ),
		};
		JsonObject out;
		out.set( "resourceTemplates", Json::array( std::move( templates ) ) );
		return out;
	}

	// ---- Mermaid Wiring Diagram ----
	static std::string buildWiringMermaid( CoreServices& svc ) {
		auto repo = CoreTools::repositoryCatalog( svc );
		std::string m = "flowchart LR\n";
		m += "  OrraEngine[\"OrraEngine Aggregate Root\"]\n";
		m += "  EventBus[\"Core::EventBus\"]\n";
		m += "  PFB[\"Core::PhysicalFieldBus\"]\n";
		m += "  OrraEngine --> EventBus\n";
		m += "  OrraEngine --> PFB\n";
		if ( const auto* studios = repo.atOrNull( "studios" ).arrayPtr() ) {
			for ( const auto& s : *studios ) {
				std::string nm = s["name"].stringValue().value_or( "" );
				if ( nm.empty() || nm == "OrraEngine" ) continue;
				std::string id = nm;
				m += "  " + id + "[\"" + nm + "\"]\n";
				m += "  OrraEngine --> " + id + "\n";
			}
		}
		static const std::vector<std::pair<const char*, const char*>> kChannels = {
			{ "pfb_vp", "pfb.velocity_pressure" },
			{ "pfb_sl", "pfb.surface_liquid" },
			{ "pfb_tp", "pfb.thermal_phase" },
			{ "pfb_ps", "pfb.porous_substrate" },
			{ "pfb_gs", "pfb.geometry_sdf" },
			{ "pfb_si", "pfb.spectral_illuminants" },
		};
		for ( const auto& [cid, label] : kChannels ) {
			m += "  " + std::string( cid ) + "[\"" + label + "\"]\n";
			m += "  PFB --> " + std::string( cid ) + "\n";
		}
		return m;
	}

	// ---- resources/read ----
	static JsonObject resourcesRead( CoreServices& svc, const Json& params ) {
		auto uriOpt = params["uri"].stringValue();
		if ( !uriOpt || uriOpt->empty() ) throw Failure::invalidParams( "resources/read needs a uri." );
		const std::string& uri = *uriOpt;

		auto makeTextResource = [&]( const std::string& mime, std::string text ) -> JsonObject {
			JsonObject item;
			item.set( "uri", uri );
			item.set( "mimeType", mime );
			item.set( "text", std::move( text ) );
			JsonObject res;
			res.set( "contents", Json::array( { Json::object( std::move( item ) ) } ) );
			return res;
		};

		// 1. skill:// resources (exact SHA-256 verified bytes)
		if ( startsWith( uri, "skill://" ) ) {
			auto file = svc.skills.file( uri );
			if ( !file ) {
				throw Failure::invalidParams( "Resource not found: " + uri, Json::pairs( { { "uri", uri } } ) );
			}
			auto bytes = readBinaryFile( file->path );
			if ( !bytes ) {
				throw Failure::invalidParams( "Resource not found: " + uri, Json::pairs( { { "uri", uri } } ) );
			}
			auto kind = SkillLibrary::fileKind( file->path, *bytes );
			JsonObject item;
			item.set( "uri", uri );
			item.set( "mimeType", kind.mime );
			if ( kind.text ) item.set( "text", *kind.text );
			else item.set( "blob", base64Encode( *bytes ) );
			JsonObject res;
			res.set( "contents", Json::array( { Json::object( std::move( item ) ) } ) );
			return res;
		}

		// 2. orra:// resources
		if ( startsWith( uri, "orra://" ) ) {
			if ( uri.find( ".." ) != std::string::npos ) {
				throw Failure::invalidParams( "Invalid resource URI: " + uri, Json::pairs( { { "uri", uri } } ) );
			}
			if ( uri == "orra://index" ) {
				auto repo = CoreTools::repositoryCatalog( svc );
				return makeTextResource( "application/json", repo.atOrNull( "engineIndex" ).pretty() );
			}
			if ( uri == "orra://studios" ) {
				auto repo = CoreTools::repositoryCatalog( svc );
				return makeTextResource( "application/json", repo.atOrNull( "studios" ).pretty() );
			}
			if ( uri == "orra://wiring/mermaid" ) {
				return makeTextResource( "text/plain", buildWiringMermaid( svc ) );
			}
			if ( startsWith( uri, "orra://config/" ) ) {
				std::string mod = uri.substr( std::strlen( "orra://config/" ) );
				auto resolved = CoreTools::resolveConfigModule( svc.workspace, mod );
				if ( !resolved ) {
					throw Failure::invalidParams( "Config module not found: " + mod, Json::pairs( { { "uri", uri } } ) );
				}
				auto cfgText = readTextFile( svc.workspace.path( resolved->first ) );
				auto standard = cfgText ? Json::tryParse( *cfgText ) : std::nullopt;
				if ( !standard ) {
					throw Failure::invalidParams( "Config could not be parsed: " + resolved->first, Json::pairs( { { "uri", uri } } ) );
				}
				ProjectSettings ps( svc.workspace );
				auto presets = ps.scanPresets();
				Json effective = ps.resolvedValues( resolved->first, *standard, presets );
				auto origins = ps.sources( resolved->first, *standard, presets );
				JsonObject originObj;
				for ( const auto& [k, o] : origins ) originObj.set( k, o.displayName() );
				Json out = Json::pairs( {
					{ "config", resolved->first },
					{ "effective", effective },
					{ "default", *standard },
					{ "origins", Json::object( std::move( originObj ) ) },
				} );
				return makeTextResource( "application/json", out.pretty() );
			}
			if ( startsWith( uri, "orra://preset/" ) ) {
				std::string id = uri.substr( std::strlen( "orra://preset/" ) );
				ProjectSettings ps( svc.workspace );
				auto presets = ps.scanPresets();
				for ( const auto& p : presets ) {
					if ( p.id == id ) {
						JsonObject out;
						out.set( "id", p.id );
						out.set( "title", p.title );
						out.set( "category", p.category );
						out.set( "domain", p.domain );
						out.set( "summary", p.summary );
						out.set( "layer", Json::integer( p.layer ) );
						out.set( "path", p.path );
						out.set( "manifest", p.manifest );
						out.set( "tags", Json::stringArray( p.tags ) );
						out.set( "modules", Json::stringArray( p.modules ) );
						if ( p.catalogOverrides ) out.set( "overrides", Json::object( *p.catalogOverrides ) );
						if ( !p.tradeoffs.empty() ) out.set( "tradeoffs", Json::object( p.tradeoffs ) );
						return makeTextResource( "application/json", Json::object( std::move( out ) ).pretty() );
					}
				}
				throw Failure::invalidParams( "Preset not found: " + id, Json::pairs( { { "uri", uri } } ) );
			}
			if ( startsWith( uri, "orra://guide/" ) ) {
				std::string guideName = uri.substr( std::strlen( "orra://guide/" ) );
				auto g = svc.guides.guideNamed( guideName );
				if ( !g ) throw Failure::invalidParams( "Guide not found: " + guideName, Json::pairs( { { "uri", uri } } ) );
				auto text = svc.guides.textOf( g->path );
				if ( !text ) throw Failure::invalidParams( "Guide text unavailable: " + g->path, Json::pairs( { { "uri", uri } } ) );
				return makeTextResource( "text/markdown", *text );
			}
			if ( startsWith( uri, "orra://stage/" ) ) {
				std::string name = uri.substr( std::strlen( "orra://stage/" ) );
				auto stages = StageHelper::scanStages( svc.workspace );
				std::string low = toLower( name );
				for ( const auto& p : stages ) {
					if ( p == name || toLower( StageHelper::stageTitle( p ) ) == low ) {
						auto text = readTextFile( svc.workspace.path( p ) );
						if ( text ) return makeTextResource( "application/json", *text );
					}
				}
				throw Failure::invalidParams( "Stage not found: " + name, Json::pairs( { { "uri", uri } } ) );
			}
			if ( startsWith( uri, "orra://repro/" ) ) {
				std::string name = uri.substr( std::strlen( "orra://repro/" ) );
				if ( name.find( '/' ) != std::string::npos ) {
					throw Failure::invalidParams( "Invalid repro name: " + name, Json::pairs( { { "uri", uri } } ) );
				}
				std::string candidate = svc.workspace.path( "Saved/OrraMetal/Repros/" + name + ( endsWith( name, ".json" ) ? "" : ".json" ) );
				if ( auto text = readTextFile( candidate ) ) return makeTextResource( "application/json", *text );
				throw Failure::invalidParams( "Repro bundle not found: " + name, Json::pairs( { { "uri", uri } } ) );
			}
			if ( startsWith( uri, "orra://job/" ) && endsWith( uri, "/log" ) ) {
				std::string id = uri.substr( std::strlen( "orra://job/" ),
											 uri.size() - std::strlen( "orra://job/" ) - std::strlen( "/log" ) );
				if ( !svc.jobs.job( id ) ) {
					throw Failure::invalidParams( "Job not found: " + id, Json::pairs( { { "uri", uri } } ) );
				}
				return makeTextResource( "text/plain", svc.jobs.tail( id, 20000 ) );
			}
		}

		throw Failure::invalidParams( "Resource not found: " + uri, Json::pairs( { { "uri", uri } } ) );
	}

	// ---- completion/complete (capped <= 50 with hasMore) ----
	static JsonObject completionComplete( CoreServices& svc, const Json& params ) {
		const Json& ref = params["ref"];
		const Json& arg = params["argument"];
		auto refType = ref["type"].stringValue();
		auto argName = arg["name"].stringValue();
		if ( !refType || !argName ) {
			throw Failure::invalidParams( "completion/complete requires ref.type and argument.name." );
		}
		std::string prefix = toLower( arg["value"].stringValue().value_or( "" ) );
		std::vector<std::string> candidates;

		auto collectStages = [&]() {
			for ( const auto& p : StageHelper::scanStages( svc.workspace ) ) {
				candidates.push_back( StageHelper::stageTitle( p ) );
			}
		};
		auto collectConfigs = [&]() {
			for ( const auto& c : svc.workspace.configFiles() ) candidates.push_back( c.module );
		};
		auto collectPresets = [&]() {
			ProjectSettings ps( svc.workspace );
			for ( const auto& p : ps.scanPresets() ) candidates.push_back( p.id );
		};
		auto collectGuides = [&]() {
			for ( const auto& g : svc.guides.guides() ) candidates.push_back( g.path );
		};
		auto collectJobs = [&]() {
			for ( const auto& j : svc.jobs.jobs() ) candidates.push_back( j.id );
		};
		auto collectRepros = [&]() {
			namespace fs = std::filesystem;
			std::error_code ec;
			std::string dir = svc.workspace.path( "Saved/OrraMetal/Repros" );
			if ( fs::is_directory( dir, ec ) ) {
				for ( const auto& e : fs::directory_iterator( dir, ec ) ) {
					if ( endsWith( e.path().filename().string(), ".json" ) ) candidates.push_back( e.path().stem().string() );
				}
			}
		};

		if ( *refType == "ref/prompt" ) {
			std::string promptName = ref["name"].stringValue().value_or( "" );
			if ( promptName == "debug-shader-failure" && *argName == "shader" ) {
				namespace fs = std::filesystem;
				std::error_code ec;
				for ( const char* dir : { "OrraMetal/Engine", "OrraMetal/Game" } ) {
					if ( !fs::is_directory( svc.workspace.path( dir ), ec ) ) continue;
					for ( fs::recursive_directory_iterator it( svc.workspace.path( dir ), ec ), end; !ec && it != end; it.increment( ec ) ) {
						if ( it->is_regular_file( ec ) && it->path().extension() == ".metal" ) {
							candidates.push_back( it->path().stem().string() );
						}
					}
				}
			} else if ( promptName == "compose-cinematic-shot" && *argName == "stage" ) {
				collectStages();
			} else if ( promptName == "compose-cinematic-shot" && *argName == "mood" ) {
				candidates = { "noir", "storm", "twilight", "cinematic", "overcast", "sunlit", "warm-interior" };
			} else if ( promptName == "audit-asset-provenance" && *argName == "asset" ) {
				for ( const auto& r : svc.workspace.resourceTables() ) candidates.push_back( r.name );
				for ( const auto& g : svc.workspace.graphFiles() ) candidates.push_back( g.name );
			} else if ( promptName == "scaffold-engine-module" && *argName == "domain" ) {
				namespace fs = std::filesystem;
				std::error_code ec;
				std::string eng = svc.workspace.path( "OrraMetal/Engine" );
				if ( fs::is_directory( eng, ec ) ) {
					for ( const auto& e : fs::directory_iterator( eng, ec ) ) {
						if ( e.is_directory( ec ) ) {
							std::string fn = e.path().filename().string();
							if ( fn != "Config" && fn != "Compat" && fn != "Docs" && fn != "Presets" ) candidates.push_back( fn );
						}
					}
				}
			} else if ( promptName == "bisect-regression" && *argName == "test" ) {
				candidates = svc.workspace.testNames();
			}
		} else if ( *refType == "ref/resource" ) {
			std::string tmpl = ref["uri"].stringValue().value_or( "" );
			if ( tmpl == "orra://config/{module}" && *argName == "module" ) collectConfigs();
			else if ( tmpl == "orra://preset/{id}" && *argName == "id" ) collectPresets();
			else if ( tmpl == "orra://guide/{path}" && *argName == "path" ) collectGuides();
			else if ( tmpl == "orra://stage/{name}" && *argName == "name" ) collectStages();
			else if ( tmpl == "orra://repro/{name}" && *argName == "name" ) collectRepros();
			else if ( tmpl == "orra://job/{id}/log" && *argName == "id" ) collectJobs();
		} else {
			throw Failure::invalidParams( "Unsupported completion ref type: " + *refType );
		}

		// Deduplicate, sort, filter by prefix/substring match, cap at kMaxCompletions.
		std::set<std::string> uniqueSet( candidates.begin(), candidates.end() );
		std::vector<std::string> prefixMatches;
		std::vector<std::string> subMatches;
		for ( const auto& c : uniqueSet ) {
			std::string low = toLower( c );
			if ( prefix.empty() || startsWith( low, prefix ) ) prefixMatches.push_back( c );
			else if ( low.find( prefix ) != std::string::npos ) subMatches.push_back( c );
		}
		std::vector<std::string> matched = std::move( prefixMatches );
		matched.insert( matched.end(), subMatches.begin(), subMatches.end() );

		size_t total = matched.size();
		bool hasMore = total > kMaxCompletions;
		if ( hasMore ) matched.resize( kMaxCompletions );

		JsonObject comp;
		comp.set( "values", Json::stringArray( matched ) );
		comp.set( "total", Json::integer( static_cast<int64_t>( total ) ) );
		comp.set( "hasMore", hasMore );
		JsonObject out;
		out.set( "completion", Json::object( std::move( comp ) ) );
		return out;
	}
};

} // namespace orra::mcp
