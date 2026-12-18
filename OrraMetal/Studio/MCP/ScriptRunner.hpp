#pragma once

#include "Json.hpp"
#include "Wire.hpp"
#include "Workspace.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <functional>
#include <libproc.h>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <signal.h>
#include <spawn.h>
#include <string>
#include <sys/resource.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace orra::mcp {

struct ScriptOutcome {
	std::optional<Json> value;
	std::optional<std::string> error;
	std::vector<std::string> logs;
	int calls = 0;
	int succeeded = 0;
	double seconds = 0.0;
	std::string sandbox;
};

// Host side of code mode: spawns `--script-worker`, enforces timeout, memory RSS cap,
// cancellation, and dispatches API / library calls back to the MCP server.
class ScriptRunner {
public:
	struct Limits {
		double seconds = 30.0;
		uint64_t memoryBytes = 768ull << 20;
		size_t logLines = 200;
		bool requireSandbox = true;
	};

	struct Request {
		std::string code;
		std::vector<std::string> api;
		std::optional<std::string> apiName;
		JsonObject globals;
		std::map<std::string, std::vector<std::string>> libraries;
	};

	using HostFn = std::function<EngineLink::CallResult( const std::string& method, const Json& params )>;

private:
	std::string executable_;
	std::vector<std::string> arguments_;

	static std::mutex& registryMutex() noexcept {
		static std::mutex m;
		return m;
	}

	static std::set<pid_t>& activeWorkers() noexcept {
		static std::set<pid_t> s;
		return s;
	}

	static uint64_t footprintBytes( pid_t pid ) noexcept {
		rusage_info_v2 usage{};
		rusage_info_t infoPtr = reinterpret_cast<rusage_info_t>( &usage );
		if ( ::proc_pid_rusage( pid, RUSAGE_INFO_V2, &infoPtr ) == 0 ) {
			return usage.ri_phys_footprint;
		}
		return 0;
	}

	static bool writeLine( int fd, const std::string& line ) noexcept {
		std::string framed = line + "\n";
		return writeAllFd( fd, framed.data(), framed.size() );
	}

public:
	explicit ScriptRunner( std::string executable, std::vector<std::string> args = { "--script-worker" } )
		: executable_( std::move( executable ) )
		, arguments_( std::move( args ) ) {}

	static void stopAll() noexcept {
		std::lock_guard<std::mutex> lock( registryMutex() );
		for ( pid_t pid : activeWorkers() ) {
			::kill( pid, SIGKILL );
		}
	}

	ScriptOutcome run(
		const Request& request,
		const Limits& limits,
		const std::function<bool()>& cancelled,
		const HostFn& host ) const {
		ScriptOutcome outcome;
		auto began = std::chrono::steady_clock::now();
		::signal( SIGPIPE, SIG_IGN );

		int toWorker[2] = { -1, -1 };
		int fromWorker[2] = { -1, -1 };
		if ( ::pipe( toWorker ) != 0 ) {
			outcome.error = "The script worker could not be started: no pipe.";
			return outcome;
		}
		if ( ::pipe( fromWorker ) != 0 ) {
			::close( toWorker[0] ); ::close( toWorker[1] );
			outcome.error = "The script worker could not be started: no pipe.";
			return outcome;
		}
		for ( int fd : { toWorker[0], toWorker[1], fromWorker[0], fromWorker[1] } ) {
			::fcntl( fd, F_SETFD, FD_CLOEXEC );
		}

		posix_spawn_file_actions_t actions;
		posix_spawn_file_actions_init( &actions );
		posix_spawn_file_actions_adddup2( &actions, toWorker[0], 0 );
		posix_spawn_file_actions_adddup2( &actions, fromWorker[1], 1 );
		posix_spawn_file_actions_addopen( &actions, 2, "/dev/null", O_WRONLY, 0 );

		posix_spawnattr_t attr;
		posix_spawnattr_init( &attr );
		posix_spawnattr_setflags( &attr, static_cast<short>( POSIX_SPAWN_CLOEXEC_DEFAULT ) );

		std::vector<std::string> argvStorage;
		argvStorage.push_back( executable_ );
		for ( const auto& a : arguments_ ) argvStorage.push_back( a );
		std::vector<char*> argv;
		for ( auto& s : argvStorage ) argv.push_back( s.data() );
		argv.push_back( nullptr );

		std::string pathEnv = "PATH=/usr/bin:/bin";
		char* envp[2] = { pathEnv.data(), nullptr };

		pid_t pid = 0;
		int rc = ::posix_spawn( &pid, executable_.c_str(), &actions, &attr, argv.data(), envp );
		posix_spawn_file_actions_destroy( &actions );
		posix_spawnattr_destroy( &attr );
		::close( toWorker[0] );
		::close( fromWorker[1] );
		int writer = toWorker[1];
		int reader = fromWorker[0];

		if ( rc != 0 ) {
			::close( writer );
			::close( reader );
			outcome.error = std::string( "The script worker could not be started: " ) + std::strerror( rc ) + ".";
			return outcome;
		}

		{
			std::lock_guard<std::mutex> lock( registryMutex() );
			activeWorkers().insert( pid );
		}

		std::mutex stopMutex;
		std::optional<std::string> stopReason;
		auto setStop = [&]( const std::string& msg ) {
			std::lock_guard<std::mutex> lock( stopMutex );
			if ( !stopReason ) stopReason = msg;
		};
		auto getStop = [&]() -> std::optional<std::string> {
			std::lock_guard<std::mutex> lock( stopMutex );
			return stopReason;
		};

		std::atomic<bool> finished{ false };
		std::thread watchdog( [&]() {
			while ( !finished.load( std::memory_order_acquire ) ) {
				std::this_thread::sleep_for( std::chrono::milliseconds( 100 ) );
				if ( finished.load( std::memory_order_acquire ) ) break;
				double elapsed = std::chrono::duration<double>( std::chrono::steady_clock::now() - began ).count();
				if ( elapsed > limits.seconds ) {
					setStop( "The script ran longer than " + std::to_string( static_cast<int>( limits.seconds ) ) +
							 " s and was stopped. Calls it had already made stay made." );
				} else if ( footprintBytes( pid ) > limits.memoryBytes ) {
					setStop( "The script used more than " + std::to_string( limits.memoryBytes >> 20 ) +
							 " MiB of memory and was stopped." );
				} else if ( cancelled && cancelled() ) {
					setStop( "The script was cancelled. Calls it had already made stay made." );
				} else {
					continue;
				}
				::kill( pid, SIGKILL );
				break;
			}
		} );

		auto cleanup = [&]() {
			finished.store( true, std::memory_order_release );
			if ( watchdog.joinable() ) watchdog.join();
			::kill( pid, SIGKILL );
			::close( writer );
			::close( reader );
			int status = 0;
			while ( ::waitpid( pid, &status, 0 ) < 0 && errno == EINTR ) {}
			{
				std::lock_guard<std::mutex> lock( registryMutex() );
				activeWorkers().erase( pid );
			}
			outcome.seconds = std::chrono::duration<double>( std::chrono::steady_clock::now() - began ).count();
		};

		JsonObject message;
		message.set( "code", request.code );
		message.set( "api", Json::stringArray( request.api ) );
		message.set( "apiName", request.apiName.value_or( "" ) );
		message.set( "globals", Json::object( request.globals ) );
		JsonObject libs;
		for ( const auto& [name, fns] : request.libraries ) libs.set( name, Json::stringArray( fns ) );
		message.set( "libraries", Json::object( std::move( libs ) ) );
		message.set( "seconds", Json::number( limits.seconds ) );

		if ( !writeLine( writer, Json::object( std::move( message ) ).serialize() ) ) {
			outcome.error = getStop().value_or( "The script worker ended before it read the script." );
			cleanup();
			return outcome;
		}

		LineReader lines( reader );
		while ( auto line = lines.next() ) {
			auto received = Json::tryParse( *line );
			if ( !received || !received->isObject() ) continue;

			if ( const auto* ready = ( *received )["ready"].objectPtr() ) {
				outcome.sandbox = ready->atOrNull( "sandbox" ).stringValue().value_or( "none" );
				if ( outcome.sandbox == "none" && limits.requireSandbox ) {
					std::string detail = ready->atOrNull( "detail" ).stringValue().value_or( "" );
					outcome.error = "The script worker could not enter the system sandbox (" + detail + "), so the script was not run.";
					cleanup();
					return outcome;
				}
			} else if ( auto logText = ( *received )["log"].stringValue() ) {
				if ( outcome.logs.size() < limits.logLines ) {
					outcome.logs.push_back( logText->substr( 0, 2000 ) );
				} else if ( outcome.logs.size() == limits.logLines ) {
					outcome.logs.push_back( "(further output was dropped)" );
				}
			} else if ( const auto* call = ( *received )["call"].objectPtr() ) {
				std::string method = call->atOrNull( "method" ).stringValue().value_or( "" );
				size_t dot = method.find( '.' );
				bool looksUp = ( dot != std::string::npos ) &&
							   request.libraries.find( method.substr( 0, dot ) ) != request.libraries.end();
				if ( !looksUp ) outcome.calls += 1;

				JsonObject reply;
				reply.set( "id", call->atOrNull( "id" ) );
				Json callParams = call->atOrNull( "params" );
				if ( callParams.isNull() ) callParams = Json::object();
				auto res = host( method, callParams );
				if ( res.ok ) {
					if ( !looksUp ) outcome.succeeded += 1;
					reply.set( "ok", *res.ok );
				} else {
					int code = res.err ? res.err->code : RemoteError::kConnectionLost;
					std::string msg = res.err ? std::string( res.err->what() ) : "The call failed.";
					reply.set( "error", Json::pairs( { { "code", Json::integer( code ) }, { "message", msg } } ) );
				}
				Json envelope = Json::pairs( { { "reply", Json::object( std::move( reply ) ) } } );
				if ( !writeLine( writer, envelope.serialize() ) ) break;
			} else if ( const auto* done = ( *received )["done"].objectPtr() ) {
				if ( auto prob = done->atOrNull( "error" ).stringValue() ) {
					outcome.error = getStop().value_or( *prob );
				} else {
					outcome.value = done->atOrNull( "ok" );
				}
				cleanup();
				return outcome;
			}
		}

		outcome.error = getStop().value_or( "The script worker ended without returning a value. It may have run out of memory." );
		cleanup();
		return outcome;
	}
};

} // namespace orra::mcp
