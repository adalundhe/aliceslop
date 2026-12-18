#pragma once

#include "CoreTools.hpp"
#include "EngineDXTools.hpp"
#include "Json.hpp"
#include "PromptsAndResources.hpp"
#include "ScriptRunner.hpp"
#include "Skills.hpp"
#include "Wire.hpp"
#include "Workspace.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace orra::mcp {

class Server {
public:
	enum class Era { Modern, Legacy };

	struct Subscription {
		Json id;
		bool tools = false;
		bool resources = false;
	};

private:
	Workspace workspace_;
	EngineLink engine_;
	JobStore jobs_;
	SkillLibrary skills_;
	GuideLibrary guides_;
	HelperLink bench_;
	HelperLink stage_;
	ScriptRunner runner_;
	DirectoryWatcher watcher_;

	std::vector<StaticTool> staticTools_;
	std::unordered_set<std::string> frontedMethods_;
	std::unique_ptr<CoreServices> services_;

	mutable std::mutex outputMutex_;
	mutable std::mutex stateMutex_;
	mutable std::mutex launchMutex_;
	std::set<std::string> askedLaunches_;

	bool legacyReady_ = false;
	std::optional<LogLevel> minLogLevel_;
	std::unordered_map<std::string, Subscription> subscriptions_;
	std::unordered_map<std::string, std::shared_ptr<CancelFlag>> inflight_;
	std::optional<std::string> listedTools_;
	std::optional<std::string> listedSkills_;
	bool watching_ = false;

	std::atomic<int> activeWorkers_{ 0 };
	std::mutex drainMutex_;
	std::condition_variable drainCv_;

	std::function<void( const Json& )> outputSink_;

	static const std::unordered_set<std::string>& modernOnlyMethods() {
		static const std::unordered_set<std::string> kModern = {
			"server/discover", "subscriptions/listen", "skills/list", "skills/get",
			"tasks/get", "tasks/update", "tasks/cancel",
		};
		return kModern;
	}

	static const std::unordered_set<std::string>& immediateMethods() {
		static const std::unordered_set<std::string> kImmediate = {
			"initialize", "server/discover", "ping", "subscriptions/listen", "logging/setLevel",
		};
		return kImmediate;
	}

	void sendJson( const Json& message ) {
		if ( outputSink_ ) {
			outputSink_( message );
			return;
		}
		std::string line = message.serialize() + "\n";
		std::lock_guard<std::mutex> lock( outputMutex_ );
		(void)writeAllFd( STDOUT_FILENO, line.data(), line.size() );
	}

	void sendFailure( const Failure& f, const Json& id ) {
		sendJson( Json::pairs( { { "jsonrpc", "2.0" }, { "id", id }, { "error", f.toJson() } } ) );
	}

	void emitLogMessage( LogLevel level, const std::string& logger, const Json& data ) {
		bool shouldSend = false;
		{
			std::lock_guard<std::mutex> lock( stateMutex_ );
			if ( minLogLevel_.has_value() && static_cast<int>( level ) >= static_cast<int>( *minLogLevel_ ) ) {
				shouldSend = true;
			}
		}
		if ( !shouldSend ) return;
		sendJson( Json::pairs( {
			{ "jsonrpc", "2.0" },
			{ "method", "notifications/message" },
			{ "params", Json::pairs( {
				{ "level", logLevelName( level ) },
				{ "logger", logger },
				{ "data", data },
			} ) },
		} ) );
	}

	Era determineEra( const std::string& method, const Json& params ) const {
		const Json& meta = params["_meta"];
		if ( auto requested = meta[Wire::kProtocolVersionKey].stringValue() ) {
			if ( *requested != Wire::kModern ) {
				throw Failure(
					Failure::kUnsupportedVersion,
					"Unsupported protocol version",
					Json::pairs( {
						{ "supported", Json::stringArray( { Wire::kModern } ) },
						{ "requested", *requested },
					} ) );
			}
			if ( !meta[Wire::kClientCapabilitiesKey].isObject() ) {
				throw Failure::invalidParams(
					std::string( "Every request in revision " ) + Wire::kModern + " carries _meta[\"" +
					Wire::kClientCapabilitiesKey + "\"], and this one does not." );
			}
			return Era::Modern;
		}
		if ( modernOnlyMethods().count( method ) > 0 ) {
			throw Failure::invalidParams(
				method + " belongs to revision " + Wire::kModern + ", where every request carries _meta[\"" +
					Wire::kProtocolVersionKey + "\"]. Earlier revisions open with initialize.",
				Json::pairs( { { "supported", Json::stringArray( { Wire::kModern } ) } } ) );
		}
		return Era::Legacy;
	}

	Json capabilities( Era era ) const {
		JsonObject out;
		out.set( "tools", Json::pairs( { { "listChanged", true } } ) );
		out.set( "resources", Json::pairs( { { "listChanged", true } } ) );
		out.set( "prompts", Json::pairs( { { "listChanged", false } } ) );
		out.set( "logging", Json::object() );
		out.set( "completions", Json::object() );
		if ( era == Era::Modern ) {
			out.set( "extensions", Json::pairs( {
				{ Wire::kSkillsExtension, Json::object() },
				{ Wire::kTasksExtension, Json::object() },
			} ) );
		}
		return Json::object( std::move( out ) );
	}

	static void setCache( JsonObject& result, int seconds, bool shared ) {
		result.set( "ttlMs", Json::integer( seconds * 1000 ) );
		result.set( "cacheScope", shared ? "public" : "private" );
	}

	std::string currentInstructions() const {
		std::vector<std::string> skillNames;
		for ( const auto& s : skills_.skills() ) skillNames.push_back( s.name );
		std::vector<std::string> toolNames;
		for ( const auto& t : staticTools_ ) toolNames.push_back( t.name );
		return Wire::buildInstructions( skillNames, toolNames );
	}

	void rememberSkills() {
		std::string sig = skills_.signature();
		std::lock_guard<std::mutex> lock( stateMutex_ );
		listedSkills_ = std::move( sig );
	}

	void startWatching() {
		{
			std::lock_guard<std::mutex> lock( stateMutex_ );
			if ( watching_ ) return;
			watching_ = true;
		}
		std::vector<std::string> dirs = workspace_.skillDirectories();
		dirs.push_back( workspace_.path( "OrraMetal/Game/Overrides" ) );
		dirs.push_back( workspace_.path( "OrraMetal/Engine/Config" ) );
		watcher_.start( dirs, [this]() {
			skills_.invalidate();
			announce();
		}, 2000 );
	}

	void notify( const std::string& method, const std::vector<Subscription>& listeners, bool legacy ) {
		for ( const auto& l : listeners ) {
			sendJson( Json::pairs( {
				{ "jsonrpc", "2.0" },
				{ "method", method },
				{ "params", Json::pairs( { { "_meta", Json::pairs( { { Wire::kSubscriptionKey, l.id } } ) } } ) },
			} ) );
		}
		if ( legacy ) {
			sendJson( Json::pairs( { { "jsonrpc", "2.0" }, { "method", method } } ) );
		}
	}

	void announce() {
		std::vector<Subscription> listeners;
		bool legacy = false;
		std::optional<std::string> toolsBefore;
		std::optional<std::string> skillsBefore;
		{
			std::lock_guard<std::mutex> lock( stateMutex_ );
			for ( const auto& entry : subscriptions_ ) listeners.push_back( entry.second );
			legacy = legacyReady_;
			toolsBefore = listedTools_;
			skillsBefore = listedSkills_;
		}
		if ( !legacy && listeners.empty() ) return;

		if ( toolsBefore ) {
			std::string now = toolSignature();
			if ( now != *toolsBefore ) {
				{
					std::lock_guard<std::mutex> lock( stateMutex_ );
					listedTools_ = now;
				}
				std::vector<Subscription> toolSubs;
				for ( const auto& s : listeners ) if ( s.tools ) toolSubs.push_back( s );
				notify( "notifications/tools/list_changed", toolSubs, legacy );
			}
		}
		if ( skillsBefore ) {
			std::string now = skills_.signature();
			if ( now != *skillsBefore ) {
				{
					std::lock_guard<std::mutex> lock( stateMutex_ );
					listedSkills_ = now;
				}
				std::vector<Subscription> resSubs;
				for ( const auto& s : listeners ) if ( s.resources ) resSubs.push_back( s );
				notify( "notifications/resources/list_changed", resSubs, legacy );
			}
		}
	}

	void handleListen( const Json& id, const Json& wanted ) {
		Subscription sub;
		sub.id = id;
		sub.tools = wanted["toolsListChanged"].boolValue().value_or( false );
		sub.resources = wanted["resourcesListChanged"].boolValue().value_or( false );
		{
			std::lock_guard<std::mutex> lock( stateMutex_ );
			subscriptions_[id.serialize()] = sub;
		}
		JsonObject honoured;
		if ( sub.tools ) honoured.set( "toolsListChanged", true );
		if ( sub.resources ) honoured.set( "resourcesListChanged", true );
		sendJson( Json::pairs( {
			{ "jsonrpc", "2.0" },
			{ "method", "notifications/subscriptions/acknowledged" },
			{ "params", Json::pairs( {
				{ "_meta", Json::pairs( { { Wire::kSubscriptionKey, id } } ) },
				{ "notifications", Json::object( std::move( honoured ) ) },
			} ) },
		} ) );
		startWatching();
	}

	JsonObject taskView( const Job& j, bool cancelled = false ) {
		JsonObject out;
		out.set( "taskId", j.id );
		std::optional<ToolResult> outcome;
		std::string status;
		std::optional<std::string> message;

		if ( cancelled || j.state == Job::State::Cancelled ) {
			status = "cancelled";
		} else if ( j.kind == "launch" ) {
			outcome = CoreTools::launchReport( *services_, j );
			status = outcome.has_value() ? "completed" : "working";
			if ( !outcome ) {
				message = ( j.state == Job::State::Queued ) ? "Waiting for the shared job lock" : "The game is starting";
			}
		} else if ( j.isFinished() ) {
			outcome = CoreTools::reportJob( *services_, j );
			status = "completed";
		} else {
			status = "working";
			message = ( j.state == Job::State::Queued ) ? "Waiting for the shared job lock" : ( j.title + " is running" );
		}

		out.set( "status", status );
		if ( message ) out.set( "statusMessage", *message );
		out.set( "createdAt", iso8601Utc( j.createdAt ) );
		double updated = ( status == "working" ) ? unixSecondsNow() : j.finishedAt.value_or( unixSecondsNow() );
		out.set( "lastUpdatedAt", iso8601Utc( updated ) );
		out.set( "ttlMs", Json::null() );
		if ( status == "working" ) out.set( "pollIntervalMs", Json::integer( 2000 ) );
		if ( outcome ) out.set( "result", Json::object( outcome->toJson() ) );
		return out;
	}

	JsonObject handleTask( const Json& params, bool cancelling ) {
		auto id = params["taskId"].stringValue();
		if ( !id ) throw Failure::invalidParams( "There is no task with that id." );
		auto j = jobs_.job( *id );
		if ( !j ) throw Failure::invalidParams( "There is no task with that id." );
		if ( !cancelling ) return taskView( *j );
		return taskView( *j, jobs_.cancel( *id ) );
	}

	CallOutcome callTool( const std::string& name, const CallContext& ctx ) {
		for ( const auto& tool : staticTools_ ) {
			if ( tool.name == name ) return tool.run( *services_, ctx );
		}
		for ( const auto& m : engineTools() ) {
			if ( m.toolName() == name ) {
				auto res = engine_.call( m.name, ctx.arguments, 30.0 );
				if ( !res.ok ) {
					return CallOutcome::fromResult( ToolResult::error( res.err ? res.err->what() : EngineLink::kNotRunning ) );
				}
				ToolResult tr = ToolResult::value( *res.ok );
				if ( auto promised = ( *res.ok )["path"].stringValue(); promised && CoreTools::isImageLocation( workspace_, *promised ) ) {
					auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds( 3 );
					while ( !CoreTools::isServableImage( workspace_, *promised ) &&
							std::chrono::steady_clock::now() < deadline && !ctx.isCancelled() ) {
						::usleep( 100000 );
					}
				}
				if ( auto path = ( *res.ok )["path"].stringValue(); path && CoreTools::isServableImage( workspace_, *path ) ) {
					if ( auto preview = Images::preview( *path ) ) tr.addImage( *preview );
				}
				return CallOutcome::fromResult( std::move( tr ) );
			}
		}
		for ( const auto& tool : staticTools_ ) {
			if ( tool.fronts ) {
				std::string underscored = *tool.fronts;
				std::replace( underscored.begin(), underscored.end(), '.', '_' );
				if ( underscored == name ) {
					return CallOutcome::fromResult( ToolResult::error(
						name + " is not a tool here: the " + tool.name + " tool covers " + *tool.fronts + ". Call " + tool.name + " instead." ) );
				}
			}
		}
		if ( !engine_.isRunning() ) {
			for ( const auto& m : EngineLink::methodsIn( engine_.remembered()["catalog"] ) ) {
				if ( m.toolName() == name ) {
					return CallOutcome::fromResult( ToolResult::error(
						name + " is an engine tool and the game is not running. Start it with the launch tool, then call " + name + " again." ) );
				}
			}
		}
		throw Failure::invalidParams( "Unknown tool: " + name );
	}

	JsonObject handleToolCall( const Json& params, Era era, CancelFlag* cancel ) {
		auto name = params["name"].stringValue();
		if ( !name ) throw Failure::invalidParams( "tools/call needs the name of a tool." );
		Json arguments = params["arguments"];
		if ( arguments.isNull() ) arguments = Json::object();
		if ( !arguments.isObject() ) throw Failure::invalidParams( "The arguments of " + *name + " must be an object." );

		const Json& meta = params["_meta"];
		Json token = meta["progressToken"];
		auto began = std::chrono::steady_clock::now();

		CallContext ctx;
		ctx.arguments = std::move( arguments );
		ctx.supportsTasks = ( era == Era::Modern ) &&
							!meta[Wire::kClientCapabilitiesKey]["extensions"][Wire::kTasksExtension].isNull();
		ctx.cancel = cancel;
		ctx.progress = [this, token, began]( const std::string& msg ) {
			if ( token.isNull() ) return;
			int elapsed = static_cast<int>( std::chrono::duration<double>( std::chrono::steady_clock::now() - began ).count() );
			sendJson( Json::pairs( {
				{ "jsonrpc", "2.0" },
				{ "method", "notifications/progress" },
				{ "params", Json::pairs( {
					{ "progressToken", token },
					{ "progress", Json::integer( elapsed ) },
					{ "message", msg },
				} ) },
			} ) );
		};

		auto outcome = callTool( *name, ctx );
		if ( outcome.task ) {
			JsonObject handle = taskView( *outcome.task );
			handle.set( "resultType", "task" );
			return handle;
		}
		return outcome.result.value_or( ToolResult::error( "Empty tool result." ) ).toJson();
	}

	void handleNotification( const std::string& method, const Json& params ) {
		if ( method == "notifications/initialized" ) {
			{
				std::lock_guard<std::mutex> lock( stateMutex_ );
				legacyReady_ = true;
			}
			startWatching();
		} else if ( method == "notifications/cancelled" ) {
			std::string key = params["requestId"].serialize();
			std::shared_ptr<CancelFlag> flag;
			bool endedSub = false;
			{
				std::lock_guard<std::mutex> lock( stateMutex_ );
				endedSub = subscriptions_.erase( key ) > 0;
				auto it = inflight_.find( key );
				if ( it != inflight_.end() ) flag = it->second;
			}
			if ( !endedSub && flag ) flag->set();
		}
	}

	void withdrawQueuedLaunches() {
		std::set<std::string> mine;
		{
			std::lock_guard<std::mutex> lock( launchMutex_ );
			mine = askedLaunches_;
		}
		for ( const auto& id : mine ) {
			if ( auto j = jobs_.job( id ); j && j->state == Job::State::Queued ) {
				jobs_.cancel( id );
			}
		}
	}

	static std::atomic<Server*>& liveServerPtr() noexcept {
		static std::atomic<Server*> ptr{ nullptr };
		return ptr;
	}

	static void onTerminationSignal( int ) {
		ScriptRunner::stopAll();
		if ( Server* s = liveServerPtr().load( std::memory_order_acquire ) ) {
			s->withdrawQueuedLaunches();
		}
		::_exit( 0 );
	}

public:
	Server( Workspace ws, const std::string& executablePath )
		: workspace_( std::move( ws ) )
		, engine_( workspace_ )
		, jobs_( workspace_ )
		, skills_( workspace_.skillDirectories() )
		, guides_( workspace_ )
		, bench_( workspace_, "Saved/OrraMetal/Studio/orra-bench", "Saved/OrraMetal/Remote/bench.sock",
				  "Saved/OrraMetal/Studio/bench.log", "The bench", 30.0 )
		, stage_( workspace_, "Saved/OrraMetal/Studio/orra-stage", "Saved/OrraMetal/Remote/stage.sock",
				  "Saved/OrraMetal/Studio/stage.log", "The stage host", 60.0 )
		, runner_( executablePath ) {
		auto core = CoreTools::all();
		auto dx = EngineDXTools::all();
		staticTools_.reserve( core.size() + dx.size() );
		for ( auto& t : core ) {
			if ( t.fronts ) frontedMethods_.insert( *t.fronts );
			staticTools_.push_back( std::move( t ) );
		}
		for ( auto& t : dx ) {
			if ( t.fronts ) frontedMethods_.insert( *t.fronts );
			staticTools_.push_back( std::move( t ) );
		}

		services_ = std::make_unique<CoreServices>(
			workspace_, engine_, jobs_, skills_, guides_, bench_, stage_, runner_,
			[this]( const std::string& id ) {
				std::lock_guard<std::mutex> lock( launchMutex_ );
				askedLaunches_.insert( id );
			},
			[this]() { return toolList(); },
			[this]() { return engineTools(); },
			[this]( LogLevel lvl, const std::string& logger, const Json& data ) {
				emitLogMessage( lvl, logger, data );
			} );
	}

	~Server() {
		watcher_.stop();
	}

	void setOutputSink( std::function<void( const Json& )> sink ) {
		outputSink_ = std::move( sink );
	}

	[[nodiscard]] const std::vector<StaticTool>& staticTools() const noexcept { return staticTools_; }
	[[nodiscard]] std::string instructions() const { return currentInstructions(); }

	[[nodiscard]] std::vector<EngineLink::Method> engineTools() {
		std::vector<EngineLink::Method> out;
		for ( auto& m : engine_.methods() ) {
			if ( startsWith( m.name, "rpc." ) || frontedMethods_.count( m.name ) > 0 ) continue;
			std::string tn = m.toolName();
			bool valid = !tn.empty() && tn.size() <= 64;
			for ( unsigned char c : tn ) {
				if ( !( std::isalnum( c ) || c == '_' || c == '-' ) ) { valid = false; break; }
			}
			if ( valid ) out.push_back( std::move( m ) );
		}
		std::sort( out.begin(), out.end(), []( const EngineLink::Method& a, const EngineLink::Method& b ) {
			return a.name < b.name;
		} );
		return out;
	}

	[[nodiscard]] std::vector<Json> toolList() {
		std::vector<Json> out;
		out.reserve( staticTools_.size() + 32 );
		for ( const auto& t : staticTools_ ) out.push_back( t.definition );
		for ( const auto& m : engineTools() ) out.push_back( CoreTools::engineToolDefinition( m ) );
		return out;
	}

	[[nodiscard]] std::string toolSignature() {
		std::string sig;
		for ( const auto& m : engineTools() ) {
			if ( !sig.empty() ) sig.push_back( '|' );
			sig += m.name + m.params.serialize() + m.summary;
		}
		return sig;
	}

	// Synchronous request evaluator (also callable directly from C++20 unit tests!).
	std::optional<Json> respond( const std::string& method, const Json& params, const Json& id, CancelFlag* cancel ) {
		try {
			Era era = determineEra( method, params );
			const Json& meta = params["_meta"];
			const Json& clientInfo = ( era == Era::Modern ) ? meta[Wire::kClientInfoKey] : params["clientInfo"];
			if ( auto cname = clientInfo["name"].stringValue(); cname && !cname->empty() ) {
				engine_.identify( *cname + " (MCP)" );
			}

			JsonObject result;
			if ( method == "server/discover" ) {
				result.set( "supportedVersions", Json::stringArray( { Wire::kModern } ) );
				result.set( "capabilities", capabilities( era ) );
				result.set( "instructions", currentInstructions() );
				setCache( result, 300, true );
			} else if ( method == "initialize" ) {
				std::string wanted = params["protocolVersion"].stringValue().value_or( "" );
				result.set( "protocolVersion", Wire::isLegacyVersion( wanted ) ? wanted : Wire::kLegacy[0] );
				result.set( "capabilities", capabilities( Era::Legacy ) );
				result.set( "serverInfo", Wire::serverInfo() );
				result.set( "instructions", currentInstructions() );
			} else if ( method == "ping" ) {
				// empty object
			} else if ( method == "tools/list" ) {
				result.set( "tools", Json::array( toolList() ) );
				std::string sig = toolSignature();
				{
					std::lock_guard<std::mutex> lock( stateMutex_ );
					listedTools_ = std::move( sig );
				}
				if ( era == Era::Modern ) setCache( result, 15, false );
			} else if ( method == "tools/call" ) {
				result = handleToolCall( params, era, cancel );
			} else if ( method == "resources/list" ) {
				result = PromptsAndResources::resourcesList( *services_ );
				rememberSkills();
				if ( era == Era::Modern ) setCache( result, 60, true );
			} else if ( method == "resources/templates/list" ) {
				result = PromptsAndResources::resourceTemplatesList();
				if ( era == Era::Modern ) setCache( result, 300, true );
			} else if ( method == "resources/read" ) {
				result = PromptsAndResources::resourcesRead( *services_, params );
				if ( era == Era::Modern ) setCache( result, 60, true );
			} else if ( method == "prompts/list" ) {
				result = PromptsAndResources::promptsList();
				if ( era == Era::Modern ) setCache( result, 300, true );
			} else if ( method == "prompts/get" ) {
				result = PromptsAndResources::promptsGet( *services_, params );
				if ( era == Era::Modern ) setCache( result, 60, true );
			} else if ( method == "completion/complete" ) {
				result = PromptsAndResources::completionComplete( *services_, params );
			} else if ( method == "logging/setLevel" ) {
				auto lvlStr = params["level"].stringValue();
				auto parsed = lvlStr ? parseLogLevel( *lvlStr ) : std::nullopt;
				if ( !parsed ) {
					throw Failure::invalidParams(
						"logging/setLevel requires level: debug, info, notice, warning, error, critical, alert, or emergency." );
				}
				{
					std::lock_guard<std::mutex> lock( stateMutex_ );
					minLogLevel_ = *parsed;
				}
				emitLogMessage( *parsed, "orra.mcp", Json::pairs( {
					{ "event", "log_level_set" }, { "level", logLevelName( *parsed ) },
				} ) );
			} else if ( method == "skills/list" ) {
				std::vector<Json> arr;
				for ( const auto& s : skills_.skills() ) arr.push_back( s.toJson() );
				result.set( "skills", Json::array( std::move( arr ) ) );
				rememberSkills();
				setCache( result, 60, true );
			} else if ( method == "skills/get" ) {
				auto uri = params["uri"].stringValue();
				if ( !uri ) throw Failure::invalidParams( "skills/get needs the uri of a SKILL.md." );
				auto skill = skills_.skill( *uri );
				if ( !skill ) throw Failure::invalidParams( "There is no skill at " + *uri + "." );
				result.set( "skill", skill->toJson() );
				setCache( result, 60, true );
			} else if ( method == "subscriptions/listen" ) {
				handleListen( id, params["notifications"] );
				return std::nullopt;
			} else if ( method == "tasks/get" ) {
				result = handleTask( params, false );
			} else if ( method == "tasks/cancel" ) {
				result = handleTask( params, true );
			} else if ( method == "tasks/update" ) {
				throw Failure::invalidParams( "That task is not waiting for input." );
			} else {
				throw Failure::methodNotFound( method );
			}

			if ( era == Era::Modern ) {
				if ( !result.contains( "resultType" ) ) result.set( "resultType", "complete" );
				result.set( "_meta", Json::pairs( { { Wire::kServerInfoKey, Wire::serverInfo() } } ) );
			}
			return Json::pairs( { { "jsonrpc", "2.0" }, { "id", id }, { "result", Json::object( std::move( result ) ) } } );
		} catch ( const Failure& f ) {
			return Json::pairs( { { "jsonrpc", "2.0" }, { "id", id }, { "error", f.toJson() } } );
		} catch ( const std::exception& e ) {
			Failure f( Failure::kInternalError, std::string( "Internal error: " ) + e.what() );
			return Json::pairs( { { "jsonrpc", "2.0" }, { "id", id }, { "error", f.toJson() } } );
		}
	}

	void receiveMessage( const Json& message, bool allowAsync = true ) {
		const auto* members = message.objectPtr();
		if ( !members ) {
			sendFailure( Failure( Failure::kInvalidRequest, "Invalid request: expected one JSON object. Batches are not supported." ), Json::null() );
			return;
		}
		auto method = members->atOrNull( "method" ).stringValue();
		if ( !method ) {
			if ( !members->contains( "result" ) && !members->contains( "error" ) ) {
				sendFailure( Failure( Failure::kInvalidRequest, "Invalid request: no method." ), members->atOrNull( "id" ) );
			}
			return;
		}
		Json params = members->atOrNull( "params" );
		if ( !members->contains( "id" ) ) {
			handleNotification( *method, params );
			return;
		}
		Json id = members->atOrNull( "id" );
		if ( !id.isString() && !id.isNumber() ) {
			sendFailure( Failure( Failure::kInvalidRequest, "Invalid request: id must be a string or a number." ), Json::null() );
			return;
		}

		auto flag = std::make_shared<CancelFlag>();
		std::string key = id.serialize();
		{
			std::lock_guard<std::mutex> lock( stateMutex_ );
			inflight_[key] = flag;
		}

		auto work = [this, method = *method, params = std::move( params ), id = std::move( id ), key = std::move( key ), flag]() {
			auto response = respond( method, params, id, flag.get() );
			{
				std::lock_guard<std::mutex> lock( stateMutex_ );
				inflight_.erase( key );
			}
			if ( response && !flag->isSet() ) sendJson( *response );
		};

		if ( !allowAsync || immediateMethods().count( *method ) > 0 ) {
			work();
		} else {
			activeWorkers_.fetch_add( 1, std::memory_order_acq_rel );
			std::thread( [this, work = std::move( work )]() mutable {
				work();
				if ( activeWorkers_.fetch_sub( 1, std::memory_order_acq_rel ) == 1 ) {
					std::lock_guard<std::mutex> lk( drainMutex_ );
					drainCv_.notify_all();
				}
			} ).detach();
		}
	}

	void run() {
		::signal( SIGPIPE, SIG_IGN );
		liveServerPtr().store( this, std::memory_order_release );
		::signal( SIGINT, &Server::onTerminationSignal );
		::signal( SIGTERM, &Server::onTerminationSignal );

		engine_.setOnChange( [this]() {
			std::thread( [this]() { announce(); } ).detach();
		} );

		LineReader reader( STDIN_FILENO );
		while ( auto line = reader.next() ) {
			bool blank = true;
			for ( char c : *line ) {
				if ( c != ' ' && c != '\t' && c != '\r' ) { blank = false; break; }
			}
			if ( blank ) continue;
			auto parsed = Json::tryParse( *line );
			if ( !parsed ) {
				sendFailure( Failure( Failure::kParseError, "Parse error: each line must be one JSON object." ), Json::null() );
				continue;
			}
			receiveMessage( *parsed, true );
		}

		// Wait briefly for any piped in-flight request to flush before tearing down.
		{
			std::unique_lock<std::mutex> lk( drainMutex_ );
			drainCv_.wait_for( lk, std::chrono::seconds( 2 ), [this]() {
				return activeWorkers_.load( std::memory_order_acquire ) == 0;
			} );
		}
		watcher_.stop();
		ScriptRunner::stopAll();
		withdrawQueuedLaunches();
		liveServerPtr().store( nullptr, std::memory_order_release );
		std::_Exit( 0 );
	}
};

} // namespace orra::mcp
