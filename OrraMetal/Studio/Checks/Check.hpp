#pragma once

// Studio's own checks, native: the bindings program, the stage host and the MCP server, each worked the way Studio
// works it, case by case, on the engine's test runner. They take the place of bind-check.py, stage-check.py and
// mcp-check.py, which went with the native cut. What each of those asserted, these assert, with the same numbers.
//
//   Tools/orra test run --binary Saved/OrraMetal/Studio/studio-checks       all three, through the native runner
//   Saved/OrraMetal/Studio/studio-checks [bind|stage|mcp] [--program PATH] [--junit FILE]
//
// Run from the repository's root, as every helper is.

#include "Engine/Remote/Json.hpp"
#include "Engine/Testing/OrraTestRunner.hpp"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace orra::studio::checks {

using engine::remote::Json;
using engine::testing::InlineCheckContext;
using engine::testing::JsonRpcResponse;
using engine::testing::TestCaseOutcome;
using engine::testing::TestCaseResult;
using engine::testing::TestSuiteReport;

// The repository's root, which every helper is started in, and the program a suite works.
struct Where {
	std::filesystem::path root;
	std::filesystem::path program;
};

// One case: its name, and what it checks, given a context that collects each failure. A case that throws fails and
// says what was thrown. What the case notes is kept with its result.
template <class Check> [[nodiscard]] TestCaseResult runCase( std::string name, std::string suite, Check&& check ) {
	TestCaseResult result{};
	result.name = std::move( name );
	result.suite = std::move( suite );
	InlineCheckContext context{};
	const auto began = std::chrono::steady_clock::now();
	try {
		check( context );
	} catch ( const std::exception& thrown ) {
		context.fail( std::string( "threw: " ) + thrown.what() );
	} catch ( ... ) {
		context.fail( "threw something that is no exception" );
	}
	result.durationMs = std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - began ).count();
	result.stdoutTail = context.logOut.str();
	result.assertionFailures = std::move( context.failures );
	if ( context.skipped ) {
		result.outcome = TestCaseOutcome::Skipped;
		if ( !context.skipReason.empty() )
			result.assertionFailures.push_back( context.skipReason );
	} else {
		result.outcome = result.assertionFailures.empty() ? TestCaseOutcome::Passed : TestCaseOutcome::Failed;
		result.exitCode = result.assertionFailures.empty() ? 0 : 1;
	}
	return result;
}

// What a call answered, as the JSON Studio reads everywhere else: its result, or nothing when it failed.
[[nodiscard]] inline Json resultOf( const JsonRpcResponse& response ) {
	if ( !response.ok() )
		return {};
	auto parsed = Json::parse( response.rawJson );
	if ( !parsed )
		return {};
	return parsed.value().at( "result" );
}

// Why a call failed, in one line.
[[nodiscard]] inline std::string whyNot( const JsonRpcResponse& response ) {
	if ( !response.transportError.empty() )
		return response.transportError;
	return "error " + std::to_string( response.errorCode ) + ": " + response.errorMessage;
}

// Whether two numbers agree to a tolerance.
[[nodiscard]] inline bool near( double value, double wanted, double tolerance ) {
	return std::isfinite( value ) && std::abs( value - wanted ) <= tolerance;
}

// One of Studio's helpers, started in the repository's root on a socket of its own, as Studio starts it, and ended
// with the suite.
class Helper {
public:
	Helper() = default;
	Helper( const Helper& ) = delete;
	Helper& operator=( const Helper& ) = delete;
	~Helper() { client_.close(); }

	[[nodiscard]] bool start( const Where& where, std::vector<std::pair<std::string, std::string>> environment = {},
							  std::string* why = nullptr ) {
		engine::testing::SubprocessOptions options{};
		options.workingDir = where.root;
		options.envOverrides = std::move( environment );
		options.passJobFd = false;
		options.gracefulShutdownMs = 1500u;
		return client_.startServer( where.program, {}, options, 30000u, 20u, 64u << 20, why );
	}

	// What the program has written to its error stream, which says why it stopped when it did.
	[[nodiscard]] std::string said( size_t most = 600 ) const {
		const std::string& all = client_.serverStderr();
		return all.size() > most ? all.substr( all.size() - most ) : all;
	}

	[[nodiscard]] JsonRpcResponse hello( std::string_view name = "studio-checks" ) {
		return client_.hello( name, "test", "1", 10000u );
	}

	// A call, and what it answered. Most of what a helper does takes well under a second; a whole performance
	// can take a while.
	[[nodiscard]] JsonRpcResponse call( std::string_view method, std::string_view params = "{}",
										uint32_t timeoutMs = 180000u ) {
		return client_.call( method, params, timeoutMs );
	}

	// The same, as JSON, failing the case with what went wrong when there is no answer.
	[[nodiscard]] Json ask( InlineCheckContext& context, std::string_view method, const Json& params = Json::object(),
							uint32_t timeoutMs = 180000u ) {
		const JsonRpcResponse response = call( method, params.text(), timeoutMs );
		if ( !response.ok() ) {
			context.fail( std::string( method ) + ": " + whyNot( response ) );
			return {};
		}
		return resultOf( response );
	}

private:
	engine::testing::UnixSocketJsonRpcClient client_{};
};

// The suites are each in a header of their own: BindChecks.hpp, StageChecks.hpp and McpChecks.hpp, each defining
// `inline TestSuiteReport <name>Suite( const Where& )` that runs its cases against the program given.

} // namespace orra::studio::checks
