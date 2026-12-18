#pragma once

#include "Json.hpp"
#include "ScriptRunner.hpp"
#include "Skills.hpp"
#include "Wire.hpp"
#include "Workspace.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace orra::mcp {

struct CallContext {
	Json arguments = Json::object();
	bool supportsTasks = false;
	CancelFlag* cancel = nullptr;
	std::function<void( const std::string& )> progress;

	[[nodiscard]] bool isCancelled() const noexcept { return cancel && cancel->isSet(); }
};

struct CallOutcome {
	std::optional<ToolResult> result;
	std::optional<Job> task;

	static CallOutcome fromResult( ToolResult r ) { return CallOutcome{ std::move( r ), std::nullopt }; }
	static CallOutcome fromTask( Job j ) { return CallOutcome{ std::nullopt, std::move( j ) }; }
};

// Shared service handles passed to CoreTools, PromptsAndResources, and EngineDXTools.
struct CoreServices {
	const Workspace& workspace;
	EngineLink& engine;
	JobStore& jobs;
	SkillLibrary& skills;
	GuideLibrary& guides;
	HelperLink& bench;
	HelperLink& stage;
	ScriptRunner& runner;

	std::function<void( const std::string& )> rememberLaunch;
	std::function<std::vector<Json>()> allToolDefinitions;
	std::function<std::vector<EngineLink::Method>()> engineTools;
	std::function<void( LogLevel, const std::string&, const Json& )> emitLog;

	mutable std::mutex repoCacheMutex;
	mutable std::optional<std::pair<std::chrono::steady_clock::time_point, JsonObject>> repoCache;
	mutable NativeGraphService graphService;

	CoreServices(
		const Workspace& ws,
		EngineLink& eng,
		JobStore& js,
		SkillLibrary& sk,
		GuideLibrary& gd,
		HelperLink& b,
		HelperLink& st,
		ScriptRunner& run,
		std::function<void( const std::string& )> remLaunch,
		std::function<std::vector<Json>()> allTools,
		std::function<std::vector<EngineLink::Method>()> engTools,
		std::function<void( LogLevel, const std::string&, const Json& )> logFn )
		: workspace( ws )
		, engine( eng )
		, jobs( js )
		, skills( sk )
		, guides( gd )
		, bench( b )
		, stage( st )
		, runner( run )
		, rememberLaunch( std::move( remLaunch ) )
		, allToolDefinitions( std::move( allTools ) )
		, engineTools( std::move( engTools ) )
		, emitLog( std::move( logFn ) ) {}

	CoreServices( const CoreServices& ) = delete;
	CoreServices& operator=( const CoreServices& ) = delete;

	[[nodiscard]] std::optional<JsonObject> cachedRepository( double maxAgeSec ) const {
		std::lock_guard<std::mutex> lock( repoCacheMutex );
		if ( !repoCache ) return std::nullopt;
		if ( std::chrono::duration<double>( std::chrono::steady_clock::now() - repoCache->first ).count() >= maxAgeSec ) {
			return std::nullopt;
		}
		return repoCache->second;
	}

	void storeRepository( const JsonObject& value ) const {
		std::lock_guard<std::mutex> lock( repoCacheMutex );
		repoCache = { std::chrono::steady_clock::now(), value };
	}

	void invalidateRepositoryCache() const {
		std::lock_guard<std::mutex> lock( repoCacheMutex );
		repoCache.reset();
	}
};

struct StaticTool {
	std::string name;
	Json definition;
	std::optional<std::string> fronts;
	std::function<CallOutcome( CoreServices&, const CallContext& )> run;
};

// ============================================================================
// Stage Path Parsing & Typed Edit Application (ported from StageTool/Stage.swift)
// ============================================================================
struct StageHelper {
	static constexpr const char* kProjectFolder = "OrraMetal/Game/Stages";
	static constexpr const char* kShippedFolder = "OrraMetal/Studio/Stage/Stages";
	static constexpr const char* kFreshStage = "{\n  \"stage\": 1,\n  \"seconds\": 10,\n  \"rate\": 30,\n  \"items\": []\n}\n";

	static std::vector<JsonText::Step> parseSteps( std::string_view path ) {
		std::vector<JsonText::Step> out;
		for ( const auto& part : splitChar( path, '.' ) ) {
			std::string_view name = part;
			std::vector<size_t> indices;
			while ( !name.empty() && name.back() == ']' ) {
				size_t open = name.rfind( '[' );
				if ( open == std::string_view::npos ) break;
				std::string_view numStr = name.substr( open + 1, name.size() - open - 2 );
				if ( numStr.empty() || numStr[0] == '-' ) {
					throw std::runtime_error( std::string( path ) + " is not a path: what is between brackets is a number from 0." );
				}
				size_t idx = 0;
				auto [ptr, ec] = std::from_chars( numStr.data(), numStr.data() + numStr.size(), idx );
				if ( ec != std::errc() || ptr != numStr.data() + numStr.size() ) {
					throw std::runtime_error( std::string( path ) + " is not a path: what is between brackets is a number from 0." );
				}
				indices.insert( indices.begin(), idx );
				name = name.substr( 0, open );
			}
			if ( name.empty() || name.find( '[' ) != std::string_view::npos || name.find( ']' ) != std::string_view::npos ) {
				throw std::runtime_error( std::string( path ) + " is not a path." );
			}
			out.push_back( JsonText::Step::fromKey( std::string( name ) ) );
			for ( size_t idx : indices ) out.push_back( JsonText::Step::fromIndex( idx ) );
		}
		if ( out.empty() ) throw std::runtime_error( "A set needs a path." );
		return out;
	}

	static std::vector<std::string> scanStages( const Workspace& ws ) {
		namespace fs = std::filesystem;
		std::vector<std::string> out;
		for ( const char* folder : { kProjectFolder, kShippedFolder } ) {
			std::error_code ec;
			std::string full = ws.path( folder );
			if ( !fs::is_directory( full, ec ) ) continue;
			std::vector<std::string> found;
			for ( const auto& entry : fs::directory_iterator( full, ec ) ) {
				std::string fn = entry.path().filename().string();
				if ( endsWith( fn, ".stage.json" ) ) found.push_back( std::move( fn ) );
			}
			std::sort( found.begin(), found.end() );
			for ( const auto& fn : found ) out.push_back( std::string( folder ) + "/" + fn );
		}
		return out;
	}

	static std::string stageTitle( const std::string& path ) {
		std::string fn = std::filesystem::path( path ).filename().string();
		if ( endsWith( fn, ".stage.json" ) ) return fn.substr( 0, fn.size() - std::strlen( ".stage.json" ) );
		return fn;
	}

	static std::optional<std::string> createStage( const std::string& name, const Workspace& ws ) {
		std::string safe;
		for ( unsigned char c : name ) {
			if ( std::isalnum( c ) || c == ' ' || c == '-' ) safe.push_back( static_cast<char>( c ) );
			else safe.push_back( '-' );
		}
		if ( trim( safe ).empty() ) return std::nullopt;
		std::string path = std::string( kProjectFolder ) + "/" + safe + ".stage.json";
		std::error_code ec;
		int num = 2;
		while ( std::filesystem::exists( ws.path( path ), ec ) ) {
			path = std::string( kProjectFolder ) + "/" + safe + " " + std::to_string( num++ ) + ".stage.json";
		}
		if ( !writeFileAtomic( ws.path( path ), kFreshStage ) ) return std::nullopt;
		return path;
	}

	static std::string freshId( const Json& doc, const std::string& role ) {
		std::unordered_set<std::string> taken;
		if ( const auto* items = doc["items"].arrayPtr() ) {
			for ( const auto& it : *items ) {
				if ( auto id = it["id"].stringValue() ) taken.insert( *id );
			}
		}
		if ( taken.count( role ) == 0 ) return role;
		int n = 2;
		while ( taken.count( role + " " + std::to_string( n ) ) > 0 ) ++n;
		return role + " " + std::to_string( n );
	}

	static void applyEditStep( const Json& step, const Json& kindsReply, JsonText& text ) {
		Json now = text.value();
		const auto* itemsPtr = now["items"].arrayPtr();
		std::vector<Json> items = itemsPtr ? *itemsPtr : std::vector<Json>{};

		auto findIndex = [&]( const std::string& id ) -> size_t {
			for ( size_t i = 0; i < items.size(); ++i ) {
				if ( items[i]["id"].stringValue().value_or( "" ) == id ) return i;
			}
			throw std::runtime_error( id + " is not on this stage" );
		};

		if ( const auto* add = step["add"].objectPtr() ) {
			auto kindName = add->atOrNull( "kind" ).stringValue();
			std::string role;
			bool foundKind = false;
			if ( kindName ) {
				if ( const auto* kindsArr = kindsReply["kinds"].arrayPtr() ) {
					for ( const auto& k : *kindsArr ) {
						if ( k["kind"].stringValue().value_or( "" ) == *kindName ) {
							role = k["role"].stringValue().value_or( "item" );
							foundKind = true;
							break;
						}
					}
				}
			}
			if ( !foundKind ) throw std::runtime_error( "add needs a kind there is. The tool lists them when nothing is given." );
			std::string id = add->atOrNull( "id" ).stringValue().value_or( freshId( now, role ) );
			if ( id.empty() ) throw std::runtime_error( id + " is taken" );
			for ( const auto& it : items ) {
				if ( it["id"].stringValue().value_or( "" ) == id ) throw std::runtime_error( id + " is taken" );
			}
			Json values = add->atOrNull( "values" );
			if ( !values.isObject() ) values = Json::object();
			Json item = Json::pairs( {
				{ "id", id },
				{ "kind", *kindName },
				{ "name", add->atOrNull( "name" ).stringValue().value_or( "" ) },
				{ "values", values },
			} );
			if ( !now["items"].isArray() ) text.insert( {}, "items", Json::array() );
			text.append( { JsonText::Step::fromKey( "items" ) }, item );
			return;
		}
		if ( auto removeId = step["remove"].stringValue() ) {
			size_t idx = findIndex( *removeId );
			text.remove( { JsonText::Step::fromKey( "items" ), JsonText::Step::fromIndex( idx ) } );
			return;
		}
		if ( const auto* ren = step["rename"].objectPtr() ) {
			auto id = ren->atOrNull( "id" ).stringValue();
			auto name = ren->atOrNull( "name" ).stringValue();
			if ( id && name ) {
				size_t idx = findIndex( *id );
				text.set( { JsonText::Step::fromKey( "items" ), JsonText::Step::fromIndex( idx ), JsonText::Step::fromKey( "name" ) },
						  Json::string( *name ) );
				return;
			}
		}
		if ( auto len = step["length"].doubleValue() ) {
			if ( !std::isfinite( *len ) || *len < 0.1 || *len > 3600.0 ) {
				throw std::runtime_error( "A shot is a tenth of a second to an hour long" );
			}
			if ( now["seconds"].isNull() ) text.insert( {}, "seconds", Json::number( *len ) );
			else text.set( { JsonText::Step::fromKey( "seconds" ) }, Json::number( *len ) );
			return;
		}
		if ( const auto* setObj = step["set"].objectPtr() ) {
			auto id = setObj->atOrNull( "id" ).stringValue();
			auto pathStr = setObj->atOrNull( "path" ).stringValue();
			if ( id && pathStr ) {
				auto steps = parseSteps( *pathStr );
				Json val = setObj->atOrNull( "value" );
				size_t idx = findIndex( *id );
				std::vector<JsonText::Step> curPath = {
					JsonText::Step::fromKey( "items" ),
					JsonText::Step::fromIndex( idx ),
				};
				Json here = items[idx];
				if ( !here["values"].isObject() ) {
					if ( val.isNull() ) return;
					text.insert( curPath, "values", Json::object() );
					here = Json::object();
				} else {
					here = here["values"];
				}
				curPath.push_back( JsonText::Step::fromKey( "values" ) );

				for ( size_t off = 0; off < steps.size(); ++off ) {
					bool isLast = ( off + 1 == steps.size() );
					const auto& st = steps[off];
					if ( !st.isIndex ) {
						Json next = here[st.key];
						if ( isLast ) {
							if ( val.isNull() ) {
								if ( !next.isNull() ) {
									auto rmPath = curPath;
									rmPath.push_back( st );
									text.remove( rmPath );
								}
							} else if ( next.isNull() && ( !here.objectPtr() || !here.objectPtr()->contains( st.key ) ) ) {
								text.insert( curPath, st.key, val );
							} else {
								auto setPath = curPath;
								setPath.push_back( st );
								text.set( setPath, val );
							}
						} else if ( next.isNull() ) {
							if ( val.isNull() ) return;
							if ( steps[off + 1].isIndex ) text.insert( curPath, st.key, Json::array() );
							else text.insert( curPath, st.key, Json::object() );
							here = Json::null();
						} else {
							here = next;
						}
					} else {
						const auto* arr = here.arrayPtr();
						size_t cnt = arr ? arr->size() : 0;
						if ( isLast ) {
							if ( val.isNull() ) {
								if ( st.index < cnt ) {
									auto rmPath = curPath;
									rmPath.push_back( st );
									text.remove( rmPath );
								}
							} else if ( st.index < cnt ) {
								auto setPath = curPath;
								setPath.push_back( st );
								text.set( setPath, val );
							} else {
								text.append( curPath, val );
							}
						} else {
							if ( st.index >= cnt ) throw std::runtime_error( "There is no such entry" );
							here = ( *arr )[st.index];
						}
					}
					curPath.push_back( st );
				}
				return;
			}
		}
		throw std::runtime_error( "A step is one of add, set, rename, remove and length." );
	}
};

// ============================================================================
// Core Tools Implementation (All 13 Original Tools + Dynamic Engine Tools)
// ============================================================================
class CoreTools {
public:
	static bool isImageLocation( const Workspace& ws, const std::string& path ) {
		namespace fs = std::filesystem;
		std::error_code ec;
		std::string resolved = fs::weakly_canonical( path, ec ).string();
		if ( ec ) resolved = path;
		std::vector<std::string> roots = {
			fs::weakly_canonical( ws.outputDirectory(), ec ).string() + "/",
			fs::weakly_canonical( ws.path( "Previews" ), ec ).string() + "/",
		};
		bool underRoot = false;
		for ( const auto& r : roots ) {
			if ( startsWith( resolved, r ) ) { underRoot = true; break; }
		}
		if ( !underRoot ) return false;
		std::string ext = toLower( fs::path( resolved ).extension().string() );
		static const std::unordered_set<std::string> kExts = { ".png", ".jpg", ".jpeg", ".webp", ".gif", ".tif", ".tiff" };
		return kExts.count( ext ) > 0;
	}

	static bool isServableImage( const Workspace& ws, const std::string& path ) {
		if ( !isImageLocation( ws, path ) ) return false;
		auto sz = fileSizeBytes( path );
		return sz.has_value() && *sz > 0 && *sz <= ( 256ll << 20 );
	}

	static Json engineToolDefinition( const EngineLink::Method& method ) {
		Json schema = method.params;
		if ( schema["type"].stringValue().value_or( "" ) != "object" ) {
			schema = Schema::object( {} );
		}
		return Schema::defineTool(
			method.toolName(),
			method.name,
			method.summary + " This is the engine method " + method.name +
				", published by the running game; it is listed only while the game runs.",
			std::move( schema ),
			method.access == "read",
			method.access == "destructive",
			false );
	}

	// ---- Status ----
	static Json statusValue( CoreServices& svc ) {
		JsonObject out;
		JsonObject game;
		auto live = svc.engine.call( "engine.status", Json::object(), 5.0 );
		if ( live.ok && live.ok->objectPtr() ) {
			game.set( "running", true );
			for ( const auto& m : live.ok->objectPtr()->members() ) game.set( m.key, m.value() );
		} else if ( svc.engine.isOpen() ) {
			game.set( "running", true );
			game.set( "answering", false );
		} else {
			game.set( "running", false );
			if ( auto built = fileMtimeSeconds( svc.workspace.gameBinary() ) ) {
				game.set( "built", iso8601Utc( *built ) );
				if ( auto cur = svc.workspace.gameIsCurrent() ) game.set( "upToDate", *cur );
			} else {
				game.set( "built", false );
			}
		}
		bool running = game.atOrNull( "running" ).boolValue().value_or( false );
		bool answeringFalse = ( game.atOrNull( "answering" ).boolValue() == std::optional<bool>( false ) );
		bool builtFalse = ( game.atOrNull( "built" ).boolValue() == std::optional<bool>( false ) );
		bool upToDateFalse = ( game.atOrNull( "upToDate" ).boolValue() == std::optional<bool>( false ) );
		out.set( "game", Json::object( std::move( game ) ) );

		std::string lock = svc.workspace.lockState();
		int waiting = svc.workspace.lockWaiters();
		out.set( "machine", Json::pairs( { { "lock", lock }, { "jobsWaiting", Json::integer( waiting ) } } ) );

		auto allJobs = svc.jobs.jobs();
		std::vector<Json> shownJobs;
		std::optional<Job> pendingLaunch;
		for ( const auto& j : allJobs ) {
			if ( !j.isFinished() ) {
				shownJobs.push_back( j.toJson() );
				if ( !pendingLaunch && j.kind == "launch" ) pendingLaunch = j;
			}
		}
		int finishedAdded = 0;
		for ( const auto& j : allJobs ) {
			if ( j.isFinished() && finishedAdded < 3 ) {
				shownJobs.push_back( j.toJson() );
				++finishedAdded;
			}
		}
		out.set( "jobs", Json::array( std::move( shownJobs ) ) );
		out.set( "skillsLeftOut", Json::stringArray( svc.skills.problems() ) );

		std::string next;
		auto engTools = svc.engineTools ? svc.engineTools() : std::vector<EngineLink::Method>{};
		if ( answeringFalse ) {
			next = "A game is open and has not answered for five seconds. It may be loading or waiting for a device. Check again in a moment.";
		} else if ( running && engTools.empty() ) {
			next = "The game answers but has drawn no frame yet, so it publishes no tools. Its window may be hidden or the screen locked. Check again once it is on screen.";
		} else if ( running ) {
			next = "The game is running. Engine tools are listed, and execute can call it; search lists what it offers.";
		} else if ( pendingLaunch ) {
			next = ( pendingLaunch->state == Job::State::Queued )
				? ( "A launch is waiting for the shared job lock (" + std::to_string( waiting ) + " job" +
					( waiting == 1 ? "" : "s" ) + " waiting). Check again shortly." )
				: "The game is starting. Check again in a moment.";
		} else if ( builtFalse ) {
			next = "The launch tool will build the game before starting it.";
		} else if ( upToDateFalse ) {
			next = "The game binary is older than its sources. The launch tool rebuilds it before starting.";
		} else {
			next = "The game is not running. Start it with the launch tool.";
		}
		out.set( "next", std::move( next ) );
		return Json::object( std::move( out ) );
	}

	// ---- Jobs / Reports ----
	static ToolResult reportJob( CoreServices& svc, const Job& j, size_t tailBytes = 4000 ) {
		std::string said;
		if ( j.state == Job::State::Failed ) {
			auto causes = JobProblem::find( svc.jobs.tail( j.id, 200000 ), svc.workspace.root() );
			if ( !causes.empty() ) {
				std::vector<Json> arr;
				for ( const auto& c : causes ) arr.push_back( c.toJson() );
				said = "\n\nCauses:\n" + Json::array( std::move( arr ) ).pretty();
			}
		}
		ToolResult res = ToolResult::text( j.toJson().pretty() + said + "\n\nEnd of log:\n" + svc.jobs.tail( j.id, tailBytes ) );
		res.isError = ( j.state == Job::State::Failed );
		return res;
	}

	static ToolResult jobHandle( CoreServices& svc, const Job& j, const std::string& note ) {
		JsonObject out = j.toJson().objectPtr() ? *j.toJson().objectPtr() : JsonObject{};
		if ( j.state == Job::State::Queued ) out.set( "jobsWaiting", Json::integer( svc.workspace.lockWaiters() ) );
		out.set( "note", note );
		return ToolResult::value( Json::object( std::move( out ) ) );
	}

	static Job waitForJob( CoreServices& svc, const Job& initial, int seconds, const CallContext& ctx,
						   const std::function<bool( const Job& )>& done ) {
		auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds( seconds );
		Job latest = svc.jobs.job( initial.id ).value_or( initial );
		auto lastNote = std::chrono::steady_clock::now();
		while ( !done( latest ) && std::chrono::steady_clock::now() < deadline && !ctx.isCancelled() ) {
			::usleep( 300000 );
			if ( auto refreshed = svc.jobs.job( initial.id ) ) latest = *refreshed;
			auto now = std::chrono::steady_clock::now();
			if ( std::chrono::duration<double>( now - lastNote ).count() > 5.0 ) {
				lastNote = now;
				if ( ctx.progress ) {
					ctx.progress( latest.state == Job::State::Queued
									  ? "Waiting for the shared job lock"
									  : ( latest.title + " is running" ) );
				}
			}
		}
		return latest;
	}

	static std::optional<ToolResult> launchReport( CoreServices& svc, const Job& j ) {
		if ( svc.engine.isRunning() ) {
			Json st = statusValue( svc );
			JsonObject out = st.objectPtr() ? *st.objectPtr() : JsonObject{};
			out.set( "job", j.id );
			std::vector<std::string> names;
			if ( svc.engineTools ) {
				for ( const auto& m : svc.engineTools() ) names.push_back( m.toolName() );
			}
			out.set( "engineTools", Json::stringArray( names ) );
			return ToolResult::value( Json::object( std::move( out ) ) );
		}
		if ( !j.isFinished() ) return std::nullopt;
		ToolResult res = reportJob( svc, j );
		res.isError = true;
		res.addText( "The game's process ended before it answered on its control socket." );
		return res;
	}

	// ---- Enriched Repository Catalog & Spec for `search` ----
	static Json buildStudiosCatalog( const Workspace& ws, const std::vector<SystemModule>& modules ) {
		std::vector<Json> studios;
		for ( const auto& m : modules ) {
			if ( m.layer == "Engine" && m.directory == "API" ) {
				JsonObject s;
				s.set( "name", m.name );
				s.set( "path", m.path );
				s.set( "purpose", m.purpose );
				s.set( "lines", Json::integer( m.lines ) );
				s.set( "inGame", m.live );
				if ( m.config ) s.set( "config", *m.config );
				if ( !m.tests.empty() ) s.set( "tests", Json::stringArray( m.tests ) );
				studios.push_back( Json::object( std::move( s ) ) );
			}
		}
		(void)ws;
		return Json::array( std::move( studios ) );
	}

	static Json buildFeaturesCatalog( const Workspace& ws ) {
		JsonObject out;
		out.set( "presets", Json::stringArray( {
			"configDefaults", "headlessServer", "playableGame",
			"openWorldSandbox", "cinematicProduction", "fullStudio",
		} ) );
		if ( auto txt = readTextFile( ws.path( "OrraMetal/Engine/Config/API/orra_engine_config.json" ) ) ) {
			if ( auto cfg = Json::tryParse( *txt ); cfg && cfg->isObject() ) {
				out.set( "defaults", *cfg );
			}
		}
		return Json::object( std::move( out ) );
	}

	static Json buildEngineIndex( const Workspace& ws, const JsonObject& repo ) {
		// Tools/orra index writes the engine's index and Tools/orra adoption says how far the game reaches into
		// each module. Both are large, so only what they sum to is given here, with where to read the rest.
		JsonObject idx;
		idx.set( "source", "synthesized" );
		if ( auto txt = readTextFile( ws.path( "OrraMetal/Engine/engine_index.json" ) ) ) {
			if ( auto parsed = Json::tryParse( *txt ); parsed && parsed->isObject() ) {
				idx.set( "source", "OrraMetal/Engine/engine_index.json" );
				idx.set( "summary", parsed->objectPtr()->atOrNull( "summary" ) );
			}
		}
		if ( auto txt = readTextFile( ws.path( "Saved/OrraMetal/Adoption.json" ) ) ) {
			if ( auto parsed = Json::tryParse( *txt ); parsed && parsed->isObject() ) {
				JsonObject adoption;
				adoption.set( "source", "Saved/OrraMetal/Adoption.json" );
				adoption.set( "levels", parsed->objectPtr()->atOrNull( "levels" ) );
				adoption.set( "summary", parsed->objectPtr()->atOrNull( "summary" ) );
				adoption.set( "domains", parsed->objectPtr()->atOrNull( "domains" ) );
				adoption.set( "observed", parsed->objectPtr()->atOrNull( "observed" ) );
				idx.set( "adoption", Json::object( std::move( adoption ) ) );
			}
		}
		idx.set( "studiosCount", Json::integer( repo.atOrNull( "studios" ).arrayPtr() ? static_cast<int64_t>( repo.atOrNull( "studios" ).arrayPtr()->size() ) : 0 ) );
		idx.set( "modulesCount", Json::integer( repo.atOrNull( "modules" ).arrayPtr() ? static_cast<int64_t>( repo.atOrNull( "modules" ).arrayPtr()->size() ) : 0 ) );
		idx.set( "partsCount", Json::integer( repo.atOrNull( "parts" ).arrayPtr() ? static_cast<int64_t>( repo.atOrNull( "parts" ).arrayPtr()->size() ) : 0 ) );
		idx.set( "presetsCount", Json::integer( repo.atOrNull( "presets" ).arrayPtr() ? static_cast<int64_t>( repo.atOrNull( "presets" ).arrayPtr()->size() ) : 0 ) );
		idx.set( "configsCount", Json::integer( repo.atOrNull( "configs" ).arrayPtr() ? static_cast<int64_t>( repo.atOrNull( "configs" ).arrayPtr()->size() ) : 0 ) );
		idx.set( "guidesCount", Json::integer( repo.atOrNull( "guides" ).arrayPtr() ? static_cast<int64_t>( repo.atOrNull( "guides" ).arrayPtr()->size() ) : 0 ) );
		idx.set( "testsCount", Json::integer( repo.atOrNull( "tests" ).arrayPtr() ? static_cast<int64_t>( repo.atOrNull( "tests" ).arrayPtr()->size() ) : 0 ) );
		return Json::object( std::move( idx ) );
	}

	static JsonObject repositoryCatalog( CoreServices& svc ) {
		if ( auto cached = svc.cachedRepository( 60.0 ) ) return *cached;
		JsonObject out;
		out.set( "tests", Json::stringArray( svc.workspace.testNames() ) );

		auto modules = SystemsCatalog::scan( svc.workspace );
		std::vector<std::string> areaOrder;
		std::unordered_map<std::string, std::vector<std::string>> held;
		std::unordered_map<std::string, int> used;
		for ( const auto& m : modules ) {
			std::string area = m.layer + ( m.directory.empty() ? "" : ( "/" + m.directory ) );
			if ( held.find( area ) == held.end() ) areaOrder.push_back( area );
			held[area].push_back( m.name );
			if ( m.live ) used[area] += 1;
		}
		std::vector<Json> partsArr;
		for ( const auto& area : areaOrder ) {
			auto pieces = splitChar( area, '/' );
			std::string system = ( pieces.size() > 1 ) ? pieces[1] : ( pieces.empty() ? area : pieces[0] );
			bool optIn = !pieces.empty() && endsWith( pieces.back(), "Frontier" );
			bool frontierPath = false;
			for ( const auto& p : pieces ) {
				if ( endsWith( p, "Frontier" ) ) { frontierPath = true; break; }
			}
			JsonObject part;
			part.set( "area", area );
			part.set( "system", system );
			part.set( "domain", system );
			part.set( "optIn", optIn );
			if ( frontierPath != optIn ) part.set( "frontierAncestor", frontierPath );
			part.set( "modules", Json::stringArray( held[area] ) );
			part.set( "inGame", Json::integer( used[area] ) );
			partsArr.push_back( Json::object( std::move( part ) ) );
		}
		out.set( "parts", Json::array( std::move( partsArr ) ) );

		std::vector<Json> modsArr;
		for ( const auto& m : modules ) {
			JsonObject e;
			e.set( "name", m.name );
			e.set( "path", m.path );
			e.set( "area", m.layer + ( m.directory.empty() ? "" : ( "/" + m.directory ) ) );
			e.set( "purpose", m.purpose );
			if ( m.files.size() > 1 ) e.set( "files", Json::stringArray( m.files ) );
			e.set( "inGame", m.live );
			if ( m.config ) {
				e.set( "config", *m.config );
				e.set( "settingsRead", m.read );
			}
			if ( !m.tests.empty() ) e.set( "tests", Json::stringArray( m.tests ) );
			modsArr.push_back( Json::object( std::move( e ) ) );
		}
		out.set( "modules", Json::array( std::move( modsArr ) ) );

		std::vector<Json> guidesArr;
		for ( const auto& g : svc.guides.guides() ) {
			std::vector<std::string> secs;
			for ( const auto& h : g.headings ) if ( h.level == 2 ) secs.push_back( h.text );
			guidesArr.push_back( Json::pairs( {
				{ "title", g.title },
				{ "path", g.path },
				{ "group", g.group },
				{ "sections", Json::stringArray( secs ) },
			} ) );
		}
		out.set( "guides", Json::array( std::move( guidesArr ) ) );

		ProjectSettings settings( svc.workspace );
		auto presets = settings.scanPresets();
		auto stackVec = settings.stack();
		std::unordered_set<std::string> activeSet( stackVec.begin(), stackVec.end() );
		auto usage = UsageCatalog::read( svc.workspace );
		std::string presetRoot = settings.presetRoot().value_or( "" );

		std::vector<Json> presetsArr;
		for ( const auto& p : presets ) {
			JsonObject e;
			e.set( "id", p.id );
			e.set( "title", p.title );
			e.set( "category", p.category );
			if ( !p.domain.empty() ) e.set( "system", p.domain );
			e.set( "summary", p.summary );
			e.set( "layer", Json::integer( p.layer ) );
			e.set( "path", p.path );
			e.set( "changes", Json::stringArray( p.modules ) );
			if ( !p.tags.empty() ) e.set( "tags", Json::stringArray( p.tags ) );
			int filesRead = 0;
			for ( const auto& m : p.modules ) {
				if ( usage.configs.count( "OrraMetal/Engine/Config/" + m ) > 0 ) ++filesRead;
			}
			e.set( "filesRead", Json::integer( filesRead ) );
			if ( auto why = p.refusal( presetRoot ) ) e.set( "refused", *why );
			e.set( "on", activeSet.count( p.id ) > 0 );
			presetsArr.push_back( Json::object( std::move( e ) ) );
		}
		out.set( "presets", Json::array( std::move( presetsArr ) ) );

		auto chosen = settings.applied( presets );
		std::vector<std::string> chosenIds;
		for ( const auto& p : chosen ) chosenIds.push_back( p.id );
		std::vector<Json> overlapsArr;
		for ( const auto& ov : settings.overlaps( chosen ) ) {
			if ( !ov.differs() ) continue;
			std::string key;
			for ( size_t i = 0; i < ov.path.size(); ++i ) {
				if ( i > 0 ) key.push_back( '.' );
				key += ov.path[i];
			}
			std::vector<Json> claimsArr;
			for ( const auto& c : ov.claims ) {
				claimsArr.push_back( Json::pairs( { { "by", c.preset.value_or( "project" ) }, { "value", c.value } } ) );
			}
			overlapsArr.push_back( Json::pairs( {
				{ "config", ov.config },
				{ "key", key },
				{ "claims", Json::array( std::move( claimsArr ) ) },
			} ) );
		}
		std::vector<std::string> configsRead( usage.configs.begin(), usage.configs.end() );
		JsonObject project;
		project.set( "overrides", ProjectSettings::kRoot );
		project.set( "presetsOn", Json::stringArray( chosenIds ) );
		project.set( "overrideDirectories", Json::stringArray( settings.overrideDirectories( presets ) ) );
		project.set( "overlaps", Json::array( std::move( overlapsArr ) ) );
		project.set( "configsRead", Json::stringArray( configsRead ) );
		out.set( "project", Json::object( std::move( project ) ) );

		std::vector<Json> resArr;
		for ( const auto& r : svc.workspace.resourceTables() ) {
			resArr.push_back( Json::pairs( {
				{ "name", r.name }, { "path", r.path },
				{ "fields", Json::stringArray( r.fields ) }, { "records", Json::integer( r.records ) },
			} ) );
		}
		out.set( "resources", Json::array( std::move( resArr ) ) );

		std::vector<Json> graphArr;
		for ( const auto& g : svc.workspace.graphFiles() ) {
			graphArr.push_back( Json::pairs( {
				{ "name", g.name }, { "domain", g.domain },
				{ "nodes", Json::integer( g.nodes ) }, { "path", g.path },
			} ) );
		}
		out.set( "graphs", Json::array( std::move( graphArr ) ) );

		std::vector<Json> cfgArr;
		for ( const auto& c : svc.workspace.configFiles() ) {
			cfgArr.push_back( Json::pairs( {
				{ "layer", c.layer }, { "module", c.module },
				{ "path", c.path }, { "keys", Json::integer( c.keys ) },
			} ) );
		}
		out.set( "configs", Json::array( std::move( cfgArr ) ) );

		out.set( "studios", buildStudiosCatalog( svc.workspace, modules ) );
		out.set( "features", buildFeaturesCatalog( svc.workspace ) );
		out.set( "engineIndex", buildEngineIndex( svc.workspace, out ) );

		svc.storeRepository( out );
		return out;
	}

	static JsonObject buildSpec( CoreServices& svc ) {
		JsonObject out;
		JsonObject game;
		Json catalog = svc.engine.liveCatalog();
		if ( catalog.isNull() ) {
			Json saved = svc.engine.remembered();
			catalog = saved["catalog"];
			game.set( "running", false );
			game.set( "catalog", catalog.isNull() ? "none" : "saved" );
			if ( !catalog.isNull() ) {
				game.set( "savedAt", saved["savedAt"] );
				game.set( "about", saved["about"] );
			}
		} else {
			game.set( "running", true );
			game.set( "catalog", "live" );
			game.set( "about", svc.engine.about() );
		}
		out.set( "game", Json::object( std::move( game ) ) );
		out.set( "methods", catalog["methods"].isArray() ? catalog["methods"] : Json::array() );
		out.set( "topics", catalog["topics"].isArray() ? catalog["topics"] : Json::array() );

		std::vector<Json> toolsArr;
		Json launchProps = Json::null();
		auto defs = svc.allToolDefinitions ? svc.allToolDefinitions() : std::vector<Json>{};
		for ( const auto& t : defs ) {
			std::string desc = t["description"].stringValue().value_or( "" );
			size_t nl = desc.find( '\n' );
			std::string summary = ( nl == std::string::npos ) ? desc : desc.substr( 0, nl );
			toolsArr.push_back( Json::pairs( { { "name", t["name"] }, { "summary", summary } } ) );
			if ( t["name"].stringValue().value_or( "" ) == "launch" ) {
				launchProps = t["inputSchema"]["properties"];
			}
		}
		out.set( "tools", Json::array( std::move( toolsArr ) ) );

		std::vector<Json> skillsArr;
		for ( const auto& s : svc.skills.skills() ) {
			skillsArr.push_back( Json::pairs( {
				{ "name", s.name }, { "description", s.description }, { "uri", s.uri() },
			} ) );
		}
		out.set( "skills", Json::array( std::move( skillsArr ) ) );

		JsonObject repo = repositoryCatalog( svc );
		for ( const auto& m : repo.members() ) out.set( m.key, m.value() );
		out.set( "launch", launchProps );
		return out;
	}

	// ---- docs.find / docs.read libraries for Code Mode ----
	static std::optional<EngineLink::CallResult> lookUpDocs( CoreServices& svc, const std::string& method, const Json& params ) {
		auto refuse = []( const std::string& msg ) -> EngineLink::CallResult {
			return { std::nullopt, RemoteError( RemoteError::kInvalidParams, msg ) };
		};
		auto placeJson = []( const Guide::Heading& h ) {
			return Json::pairs( { { "level", Json::integer( h.level ) }, { "section", h.text }, { "line", Json::integer( h.line ) } } );
		};
		if ( method == "docs.find" ) {
			auto text = params["text"].stringValue();
			if ( !text || trim( *text ).empty() ) {
				return refuse( "docs.find takes { text, guide?, limit? }: the words to look for, and a guide's path or title to keep to." );
			}
			int limit = static_cast<int>( params["limit"].intValue().value_or( 10 ) );
			if ( limit < 1 || limit > 60 ) return refuse( "limit must be 1 to 60." );
			auto passages = svc.guides.find( *text, params["guide"].stringValue(), limit );
			std::vector<Json> arr;
			for ( const auto& p : passages ) {
				arr.push_back( Json::pairs( {
					{ "guide", p.guide }, { "path", p.path }, { "section", p.section },
					{ "line", Json::integer( p.line ) }, { "text", p.text },
				} ) );
			}
			return EngineLink::CallResult{ Json::array( std::move( arr ) ), std::nullopt };
		}
		if ( method == "docs.read" ) {
			auto name = params["path"].stringValue();
			if ( !name ) name = params["guide"].stringValue();
			if ( !name ) {
				return refuse( "docs.read takes { guide, section? or line?, limit? }: a path, file name or title from spec.guides or docs.find." );
			}
			auto guide = svc.guides.guideNamed( *name );
			if ( !guide ) return refuse( "No guide is called " + *name + ". spec.guides in the search tool lists them." );
			int limit = static_cast<int>( params["limit"].intValue().value_or( 12000 ) );
			if ( limit < 500 || limit > 60000 ) return refuse( "limit must be 500 to 60000 characters." );
			auto section = params["section"].stringValue();
			std::optional<int> lineOpt;
			if ( auto l = params["line"].intValue() ) lineOpt = static_cast<int>( *l );
			auto reading = svc.guides.read( *guide, section, lineOpt, limit );
			if ( !reading ) {
				std::string near;
				int cnt = 0;
				for ( const auto& h : guide->headings ) {
					if ( h.level == 2 && cnt < 12 ) {
						if ( cnt > 0 ) near += "; ";
						near += h.text;
						++cnt;
					}
				}
				return refuse( guide->title + " has no section called " + section.value_or( "" ) + ". It has: " + near + "." );
			}
			JsonObject out;
			out.set( "guide", reading->guide.title );
			out.set( "path", reading->guide.path );
			if ( reading->heading ) {
				out.set( "section", reading->heading->text );
				out.set( "line", Json::integer( reading->heading->line ) );
			}
			out.set( "text", reading->text );
			if ( reading->cut ) out.set( "cut", true );
			if ( reading->cut || !reading->heading ) {
				std::vector<Json> parts;
				for ( const auto& p : reading->parts ) parts.push_back( placeJson( p ) );
				out.set( "parts", Json::array( std::move( parts ) ) );
			}
			return EngineLink::CallResult{ Json::object( std::move( out ) ), std::nullopt };
		}
		return std::nullopt;
	}

	static ToolResult formatScriptResult( const ScriptOutcome& outcome, bool truncate, const std::vector<std::string>& attachments ) {
		ToolResult result;
		std::string text;
		if ( outcome.error ) {
			result.isError = true;
			text = "Error: " + *outcome.error;
			if ( outcome.succeeded > 0 ) {
				text += ( outcome.succeeded == 1 )
					? "\n1 call had succeeded before it stopped; its effect stays."
					: ( "\n" + std::to_string( outcome.succeeded ) + " calls had succeeded before it stopped; their effects stay." );
			}
		} else {
			Json value = outcome.value.value_or( Json::null() );
			if ( truncate ) {
				int budget = Truncation::kDefaultCharacters;
				auto fitted = Truncation::fit( value, budget );
				text = fitted.value.pretty();
				int rounds = 0;
				while ( fitted.truncated && static_cast<int>( text.size() ) > Truncation::kDefaultCharacters && rounds < 4 ) {
					budget = std::max( 1000, budget * Truncation::kDefaultCharacters / static_cast<int>( text.size() ) * 9 / 10 );
					fitted = Truncation::fit( value, budget );
					text = fitted.value.pretty();
					++rounds;
				}
				if ( fitted.truncated ) {
					text += "\n\nThe result was cut to fit. Return less from the function, or pass truncate false.";
				}
				if ( fitted.value.isObject() && !fitted.truncated && outcome.logs.empty() ) {
					result.structuredContent = fitted.value;
				}
			} else {
				text = value.pretty();
				if ( value.isObject() && outcome.logs.empty() ) result.structuredContent = value;
			}
		}
		if ( !outcome.logs.empty() ) {
			std::string logged;
			for ( size_t i = 0; i < outcome.logs.size(); ++i ) {
				if ( i > 0 ) logged.push_back( '\n' );
				logged += outcome.logs[i];
			}
			if ( logged.size() > 8000 ) logged = logged.substr( 0, 8000 ) + "\n" + Truncation::kMarker;
			text += "\n\nconsole:\n" + logged;
		}
		result.addText( std::move( text ) );
		int edge = attachments.size() > 1 ? 1024 : Images::kDefaultEdge;
		for ( const auto& path : attachments ) {
			if ( auto preview = Images::preview( path, edge ) ) result.addImage( *preview );
		}
		return result;
	}

	// ---- Individual Tool Handlers ----
	static ToolResult runSearch( CoreServices& svc, const CallContext& ctx ) {
		auto code = ctx.arguments["code"].stringValue();
		if ( !code || code->empty() ) {
			return ToolResult::error( "code is required: a JavaScript async arrow function, such as async () => spec.methods.map(m => m.name)" );
		}
		ScriptRunner::Request req;
		req.code = *code;
		req.globals.set( "spec", Json::object( buildSpec( svc ) ) );
		req.libraries["docs"] = { "find", "read" };
		ScriptRunner::Limits limits;
		limits.seconds = 20.0;
		auto outcome = svc.runner.run(
			req, limits,
			[&]() { return ctx.isCancelled(); },
			[&]( const std::string& method, const Json& params ) -> EngineLink::CallResult {
				if ( auto docRes = lookUpDocs( svc, method, params ) ) return *docRes;
				return { std::nullopt, RemoteError( RemoteError::kRefused, "search has no API to call (" + method + "). Use the execute tool to call the game." ) };
			} );
		return formatScriptResult( outcome, ctx.arguments["truncate"].boolValue().value_or( true ), {} );
	}

	static ToolResult runExecute( CoreServices& svc, const CallContext& ctx ) {
		auto code = ctx.arguments["code"].stringValue();
		if ( !code || code->empty() ) {
			return ToolResult::error( "code is required: a JavaScript async arrow function, such as async () => orra.engine.status()" );
		}
		int seconds = static_cast<int>( ctx.arguments["timeout_seconds"].intValue().value_or( 30 ) );
		if ( seconds < 1 || seconds > 120 ) return ToolResult::error( "timeout_seconds must be 1 to 120." );
		auto methods = svc.engine.methods();
		if ( methods.empty() ) return ToolResult::error( EngineLink::kNotRunning );

		std::unordered_map<std::string, EngineLink::Method> known;
		std::vector<std::string> apiNames;
		for ( const auto& m : methods ) {
			known[m.name] = m;
			apiNames.push_back( m.name );
		}
		apiNames.push_back( "attach" );
		apiNames.push_back( "sleep" );

		static const std::unordered_map<std::string, std::string> kFronts = {
			{ "engine.status", "status" }, { "frame.capture", "capture" }, { "engine.quit", "stop" },
		};

		ScriptRunner::Request req;
		req.code = *code;
		req.apiName = "orra";
		req.api = std::move( apiNames );
		req.libraries["docs"] = { "find", "read" };
		ScriptRunner::Limits limits;
		limits.seconds = static_cast<double>( seconds );
		auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds( seconds );
		std::vector<std::string> attachments;

		auto outcome = svc.runner.run(
			req, limits,
			[&]() { return ctx.isCancelled(); },
			[&]( const std::string& method, const Json& params ) -> EngineLink::CallResult {
				if ( auto docRes = lookUpDocs( svc, method, params ) ) return *docRes;
				if ( method == "attach" ) {
					auto path = params["path"].stringValue();
					if ( !path ) return { std::nullopt, RemoteError( RemoteError::kInvalidParams, "attach takes { path }: an image file the game wrote." ) };
					if ( !isServableImage( svc.workspace, *path ) ) {
						return { std::nullopt, RemoteError( RemoteError::kRefused,
							"Only image files under Saved/OrraMetal or Previews can be attached, and " + *path + " is not one." ) };
					}
					if ( attachments.size() >= 8 ) {
						return { std::nullopt, RemoteError( RemoteError::kRefused, "A result carries at most 8 images." ) };
					}
					attachments.push_back( *path );
					return { Json::pairs( { { "attached", Json::integer( static_cast<int64_t>( attachments.size() ) ) } } ), std::nullopt };
				}
				if ( method == "sleep" ) {
					auto wanted = params["seconds"].doubleValue();
					if ( !wanted || !std::isfinite( *wanted ) || *wanted < 0.0 || *wanted > 30.0 ) {
						return { std::nullopt, RemoteError( RemoteError::kInvalidParams, "sleep takes { seconds } from 0 to 30." ) };
					}
					double remaining = std::max( 0.0, std::chrono::duration<double>( deadline - std::chrono::steady_clock::now() ).count() );
					double sleepFor = std::min( *wanted, remaining );
					if ( sleepFor > 0.0 ) {
						std::this_thread::sleep_for( std::chrono::milliseconds( static_cast<int64_t>( sleepFor * 1000.0 ) ) );
					}
					return { Json::object(), std::nullopt };
				}
				auto it = known.find( method );
				if ( it == known.end() ) {
					return { std::nullopt, RemoteError( RemoteError::kMethodNotFound,
						"The game has no method of that name. spec.methods in the search tool lists what it has." ) };
				}
				if ( it->second.access == "destructive" ) {
					auto fit = kFronts.find( method );
					std::string instead = ( fit != kFronts.end() ) ? ( "the " + fit->second + " tool" ) : ( "the " + it->second.toolName() + " tool" );
					return { std::nullopt, RemoteError( RemoteError::kRefused,
						"It is destructive, so it is not callable from a script. Use " + instead + " in a call of its own." ) };
				}
				double rem = std::chrono::duration<double>( deadline - std::chrono::steady_clock::now() ).count();
				return svc.engine.call( method, params, std::min( 30.0, std::max( 1.0, rem ) ) );
			} );
		return formatScriptResult( outcome, ctx.arguments["truncate"].boolValue().value_or( true ), attachments );
	}

	static ToolResult runCapture( CoreServices& svc, const CallContext& ctx ) {
		int edge = static_cast<int>( ctx.arguments["max_edge"].intValue().value_or( Images::kDefaultEdge ) );
		if ( edge < 256 || edge > 2576 ) return ToolResult::error( "max_edge must be 256 to 2576." );
		auto shot = svc.engine.call( "frame.capture", Json::object(), 20.0 );
		if ( !shot.ok ) return ToolResult::error( shot.err ? shot.err->what() : EngineLink::kNotRunning );
		auto path = ( *shot.ok )["path"].stringValue();
		std::optional<ImagePreview> preview = path ? Images::preview( *path, edge ) : std::nullopt;
		if ( !preview ) {
			return ToolResult::error( "The game reported a capture, but its file could not be read: " + shot.ok->serialize() );
		}
		JsonObject described = shot.ok->objectPtr() ? *shot.ok->objectPtr() : JsonObject{};
		described.set( "shown", Json::pairs( { { "width", Json::integer( preview->width ) }, { "height", Json::integer( preview->height ) } } ) );
		ToolResult res = ToolResult::value( Json::object( std::move( described ) ) );
		res.addImage( *preview );
		return res;
	}

	static std::optional<int> waitSeconds( const CallContext& ctx, int fallback ) {
		if ( ctx.arguments["wait_seconds"].isNull() ) return fallback;
		auto v = ctx.arguments["wait_seconds"].intValue();
		if ( !v || *v < 0 || *v > 600 ) return std::nullopt;
		return static_cast<int>( *v );
	}

	static std::optional<std::string> blockedByGame( CoreServices& svc, const CallContext& ctx, const std::string& what ) {
		if ( ctx.arguments["queue"].boolValue().value_or( false ) ) return std::nullopt;
		if ( !svc.engine.isOpen() && !svc.jobs.active( "launch" ).has_value() ) return std::nullopt;
		return "The game is running and holds the shared job lock, so " + what +
			   " cannot start until it exits. Stop it with the stop tool first, or pass queue true to line this up behind it.";
	}

	static CallOutcome runBuild( CoreServices& svc, const CallContext& ctx ) {
		if ( const auto* obj = ctx.arguments.objectPtr() ) {
			for ( const auto& m : obj->members() ) {
				if ( m.key != "queue" && m.key != "wait_seconds" ) {
					return CallOutcome::fromResult( ToolResult::error(
						"Unknown build option " + m.key + ". Every build uses the project\xE2\x80\x99s provenance checks." ) );
				}
			}
		}
		auto seconds = waitSeconds( ctx, 60 );
		if ( !seconds ) return CallOutcome::fromResult( ToolResult::error( "wait_seconds must be 0 to 600." ) );
		if ( auto active = svc.jobs.active( "build" ) ) {
			return CallOutcome::fromResult( jobHandle( svc, *active, "A build is already under way. Check it with the job tool." ) );
		}
		if ( auto blocked = blockedByGame( svc, ctx, "a build" ) ) return CallOutcome::fromResult( ToolResult::error( *blocked ) );
		try {
			Job j = svc.jobs.start( "build", "Build", svc.workspace.buildScript() );
			if ( ctx.supportsTasks ) return CallOutcome::fromTask( j );
			Job latest = waitForJob( svc, j, *seconds, ctx, []( const Job& cur ) { return cur.isFinished(); } );
			if ( latest.isFinished() ) return CallOutcome::fromResult( reportJob( svc, latest ) );
			return CallOutcome::fromResult( jobHandle( svc, latest, "The build is still going. Check it with the job tool, or cancel it with stop." ) );
		} catch ( const std::exception& e ) {
			return CallOutcome::fromResult( ToolResult::error( e.what() ) );
		}
	}

	static CallOutcome runTest( CoreServices& svc, const CallContext& ctx ) {
		auto seconds = waitSeconds( ctx, 60 );
		if ( !seconds ) return CallOutcome::fromResult( ToolResult::error( "wait_seconds must be 0 to 600." ) );
		auto name = ctx.arguments["name"].stringValue();
		if ( !name || name->empty() ) {
			return CallOutcome::fromResult( ToolResult::error( "name is required: the test program to run, such as RemoteProtocolTest." ) );
		}
		auto known = svc.workspace.testNames();
		if ( std::find( known.begin(), known.end(), *name ) == known.end() ) {
			std::string low = toLower( *name );
			std::vector<std::string> close;
			for ( const auto& k : known ) {
				if ( toLower( k ).find( low ) != std::string::npos && close.size() < 12 ) close.push_back( k );
			}
			std::string hint;
			if ( close.empty() ) {
				hint = "spec.tests in the search tool lists all " + std::to_string( known.size() ) + ".";
			} else {
				hint = "Did you mean: ";
				for ( size_t i = 0; i < close.size(); ++i ) {
					if ( i > 0 ) hint += ", ";
					hint += close[i];
				}
				hint += "?";
			}
			return CallOutcome::fromResult( ToolResult::error( "There is no test program named " + *name + " in OrraMetal/tests. " + hint ) );
		}
		auto rules = svc.workspace.testsWithRules();
		if ( !rules.empty() && rules.count( *name ) == 0 ) {
			return CallOutcome::fromResult( ToolResult::error(
				*name + " is in OrraMetal/tests, but the Makefile has no rule for it, so it cannot be built or run here. "
				"Add it to ENGINE_MM_TEST_NAMES, ENGINE_CPP_TEST_NAMES, or TEST_NAMES first." ) );
		}
		if ( auto blocked = blockedByGame( svc, ctx, "a test" ) ) return CallOutcome::fromResult( ToolResult::error( *blocked ) );
		try {
			Job j = svc.jobs.start( "test", *name, svc.workspace.testScript( *name ), {}, svc.workspace.testJobClass( *name ) );
			if ( ctx.supportsTasks ) return CallOutcome::fromTask( j );
			Job latest = waitForJob( svc, j, *seconds, ctx, []( const Job& cur ) { return cur.isFinished(); } );
			if ( latest.isFinished() ) return CallOutcome::fromResult( reportJob( svc, latest ) );
			return CallOutcome::fromResult( jobHandle( svc, latest, "The test is still going. Check it with the job tool, or cancel it with stop." ) );
		} catch ( const std::exception& e ) {
			return CallOutcome::fromResult( ToolResult::error( e.what() ) );
		}
	}

	static CallOutcome runLaunch( CoreServices& svc, const CallContext& ctx ) {
		auto seconds = waitSeconds( ctx, 30 );
		if ( !seconds ) return CallOutcome::fromResult( ToolResult::error( "wait_seconds must be 0 to 600." ) );
		if ( auto bad = LaunchOptions::malformedOption( ctx.arguments ) ) {
			return CallOutcome::fromResult( ToolResult::error( *bad ) );
		}
		LaunchOptions opts = LaunchOptions::fromJson( ctx.arguments );
		if ( ctx.arguments["studio"].isNull() ) {
			std::error_code ec;
			opts.studio = std::filesystem::exists( svc.workspace.overlayLibrary(), ec );
		}
		if ( auto prob = opts.problem() ) {
			return CallOutcome::fromResult( ToolResult::error( "Those launch options will not work: " + *prob + "." ) );
		}
		if ( svc.engine.isRunning() ) {
			Json st = statusValue( svc );
			JsonObject out = st.objectPtr() ? *st.objectPtr() : JsonObject{};
			out.set( "note", "The game was already running; nothing was started. Launch options apply only to a new session." );
			return CallOutcome::fromResult( ToolResult::value( Json::object( std::move( out ) ) ) );
		}
		Job j;
		if ( auto pending = svc.jobs.active( "launch" ) ) {
			j = *pending;
		} else {
			try {
				j = svc.jobs.start( "launch", "Saint Orra", svc.workspace.launchScript( opts ), svc.workspace.launchEnvironment( opts ) );
				if ( svc.rememberLaunch ) svc.rememberLaunch( j.id );
			} catch ( const std::exception& e ) {
				return CallOutcome::fromResult( ToolResult::error( e.what() ) );
			}
		}
		if ( ctx.supportsTasks ) return CallOutcome::fromTask( j );
		Job latest = waitForJob( svc, j, *seconds, ctx, [&]( const Job& cur ) {
			return cur.isFinished() || svc.engine.isRunning();
		} );
		if ( auto rep = launchReport( svc, latest ) ) return CallOutcome::fromResult( std::move( *rep ) );
		return CallOutcome::fromResult( jobHandle(
			svc, latest,
			latest.state == Job::State::Queued
				? "The game is waiting for the shared job lock. The status tool shows when it has come up."
				: "The game is starting. The status tool shows when it has come up." ) );
	}

	static ToolResult runStop( CoreServices& svc, const CallContext& ctx ) {
		if ( auto id = ctx.arguments["job"].stringValue() ) {
			auto j = svc.jobs.job( *id );
			if ( !j ) return ToolResult::error( "There is no job with the id " + *id + ". The job tool lists recent ones." );
			if ( !svc.jobs.cancel( *id ) ) {
				return ToolResult::text( j->title + " had already finished (" + j->stateName() + ")." );
			}
			return ToolResult::text( "Cancelled " + j->title + " (" + *id + ")." );
		}
		if ( svc.engine.isRunning() ) {
			(void)svc.engine.call( "engine.quit", Json::object(), 5.0 );
			auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds( 8 );
			while ( svc.engine.isRunning() && std::chrono::steady_clock::now() < deadline ) ::usleep( 300000 );
			if ( !svc.engine.isRunning() ) return ToolResult::text( "The game has stopped, which releases the shared job lock." );
		}
		if ( auto session = svc.jobs.active( "launch" ) ) {
			svc.jobs.cancel( session->id );
			return ToolResult::text( "The game did not quit when asked, so its process was ended (" + session->id + ")." );
		}
		if ( svc.engine.isOpen() ) {
			return ToolResult::error(
				"The game did not quit when asked, and it was not started by this server, so there is no process this server may end. Close its window." );
		}
		return ToolResult::text( "The game is not running." );
	}

	static ToolResult runJob( CoreServices& svc, const CallContext& ctx ) {
		int tail = static_cast<int>( ctx.arguments["tail_bytes"].intValue().value_or( 4000 ) );
		if ( tail < 200 || tail > 20000 ) return ToolResult::error( "tail_bytes must be 200 to 20000." );
		auto id = ctx.arguments["job"].stringValue();
		if ( !id ) {
			auto all = svc.jobs.jobs();
			std::vector<Json> recent;
			for ( size_t i = 0; i < all.size() && i < 12; ++i ) recent.push_back( all[i].toJson() );
			return ToolResult::value( Json::pairs( { { "jobs", Json::array( std::move( recent ) ) } } ) );
		}
		auto j = svc.jobs.job( *id );
		if ( !j ) return ToolResult::error( "There is no job with the id " + *id + ". Call job with no id to list recent ones." );
		if ( j->isFinished() ) return reportJob( svc, *j, static_cast<size_t>( tail ) );
		JsonObject out = j->toJson().objectPtr() ? *j->toJson().objectPtr() : JsonObject{};
		if ( j->state == Job::State::Queued ) out.set( "jobsWaiting", Json::integer( svc.workspace.lockWaiters() ) );
		return ToolResult::text( Json::object( std::move( out ) ).pretty() + "\n\nEnd of log:\n" + svc.jobs.tail( *id, static_cast<size_t>( tail ) ) );
	}

	// ---- Settings Tool (Engine-first config lookup, strict finite values, sparse Game/Overrides writes) ----
	static std::optional<std::pair<std::string, std::vector<std::string>>> resolveConfigModule( const Workspace& ws, const std::string& name ) {
		auto files = ws.configFiles();
		// Sort Engine-first while preserving path order within each layer.
		std::stable_sort( files.begin(), files.end(), []( const Workspace::ConfigFile& a, const Workspace::ConfigFile& b ) {
			if ( a.layer != b.layer ) return a.layer == "Engine";
			return a.path < b.path;
		} );
		std::string low = toLower( name );
		std::string wanted = low;
		if ( endsWith( wanted, "_config.json" ) ) wanted.resize( wanted.size() - std::strlen( "_config.json" ) );
		std::string snakeName = toLower( SystemsCatalog::snake( name ) );

		const Workspace::ConfigFile* found = nullptr;
		for ( const auto& f : files ) if ( toLower( f.path ) == low ) { found = &f; break; }
		if ( !found ) for ( const auto& f : files ) if ( toLower( f.module ) == wanted ) { found = &f; break; }
		if ( !found ) {
			for ( const auto& f : files ) {
				std::string last = std::filesystem::path( f.module ).filename().string();
				if ( toLower( last ) == snakeName ) { found = &f; break; }
			}
		}
		if ( !found ) {
			for ( const auto& f : files ) {
				if ( endsWith( toLower( f.module ), "/" + wanted ) ) { found = &f; break; }
			}
		}
		if ( !found ) return std::nullopt;

		std::filesystem::path mp( found->module );
		std::string parent = mp.parent_path().generic_string();
		std::string stem = mp.filename().string();
		std::string dir = "OrraMetal/" + found->layer + ( parent.empty() ? "" : ( "/" + parent ) );
		std::vector<std::string> sources;
		std::error_code ec;
		if ( std::filesystem::is_directory( ws.path( dir ), ec ) ) {
			for ( const auto& entry : std::filesystem::directory_iterator( ws.path( dir ), ec ) ) {
				std::string fn = entry.path().filename().string();
				std::string ext = entry.path().extension().string();
				if ( ext == ".hpp" || ext == ".h" || ext == ".inl" || ext == ".mm" || ext == ".cpp" ) {
					if ( SystemsCatalog::snake( entry.path().stem().string() ) == stem ) {
						sources.push_back( dir + "/" + fn );
					}
				}
			}
		}
		return std::make_pair( found->path, std::move( sources ) );
	}

	static std::optional<std::string> settingsRefusal(
		const Json& value, const Json& now, const SettingRule* rule,
		const std::string* fixedReason, const std::vector<std::string>* words ) {
		if ( fixedReason ) return "it is fixed when the code is compiled. " + *fixedReason + ".";
		auto checkNum = [&]( double n ) -> std::optional<std::string> {
			if ( !std::isfinite( n ) ) return "it takes a finite number.";
			if ( rule && rule->kind == SettingRule::Kind::Whole && std::trunc( n ) != n ) return "it takes a whole number.";
			if ( rule && rule->least && n < *rule->least ) return "it must be at least " + Json::number( *rule->least ).serialize() + ".";
			if ( rule && rule->most && n > *rule->most ) return "it must be at most " + Json::number( *rule->most ).serialize() + ".";
			return std::nullopt;
		};
		if ( now.isBool() ) return value.isBool() ? std::nullopt : std::optional<std::string>( "it takes true or false." );
		if ( now.isNumber() ) {
			auto d = value.doubleValue();
			if ( !d ) return "it takes a number.";
			return checkNum( *d );
		}
		if ( now.isString() ) {
			auto w = value.stringValue();
			if ( !w ) return "it takes a word.";
			if ( words && std::find( words->begin(), words->end(), *w ) == words->end() ) {
				std::string joined;
				for ( size_t i = 0; i < words->size(); ++i ) { if ( i > 0 ) joined += ", "; joined += ( *words )[i]; }
				return "it must be one of: " + joined + ".";
			}
			return std::nullopt;
		}
		if ( const auto* items = now.arrayPtr() ) {
			const auto* given = value.arrayPtr();
			if ( !given ) return "it takes a whole array.";
			bool allNum = items->size() <= 4;
			if ( allNum ) for ( const auto& it : *items ) if ( !it.isNumber() ) allNum = false;
			if ( allNum ) {
				if ( given->size() != items->size() ) return "it takes " + std::to_string( items->size() ) + " numbers.";
				for ( const auto& g : *given ) {
					auto d = g.doubleValue();
					if ( !d ) return "it takes " + std::to_string( items->size() ) + " numbers.";
					if ( auto bad = checkNum( *d ) ) return bad;
				}
			}
			return std::nullopt;
		}
		if ( now.isObject() ) return "it is a group of settings. Change one of those inside it.";
		return std::nullopt;
	}

	static ToolResult runSettings( CoreServices& svc, const CallContext& ctx ) {
		ProjectSettings settings( svc.workspace );
		auto presets = settings.scanPresets();
		std::string presetRoot = settings.presetRoot().value_or( "" );

		if ( const auto* wantedPresets = ctx.arguments["presets"].arrayPtr() ) {
			std::vector<std::string> ids;
			for ( const auto& item : *wantedPresets ) {
				if ( auto s = item.stringValue() ) ids.push_back( *s );
			}
			for ( const auto& id : ids ) {
				const Preset* found = nullptr;
				for ( const auto& p : presets ) if ( p.id == id ) { found = &p; break; }
				if ( !found ) {
					std::string tail = toLower( std::filesystem::path( id ).filename().string() );
					std::vector<std::string> close;
					for ( const auto& p : presets ) {
						if ( toLower( p.id ).find( tail ) != std::string::npos && close.size() < 6 ) close.push_back( p.id );
					}
					std::string hint = close.empty() ? "spec.presets in the search tool lists them." : ( "Did you mean: " + [&]() {
						std::string s; for ( size_t i = 0; i < close.size(); ++i ) { if ( i ) s += ", "; s += close[i]; } return s + "?";
					}() );
					return ToolResult::error( "There is no preset " + id + ". " + hint );
				}
				if ( auto why = found->refusal( presetRoot ) ) return ToolResult::error( *why );
			}
			try {
				settings.setStack( ids );
				svc.invalidateRepositoryCache();
			} catch ( const std::exception& e ) {
				return ToolResult::error( std::string( "The presets were not changed: " ) + e.what() );
			}
		}

		auto modName = ctx.arguments["module"].stringValue();
		if ( !modName ) {
			if ( !ctx.arguments["key"].isNull() ) return ToolResult::error( "key needs module: the module whose setting it is." );
			// Overview
			auto usage = UsageCatalog::read( svc.workspace );
			auto chosen = settings.applied( presets );
			std::vector<Json> chosenArr;
			for ( const auto& p : chosen ) {
				int filesRead = 0;
				for ( const auto& m : p.modules ) if ( usage.configs.count( "OrraMetal/Engine/Config/" + m ) > 0 ) ++filesRead;
				chosenArr.push_back( Json::pairs( {
					{ "id", p.id }, { "title", p.title },
					{ "files", Json::integer( static_cast<int64_t>( p.modules.size() ) ) },
					{ "filesRead", Json::integer( filesRead ) },
				} ) );
			}
			std::vector<Json> overlapsArr;
			for ( const auto& ov : settings.overlaps( chosen ) ) {
				if ( !ov.differs() ) continue;
				std::string key;
				for ( size_t i = 0; i < ov.path.size(); ++i ) { if ( i ) key.push_back( '.' ); key += ov.path[i]; }
				std::vector<Json> claimsArr;
				for ( const auto& c : ov.claims ) {
					claimsArr.push_back( Json::pairs( { { "by", c.preset.value_or( "project" ) }, { "value", c.value } } ) );
				}
				overlapsArr.push_back( Json::pairs( { { "config", ov.config }, { "key", key }, { "claims", Json::array( std::move( claimsArr ) ) } } ) );
			}
			std::vector<Json> changedArr;
			for ( const auto& f : svc.workspace.configFiles() ) {
				if ( f.module == "Runtime/studio_profiles" ) continue;
				for ( const auto& leaf : ProjectSettings::leaves( settings.overrideFor( f.path ) ) ) {
					std::string key;
					for ( size_t i = 0; i < leaf.path.size(); ++i ) { if ( i ) key.push_back( '.' ); key += leaf.path[i]; }
					changedArr.push_back( Json::pairs( {
						{ "config", f.path }, { "key", key }, { "value", leaf.value },
						{ "readByTheGame", usage.configs.count( f.path ) > 0 },
					} ) );
				}
			}
			return ToolResult::value( Json::pairs( {
				{ "presets", Json::array( std::move( chosenArr ) ) },
				{ "overlaps", Json::array( std::move( overlapsArr ) ) },
				{ "changed", Json::array( std::move( changedArr ) ) },
				{ "applies", "at the next launch" },
			} ) );
		}

		auto resolved = resolveConfigModule( svc.workspace, *modName );
		if ( !resolved ) {
			std::string low = toLower( *modName );
			std::vector<std::string> close;
			for ( const auto& f : svc.workspace.configFiles() ) {
				if ( toLower( f.module ).find( low ) != std::string::npos && close.size() < 8 ) close.push_back( f.module );
			}
			std::string hint = close.empty() ? "spec.configs in the search tool lists those that do." : ( "Did you mean: " + [&]() {
				std::string s; for ( size_t i = 0; i < close.size(); ++i ) { if ( i ) s += ", "; s += close[i]; } return s + "?";
			}() );
			return ToolResult::error( "No module called " + *modName + " has settings. " + hint );
		}
		const auto& [configPath, sources] = *resolved;
		auto cfgText = readTextFile( svc.workspace.path( configPath ) );
		auto standard = cfgText ? Json::tryParse( *cfgText ) : std::nullopt;
		if ( !standard || !standard->isObject() ) return ToolResult::error( configPath + " could not be read." );

		std::string srcConcat;
		for ( const auto& s : sources ) {
			if ( auto t = readTextFile( svc.workspace.path( s ) ) ) { srcConcat += *t; srcConcat.push_back( '\n' ); }
		}
		auto rules = SettingsCatalog::rules( srcConcat );
		auto fixed = SettingsCatalog::fixed( srcConcat );
		auto choices = SettingsCatalog::choices( srcConcat );

		auto wantedKey = ctx.arguments["key"].stringValue();
		if ( wantedKey ) {
			auto keyPath = splitChar( *wantedKey, '.' );
			Json curVal = settings.resolvedValues( configPath, *standard, presets );
			const Json* ptr = &curVal;
			for ( const auto& step : keyPath ) ptr = &( *ptr )[step];
			if ( keyPath.empty() || ptr->isNull() ) {
				auto allLeaves = ProjectSettings::leaves( *standard );
				std::string avail;
				for ( size_t i = 0; i < allLeaves.size() && i < 40; ++i ) {
					if ( i > 0 ) avail += ", ";
					for ( size_t j = 0; j < allLeaves[i].path.size(); ++j ) {
						if ( j > 0 ) avail.push_back( '.' );
						avail += allLeaves[i].path[j];
					}
				}
				return ToolResult::error( configPath + " has no setting " + *wantedKey + ". It has: " + avail + "." );
			}
			const std::string& last = keyPath.back();
			try {
				if ( ctx.arguments["reset"].boolValue().value_or( false ) ) {
					settings.reset( configPath, keyPath );
					svc.invalidateRepositoryCache();
				} else if ( !ctx.arguments["value"].isNull() ) {
					const Json& val = ctx.arguments["value"];
					const SettingRule* rPtr = rules.count( last ) ? &rules[last] : nullptr;
					const std::string* fPtr = fixed.count( last ) ? &fixed[last] : nullptr;
					const std::vector<std::string>* wPtr = nullptr;
					if ( auto curWord = ptr->stringValue() ) {
						for ( const auto& group : choices ) {
							if ( std::find( group.begin(), group.end(), *curWord ) != group.end() ) { wPtr = &group; break; }
						}
					}
					if ( auto why = settingsRefusal( val, *ptr, rPtr, fPtr, wPtr ) ) {
						return ToolResult::error( *wantedKey + " was not changed: " + *why );
					}
					settings.set( configPath, keyPath, val, ( *standard )["schema_version"] );
					svc.invalidateRepositoryCache();
				}
			} catch ( const std::exception& e ) {
				return ToolResult::error( *wantedKey + " was not changed: " + e.what() );
			}
		} else if ( ctx.arguments["reset"].boolValue().value_or( false ) || !ctx.arguments["value"].isNull() ) {
			return ToolResult::error( "key is required to change a setting." );
		}

		Json now = settings.resolvedValues( configPath, *standard, presets );
		auto origins = settings.sources( configPath, *standard, presets );
		std::vector<Json> listed;
		for ( const auto& leaf : ProjectSettings::leaves( now ) ) {
			std::string dotKey, slashKey;
			for ( size_t i = 0; i < leaf.path.size(); ++i ) {
				if ( i > 0 ) { dotKey.push_back( '.' ); slashKey.push_back( '/' ); }
				dotKey += leaf.path[i];
				slashKey += leaf.path[i];
			}
			if ( wantedKey && dotKey != *wantedKey && !startsWith( dotKey, *wantedKey + "." ) ) continue;
			std::string last = leaf.path.empty() ? "" : leaf.path.back();
			JsonObject entry;
			entry.set( "key", dotKey );
			entry.set( "value", leaf.value );
			if ( auto oit = origins.find( slashKey ); oit != origins.end() ) {
				entry.set( "from", oit->second.displayName() );
				const Json* def = &( *standard );
				for ( const auto& step : leaf.path ) def = &( *def )[step];
				entry.set( "default", *def );
			}
			if ( auto rit = rules.find( last ); rit != rules.end() ) {
				if ( rit->second.least ) entry.set( "least", Json::number( *rit->second.least ) );
				if ( rit->second.most ) entry.set( "most", Json::number( *rit->second.most ) );
			}
			if ( auto w = leaf.value.stringValue() ) {
				for ( const auto& group : choices ) {
					if ( std::find( group.begin(), group.end(), *w ) != group.end() ) {
						entry.set( "words", Json::stringArray( group ) );
						break;
					}
				}
			}
			if ( auto fit = fixed.find( last ); fit != fixed.end() ) entry.set( "fixed", fit->second );
			listed.push_back( Json::object( std::move( entry ) ) );
		}

		auto read = UsageCatalog::read( svc.workspace ).reads( configPath );
		JsonObject out;
		out.set( "config", configPath );
		out.set( "readByTheGame", read.has_value() ? Json::boolean( *read ) : Json::null() );
		if ( read == std::optional<bool>( false ) ) {
			out.set( "note", "No recent session of the game read this file, so changing it changes nothing in play." );
		}
		out.set( "settings", Json::array( std::move( listed ) ) );
		if ( wantedKey.has_value() || !ctx.arguments["presets"].isNull() ) out.set( "applies", "at the next launch" );
		return ToolResult::value( Json::object( std::move( out ) ) );
	}

	// ---- Graph Tool ----
	static ToolResult runGraph( CoreServices& svc, const CallContext& ctx ) {
		auto name = ctx.arguments["name"].stringValue();
		if ( !name || name->empty() ) return ToolResult::error( "name is required: the graph, such as EffortExpression." );
		std::string action = ctx.arguments["action"].stringValue().value_or( "check" );
		if ( action != "check" && action != "check_shader" && action != "trace" && action != "code" && action != "publish" ) {
			return ToolResult::error( "action must be check, check_shader, trace, code or publish." );
		}
		std::string relPath = "OrraMetal/Game/Graphs/" + *name + ".json";
		auto onDisk = readBinaryFile( svc.workspace.path( relPath ) );
		JsonObject payload;
		if ( ctx.arguments["source"].isObject() ) {
			if ( ( action == "check_shader" || action == "publish" ) && ctx.arguments["source"]["name"].stringValue() != name ) {
				return ToolResult::error( "Use the draft graph’s name for this action." );
			}
			payload.set( "graph", ctx.arguments["source"] );
		} else if ( onDisk ) {
			payload.set( "text", std::string( reinterpret_cast<const char*>( onDisk->data() ), onDisk->size() ) );
		} else {
			std::string low = toLower( *name );
			std::vector<std::string> close;
			for ( const auto& g : svc.workspace.graphFiles() ) {
				if ( toLower( g.name ).find( low ) != std::string::npos && close.size() < 8 ) close.push_back( g.name );
			}
			std::string hint = close.empty() ? "spec.graphs in the search tool lists them." : ( "Did you mean: " + [&]() {
				std::string s; for ( size_t i = 0; i < close.size(); ++i ) { if ( i ) s += ", "; s += close[i]; } return s + "?";
			}() );
			return ToolResult::error( "There is no graph called " + *name + ". " + hint );
		}
		if ( !ctx.arguments["values"].isNull() ) payload.set( "values", ctx.arguments["values"] );
		if ( !ctx.arguments["keys"].isNull() ) payload.set( "keys", ctx.arguments["keys"] );
		if ( action == "publish" ) {
			payload.set( "revision", onDisk ? Json::string( Sha256::hex( *onDisk ) ) : Json::null() );
		}
		payload.set( "id", Json::integer( 1 ) );
		payload.set( "command", "graph." + ( action == "publish" ? std::string( "save" ) : action ) );

		// Route every graph action (check, code, trace, check_shader, publish) directly in-process
		// via native C++20 `engine::graph::GraphAuthoringService` (zero Python subprocesses, warm
		// LRU trace cache, compiled trace runner, linked orra-dag shader checking, Resources/*.json
		// UUID validation, and atomic lock-guarded publish with rollback).
		std::optional<Json> reply = svc.graphService.call( svc.workspace, Json::object( std::move( payload ) ) );
		if ( !reply ) {
			return ToolResult::error( *name + " was refused: In-process graph authoring service returned no reply." );
		}
		if ( auto prob = ( *reply )["error"].stringValue() ) {
			return ToolResult::error( *name + " was refused: " + *prob );
		}
		Json value = ( *reply )["ok"];
		if ( action == "check_shader" && ( value["inputs"].intValue().value_or( 0 ) <= 0
			 || value["library_sha256"].stringValue().value_or( "" ).size() != 64
			 || value["source_sha256"].stringValue().value_or( "" ).size() != 64 ) ) {
			return ToolResult::error( *name + ": incomplete game shader check." );
		}
		if ( action == "publish" && ( value["graph"]["name"].stringValue() != name
			 || value["revision"].stringValue().value_or( "" ).size() != 64 ) ) {
			return ToolResult::error( *name + ": missing saved revision. Reopen the graph to check publication." );
		}
		if ( action != "trace" || !value["columns"].isObject() ) return ToolResult::value( value );

		const auto* columns = value["columns"].objectPtr();
		std::vector<std::string> asked;
		if ( const auto* arr = ctx.arguments["nodes"].arrayPtr() ) {
			for ( const auto& it : *arr ) if ( auto s = it.stringValue() ) asked.push_back( *s );
		}
		std::vector<std::string> names;
		if ( asked.empty() ) {
			for ( const auto& k : columns->keys() ) if ( k.find( '/' ) == std::string::npos ) names.push_back( k );
		} else {
			names = asked;
		}
		int samples = static_cast<int>( value["samples"].intValue().value_or( 0 ) );
		int every = std::max( 1, samples / 24 );
		JsonObject out;
		out.set( "seconds", Json::integer( 2 ) );
		out.set( "samples", Json::integer( ( samples + every - 1 ) / every ) );
		JsonObject shown;
		for ( const auto& col : names ) {
			const auto* vals = columns->atOrNull( col ).arrayPtr();
			if ( !vals ) continue;
			std::vector<Json> sub;
			for ( size_t i = 0; i < vals->size(); i += static_cast<size_t>( every ) ) sub.push_back( ( *vals )[i] );
			shown.set( col, Json::array( std::move( sub ) ) );
		}
		out.set( "values", Json::object( std::move( shown ) ) );
		if ( asked.empty() ) {
			std::vector<std::string> internalNodes;
			for ( const auto& k : columns->keys() ) if ( k.find( '/' ) != std::string::npos ) internalNodes.push_back( k );
			out.set( "nodes", Json::stringArray( internalNodes ) );
		}
		if ( const auto* valObj = value.objectPtr() ) {
			for ( const auto& m : valObj->members() ) {
				if ( m.key != "columns" && m.key != "samples" ) out.set( m.key, m.value() );
			}
		}
		return ToolResult::value( Json::object( std::move( out ) ) );
	}

	// ---- Bench Tool ----
	static Json briefBench( const Json& value ) {
		if ( !value.isObject() ) return value;
		const auto* shapes = value["shapes"].arrayPtr();
		if ( !shapes || shapes->size() <= 12 ) return value;
		JsonObject out = *value.objectPtr();
		std::vector<Json> first12( shapes->begin(), shapes->begin() + 12 );
		out.set( "shapes", Json::array( std::move( first12 ) ) );
		out.set( "shapesOmitted", Json::integer( static_cast<int64_t>( shapes->size() - 12 ) ) );
		return Json::object( std::move( out ) );
	}

	static ToolResult runBench( CoreServices& svc, const CallContext& ctx ) {
		auto answer = []( const EngineLink::CallResult& r ) -> ToolResult {
			if ( r.ok ) return ToolResult::value( briefBench( *r.ok ) );
			return ToolResult::error( r.err ? r.err->what() : "The bench is not running." );
		};
		auto listedRes = svc.bench.call( "bench.labs" );
		if ( !listedRes.ok ) return ToolResult::error( listedRes.err ? listedRes.err->what() : "The bench is not running." );
		Json listed = *listedRes.ok;

		struct Lab { std::string owner; std::string module; };
		std::vector<Lab> labs;
		if ( const auto* arr = listed["labs"].arrayPtr() ) {
			for ( const auto& e : *arr ) {
				if ( auto own = e["owner"].stringValue() ) {
					labs.push_back( Lab{ *own, e["module"].stringValue().value_or( "" ) } );
				}
			}
		}
		auto wanted = ctx.arguments["lab"].stringValue();
		if ( !wanted ) return ToolResult::value( listed );
		std::string low = toLower( *wanted );
		const Lab* lab = nullptr;
		for ( const auto& l : labs ) if ( l.owner == low ) { lab = &l; break; }
		if ( !lab ) {
			std::string avail;
			for ( size_t i = 0; i < labs.size(); ++i ) { if ( i ) avail += ", "; avail += labs[i].owner; }
			return ToolResult::error( "There is nothing called " + *wanted + " on the bench. It has: " + avail + "." );
		}
		if ( ctx.arguments["set"].isObject() ) {
			auto setRes = svc.bench.call( lab->owner + ".set", ctx.arguments["set"] );
			if ( !setRes.ok ) return answer( setRes );
			if ( ctx.arguments["do"].isNull() && !ctx.arguments["settings"].boolValue().value_or( false ) ) return answer( setRes );
		}
		if ( auto action = ctx.arguments["do"].stringValue() ) {
			std::string verb = startsWith( *action, lab->owner + "." ) ? action->substr( lab->owner.size() + 1 ) : *action;
			if ( verb == "get" || verb == "set" ) {
				return ToolResult::error( verb + " is not an action. Use set to change settings; the results come with every answer." );
			}
			Json withArgs = ctx.arguments["with"].isNull() ? Json::object() : ctx.arguments["with"];
			return answer( svc.bench.call( lab->owner + "." + verb, withArgs ) );
		}
		auto now = svc.bench.call( lab->owner + ".get" );
		if ( !ctx.arguments["settings"].boolValue().value_or( false ) || !now.ok ) return answer( now );
		auto described = svc.bench.call( "rpc.describe" );
		if ( !described.ok ) return answer( now );

		JsonObject out;
		Json settingsProps = Json::null();
		std::vector<Json> actionsArr;
		if ( const auto* methods = ( *described.ok )["methods"].arrayPtr() ) {
			for ( const auto& m : *methods ) {
				std::string mn = m["name"].stringValue().value_or( "" );
				if ( !startsWith( mn, lab->owner + "." ) ) continue;
				if ( mn == lab->owner + ".set" ) {
					settingsProps = m["params"]["properties"];
				} else if ( mn != lab->owner + ".get" ) {
					actionsArr.push_back( Json::pairs( {
						{ "do", mn.substr( lab->owner.size() + 1 ) },
						{ "summary", m["summary"] },
						{ "with", m["params"]["properties"] },
					} ) );
				}
			}
		}
		out.set( "settings", settingsProps );
		out.set( "actions", Json::array( std::move( actionsArr ) ) );
		out.set( "module", lab->module );
		out.set( "results", briefBench( *now.ok ) );
		return ToolResult::value( Json::object( std::move( out ) ) );
	}

	// ---- Stage Tool ----
	static ToolResult runStage( CoreServices& svc, const CallContext& ctx ) {
		auto kindsRes = svc.stage.call( "stage.kinds" );
		if ( !kindsRes.ok ) return ToolResult::error( kindsRes.err ? kindsRes.err->what() : "The stage host is not running." );
		Json kinds = *kindsRes.ok;
		const auto* kindsArr = kinds["kinds"].arrayPtr();
		if ( !kindsArr || kindsArr->empty() ) return ToolResult::error( "The stage host gave no kinds." );

		if ( auto wantedKind = ctx.arguments["kind"].stringValue() ) {
			for ( const auto& entry : *kindsArr ) {
				if ( entry["kind"].stringValue().value_or( "" ) == *wantedKind ) {
					JsonObject out = entry.objectPtr() ? *entry.objectPtr() : JsonObject{};
					auto owner = entry["owner"].stringValue();
					auto pillar = entry["pillar"].stringValue();
					if ( owner && pillar && !pillar->empty() ) out.set( "drives", kinds["params"][*owner] );
					return ToolResult::value( Json::object( std::move( out ) ) );
				}
			}
			std::string avail;
			for ( size_t i = 0; i < kindsArr->size(); ++i ) {
				if ( i ) avail += ", ";
				avail += ( *kindsArr )[i]["kind"].stringValue().value_or( "" );
			}
			return ToolResult::error( "There is no kind " + *wantedKind + ". There are: " + avail + "." );
		}

		auto named = ctx.arguments["stage"].stringValue();
		if ( !named ) {
			std::vector<Json> kindSummaries;
			for ( const auto& k : *kindsArr ) {
				std::string pillar = k["pillar"].stringValue().value_or( "" );
				kindSummaries.push_back( Json::pairs( {
					{ "kind", k["kind"] }, { "is", k["type"] },
					{ "works", pillar.empty() ? Json::null() : Json::string( pillar ) },
				} ) );
			}
			std::vector<Json> inputsArr;
			if ( const auto* ins = kinds["inputs"].arrayPtr() ) {
				for ( const auto& in : *ins ) inputsArr.push_back( in["name"] );
			}
			return ToolResult::value( Json::pairs( {
				{ "stages", Json::stringArray( StageHelper::scanStages( svc.workspace ) ) },
				{ "kinds", Json::array( std::move( kindSummaries ) ) },
				{ "inputs", Json::array( std::move( inputsArr ) ) },
				{ "problems", kinds["faults"] },
			} ) );
		}

		auto known = StageHelper::scanStages( svc.workspace );
		std::optional<std::string> stagePath;
		for ( const auto& p : known ) if ( p == *named ) { stagePath = p; break; }
		if ( !stagePath ) {
			std::string low = toLower( *named );
			for ( const auto& p : known ) if ( toLower( StageHelper::stageTitle( p ) ) == low ) { stagePath = p; break; }
		}
		if ( !stagePath && endsWith( *named, ".stage.json" ) ) {
			std::error_code ec;
			if ( std::filesystem::exists( svc.workspace.path( *named ), ec ) ) stagePath = *named;
		}
		if ( !stagePath ) {
			if ( !ctx.arguments["create"].boolValue().value_or( false ) ) {
				std::string avail;
				for ( size_t i = 0; i < known.size(); ++i ) { if ( i ) avail += ", "; avail += StageHelper::stageTitle( known[i] ); }
				return ToolResult::error( "There is no stage " + *named + ". There are: " + avail + ". Give create to make it." );
			}
			stagePath = StageHelper::createStage( StageHelper::stageTitle( *named ), svc.workspace );
			if ( !stagePath ) return ToolResult::error( "A stage could not be made under that name." );
		}

		auto rawText = readTextFile( svc.workspace.path( *stagePath ) );
		if ( !rawText ) return ToolResult::error( *named + " could not be read as a stage." );
		std::optional<JsonText> docText;
		try {
			docText.emplace( *rawText );
		} catch ( ... ) {
			return ToolResult::error( *named + " could not be read as a stage." );
		}

		const auto* stepsArr = ctx.arguments["edit"].arrayPtr();
		size_t stepCount = stepsArr ? stepsArr->size() : 0;
		for ( size_t i = 0; i < stepCount; ++i ) {
			try {
				StageHelper::applyEditStep( ( *stepsArr )[i], kinds, *docText );
			} catch ( const std::exception& e ) {
				return ToolResult::error( "Step " + std::to_string( i + 1 ) + " of the edit was refused, and nothing was written: " + e.what() );
			}
		}
		if ( stepCount > 0 ) {
			if ( !writeFileAtomic( svc.workspace.path( *stagePath ), docText->text() ) ) {
				return ToolResult::error( "The stage could not be written." );
			}
		}

		Json docVal = docText->value();
		double docSeconds = docVal["seconds"].doubleValue().value_or( 10.0 );
		double docRate = docVal["rate"].doubleValue().value_or( 30.0 );
		Json itemsJson = docVal["items"].isArray() ? docVal["items"] : Json::array();
		Json performPayload = Json::pairs( {
			{ "document", Json::pairs( { { "seconds", Json::number( docSeconds ) }, { "rate", Json::number( docRate ) }, { "items", itemsJson } } ) },
		} );
		auto toldRes = svc.stage.call( "stage.perform", performPayload );
		if ( !toldRes.ok ) return ToolResult::error( toldRes.err ? toldRes.err->what() : "The stage host performed nothing." );
		Json told = *toldRes.ok;

		int frames = static_cast<int>( told["frames"].intValue().value_or( 0 ) );
		if ( frames <= 0 ) return ToolResult::error( "The stage host performed nothing." );
		double rate = told["rate"].doubleValue().value_or( 30.0 );
		auto round2 = []( double v ) { return Json::number( std::round( v * 100.0 ) / 100.0 ); };
		auto round3 = []( double v ) { return Json::number( std::round( v * 1000.0 ) / 1000.0 ); };

		struct Curve {
			bool moves = false;
			double steady = 0.0;
			std::vector<double> samples;
			double at( int f ) const {
				if ( !moves ) return steady;
				if ( samples.empty() ) return 0.0;
				int clamped = std::min( std::max( f, 0 ), static_cast<int>( samples.size() ) - 1 );
				return samples[static_cast<size_t>( clamped )];
			}
			std::pair<double, double> span() const {
				if ( !moves ) return { steady, steady };
				if ( samples.empty() ) return { 0.0, 0.0 };
				auto [mn, mx] = std::minmax_element( samples.begin(), samples.end() );
				return { *mn, *mx };
			}
		};

		std::map<std::string, std::map<std::string, Curve>> allValues;
		std::map<std::string, std::map<std::string, std::string>> allTexts;
		if ( const auto* thingsObj = told["things"].objectPtr() ) {
			for ( const auto& tm : thingsObj->members() ) {
				if ( const auto* textsObj = tm.value()["texts"].objectPtr() ) {
					for ( const auto& tx : textsObj->members() ) {
						if ( auto s = tx.value().stringValue() ) allTexts[tm.key][tx.key] = *s;
					}
				}
				if ( const auto* valsObj = tm.value()["values"].objectPtr() ) {
					for ( const auto& vm : valsObj->members() ) {
						Curve c;
						if ( const auto* arr = vm.value().arrayPtr() ) {
							c.moves = true;
							c.samples.reserve( arr->size() );
							for ( const auto& v : *arr ) c.samples.push_back( v.doubleValue().value_or( 0.0 ) );
						} else if ( auto d = vm.value().doubleValue() ) {
							c.moves = false;
							c.steady = *d;
						} else {
							continue;
						}
						allValues[tm.key][vm.key] = std::move( c );
					}
				}
			}
		}

		JsonObject out;
		out.set( "stage", *stagePath );
		out.set( "seconds", Json::number( docSeconds ) );
		out.set( "frames", Json::integer( frames ) );
		if ( stepCount > 0 ) out.set( "written", Json::integer( static_cast<int64_t>( stepCount ) ) );

		std::vector<Json> wrongArr;
		if ( const auto* faults = told["faults"].arrayPtr() ) {
			for ( const auto& f : *faults ) {
				wrongArr.push_back( Json::pairs( {
					{ "thing", f["item"].stringValue().value_or( "" ) },
					{ "at", f["path"].stringValue().value_or( "" ) },
					{ "why", f["message"].stringValue().value_or( "" ) },
				} ) );
			}
		}
		out.set( "wrong", Json::array( std::move( wrongArr ) ) );

		if ( auto wantedThing = ctx.arguments["thing"].stringValue() ) {
			const Json* foundItem = nullptr;
			std::string avail;
			if ( const auto* arr = itemsJson.arrayPtr() ) {
				for ( size_t i = 0; i < arr->size(); ++i ) {
					std::string id = ( *arr )[i]["id"].stringValue().value_or( "" );
					if ( i ) avail += ", ";
					avail += id;
					if ( id == *wantedThing ) foundItem = &( *arr )[i];
				}
			}
			if ( !foundItem ) return ToolResult::error( "There is no " + *wantedThing + " on this stage. There are: " + avail + "." );
			out.set( "item", *foundItem );
			JsonObject valsOut;
			if ( auto vit = allValues.find( *wantedThing ); vit != allValues.end() ) {
				for ( const auto& [k, c] : vit->second ) {
					if ( c.moves ) {
						auto [lo, hi] = c.span();
						valsOut.set( k, Json::array( { round3( c.at( 0 ) ), round3( lo ), round3( hi ), round3( c.at( frames - 1 ) ) } ) );
					} else {
						valsOut.set( k, round3( c.at( 0 ) ) );
					}
				}
			}
			out.set( "values", Json::object( std::move( valsOut ) ) );
			JsonObject saidOut;
			if ( auto tit = allTexts.find( *wantedThing ); tit != allTexts.end() ) {
				for ( const auto& [k, v] : tit->second ) saidOut.set( k, v.substr( 0, 200 ) );
			}
			out.set( "said", Json::object( std::move( saidOut ) ) );
		} else {
			std::vector<Json> thingsSummary;
			if ( const auto* arr = itemsJson.arrayPtr() ) {
				for ( const auto& it : *arr ) {
					std::string nm = it["name"].stringValue().value_or( "" );
					thingsSummary.push_back( Json::pairs( {
						{ "id", it["id"] }, { "kind", it["kind"] },
						{ "name", nm.empty() ? Json::null() : Json::string( nm ) },
					} ) );
				}
			}
			out.set( "things", Json::array( std::move( thingsSummary ) ) );

			std::vector<Json> happened;
			const auto* evs = told["events"].arrayPtr();
			size_t totalEvs = evs ? evs->size() : 0;
			for ( size_t i = 0; i < totalEvs && i < 120; ++i ) {
				const auto& ev = ( *evs )[i];
				int fr = static_cast<int>( ev["frame"].intValue().value_or( 0 ) );
				std::string more = ev["text"].stringValue().value_or( "" );
				std::string by = ev["from"].stringValue().value_or( "" );
				happened.push_back( Json::pairs( {
					{ "at", round2( rate > 0.0 ? static_cast<double>( fr ) / rate : 0.0 ) },
					{ "what", ev["kind"].stringValue().value_or( "" ) },
					{ "thing", ev["thing"].stringValue().value_or( "" ) },
					// The engine system that raised it, which is where to look when it should not have been.
					{ "by", by.empty() ? Json::null() : Json::string( by ) },
					{ "more", more.empty() ? Json::null() : Json::string( more ) },
				} ) );
			}
			out.set( "happened", Json::array( std::move( happened ) ) );
			if ( totalEvs > 120 ) out.set( "happenedOmitted", Json::integer( static_cast<int64_t>( totalEvs - 120 ) ) );

			JsonObject moved;
			int left = 160;
			for ( const auto& [thing, curves] : allValues ) {
				JsonObject each;
				for ( const auto& [name, c] : curves ) {
					if ( c.moves && !startsWith( name, "j." ) && left > 0 ) {
						auto [lo, hi] = c.span();
						each.set( name, Json::array( { round3( c.at( 0 ) ), round3( lo ), round3( hi ), round3( c.at( frames - 1 ) ) } ) );
						--left;
					}
				}
				if ( !each.empty() ) moved.set( thing, Json::object( std::move( each ) ) );
			}
			out.set( "moved", Json::object( std::move( moved ) ) );
			if ( left == 0 ) out.set( "movedOmitted", "More moved than is listed. thing gives all of one." );
		}

		if ( const auto* asked = ctx.arguments["sample"].arrayPtr() ) {
			std::vector<Json> sampled;
			for ( const auto& each : *asked ) {
				std::string thing = each["thing"].stringValue().value_or( "" );
				std::string valName = each["value"].stringValue().value_or( "" );
				auto vit = allValues.find( thing );
				if ( vit == allValues.end() || vit->second.find( valName ) == vit->second.end() ) {
					sampled.push_back( Json::pairs( {
						{ "thing", thing }, { "value", valName }, { "why", "No such value. thing lists what there is." },
					} ) );
					continue;
				}
				const Curve& curve = vit->second[valName];
				std::vector<Json> atArr, isArr;
				if ( const auto* moments = each["at"].arrayPtr() ) {
					for ( const auto& m : *moments ) {
						if ( auto sec = m.doubleValue() ) {
							atArr.push_back( Json::number( *sec ) );
							int fr = std::min( std::max( static_cast<int>( std::llround( *sec * rate ) ), 0 ), frames - 1 );
							isArr.push_back( round3( curve.at( fr ) ) );
						}
					}
				}
				sampled.push_back( Json::pairs( {
					{ "thing", thing }, { "value", valName },
					{ "at", Json::array( std::move( atArr ) ) },
					{ "is", Json::array( std::move( isArr ) ) },
				} ) );
			}
			out.set( "sampled", Json::array( std::move( sampled ) ) );
		}
		return ToolResult::value( Json::object( std::move( out ) ) );
	}

	// ---- Registration of All 13 Original Core Tools ----
	static std::vector<StaticTool> all() {
		Json waitSchema = Schema::integer(
			0, 600, "How long to wait for the result before returning the job id instead. Clients that support tasks get a task at once." );
		std::vector<Json> sampleChoices;
		for ( int s : LaunchOptions::sampleCounts() ) sampleChoices.push_back( Json::integer( s ) );

		return {
			StaticTool{
				"status",
				Schema::defineTool(
					"status", "Status",
					"Reports the state of the game, the machine and recent jobs in one call: whether the game is "
					"running and where the player is, whether the shared job lock is held and how many jobs wait "
					"for it, which jobs are queued or running, and the step that would move things forward. "
					"Read-only and quick. Useful first, and again after launch or build to see whether the work has finished.",
					Schema::object( {} ), true, false, true ),
				"engine.status",
				[]( CoreServices& svc, const CallContext& ) { return CallOutcome::fromResult( ToolResult::value( statusValue( svc ) ) ); },
			},
			StaticTool{
				"search",
				Schema::defineTool(
					"search", "Search the engine catalog",
					"Code mode, discovery half. Runs a JavaScript async arrow function against `spec`, a catalog "
					"of this engine, and returns what the function returns. Nothing in the game changes.\n\n"
					"spec.game: { running, catalog: 'live' | 'saved' | 'none', about }\n"
					"spec.methods: engine methods, each { name, summary, access: 'read' | 'write' | 'destructive', params: JSON Schema }\n"
					"spec.topics: event topics, each { name, summary, payload }\n"
					"spec.tools: this server's tools, each { name, summary }\n"
					"spec.skills: each { name, description, uri }\n"
					"spec.tests: names of the engine's test programs\n"
					"spec.studios: top-level Engine/API studio headers and OrraEngine composition entrypoints\n"
					"spec.engineIndex: machine-readable engine index summary (or Engine/Docs/INDEX.json)\n"
					"spec.features: OrraEngineFeatures presets and default studio toggles\n"
					"spec.modules: every engine and game source module, each { name, path, area, purpose, inGame, config?, settingsRead?, tests? }\n"
					"spec.parts: the parts each system is made of, each { area, system, domain, optIn, modules, inGame }; a Frontier part is opt-in\n"
					"spec.presets: the engine's presets, each { id, title, category, system?, summary, layer, tags?, path, changes, filesRead, refused?, on }\n"
					"spec.project: { overrides, presetsOn, overrideDirectories, overlaps, configsRead }\n"
					"spec.resources, spec.graphs, spec.configs: authored data tables, node graphs and config files, with paths\n"
					"spec.guides: the engine's manual in reading order, then the project's notes, each { title, path, group, sections }\n"
					"spec.launch: the game's launch options\n\n"
					"Also available: `await docs.find({ text, guide?, limit? })` and `await docs.read({ guide, section? or line?, limit? })`. "
					"Results over about 6,000 tokens are cut structurally and marked; narrow the function, or pass truncate false.",
					Schema::object( {
						{ "code", Schema::string( "A JavaScript async arrow function. Its return value is the result." ) },
						{ "truncate", Schema::boolean( "Cut large results to about 6,000 tokens. Defaults to true." ) },
					}, { "code" } ),
					true, false, true ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return CallOutcome::fromResult( runSearch( svc, ctx ) ); },
			},
			StaticTool{
				"execute",
				Schema::defineTool(
					"execute", "Run code against the game",
					"Code mode, action half. Runs a JavaScript async arrow function that calls the running game "
					"and returns what the function returns. Each engine method is a function taking one object "
					"of named parameters, for example `await orra.camera.set({ yaw: 3.5 })` or "
					"`await orra.sim.step({ ticks: 12 })`; `orra.call('camera.set', { yaw: 3.5 })` does the same "
					"by name. Method names and parameter schemas come from the search tool.\n\n"
					"Also available: `await orra.attach({ path })` adds an image file to the result, and "
					"`await orra.sleep({ seconds })` waits in real time. `docs.find` and `docs.read` work here too. "
					"There are no timers, files or network. Destructive methods are refused here and have their own tools.",
					Schema::object( {
						{ "code", Schema::string( "A JavaScript async arrow function. Its return value is the result." ) },
						{ "timeout_seconds", Schema::integer( 1, 120, "When to stop the script. Defaults to 30." ) },
						{ "truncate", Schema::boolean( "Cut large results to about 6,000 tokens. Defaults to true." ) },
					}, { "code" } ),
					false, false, true ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return CallOutcome::fromResult( runExecute( svc, ctx ) ); },
			},
			StaticTool{
				"capture",
				Schema::defineTool(
					"capture", "Capture the frame",
					"Returns the frame the game is presenting as an image, with the path of the full-size PNG on "
					"disk. The picture is the game's own render target, without any editor panels. The inline "
					"copy is scaled so its longest edge is at most max_edge pixels; the file keeps full "
					"resolution. Works while the simulation is paused. Fails with the reason when the game is "
					"not running or its window is hidden, since a hidden window draws no frames.",
					Schema::object( {
						{ "max_edge", Schema::integer( 256, 2576, "Longest edge of the inline image, in pixels. Defaults to 1456." ) },
					} ),
					true, false, true ),
				"frame.capture",
				[]( CoreServices& svc, const CallContext& ctx ) { return CallOutcome::fromResult( runCapture( svc, ctx ) ); },
			},
			StaticTool{
				"build",
				Schema::defineTool(
					"build", "Build the game",
					"Builds the game and its shaders. The build goes through the machine's shared job lock, so "
					"it waits its turn behind other jobs and can take minutes. OrraMetal/build.sh verifies the "
					"build inputs and products. The game holds the lock during play. Set queue to true to "
					"start the build when the game exits. A failed build returns the end of the compiler output.",
					Schema::object( {
						{ "queue", Schema::boolean( "Line the build up behind a running game instead of refusing. Defaults to false." ) },
						{ "wait_seconds", waitSchema },
					} ) ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runBuild( svc, ctx ); },
			},
			StaticTool{
				"test",
				Schema::defineTool(
					"test", "Run an engine test",
					"Builds and runs one of the engine's test programs by name, such as RemoteProtocolTest. "
					"Names are in spec.tests (search tool). Goes through the shared job lock like build. Returns "
					"whether it passed and the end of its output.",
					Schema::object( {
						{ "name", Schema::string( "The test program's name, as in OrraMetal/tests." ) },
						{ "queue", Schema::boolean( "Line the test up behind a running game instead of refusing. Defaults to false." ) },
						{ "wait_seconds", waitSchema },
					}, { "name" } ) ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runTest( svc, ctx ); },
			},
			StaticTool{
				"launch",
				Schema::defineTool(
					"launch", "Launch the game",
					"Reports the current session or uses the project launcher to build, verify and start the "
					"game with remote control on. The shared job lock covers the build and the entire session. Once "
					"it answers, engine tools such as camera_set are added to the tool list and the execute "
					"tool can call it. The options are the game's own launch flags; they are fixed for the "
					"session, so changing one means stopping and launching again.",
					Schema::object( {
						{ "session", Schema::choice( { "review", "campaign" },
							"review does not save, has no audio and allows moving between places. campaign is normal play. Defaults to review." ) },
						{ "width", Schema::integer( 320, 8192, "Render width in pixels." ) },
						{ "samples", Json::pairs( { { "type", "integer" }, { "enum", Json::array( std::move( sampleChoices ) ) }, { "description", "Samples per pixel." } } ) },
						{ "rays", Schema::choice( LaunchOptions::rayModes(), "Ray tracing mode." ) },
						{ "lighting", Schema::choice( LaunchOptions::lightingModes(), "Lighting mode." ) },
						{ "site", Json::pairs( { { "type", "integer" }, { "minimum", Json::integer( 0 ) },
							{ "description", "Start at this numbered place; the game's world.places method lists them. Review sessions only." } } ) },
						{ "inspect", Schema::string( "Compile the inspection views and start on this one. Review sessions only." ) },
						{ "climate", Schema::integer( 0, 4319, "Start this many seconds into the weather cycle. Review sessions only." ) },
						{ "studio", Schema::boolean( "Show the Orra Studio panels in the game window. Defaults to true when Studio is built." ) },
						{ "wait_seconds", Schema::integer( 0, 600, "How long to wait for the game to answer before returning the job id instead." ) },
					} ) ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return runLaunch( svc, ctx ); },
			},
			StaticTool{
				"stop",
				Schema::defineTool(
					"stop", "Stop the game or a job",
					"Stops the running game, or cancels a job. With no arguments it asks the game to quit and, "
					"if the game does not answer, ends its process. With job it cancels that queued or running "
					"build, test or session. Stopping the game releases the shared job lock.",
					Schema::object( {
						{ "job", Schema::string( "A job id to cancel instead of stopping the game." ) },
					} ),
					false, true, false ),
				"engine.quit",
				[]( CoreServices& svc, const CallContext& ctx ) { return CallOutcome::fromResult( runStop( svc, ctx ) ); },
			},
			StaticTool{
				"job",
				Schema::defineTool(
					"job", "Job state and log",
					"Shows one job's state and the end of its log, or lists recent jobs when no id is given. "
					"Jobs are builds, tests and game sessions started through this server or Orra Studio. Their "
					"state is on disk, so it survives a restart of this server.",
					Schema::object( {
						{ "job", Schema::string( "The job id. Leave out to list recent jobs." ) },
						{ "tail_bytes", Schema::integer( 200, 20000, "How much of the end of the log to return. Defaults to 4000." ) },
					} ),
					true, false, false ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return CallOutcome::fromResult( runJob( svc, ctx ) ); },
			},
			StaticTool{
				"settings",
				Schema::defineTool(
					"settings", "Settings and presets",
					"Reads and changes this project's settings. With nothing given it shows the presets that are on, "
					"in order, what they disagree on, and every value the project has changed. With module it shows "
					"that module's settings as a launch will read them: each value, its limits or allowed words, "
					"where it comes from, and whether the game reads the file at all. With module, key and value it "
					"changes one value; with module, key and reset it takes the project's change back. With presets "
					"it replaces the whole ordered list of presets that are on; later ones win.\n\n"
					"Changes are partial files under OrraMetal/Game/Overrides; the engine's defaults are never "
					"edited. They apply at the next launch. A value outside the limits, a setting fixed when the code "
					"was compiled, and a preset that stops the game from starting are refused with the reason.",
					Schema::object( {
						{ "module", Schema::string( "A module with settings, by name or config path, such as SoundConfig's 'Audio/sound' or 'ParallelSolver'." ) },
						{ "key", Schema::string( "The setting, with dots down to a nested one, such as default_stick.response_curve." ) },
						{ "value", Json::pairs( { { "description", "The new value: a number, true or false, a word, or a whole array." } } ) },
						{ "reset", Schema::boolean( "Take the project's change to this key back." ) },
						{ "presets", Schema::stringArray( "The ids of every preset that should be on, in the order they apply. An empty list turns all of them off.", 32 ) },
					} ) ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return CallOutcome::fromResult( runSettings( svc, ctx ) ); },
			},
			StaticTool{
				"graph",
				Schema::defineTool(
					"graph", "Node graphs",
					"Works on one of the game's node graphs through the engine's own compiler. check validates it and "
					"gives its inputs, outputs, and evaluation order. check_shader compiles and links a Metal draft with the game’s "
					"shader inputs without saving or launching the game. trace runs it for two seconds from given starting "
					"values and keyframes and gives every node's value over time. code gives the C++ and Metal it compiles to. "
					"publish writes the graph and its generated code together, after the same checks, and needs a rebuild to reach the game.\n\n"
					"The graph is the file on disk unless source gives an edited one. spec.graphs in the search tool lists them.",
					Schema::object( {
						{ "name", Schema::string( "The graph's name, such as EffortExpression." ) },
						{ "action", Schema::choice( { "check", "check_shader", "trace", "code", "publish" }, "What to do with it. Defaults to check." ) },
						{ "source", Json::pairs( { { "type", "object" }, { "description", "An edited graph to use instead of the file, in the same form as the file." } } ) },
						{ "values", Json::pairs( { { "type", "object" }, { "description", "For trace: starting values by input name." } } ) },
						{ "keys", Json::pairs( { { "type", "array" }, { "items", Json::pairs( { { "type", "object" } } ) },
							{ "description", "For trace: changes over time, each { time, name, value } with time in seconds from 0 to 2." } } ) },
						{ "nodes", Schema::stringArray( "For trace: only these nodes. Defaults to the inputs and outputs." ) },
					}, { "name" } ) ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return CallOutcome::fromResult( runGraph( svc, ctx ) ); },
			},
			StaticTool{
				"bench",
				Schema::defineTool(
					"bench", "Bench",
					"Runs opt-in parts of the engine that the game does not use, each on its own, with real results: a "
					"rigid body solver, jointed bodies, a route planner, a lens, film stock, sound in a room, sound made "
					"from motion, and batches of fights. Use it to see what a subsystem does or what a setting changes "
					"before adopting it. It needs no running game and no screen, and starts itself.\n\n"
					"With nothing given it lists what is on the bench. With lab it gives that one's results: "
					"measurements, curves as points, and drawings as marks. set changes settings first, do runs one of "
					"its actions, and settings adds every setting with its limits.",
					Schema::object( {
						{ "lab", Schema::string( "Which one, by its owner name, such as lens or rigid." ) },
						{ "set", Json::pairs( { { "type", "object" }, { "description", "Settings to change before reading the results, by name." } } ) },
						{ "do", Schema::string( "One of its actions, such as reset or blast." ) },
						{ "with", Json::pairs( { { "type", "object" }, { "description", "What the action takes." } } ) },
						{ "settings", Schema::boolean( "Give every setting with its meaning and limits, and the actions. Defaults to false." ) },
					} ) ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return CallOutcome::fromResult( runBench( svc, ctx ) ); },
			},
			StaticTool{
				"stage",
				Schema::defineTool(
					"stage", "Stage",
					"Builds and performs a stage: cameras on rails, lights, people who walk and wait, figures the engine "
					"poses, models laid down, and what works them by place, by event, over time and from a signal. "
					"Every kind of thing is one of the engine's own structs, and a performance runs the whole shot "
					"through the engine's own systems and says what they did. It needs no running game and no screen.\n\n"
					"With nothing given it lists the stages and the kinds. kind describes one kind. stage reads one and "
					"performs it: what is on it, what happened and when, what is wrong, and every value that moved. edit "
					"changes the file first, a step at a time. sample gives exact numbers at chosen moments.",
					Schema::object( {
						{ "kind", Schema::string( "Describe one kind, such as people.rule or light.light." ) },
						{ "stage", Schema::string( "A stage, by its name or its path from the top of the project, such as Courtyard." ) },
						{ "create", Schema::boolean( "Make the stage in the project when there is none of that name. Defaults to false." ) },
						{ "edit", Json::pairs( { { "type", "array" }, { "items", Json::pairs( { { "type", "object" } } ) },
							{ "description", "Changes to make to the file before performing it, in order." } } ) },
						{ "sample", Json::pairs( { { "type", "array" }, { "items", Json::pairs( { { "type", "object" } } ) },
							{ "description", "Exact values, each { thing, value, at } with at a list of seconds. A place is three values: positionCm.x, positionCm.y, positionCm.z." } } ) },
						{ "thing", Schema::string( "Give every value of this one thing, moving or not, and what is said of it." ) },
					} ) ),
				std::nullopt,
				[]( CoreServices& svc, const CallContext& ctx ) { return CallOutcome::fromResult( runStage( svc, ctx ) ); },
			},
		};
	}
};

} // namespace orra::mcp
