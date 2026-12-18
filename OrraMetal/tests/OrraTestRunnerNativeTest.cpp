#include "Engine/Testing/OrraTestRunner.hpp"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#if defined( __APPLE__ )
#include <mach-o/dyld.h>
#endif

namespace {

void expect( bool condition, const std::string& message ) {
	if ( !condition )
		throw std::runtime_error( "OrraTestRunnerNativeTest failure: " + message );
}

[[nodiscard]] std::string resolveSelfExecutablePath( const char* argv0 ) {
#if defined( __APPLE__ )
	uint32_t size = 0u;
	(void)_NSGetExecutablePath( nullptr, &size );
	if ( size > 0u ) {
		std::vector<char> buf( static_cast<size_t>( size ) + 1u, '\0' );
		if ( _NSGetExecutablePath( buf.data(), &size ) == 0 ) {
			std::error_code ec;
			const auto canon = std::filesystem::weakly_canonical( buf.data(), ec );
			return ec ? std::string( buf.data() ) : canon.string();
		}
	}
#endif
	return argv0 != nullptr ? std::string( argv0 ) : std::string( "OrraTestRunnerNativeTest" );
}

struct EnvRestoreGuard {
	std::string key{};
	std::optional<std::string> previous{};

	explicit EnvRestoreGuard( std::string varName ) : key( std::move( varName ) ) {
		if ( const char* val = std::getenv( key.c_str() ) )
			previous = std::string( val );
	}

	~EnvRestoreGuard() {
		if ( previous.has_value() )
			(void)::setenv( key.c_str(), previous->c_str(), 1 );
		else
			(void)::unsetenv( key.c_str() );
	}
};

struct TempDirGuard {
	std::filesystem::path dir{};

	explicit TempDirGuard( std::string_view tag ) {
		dir = engine::testing::runner_detail::createShortEphemeralSocketDir( tag );
	}

	~TempDirGuard() {
		std::error_code ec;
		std::filesystem::remove_all( dir, ec );
	}
};

// ============================================================================
// Self-Re-Exec Child Helper Modes (Zero External Scripts or Binaries Needed)
// ============================================================================

int runChildEchoMode( int argc, char** argv ) {
	int exitCode = 0;
	size_t extraStdoutBytes = 0u;
	std::string stderrMsg = "warn-msg";
	for ( int i = 2; i < argc; ++i ) {
		const std::string_view arg( argv[i] );
		if ( arg == "--exit-code" && i + 1 < argc ) {
			exitCode = std::atoi( argv[++i] );
		} else if ( arg == "--stdout-bytes" && i + 1 < argc ) {
			extraStdoutBytes = static_cast<size_t>( std::strtoull( argv[++i], nullptr, 10 ) );
		} else if ( arg == "--stderr-msg" && i + 1 < argc ) {
			stderrMsg = argv[++i];
		}
	}

	std::printf( "STDOUT_LINE=hello-runner\n" );
	if ( const char* jobFd = std::getenv( "ORRA_JOB_FD" ) )
		std::printf( "ORRA_JOB_FD=present:%s\n", jobFd );
	else
		std::printf( "ORRA_JOB_FD=absent\n" );
	if ( const char* custom = std::getenv( "ORRA_CUSTOM_VAR" ) )
		std::printf( "ORRA_CUSTOM_VAR=%s\n", custom );
	if ( extraStdoutBytes > 0u ) {
		const std::string payload( extraStdoutBytes, 'X' );
		(void)std::fwrite( payload.data(), 1u, payload.size(), stdout );
		std::printf( "\n" );
	}
	std::fflush( stdout );

	std::fprintf( stderr, "STDERR_LINE=%s\n", stderrMsg.c_str() );
	std::fflush( stderr );
	return exitCode;
}

int runChildSleepMode( int argc, char** argv ) {
	int sleepMs = 5000;
	if ( argc >= 3 )
		sleepMs = std::atoi( argv[2] );
	std::this_thread::sleep_for( std::chrono::milliseconds( std::max( 1, sleepMs ) ) );
	return 0;
}

int runChildIgnoreSigtermMode() {
	std::signal( SIGTERM, SIG_IGN );
	std::printf( "ARMED\n" );
	std::fflush( stdout );
	std::this_thread::sleep_for( std::chrono::seconds( 10 ) );
	return 0;
}

[[nodiscard]] std::string formatIdJson( const engine::core::ConfigObject& req ) {
	const engine::core::ConfigValue* idVal = req.find( "id" );
	if ( idVal == nullptr )
		return "null";
	return engine::testing::runner_detail::serializeConfigValue( *idVal );
}

[[nodiscard]] std::optional<std::string> handleMockMcpMessage( std::string_view raw ) {
	auto parsed = engine::core::parseConfigJson( raw, "<mock-mcp>" );
	if ( !parsed ) {
		return std::string(
			R"({"jsonrpc":"2.0","id":null,"error":{"code":-32700,"message":"Parse error"}})" );
	}
	if ( !parsed.value().isObject() ) {
		return std::string(
			R"({"jsonrpc":"2.0","id":null,"error":{"code":-32600,"message":"Invalid Request"}})" );
	}

	const auto& obj = parsed.value().asObject();
	const std::string method = engine::testing::runner_detail::jsonStringOrEmpty( obj, "method" );
	if ( !obj.contains( "id" ) ) {
		// JSON-RPC notification: must emit no reply.
		return std::nullopt;
	}
	const std::string idJson = formatIdJson( obj );
	const engine::core::ConfigObject* params = nullptr;
	if ( const auto* p = obj.find( "params" ); p != nullptr && p->isObject() )
		params = &p->asObject();

	auto okResp = [&]( std::string_view resultJson ) -> std::string {
		return "{\"jsonrpc\":\"2.0\",\"id\":" + idJson + ",\"result\":" + std::string( resultJson ) + "}";
	};
	auto errResp = [&]( int code, std::string_view msg ) -> std::string {
		return "{\"jsonrpc\":\"2.0\",\"id\":" + idJson + ",\"error\":{\"code\":" + std::to_string( code ) +
			   ",\"message\":" + engine::testing::runner_detail::quoteJsonString( msg ) + "}}";
	};

	if ( method == "server/discover" ) {
		if ( params == nullptr || !params->contains( "_meta" ) )
			return errResp( -32602, "missing required _meta for 2026-07-28" );
		const auto* metaVal = params->find( "_meta" );
		if ( metaVal == nullptr || !metaVal->isObject() )
			return errResp( -32602, "invalid _meta object" );
		const std::string pv = engine::testing::runner_detail::jsonStringOrEmpty(
			metaVal->asObject(), "io.modelcontextprotocol/protocolVersion" );
		if ( pv != "2026-07-28" )
			return errResp( -32022, "unsupported protocolVersion" );
		return okResp(
			R"({"resultType":"complete","supportedVersions":["2026-07-28"],"ttlMs":60000,"cacheScope":"private","capabilities":{"tools":{"listChanged":true},"resources":{"listChanged":true},"prompts":{}},"instructions":"Mock engine MCP server for native test runner verification.","_meta":{"io.modelcontextprotocol/serverInfo":{"name":"orra-mock","version":"1.0.0"}}})" );
	}

	if ( method == "initialize" ) {
		return okResp(
			R"({"protocolVersion":"2025-11-25","serverInfo":{"name":"orra-mock","version":"1.0.0"},"capabilities":{"tools":{"listChanged":true}}})" );
	}

	if ( method == "tools/list" ) {
		return okResp(
			R"({"resultType":"complete","ttlMs":60000,"cacheScope":"private","tools":[)"
			R"({"name":"status","description":"Return mock engine status.","inputSchema":{"type":"object","properties":{}},"annotations":{"readOnlyHint":true,"destructiveHint":false,"openWorldHint":false}},)"
			R"({"name":"echo","description":"Echo arguments back as structured JSON.","inputSchema":{"type":"object","properties":{"tag":{"type":"string"}}},"annotations":{"readOnlyHint":true,"destructiveHint":false,"openWorldHint":false}},)"
			R"({"name":"fail_tool","description":"Intentional failing tool for error-path verification.","inputSchema":{"type":"object","properties":{}},"annotations":{"readOnlyHint":true,"destructiveHint":false,"openWorldHint":false}})"
			R"(]})" );
	}

	if ( method == "tools/call" ) {
		if ( params == nullptr )
			return errResp( -32602, "missing params" );
		const std::string toolName = engine::testing::runner_detail::jsonStringOrEmpty( *params, "name" );
		if ( toolName == "status" ) {
			const std::string payload = R"({"running":false,"lock":"free","jobs":[]})";
			return okResp( "{\"isError\":false,\"content\":[{\"type\":\"text\",\"text\":" +
						   engine::testing::runner_detail::quoteJsonString( payload ) +
						   "}],\"structuredContent\":" + payload + "}" );
		}
		if ( toolName == "echo" ) {
			const auto* argsVal = params->find( "arguments" );
			const std::string payload =
				argsVal != nullptr ? engine::testing::runner_detail::serializeConfigValue( *argsVal )
								   : std::string( "{}" );
			return okResp( "{\"isError\":false,\"content\":[{\"type\":\"text\",\"text\":" +
						   engine::testing::runner_detail::quoteJsonString( payload ) +
						   "}],\"structuredContent\":" + payload + "}" );
		}
		if ( toolName == "fail_tool" ) {
			return okResp(
				R"({"isError":true,"content":[{"type":"text","text":"simulated tool failure"}]})" );
		}
		return errResp( -32602, "unknown tool: " + toolName );
	}

	if ( method == "prompts/list" ) {
		return okResp(
			R"({"prompts":[{"name":"debug-probe","description":"Diagnostic probe prompt"},{"name":"audit-probe","description":"Audit probe prompt"}]})" );
	}

	if ( method == "prompts/get" ) {
		const std::string pName =
			params != nullptr ? engine::testing::runner_detail::jsonStringOrEmpty( *params, "name" )
							  : std::string{};
		if ( pName == "debug-probe" )
			return okResp( R"({"messages":[{"role":"user","content":{"type":"text","text":"debug"}}]})" );
		return errResp( -32602, "unknown prompt: " + pName );
	}

	if ( method == "resources/list" ) {
		return okResp(
			R"({"resources":[{"uri":"orra://index","name":"index"},{"uri":"orra://status","name":"status"}]})" );
	}

	if ( method == "resources/read" ) {
		const std::string uri =
			params != nullptr ? engine::testing::runner_detail::jsonStringOrEmpty( *params, "uri" )
							  : std::string{};
		if ( uri.find( ".." ) != std::string::npos )
			return errResp( -32602, "path traversal forbidden" );
		if ( uri == "orra://index" )
			return okResp( R"({"contents":[{"uri":"orra://index","text":"{\"schema_version\":1}"}]})" );
		return errResp( -32602, "unknown resource: " + uri );
	}

	if ( method == "completion/complete" ) {
		return okResp( R"({"completion":{"values":["Core","Testing"],"hasMore":false}})" );
	}

	return errResp( -32601, "Method not found: " + method );
}

int runMockMcpServerMode( int argc, char** argv ) {
	bool contentLengthFraming = false;
	for ( int i = 2; i < argc; ++i ) {
		if ( std::string_view( argv[i] ) == "--framing=content-length" )
			contentLengthFraming = true;
	}

	auto sendReply = [&]( const std::string& json ) {
		if ( contentLengthFraming ) {
			std::printf( "Content-Length: %zu\r\n\r\n", json.size() );
			(void)std::fwrite( json.data(), 1u, json.size(), stdout );
		} else {
			(void)std::fwrite( json.data(), 1u, json.size(), stdout );
			std::fputc( '\n', stdout );
		}
		std::fflush( stdout );
	};

	if ( !contentLengthFraming ) {
		std::string line;
		while ( std::getline( std::cin, line ) ) {
			if ( !line.empty() && line.back() == '\r' )
				line.pop_back();
			if ( line.empty() )
				continue;
			if ( auto reply = handleMockMcpMessage( line ); reply.has_value() )
				sendReply( *reply );
		}
		return 0;
	}

	// Content-Length loop over stdin
	while ( true ) {
		size_t contentLength = 0u;
		bool gotHeader = false;
		std::string headerLine;
		while ( std::getline( std::cin, headerLine ) ) {
			if ( !headerLine.empty() && headerLine.back() == '\r' )
				headerLine.pop_back();
			if ( headerLine.empty() ) {
				if ( gotHeader )
					break;
				continue;
			}
			if ( engine::testing::runner_detail::asciiCaseInsensitiveStartsWith( headerLine, "content-length:" ) ) {
				const std::string_view numStr =
					engine::testing::runner_detail::trimAscii( std::string_view( headerLine ).substr( 15u ) );
				contentLength = static_cast<size_t>( std::strtoull( std::string( numStr ).c_str(), nullptr, 10 ) );
				gotHeader = true;
			}
		}
		if ( !gotHeader )
			break;
		std::string body( contentLength, '\0' );
		if ( !std::cin.read( body.data(), static_cast<std::streamsize>( contentLength ) ) )
			break;
		if ( auto reply = handleMockMcpMessage( body ); reply.has_value() )
			sendReply( *reply );
	}
	return 0;
}

int runMockCliMode( int argc, char** argv ) {
	if ( argc < 3 ) {
		std::fprintf( stderr, "missing subcommand\n" );
		return 2;
	}
	const std::string_view cmd( argv[2] );
	if ( cmd == "--version" ) {
		std::printf( "orra-mock 1.0.0\n" );
		return 0;
	}
	if ( cmd == "status" ) {
		std::printf(
			"%s\n",
			R"({"schema_version":1,"ok":true,"diagnostics":[{"severity":"info","rule":"clean-check","file":"Engine/Testing/OrraTestRunner.h","line":1,"col":1,"symbol":"OrraTestRunner","feature":"testing","message":"ok","fix_hint":""}]})" );
		return 0;
	}
	if ( cmd == "bad-json" ) {
		std::printf( "{broken json\n" );
		return 0;
	}
	if ( cmd == "fail-code" ) {
		std::fprintf( stderr, "intentional cli error\n" );
		return 3;
	}
	std::fprintf( stderr, "unknown subcommand: %.*s\n", static_cast<int>( cmd.size() ), cmd.data() );
	return 2;
}

// ============================================================================
// In-Process Ephemeral AF_UNIX Mock JSON-RPC 2.0 Server Thread
// ============================================================================

class MockUnixRpcServer {
	TempDirGuard dir_;
	std::filesystem::path sockPath_;
	int listenFd_ = -1;
	std::atomic<bool> stop_{ false };
	std::thread worker_{};

	static std::string handleRequest( std::string_view line ) {
		auto parsed = engine::core::parseConfigJson( line, "<mock-unix-rpc>" );
		if ( !parsed || !parsed.value().isObject() )
			return R"({"jsonrpc":"2.0","id":null,"error":{"code":-32700,"message":"Parse error"}})";
		const auto& req = parsed.value().asObject();
		const std::string idJson = formatIdJson( req );
		const std::string method = engine::testing::runner_detail::jsonStringOrEmpty( req, "method" );
		const engine::core::ConfigObject* params = nullptr;
		if ( const auto* p = req.find( "params" ); p != nullptr && p->isObject() )
			params = &p->asObject();

		auto okResp = [&]( std::string_view resJson ) -> std::string {
			return "{\"jsonrpc\":\"2.0\",\"id\":" + idJson + ",\"result\":" + std::string( resJson ) + "}";
		};
		auto errResp = [&]( int code, std::string_view msg ) -> std::string {
			return "{\"jsonrpc\":\"2.0\",\"id\":" + idJson + ",\"error\":{\"code\":" + std::to_string( code ) +
				   ",\"message\":" + engine::testing::runner_detail::quoteJsonString( msg ) + "}}";
		};

		if ( method == "rpc.hello" ) {
			return okResp( R"({"engine":"OrraMetal","game":"MockUnix","bench":true,"stage":true,"bind":true})" );
		}
		if ( method == "bench.labs" ) {
			if ( params != nullptr && params->size() > 0u )
				return errResp( -32602, "bench.labs takes no parameters" );
			return okResp(
				R"({"labs":[)"
				R"({"owner":"rigid","title":"Rigid","summary":"Rigid body solver","module":"Engine/Physics/Rigid"},)"
				R"({"owner":"lens","title":"Lens","summary":"Wave optics bench","module":"Engine/Camera/Optics"})"
				R"(]})" );
		}
		if ( method == "stage.kinds" ) {
			return okResp(
				R"({"faults":[],"kinds":[)"
				R"({"kind":"camera.rail","rules":{"properties":{"knots":{"type":"array"}}}},)"
				R"({"kind":"camera.camera","rules":{"properties":{"rail":{"type":"string"}}}},)"
				R"({"kind":"light.light","rules":{"properties":{"rigKind":{"type":"string"}}}})"
				R"(],"params":{"show":{"groups":[{"name":"Core","params":[{"name":"LightingCctKelvin"},{"name":"CameraExposureBiasEv"}]}]}}})" );
		}
		if ( method == "stage.perform" ) {
			if ( params == nullptr )
				return errResp( -32602, "missing params" );
			const auto* docVal = params->find( "document" );
			if ( docVal == nullptr || !docVal->isObject() )
				return errResp( -32602, "missing document" );
			const auto* itemsVal = docVal->asObject().find( "items" );
			bool hasGhost = false;
			bool hasFlash = false;
			bool hasStrobe = false;
			if ( itemsVal != nullptr && itemsVal->isArray() ) {
				for ( size_t i = 0u; i < itemsVal->asArray().size(); ++i ) {
					if ( !itemsVal->asArray()[i].isObject() )
						continue;
					const auto& it = itemsVal->asArray()[i].asObject();
					const std::string kind = engine::testing::runner_detail::jsonStringOrEmpty( it, "kind" );
					const std::string id = engine::testing::runner_detail::jsonStringOrEmpty( it, "id" );
					if ( kind.find( "__orra_ghost__" ) != std::string::npos )
						hasGhost = true;
					if ( id == "flash_lane" )
						hasFlash = true;
					if ( id == "strobe_lane" )
						hasStrobe = true;
				}
			}
			if ( hasGhost ) {
				return okResp(
					R"({"frames":30,"rate":30,"faults":[{"item":"ghost","path":"","message":"unknown stage kind"}],"events":[],"things":{}})" );
			}
			if ( hasFlash ) {
				return okResp(
					R"({"frames":60,"rate":30,"faults":[{"item":"flasher","path":"safety.wcag_flash","message":"WCAG 2.3.1 / ITU-R BT.1702 flash rate > 3 Hz"}],"events":[{"kind":"safety","thing":"flasher","text":"wcag_flash","frame":15}],"things":{}})" );
			}
			if ( hasStrobe ) {
				return okResp(
					R"({"frames":60,"rate":30,"faults":[{"item":"strober","path":"safety.strobe_rate","message":"strobe > 3 Hz"},{"item":"shaky","path":"safety.camera_roll","message":"reduced motion roll exceeded"},{"item":"shaky","path":"safety.fov_warp","message":"reduced motion fov warp exceeded"}],"events":[{"kind":"safety","thing":"strober","text":"strobe_rate","frame":1},{"kind":"safety","thing":"shaky","text":"camera_roll","frame":15}],"things":{}})" );
			}
			return okResp(
				R"({"frames":30,"rate":30,"faults":[],"events":[],"things":{"cam":{"values":{"x":0.0}}}})" );
		}
		if ( method == "bind.list" ) {
			return okResp(
				R"({"missing":[],"bindings":[{"id":"Core/Alpha","about":"Core alpha check","state":false}]})" );
		}
		if ( method == "bind.describe" ) {
			return okResp(
				R"({"input":{"properties":{"gain":{"type":"number"}}},"answer":{"properties":{"out":{"type":"number"}}}})" );
		}
		if ( method == "bind.run" ) {
			if ( params == nullptr )
				return errResp( -32602, "missing params" );
			const std::string id = engine::testing::runner_detail::jsonStringOrEmpty( *params, "id" );
			if ( id != "Core/Alpha" )
				return errResp( -32602, "unknown binding id: " + id );
			if ( const auto* inp = params->find( "input" );
				 inp != nullptr && inp->isObject() && inp->asObject().contains( "__orra_unknown_input__" ) ) {
				return errResp( -32602, "unknown input key __orra_unknown_input__" );
			}
			return okResp( R"({"faults":[],"answer":{"out":42.0}})" );
		}
		if ( method == "bench.quit" || method == "stage.quit" ) {
			return okResp( R"({"quitting":true})" );
		}
		return errResp( -32601, "Method not found: " + method );
	}

	void serveClient( int clientFd ) {
		engine::testing::runner_detail::setNonBlocking( clientFd );
		engine::testing::runner_detail::disableSigPipe( clientFd, true );
		std::string buf;
		while ( !stop_.load( std::memory_order_acquire ) ) {
			struct pollfd pfd{};
			pfd.fd = clientFd;
			pfd.events = POLLIN;
			const int pr = ::poll( &pfd, 1u, 25 );
			if ( pr < 0 && errno == EINTR )
				continue;
			if ( pr == 0 )
				continue;
			if ( pr < 0 )
				break;
			char chunk[4096];
			const ssize_t n = ::read( clientFd, chunk, sizeof( chunk ) );
			if ( n <= 0 ) {
				if ( n < 0 && ( errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK ) )
					continue;
				break;
			}
			buf.append( chunk, static_cast<size_t>( n ) );
			while ( true ) {
				const size_t nl = buf.find( '\n' );
				if ( nl == std::string::npos )
					break;
				const std::string line = buf.substr( 0u, nl );
				buf.erase( 0u, nl + 1u );
				if ( line.empty() )
					continue;
				std::string resp = handleRequest( line );
				resp.push_back( '\n' );
				std::string writeErr;
				if ( !engine::testing::runner_detail::writeAllNonBlocking( clientFd, resp, 2000u, writeErr ) )
					return;
			}
		}
	}

	void serveLoop() {
		while ( !stop_.load( std::memory_order_acquire ) ) {
			struct pollfd pfd{};
			pfd.fd = listenFd_;
			pfd.events = POLLIN;
			const int pr = ::poll( &pfd, 1u, 25 );
			if ( pr <= 0 )
				continue;
			const int clientFd = ::accept( listenFd_, nullptr, nullptr );
			if ( clientFd < 0 )
				continue;
			serveClient( clientFd );
			::close( clientFd );
		}
	}

public:
	MockUnixRpcServer() : dir_( "ut_srv" ), sockPath_( dir_.dir / "s.sock" ) {
		listenFd_ = ::socket( AF_UNIX, SOCK_STREAM, 0 );
		expect( listenFd_ >= 0, "mock AF_UNIX socket() failed" );
		engine::testing::runner_detail::setCloseOnExec( listenFd_ );
		engine::testing::runner_detail::setNonBlocking( listenFd_ );

		sockaddr_un addr{};
		const std::string pathStr = sockPath_.string();
		expect( pathStr.size() < sizeof( addr.sun_path ), "mock socket path too long for sockaddr_un" );
		addr.sun_family = AF_UNIX;
		std::memcpy( addr.sun_path, pathStr.data(), pathStr.size() );
		(void)::unlink( pathStr.c_str() );

		expect( ::bind( listenFd_, reinterpret_cast<const sockaddr*>( &addr ), sizeof( addr ) ) == 0,
				"mock AF_UNIX bind() failed" );
		expect( ::listen( listenFd_, 8 ) == 0, "mock AF_UNIX listen() failed" );
		worker_ = std::thread( [this]() { serveLoop(); } );
	}

	~MockUnixRpcServer() {
		stop_.store( true, std::memory_order_release );
		if ( worker_.joinable() )
			worker_.join();
		engine::testing::runner_detail::closeFd( listenFd_ );
	}

	[[nodiscard]] const std::filesystem::path& socketPath() const noexcept { return sockPath_; }
};

// ============================================================================
// Test 1: Config Mirror Loading & Strict Negative Controls
// ============================================================================

void testConfigMirrorAndValidation() {
	using namespace engine::testing;

	engine::core::ConfigRegistry registry{};
	const auto loaded = OrraTestRunnerConfig::loadDefaultConfig( registry );
	expect( static_cast<bool>( loaded ),
			"loadDefaultConfig(Testing/OrraTestRunner) failed: " +
				( loaded ? std::string{} : loaded.error().format() ) );
	const OrraTestRunnerConfig& cfg = *loaded.value();
	expect( cfg.schemaVersion == 1u, "schema_version must be 1" );
	expect( cfg.defaultExecutionClass == TestExecutionClass::SharedCpuOnly, "default execution class mismatch" );
	expect( cfg.maxParallelSharedWorkers >= 1u, "maxParallelSharedWorkers must be >= 1" );
	expect( cfg.stripJobFdByDefault, "stripJobFdByDefault should default true" );
	expect( cfg.benchContract.invalidParamErrorCode == -32602, "bench invalid param error code mismatch" );
	expect( cfg.stageContract.wcagFlashHzThreshold == 3.0, "WCAG flash threshold mismatch" );

	// Verify contract spec builders preserve config knobs cleanly.
	const auto mcpSpec = cfg.makeMcpContractSpec();
	expect( mcpSpec.expectedServerName == cfg.mcpContract.expectedServerName, "mcp spec server name mismatch" );
	const auto benchSpec = cfg.makeBenchContractSpec();
	expect( benchSpec.expectedInvalidParamCode == -32602, "bench spec error code mismatch" );
	const auto stageSpec = cfg.makeStageContractSpec();
	expect( stageSpec.verifyWcagSafetyGate == cfg.stageContract.verifyWcagSafetyGate, "stage spec WCAG flag mismatch" );
	const auto bindSpec = cfg.makeBindContractSpec();
	expect( bindSpec.maxSingleRunMs == cfg.bindContract.maxSingleRunMs, "bind spec latency mismatch" );
	const auto cliSpec = cfg.makeCliContractSpec();
	expect( cliSpec.maxSubcommandLatencyMs == cfg.cliContract.maxSubcommandLatencyMs, "cli spec latency mismatch" );

	// Direct file load via resolved mirrored path.
	const auto resolvedPath = engine::core::resolveEngineConfigPath( "Testing/OrraTestRunner" );
	const auto direct = OrraTestRunnerConfig::loadFromFile( resolvedPath );
	expect( static_cast<bool>( direct ), "OrraTestRunnerConfig::loadFromFile failed" );

	// Negative controls: unknown key, invalid execution class, schema version mismatch.
	{
		std::ifstream ifs( resolvedPath, std::ios::binary );
		std::ostringstream oss;
		oss << ifs.rdbuf();
		const std::string validJson = oss.str();

		const size_t closePos = validJson.rfind( '}' );
		expect( closePos != std::string::npos, "valid JSON missing closing brace" );
		const std::string withExtraKey =
			validJson.substr( 0u, closePos ) + ", \"unexpected_bogus_key\": 123 }\n";
		auto parsedExtra = engine::core::parseConfigJson( withExtraKey, "<extra>" );
		expect( static_cast<bool>( parsedExtra ), "withExtraKey should parse as JSON" );
		const auto resExtra = OrraTestRunnerConfig::fromConfig( parsedExtra.value().asObject(), "<extra>" );
		expect( !resExtra && resExtra.error().code == engine::core::ConfigErrorCode::UnknownKey,
				"unknown key must fail with UnknownKey" );

		std::string badClass = validJson;
		const size_t posClass = badClass.find( "\"shared\"" );
		expect( posClass != std::string::npos, "expected \"shared\" token" );
		badClass.replace( posClass, 8u, "\"turbo\"" );
		auto parsedBadClass = engine::core::parseConfigJson( badClass, "<bad-class>" );
		expect( static_cast<bool>( parsedBadClass ), "badClass should parse as JSON" );
		const auto resBadClass = OrraTestRunnerConfig::fromConfig( parsedBadClass.value().asObject(), "<bad-class>" );
		expect( !resBadClass && resBadClass.error().code == engine::core::ConfigErrorCode::RangeViolation,
				"invalid default_execution_class must fail with RangeViolation" );

		std::string badVer = validJson;
		const size_t posVer = badVer.find( "\"schema_version\": 1" );
		expect( posVer != std::string::npos, "expected schema_version: 1" );
		badVer.replace( posVer, 19u, "\"schema_version\": 9" );
		auto parsedBadVer = engine::core::parseConfigJson( badVer, "<bad-ver>" );
		expect( static_cast<bool>( parsedBadVer ), "badVer should parse as JSON" );
		const auto resBadVer = OrraTestRunnerConfig::fromConfig( parsedBadVer.value().asObject(), "<bad-ver>" );
		expect( !resBadVer && resBadVer.error().code == engine::core::ConfigErrorCode::SchemaVersionMismatch,
				"wrong schema_version must fail with SchemaVersionMismatch" );
	}
}

// ============================================================================
// Test 2: SubprocessHarness (Capture, ORRA_JOB_FD Stripping, Exit Code, Timeout)
// ============================================================================

void testSubprocessHarness( const std::string& selfExe ) {
	using namespace engine::testing;

	// 1. Stdout/stderr capture + clean ORRA_JOB_FD stripping when passJobFd == false.
	{
		EnvRestoreGuard jobGuard( "ORRA_JOB_FD" );
		(void)::setenv( "ORRA_JOB_FD", "42", 1 );

		SubprocessOptions opts{};
		opts.passJobFd = false;
		opts.envOverrides = { { "ORRA_CUSTOM_VAR", "engine-ok" } };
		opts.timeoutMs = 5000u;

		const SubprocessResult res = SubprocessHarness::run( { selfExe, "--child-echo" }, opts );
		expect( res.spawned, "child-echo failed to spawn: " + res.spawnError );
		expect( !res.timedOut && !res.crashed, "child-echo unexpectedly timed out or crashed" );
		expect( res.exitCode == 0, "child-echo expected exit 0" );
		expect( res.stdoutData.find( "STDOUT_LINE=hello-runner" ) != std::string::npos,
				"stdout missing STDOUT_LINE" );
		expect( res.stdoutData.find( "ORRA_JOB_FD=absent" ) != std::string::npos,
				"ORRA_JOB_FD was NOT stripped when passJobFd == false; stdout=" + res.stdoutData );
		expect( res.stdoutData.find( "ORRA_CUSTOM_VAR=engine-ok" ) != std::string::npos,
				"envOverride missing in child" );
		expect( res.stderrData.find( "STDERR_LINE=warn-msg" ) != std::string::npos,
				"stderr missing STDERR_LINE" );

		// Also verify passJobFd == true preserves ORRA_JOB_FD explicitly.
		opts.passJobFd = true;
		const SubprocessResult withFd = SubprocessHarness::run( { selfExe, "--child-echo" }, opts );
		expect( withFd.spawned && withFd.exitCode == 0, "child-echo with passJobFd=true failed" );
		expect( withFd.stdoutData.find( "ORRA_JOB_FD=present:42" ) != std::string::npos,
				"ORRA_JOB_FD should be preserved when passJobFd == true" );
	}

	// 2. Non-zero exit code capture + byte cap truncation without pipe deadlock.
	{
		SubprocessOptions opts{};
		opts.maxStdoutBytes = 128u;
		opts.timeoutMs = 5000u;
		const SubprocessResult res = SubprocessHarness::run(
			{ selfExe, "--child-echo", "--exit-code", "17", "--stdout-bytes", "32768", "--stderr-msg", "boom" }, opts );
		expect( res.spawned && !res.timedOut && !res.crashed, "non-zero exit child failed unexpectedly" );
		expect( res.exitCode == 17, "expected exit code 17, got " + std::to_string( res.exitCode ) );
		expect( res.stdoutTruncated && res.stdoutData.size() == 128u && res.totalStdoutBytes >= 32768u,
				"stdout byte cap truncation failed" );
		expect( res.stderrData.find( "STDERR_LINE=boom" ) != std::string::npos, "stderr missing 'boom'" );
	}

	// 3. Wall-clock timeout enforcement (SIGTERM path).
	{
		SubprocessOptions opts{};
		opts.timeoutMs = 120u;
		opts.gracefulShutdownMs = 100u;
		const SubprocessResult res = SubprocessHarness::run( { selfExe, "--child-sleep", "10000" }, opts );
		expect( res.spawned, "child-sleep failed to spawn" );
		expect( res.timedOut, "child-sleep must be marked timedOut" );
		expect( !res.crashed, "timed-out process should not be misclassified as crashed" );
		expect( res.durationMs < 2500.0, "timeout enforcement took too long: " + std::to_string( res.durationMs ) );
	}

	// 4. SIGTERM -> grace -> SIGKILL escalation when child ignores SIGTERM.
	{
		SubprocessOptions opts{};
		opts.timeoutMs = 300u;
		opts.gracefulShutdownMs = 100u;
		const SubprocessResult res = SubprocessHarness::run( { selfExe, "--child-ignore-sigterm" }, opts );
		expect( res.spawned, "child-ignore-sigterm failed to spawn" );
		expect( res.stdoutData.find( "ARMED" ) != std::string::npos,
				"child-ignore-sigterm did not reach SIGTERM-ignore state before timeout" );
		expect( res.timedOut, "child-ignore-sigterm must time out" );
		expect( res.terminationSignal == SIGKILL,
				"expected SIGKILL escalation, got signal " + std::to_string( res.terminationSignal ) );
		expect( res.durationMs < 2500.0, "SIGKILL escalation took too long" );
	}
}

// ============================================================================
// Test 3: StdioJsonRpcClient (Loopback Pipe + Self-Re-Exec MCP Contract Suites)
// ============================================================================

void testStdioJsonRpcAndMcpContract( const std::string& selfExe ) {
	using namespace engine::testing;

	// 1. Direct loopback pipe test via attachPipes() (zero subprocess spawn).
	{
		int c2s[2] = { -1, -1 };
		int s2c[2] = { -1, -1 };
		expect( runner_detail::createCloexecPipe( c2s ) && runner_detail::createCloexecPipe( s2c ),
				"loopback pipe creation failed" );

		std::thread responder( [readFd = c2s[0], writeFd = s2c[1]]() {
			std::string buf;
			char chunk[1024];
			while ( true ) {
				const ssize_t n = ::read( readFd, chunk, sizeof( chunk ) );
				if ( n <= 0 )
					break;
				buf.append( chunk, static_cast<size_t>( n ) );
				while ( true ) {
					const size_t nl = buf.find( '\n' );
					if ( nl == std::string::npos )
						break;
					const std::string line = buf.substr( 0u, nl );
					buf.erase( 0u, nl + 1u );
					if ( auto reply = handleMockMcpMessage( line ); reply.has_value() ) {
						std::string out = *reply + "\n";
						std::string err;
						(void)runner_detail::writeAllNonBlocking( writeFd, out, 2000u, err );
					}
				}
			}
			::close( readFd );
			::close( writeFd );
		} );

		StdioJsonRpcClient pipeClient{};
		pipeClient.attachPipes( c2s[1], s2c[0], -1, JsonRpcFraming::NewlineDelimited, true );
		const auto init = pipeClient.initialize( "2025-11-25", "loopback", "1.0", "{}", 3000u );
		expect( init.ok(), "loopback pipe initialize failed: " + init.transportError );
		expect( pipeClient.sendInitializedNotification( 3000u ), "loopback initialized notification failed" );
		const auto tools = pipeClient.toolsList( false, 3000u );
		expect( tools.ok(), "loopback tools/list failed" );
		(void)pipeClient.close( 500u );
		responder.join();
	}

	// 2. Full MCP Contract Suite over BOTH NewlineDelimited AND ContentLength framing.
	for ( const JsonRpcFraming framing : { JsonRpcFraming::NewlineDelimited, JsonRpcFraming::ContentLength } ) {
		McpContractSpec spec{};
		spec.suiteName = framing == JsonRpcFraming::NewlineDelimited ? "McpNewline" : "McpContentLength";
		spec.binaryPath = selfExe;
		spec.extraArgs = {
			"--mock-mcp-server",
			framing == JsonRpcFraming::NewlineDelimited ? "--framing=newline" : "--framing=content-length",
		};
		spec.framing = framing;
		spec.expectedServerName = "orra-mock";
		spec.expectedServerVersion = "1.0.0";
		spec.minToolCount = 3u;
		spec.minPromptCount = 2u;
		spec.minResourceCount = 2u;
		spec.requiredTools = { "status", "echo", "fail_tool" };
		spec.requiredPrompts = { "debug-probe" };
		spec.requiredResources = { "orra://index" };
		spec.completionResourceUriTemplate = "orra://config/{module}";
		spec.completionArgumentName = "module";
		spec.completionArgumentPrefix = "C";
		spec.toolProbes = {
			McpToolProbe{ "status", "{}", false, true, { "\"running\":false" } },
			McpToolProbe{ "echo", R"({"tag":"roundtrip"})", false, true, { "roundtrip" } },
			McpToolProbe{ "fail_tool", "{}", true, false, { "simulated tool failure" } },
		};

		const TestSuiteReport rep = ContractSuiteLibrary::runMcpContractSuite( spec );
		expect( rep.allPassed(),
				spec.suiteName + " failed:\n" + rep.formatConsoleSummary() );
		expect( rep.passedCount >= 8u,
				spec.suiteName + " expected >= 8 passing contract cases, got " + std::to_string( rep.passedCount ) );
	}

	// 3. Negative control: mismatched expectedServerName must fail loudly.
	{
		McpContractSpec badSpec{};
		badSpec.suiteName = "McpNegative";
		badSpec.binaryPath = selfExe;
		badSpec.extraArgs = { "--mock-mcp-server" };
		badSpec.expectedServerName = "wrong-server-name";
		badSpec.verifyLegacyHandshake = false;
		badSpec.verifyErrorCodes = false;
		badSpec.verifyPrompts = false;
		badSpec.verifyResources = false;
		badSpec.verifyCompletions = false;
		const TestSuiteReport rep = ContractSuiteLibrary::runMcpContractSuite( badSpec );
		expect( !rep.allPassed() && rep.failedCount >= 1u,
				"MCP negative control with wrong server name should have failed" );
	}
}

// ============================================================================
// Test 4: UnixSocketJsonRpcClient & Bench/Stage/Bind Contract Suites
// ============================================================================

void testUnixSocketJsonRpcAndContracts() {
	using namespace engine::testing;

	MockUnixRpcServer mockServer{};

	// 1. Direct UnixSocketJsonRpcClient verification (`rpc.hello`, `bench.labs`, `-32602`, `-32601`).
	{
		UnixSocketJsonRpcClient client{};
		std::string err;
		expect( client.connectExisting( mockServer.socketPath(), 3000u, 10u, 1048576u, &err ),
				"UnixSocketJsonRpcClient failed to connect: " + err );

		const auto hello = client.hello( "native-test", "test", "1", 3000u );
		expect( hello.ok(), "rpc.hello failed: " + hello.transportError + " " + hello.errorMessage );

		const auto labs = client.call( "bench.labs", "{}", 3000u );
		expect( labs.ok(), "bench.labs failed: " + labs.transportError );
		expect( labs.resultObject() != nullptr && labs.resultObject()->find( "labs" ) != nullptr &&
					labs.resultObject()->find( "labs" )->asArray().size() == 2u,
				"bench.labs expected 2 labs" );

		const auto invalidParam = client.call( "bench.labs", R"({"bogus":1})", 3000u );
		expect( invalidParam.transportOk && invalidParam.hasError && invalidParam.errorCode == -32602,
				"bench.labs invalid param expected -32602" );

		const auto unknownMethod = client.call( "no.such.method", "{}", 3000u );
		expect( unknownMethod.transportOk && unknownMethod.hasError && unknownMethod.errorCode == -32601,
				"unknown method expected -32601" );

		client.close();
	}

	// 2. Full Bench Contract Suite against in-process ephemeral AF_UNIX server.
	{
		UnixRpcContractSpec spec{};
		spec.suiteName = "MockBenchContract";
		spec.existingSocketPath = mockServer.socketPath();
		spec.expectedServerTag = "MockUnix";
		spec.minCatalogCount = 2u;
		spec.requiredCatalogNames = { "rigid", "lens" };
		spec.verifyInvalidParamError = true;
		spec.expectedInvalidParamCode = -32602;
		spec.invalidParamMethod = "bench.labs";

		const TestSuiteReport rep = ContractSuiteLibrary::runUnixRpcBenchContractSuite( spec );
		expect( rep.allPassed(), "Bench contract suite failed:\n" + rep.formatConsoleSummary() );
		expect( rep.passedCount == 3u, "Bench contract suite expected 3 passing cases" );
	}

	// 3. Full Stage Contract Suite including WCAG 2.3.1 / ITU-R BT.1702 photosensitive safety gate!
	{
		UnixRpcContractSpec spec{};
		spec.suiteName = "MockStageContract";
		spec.existingSocketPath = mockServer.socketPath();
		spec.expectedServerTag = "MockUnix";
		spec.minCatalogCount = 3u;
		spec.minParamCount = 2u;
		spec.requiredCatalogNames = { "camera.rail", "camera.camera", "light.light" };
		spec.verifyDeterminism = true;
		spec.verifyWcagSafetyGate = true;
		spec.wcagFlashHzThreshold = 3.0;

		const TestSuiteReport rep = ContractSuiteLibrary::runUnixRpcStageContractSuite( spec );
		expect( rep.allPassed(), "Stage contract suite failed:\n" + rep.formatConsoleSummary() );
		expect( rep.passedCount == 5u, "Stage contract suite expected 5 passing cases" );
	}

	// 4. Full Bind Contract Suite against in-process ephemeral AF_UNIX server.
	{
		UnixRpcContractSpec spec{};
		spec.suiteName = "MockBindContract";
		spec.existingSocketPath = mockServer.socketPath();
		spec.minCatalogCount = 1u;
		spec.requiredCatalogNames = { "Core/Alpha" };
		spec.verifyDeterminism = true;

		const TestSuiteReport rep = ContractSuiteLibrary::runUnixRpcBindContractSuite( spec );
		expect( rep.allPassed(), "Bind contract suite failed:\n" + rep.formatConsoleSummary() );
		expect( rep.passedCount == 2u, "Bind contract suite expected 2 passing cases" );
	}
}

// ============================================================================
// Test 5: CLI Black-Box Contract Suite
// ============================================================================

void testCliContractSuite( const std::string& selfExe ) {
	using namespace engine::testing;

	CliContractSpec spec{};
	spec.suiteName = "MockCliContract";
	spec.commandPrefix = { selfExe };
	spec.executablePath = "--mock-cli";
	spec.defaultTimeoutMs = 5000u;
	spec.maxSubcommandLatencyMs = 5000u;
	spec.verifyStrictJson = true;
	spec.verifyNegativeErrorPaths = true;

	CliSubcommandProbe statusProbe{};
	statusProbe.caseName = "cli.status_json";
	statusProbe.args = { "status" };
	statusProbe.expectedExitCode = 0;
	statusProbe.expectStrictJson = true;
	statusProbe.expectedOkField = true;
	statusProbe.requireDiagnosticsSchema = true;
	statusProbe.requiredJsonKeys = { "schema_version", "ok", "diagnostics" };

	CliSubcommandProbe failProbe{};
	failProbe.caseName = "cli.expected_error_code";
	failProbe.args = { "fail-code" };
	failProbe.expectedExitCode = 3;
	failProbe.expectStrictJson = false;
	failProbe.expectedStderrSubstrings = { "intentional cli error" };

	spec.probes = { statusProbe, failProbe };

	const TestSuiteReport rep = ContractSuiteLibrary::runCliContractSuite( spec );
	expect( rep.allPassed(), "CLI contract suite failed:\n" + rep.formatConsoleSummary() );
	expect( rep.passedCount == 3u, "CLI contract suite expected 3 passing cases (2 probes + negative probe)" );

	// Negative control: malformed JSON must fail strict JSON verification.
	CliContractSpec badSpec = spec;
	badSpec.verifyNegativeErrorPaths = false;
	CliSubcommandProbe badJsonProbe{};
	badJsonProbe.caseName = "cli.bad_json";
	badJsonProbe.args = { "bad-json" };
	badJsonProbe.expectedExitCode = 0;
	badJsonProbe.expectStrictJson = true;
	badSpec.probes = { badJsonProbe };
	const TestSuiteReport badRep = ContractSuiteLibrary::runCliContractSuite( badSpec );
	expect( !badRep.allPassed() && badRep.failedCount == 1u,
			"CLI strict JSON check must reject malformed JSON output" );
}

// ============================================================================
// Test 6: OrraTestRunner Scheduling, Filtering, Deterministic Reporting,
//         JUnit XML Emission, and Strict JSON Report Round-Trip
// ============================================================================

void testOrchestratorSchedulingFilteringAndReports( const std::string& selfExe ) {
	using namespace engine::testing;

	OrraTestRunnerConfig cfg{};
	cfg.maxParallelSharedWorkers = 3u;
	cfg.deterministicSeed = 4242u;
	cfg.defaultTimeoutMs = 5000u;

	OrraTestRunner runner( cfg );

	std::atomic<int> activeShared{ 0 };
	std::atomic<int> peakShared{ 0 };
	std::atomic<int> activeExclusive{ 0 };
	std::atomic<bool> exclusivityViolated{ false };

	for ( int i = 0; i < 6; ++i ) {
		runner.addInlineTest(
			"shared_" + std::to_string( i ), "Scheduling",
			[&]( InlineCheckContext& ctx ) {
				const int cur = activeShared.fetch_add( 1, std::memory_order_acq_rel ) + 1;
				int prevPeak = peakShared.load( std::memory_order_relaxed );
				while ( cur > prevPeak && !peakShared.compare_exchange_weak( prevPeak, cur ) ) {
				}
				if ( activeExclusive.load( std::memory_order_acquire ) != 0 )
					exclusivityViolated.store( true, std::memory_order_release );
				std::this_thread::sleep_for( std::chrono::milliseconds( 15 ) );
				if ( activeExclusive.load( std::memory_order_acquire ) != 0 )
					exclusivityViolated.store( true, std::memory_order_release );
				activeShared.fetch_sub( 1, std::memory_order_acq_rel );
				ctx.note( "shared ok" );
			},
			TestExecutionClass::SharedCpuOnly );
	}

	for ( int i = 0; i < 3; ++i ) {
		runner.addInlineTest(
			"exclusive_" + std::to_string( i ), "Scheduling",
			[&]( InlineCheckContext& ctx ) {
				const int curEx = activeExclusive.fetch_add( 1, std::memory_order_acq_rel ) + 1;
				if ( curEx != 1 || activeShared.load( std::memory_order_acquire ) != 0 )
					exclusivityViolated.store( true, std::memory_order_release );
				std::this_thread::sleep_for( std::chrono::milliseconds( 10 ) );
				if ( activeExclusive.load( std::memory_order_acquire ) != 1 ||
					 activeShared.load( std::memory_order_acquire ) != 0 )
					exclusivityViolated.store( true, std::memory_order_release );
				activeExclusive.fetch_sub( 1, std::memory_order_acq_rel );
				ctx.note( "exclusive ok" );
			},
			TestExecutionClass::ExclusiveGpuOrBuild );
	}

	// Native binary test + skipped test + deterministic failing test with XML special characters.
	runner.addNativeBinaryTest( "native_echo", "Native", { selfExe, "--child-echo" },
								TestExecutionClass::SharedCpuOnly, 5000u );
	runner.addInlineTest(
		"skipped_case", "Diagnostics", []( InlineCheckContext& ctx ) { ctx.skip( "intentionally skipped" ); },
		TestExecutionClass::SharedCpuOnly );
	runner.addInlineTest(
		"deterministic_failure", "Diagnostics",
		[]( InlineCheckContext& ctx ) {
			ctx.expect( false, "expected a < b && \"quoted\" & 'single' > 0" );
		},
		TestExecutionClass::SharedCpuOnly );

	// 1. Full run: verify scheduling guarantees + deterministic order + failure & skip counts.
	const TestSuiteReport full = runner.runAll( {}, "OrraMasterSuite" );
	expect( !exclusivityViolated.load( std::memory_order_acquire ),
			"ExclusiveGpuOrBuild overlapped with another test!" );
	expect( peakShared.load( std::memory_order_acquire ) <= static_cast<int>( cfg.maxParallelSharedWorkers ),
			"SharedCpuOnly exceeded maxParallelSharedWorkers" );
	expect( full.totalCount == 12u, "expected 12 total results, got " + std::to_string( full.totalCount ) );
	expect( full.passedCount == 10u, "expected 10 passed, got " + std::to_string( full.passedCount ) );
	expect( full.skippedCount == 1u, "expected 1 skipped, got " + std::to_string( full.skippedCount ) );
	expect( full.failedCount == 1u, "expected 1 failed, got " + std::to_string( full.failedCount ) );
	expect( !full.allPassed(), "allPassed() must be false when a failure occurred" );
	expect( full.deterministicSeed == 4242u, "deterministicSeed mismatch" );

	// Deterministic registration order preserved even across parallel shared workers.
	expect( full.results[0].name == "shared_0" && full.results[5].name == "shared_5" &&
				full.results[6].name == "exclusive_0" && full.results[9].name == "native_echo" &&
				full.results[11].name == "deterministic_failure",
			"result ordering was not deterministic" );

	// 2. Regex filtering (`includeRegex` + `excludeRegex` + `recordFilteredAsSkipped`).
	RunFilter filter{};
	filter.includeRegex = "Scheduling::shared_[0-2]|Diagnostics::deterministic";
	filter.excludeRegex = "deterministic";
	filter.recordFilteredAsSkipped = true;
	const TestSuiteReport filtered = runner.runAll( filter, "FilteredSuite" );
	expect( filtered.passedCount == 3u && filtered.failedCount == 0u && filtered.skippedCount == 9u,
			"regex filtering counts mismatch: passed=" + std::to_string( filtered.passedCount ) +
				" skipped=" + std::to_string( filtered.skippedCount ) );

	// 3. Valid JUnit XML emission + XML entity escaping.
	const std::string xml = full.toJunitXml();
	expect( xml.find( "<?xml version=\"1.0\" encoding=\"UTF-8\"?>" ) == 0u, "missing XML header" );
	expect( xml.find( "<testsuites name=\"OrraMasterSuite\" tests=\"12\" failures=\"1\" errors=\"0\" skipped=\"1\"" ) !=
				std::string::npos,
			"JUnit testsuites summary attributes mismatch" );
	expect( xml.find( "<skipped message=\"intentionally skipped\"/>" ) != std::string::npos,
			"JUnit missing <skipped> element" );
	expect( xml.find( "expected a &lt; b &amp;&amp; &quot;quoted&quot; &amp; &apos;single&apos; &gt; 0" ) !=
				std::string::npos,
			"JUnit XML entity escaping failed" );

	// 4. Strict RFC 8259 JSON report round-trip via `engine::core::parseConfigJson`.
	const std::string jsonStr = full.toJson();
	const auto parsedJson = engine::core::parseConfigJson( jsonStr, "<report.json>" );
	expect( static_cast<bool>( parsedJson ),
			"TestSuiteReport::toJson() failed strict RFC 8259 parse: " +
				( parsedJson ? std::string{} : parsedJson.error().format() ) );
	const auto& obj = parsedJson.value().asObject();
	expect( obj.find( "schema_version" )->asInt() == 1, "JSON report schema_version mismatch" );
	expect( obj.find( "ok" )->asBool() == false, "JSON report ok must be false" );
	expect( obj.find( "deterministic_seed" )->asInt() == 4242, "JSON report deterministic_seed mismatch" );
	expect( obj.find( "total" )->asInt() == 12 && obj.find( "passed" )->asInt() == 10 &&
				obj.find( "failed" )->asInt() == 1 && obj.find( "skipped" )->asInt() == 1 &&
				obj.find( "timed_out" )->asInt() == 0 && obj.find( "crashed" )->asInt() == 0,
			"JSON report counters mismatch" );
	expect( obj.find( "results" )->asArray().size() == 12u, "JSON report results array size mismatch" );

	// 5. Console summary + disk writeReports round-trip.
	const std::string console = full.formatConsoleSummary();
	expect( console.find( "OrraMasterSuite" ) != std::string::npos &&
				console.find( "10 passed, 1 failed, 1 skipped" ) != std::string::npos,
			"console summary missing expected counts" );

	TempDirGuard outDir( "ut_rep" );
	std::string writeErr;
	expect( full.writeReports( outDir.dir, "master", true, true, &writeErr ),
			"writeReports failed: " + writeErr );
	expect( std::filesystem::is_regular_file( outDir.dir / "master.junit.xml" ), "missing written JUnit XML file" );
	const auto diskJson = engine::core::parseConfigFile( outDir.dir / "master.report.json" );
	expect( static_cast<bool>( diskJson ), "written JSON report failed strict parse" );
}

} // namespace

int main( int argc, char** argv ) {
	if ( argc >= 2 ) {
		const std::string_view mode( argv[1] );
		if ( mode == "--child-echo" )
			return runChildEchoMode( argc, argv );
		if ( mode == "--child-sleep" )
			return runChildSleepMode( argc, argv );
		if ( mode == "--child-ignore-sigterm" )
			return runChildIgnoreSigtermMode();
		if ( mode == "--mock-mcp-server" )
			return runMockMcpServerMode( argc, argv );
		if ( mode == "--mock-cli" )
			return runMockCliMode( argc, argv );
	}

	try {
		const std::string selfExe = resolveSelfExecutablePath( argc > 0 ? argv[0] : nullptr );
		testConfigMirrorAndValidation();
		testSubprocessHarness( selfExe );
		testStdioJsonRpcAndMcpContract( selfExe );
		testUnixSocketJsonRpcAndContracts();
		testCliContractSuite( selfExe );
		testOrchestratorSchedulingFilteringAndReports( selfExe );
		std::printf( "OrraTestRunnerNativeTest: ALL PASSED\n" );
		return 0;
	} catch ( const std::exception& ex ) {
		std::fprintf( stderr, "OrraTestRunnerNativeTest FAILED: %s\n", ex.what() );
		return 1;
	}
}
