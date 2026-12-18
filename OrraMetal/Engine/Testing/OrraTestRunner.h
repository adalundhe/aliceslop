#pragma once

#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <limits>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::testing {

// ============================================================================
// Execution Classification & Outcomes
// ============================================================================

enum class TestExecutionClass : uint8_t {
	ExclusiveGpuOrBuild,
	SharedCpuOnly,
};

[[nodiscard]] constexpr std::string_view testExecutionClassName( TestExecutionClass execClass ) noexcept {
	switch ( execClass ) {
		case TestExecutionClass::ExclusiveGpuOrBuild:
			return "exclusive";
		case TestExecutionClass::SharedCpuOnly:
			return "shared";
	}
	return "unknown";
}

[[nodiscard]] constexpr std::optional<TestExecutionClass>
parseTestExecutionClass( std::string_view text ) noexcept {
	if ( text == "exclusive" || text == "ExclusiveGpuOrBuild" )
		return TestExecutionClass::ExclusiveGpuOrBuild;
	if ( text == "shared" || text == "SharedCpuOnly" )
		return TestExecutionClass::SharedCpuOnly;
	return std::nullopt;
}

enum class TestCaseOutcome : uint8_t {
	Passed,
	Failed,
	Skipped,
	TimedOut,
	Crashed,
};

[[nodiscard]] constexpr std::string_view testCaseOutcomeName( TestCaseOutcome outcome ) noexcept {
	switch ( outcome ) {
		case TestCaseOutcome::Passed:
			return "passed";
		case TestCaseOutcome::Failed:
			return "failed";
		case TestCaseOutcome::Skipped:
			return "skipped";
		case TestCaseOutcome::TimedOut:
			return "timed_out";
		case TestCaseOutcome::Crashed:
			return "crashed";
	}
	return "unknown";
}

enum class JsonRpcFraming : uint8_t {
	NewlineDelimited,
	ContentLength,
};

enum class TestCaseKind : uint8_t {
	NativeBinary,
	InlineCallback,
};

// ============================================================================
// Pure RFC 8259 JSON & XML 1.0 Serialization Helpers (Zero External Deps)
// ============================================================================

namespace runner_detail {

[[nodiscard]] inline std::string escapeJsonString( std::string_view input ) {
	std::string out;
	out.reserve( input.size() + 8u );
	static constexpr char kHex[] = "0123456789abcdef";
	for ( const char ch : input ) {
		const unsigned char uch = static_cast<unsigned char>( ch );
		switch ( ch ) {
			case '"':
				out.append( "\\\"" );
				break;
			case '\\':
				out.append( "\\\\" );
				break;
			case '\b':
				out.append( "\\b" );
				break;
			case '\f':
				out.append( "\\f" );
				break;
			case '\n':
				out.append( "\\n" );
				break;
			case '\r':
				out.append( "\\r" );
				break;
			case '\t':
				out.append( "\\t" );
				break;
			default:
				if ( uch < 0x20u ) {
					out.append( "\\u00" );
					out.push_back( kHex[( uch >> 4u ) & 0x0Fu] );
					out.push_back( kHex[uch & 0x0Fu] );
				} else {
					out.push_back( ch );
				}
				break;
		}
	}
	return out;
}

[[nodiscard]] inline std::string quoteJsonString( std::string_view input ) {
	std::string out;
	out.reserve( input.size() + 10u );
	out.push_back( '"' );
	out.append( escapeJsonString( input ) );
	out.push_back( '"' );
	return out;
}

[[nodiscard]] inline std::string formatJsonDouble( double value ) {
	if ( !std::isfinite( value ) )
		return "null";
	if ( value == 0.0 )
		return "0";
	std::array<char, 64> buf{};
	const auto [end, ec] =
		std::to_chars( buf.data(), buf.data() + buf.size(), value, std::chars_format::general );
	if ( ec == std::errc{} )
		return std::string( buf.data(), static_cast<size_t>( end - buf.data() ) );
	std::ostringstream oss;
	oss.imbue( std::locale::classic() );
	oss << std::setprecision( 15 ) << value;
	return oss.str();
}

[[nodiscard]] inline std::string escapeXmlText( std::string_view input ) {
	std::string out;
	out.reserve( input.size() + 16u );
	for ( const char ch : input ) {
		const unsigned char uch = static_cast<unsigned char>( ch );
		switch ( ch ) {
			case '&':
				out.append( "&amp;" );
				break;
			case '<':
				out.append( "&lt;" );
				break;
			case '>':
				out.append( "&gt;" );
				break;
			case '"':
				out.append( "&quot;" );
				break;
			case '\'':
				out.append( "&apos;" );
				break;
			default:
				if ( uch < 0x20u && ch != '\t' && ch != '\n' && ch != '\r' )
					out.push_back( '?' );
				else
					out.push_back( ch );
				break;
		}
	}
	return out;
}

[[nodiscard]] inline std::string tailExcerpt( std::string_view text, size_t maxBytes ) {
	if ( maxBytes == 0u || text.size() <= maxBytes )
		return std::string( text );
	return std::string( text.substr( text.size() - maxBytes ) );
}

inline void appendSerializedConfigValue( const engine::core::ConfigValue& val, std::string& out ) {
	switch ( val.kind() ) {
		case engine::core::ConfigValueKind::Null:
			out.append( "null" );
			return;
		case engine::core::ConfigValueKind::Bool:
			out.append( val.asBool() ? "true" : "false" );
			return;
		case engine::core::ConfigValueKind::Int:
			out.append( std::to_string( val.asInt() ) );
			return;
		case engine::core::ConfigValueKind::Double:
			out.append( formatJsonDouble( val.asNumber() ) );
			return;
		case engine::core::ConfigValueKind::String:
			out.push_back( '"' );
			out.append( escapeJsonString( val.asString() ) );
			out.push_back( '"' );
			return;
		case engine::core::ConfigValueKind::Array: {
			const auto& arr = val.asArray();
			out.push_back( '[' );
			for ( size_t i = 0u; i < arr.size(); ++i ) {
				if ( i > 0u )
					out.push_back( ',' );
				appendSerializedConfigValue( arr[i], out );
			}
			out.push_back( ']' );
			return;
		}
		case engine::core::ConfigValueKind::Object: {
			const auto& obj = val.asObject();
			out.push_back( '{' );
			for ( size_t i = 0u; i < obj.size(); ++i ) {
				if ( i > 0u )
					out.push_back( ',' );
				const auto& m = obj.memberAt( i );
				out.push_back( '"' );
				out.append( escapeJsonString( m.key ) );
				out.append( "\":" );
				appendSerializedConfigValue( m.value, out );
			}
			out.push_back( '}' );
			return;
		}
	}
}

[[nodiscard]] inline std::string serializeConfigValue( const engine::core::ConfigValue& val ) {
	std::string out;
	appendSerializedConfigValue( val, out );
	return out;
}

[[nodiscard]] inline bool configValuesEqual( const engine::core::ConfigValue& a,
											 const engine::core::ConfigValue& b ) noexcept {
	if ( a.isNumber() && b.isNumber() ) {
		if ( a.isInt() && b.isInt() )
			return a.asInt() == b.asInt();
		return a.asNumber() == b.asNumber();
	}
	if ( a.kind() != b.kind() )
		return false;
	switch ( a.kind() ) {
		case engine::core::ConfigValueKind::Null:
			return true;
		case engine::core::ConfigValueKind::Bool:
			return a.asBool() == b.asBool();
		case engine::core::ConfigValueKind::Int:
			return a.asInt() == b.asInt();
		case engine::core::ConfigValueKind::Double:
			return a.asNumber() == b.asNumber();
		case engine::core::ConfigValueKind::String:
			return a.asString() == b.asString();
		case engine::core::ConfigValueKind::Array: {
			const auto& aa = a.asArray();
			const auto& bb = b.asArray();
			if ( aa.size() != bb.size() )
				return false;
			for ( size_t i = 0u; i < aa.size(); ++i ) {
				if ( !configValuesEqual( aa[i], bb[i] ) )
					return false;
			}
			return true;
		}
		case engine::core::ConfigValueKind::Object: {
			const auto& oa = a.asObject();
			const auto& ob = b.asObject();
			if ( oa.size() != ob.size() )
				return false;
			for ( size_t i = 0u; i < oa.size(); ++i ) {
				const auto& m = oa.memberAt( i );
				const engine::core::ConfigValue* other = ob.find( m.key );
				if ( other == nullptr || !configValuesEqual( m.value, *other ) )
					return false;
			}
			return true;
		}
	}
	return false;
}

} // namespace runner_detail

// ============================================================================
// Contract Specification Structs (100% Engine-Generic & Configurable)
// ============================================================================

struct McpToolProbe {
	std::string toolName{};
	std::string argumentsJson{ "{}" };
	bool expectError = false;
	bool requireStructuredContent = true;
	std::vector<std::string> expectedTextSubstrings{};
};

struct McpContractSpec {
	std::string suiteName{ "McpContract" };
	std::filesystem::path binaryPath{ "Saved/OrraMetal/Studio/orra-mcp" };
	std::vector<std::string> extraArgs{};
	std::filesystem::path workingDir{};
	JsonRpcFraming framing = JsonRpcFraming::NewlineDelimited;
	std::string modernProtocolVersion{ "2026-07-28" };
	std::string legacyProtocolVersion{ "2025-11-25" };
	std::string expectedServerName{ "orra" };
	std::string expectedServerVersion{};
	std::string clientName{ "orra-test-runner" };
	std::string clientVersion{ "1.0" };
	uint32_t handshakeTimeoutMs = 10000u;
	uint32_t callTimeoutMs = 30000u;
	uint32_t gracefulShutdownMs = 1500u;
	uint32_t maxFrameBytes = 16777216u;
	bool useLegacyInitialize = false;
	bool verifyLegacyHandshake = true;
	bool verifyModernDiscover = true;
	bool verifyErrorCodes = true;
	bool verifyPrompts = true;
	bool verifyResources = true;
	bool verifyCompletions = true;
	bool requireStructuredContent = true;
	bool requireZeroStrayStderr = true;
	size_t minToolCount = 1u;
	size_t minPromptCount = 0u;
	size_t minResourceCount = 0u;
	std::vector<std::string> requiredTools{};
	std::vector<std::string> requiredPrompts{};
	std::vector<std::string> requiredResources{};
	std::vector<McpToolProbe> toolProbes{};
	std::string completionResourceUriTemplate{};
	std::string completionArgumentName{ "module" };
	std::string completionArgumentPrefix{};
	std::string completionPromptName{};
	std::string completionPromptArgName{};
	std::string completionPromptArgPrefix{};
};

struct UnixRpcProbe {
	std::string caseName{};
	std::string method{};
	std::string paramsJson{ "{}" };
	bool expectError = false;
	std::optional<int64_t> expectedErrorCode{};
	std::vector<std::string> requiredResultKeys{};
	std::string expectedErrorSubstring{};
};

struct UnixRpcContractSpec {
	std::string suiteName{ "UnixRpcContract" };
	std::filesystem::path binaryPath{};
	std::vector<std::string> extraArgs{};
	std::filesystem::path workingDir{};
	std::filesystem::path existingSocketPath{};
	std::vector<std::pair<std::string, std::string>> envOverrides{};
	std::string clientName{ "orra-test-runner" };
	std::string clientKind{ "test" };
	std::string clientVersion{ "1" };
	std::string expectedServerTag{};
	std::string quitMethod{};
	uint32_t readyTimeoutMs = 10000u;
	uint32_t pollIntervalMs = 20u;
	uint32_t callTimeoutMs = 30000u;
	uint32_t gracefulShutdownMs = 1500u;
	uint32_t maxFrameBytes = 16777216u;
	size_t minCatalogCount = 1u;
	size_t minParamCount = 0u;
	std::vector<std::string> requiredCatalogNames{};
	bool verifyInvalidParamError = true;
	int64_t expectedInvalidParamCode = -32602;
	std::string invalidParamMethod{};
	std::string invalidParamJson{ R"({"__orra_invalid_param__":true})" };
	bool verifyDeterminism = true;
	bool verifyWcagSafetyGate = true;
	double wcagFlashHzThreshold = 3.0;
	uint32_t maxSingleRunMs = 3500u;
	std::filesystem::path optionalStageDocumentPath{};
	std::vector<UnixRpcProbe> customProbes{};
};

struct CliSubcommandProbe {
	std::string caseName{};
	std::vector<std::string> args{};
	int expectedExitCode = 0;
	bool expectStrictJson = true;
	std::optional<bool> expectedOkField{};
	bool requireDiagnosticsSchema = false;
	std::vector<std::string> requiredJsonKeys{};
	std::vector<std::string> expectedStdoutSubstrings{};
	std::vector<std::string> expectedStderrSubstrings{};
	uint32_t maxLatencyMs = 0u;
};

struct CliContractSpec {
	std::string suiteName{ "CliContract" };
	std::filesystem::path executablePath{ "Tools/orra" };
	std::vector<std::string> commandPrefix{};
	std::filesystem::path workingDir{};
	uint32_t defaultTimeoutMs = 15000u;
	uint32_t gracefulShutdownMs = 1500u;
	uint32_t maxSubcommandLatencyMs = 15000u;
	bool verifyStrictJson = true;
	bool verifyNegativeErrorPaths = true;
	std::vector<CliSubcommandProbe> probes{};
};

// ============================================================================
// Mirrored Config Schema (`Engine/Config/Testing/orra_test_runner_config.json`)
// ============================================================================

struct McpContractDefaults {
	std::string binaryPath{ "Saved/OrraMetal/Studio/orra-mcp" };
	std::string modernProtocolVersion{ "2026-07-28" };
	std::string legacyProtocolVersion{ "2025-11-25" };
	std::string expectedServerName{ "orra" };
	uint32_t minStaticToolCount = 13u;
	uint32_t minPromptCount = 4u;
	uint32_t minResourceCount = 1u;
	bool requireStructuredContent = true;
	bool requireZeroStrayStderr = true;
	bool verifyLegacyHandshake = true;
	bool verifyErrorCodes = true;
};

struct BenchContractDefaults {
	std::string binaryPath{ "Saved/OrraMetal/Studio/orra-bench" };
	std::string expectedServerTag{ "Bench" };
	uint32_t minLabCount = 8u;
	bool verifyInvalidParamCode = true;
	int32_t invalidParamErrorCode = -32602;
};

struct StageContractDefaults {
	std::string binaryPath{ "Saved/OrraMetal/Studio/orra-stage" };
	std::string expectedServerTag{ "Stage" };
	uint32_t minKindCount = 10u;
	uint32_t minShowParamCount = 20u;
	bool verifyDeterminism = true;
	bool verifyWcagSafetyGate = true;
	double wcagFlashHzThreshold = 3.0;
};

struct BindContractDefaults {
	std::string binaryPath{ "Saved/OrraMetal/Studio/orra-bind" };
	uint32_t minBindingCount = 1u;
	uint32_t maxSingleRunMs = 3500u;
	bool verifyDeterminism = true;
};

struct CliContractDefaults {
	std::string executablePath{ "Tools/orra" };
	uint32_t maxSubcommandLatencyMs = 15000u;
	bool verifyStrictJson = true;
	bool verifyNegativeErrorPaths = true;
};

struct OrraTestRunnerConfig {
	uint32_t schemaVersion = 1u;
	TestExecutionClass defaultExecutionClass = TestExecutionClass::SharedCpuOnly;
	uint32_t defaultTimeoutMs = 30000u;
	uint32_t gracefulShutdownMs = 1500u;
	uint32_t maxParallelSharedWorkers = 4u;
	uint32_t maxStdoutCaptureBytes = 262144u;
	uint32_t maxStderrCaptureBytes = 262144u;
	uint32_t tailExcerptBytes = 8192u;
	bool stripJobFdByDefault = true;
	std::string reportOutputDir{ "Saved/OrraMetal/TestReports" };
	bool emitJunitXml = true;
	bool emitJsonReport = true;
	uint32_t deterministicSeed = 1337u;
	uint32_t jsonRpcHandshakeTimeoutMs = 10000u;
	uint32_t jsonRpcCallTimeoutMs = 30000u;
	uint32_t unixSocketPollIntervalMs = 20u;
	uint32_t unixSocketReadyTimeoutMs = 10000u;
	uint32_t maxJsonRpcFrameBytes = 16777216u;
	McpContractDefaults mcpContract{};
	BenchContractDefaults benchContract{};
	StageContractDefaults stageContract{};
	BindContractDefaults bindContract{};
	CliContractDefaults cliContract{};

	[[nodiscard]] static engine::core::ConfigResult<OrraTestRunnerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader reader( obj, filePath );
		OrraTestRunnerConfig cfg{};
		cfg.schemaVersion = reader.requireSchemaVersion( 1u );
		const std::string execClassStr = reader.requireString( "default_execution_class" );
		if ( reader.ok() ) {
			const auto parsedClass = parseTestExecutionClass( execClassStr );
			if ( !parsedClass.has_value() ) {
				reader.fail( engine::core::ConfigErrorCode::RangeViolation, "default_execution_class",
							 "expected 'shared' or 'exclusive', got '" + execClassStr + "'" );
			} else {
				cfg.defaultExecutionClass = *parsedClass;
			}
		}
		cfg.defaultTimeoutMs = reader.requireUint( "default_timeout_ms", 100u, 3600000u );
		cfg.gracefulShutdownMs = reader.requireUint( "graceful_shutdown_ms", 20u, 60000u );
		cfg.maxParallelSharedWorkers = reader.requireUint( "max_parallel_shared_workers", 1u, 64u );
		cfg.maxStdoutCaptureBytes = reader.requireUint( "max_stdout_capture_bytes", 1024u, 67108864u );
		cfg.maxStderrCaptureBytes = reader.requireUint( "max_stderr_capture_bytes", 1024u, 67108864u );
		cfg.tailExcerptBytes = reader.requireUint( "tail_excerpt_bytes", 256u, 1048576u );
		cfg.stripJobFdByDefault = reader.requireBool( "strip_job_fd_by_default" );
		cfg.reportOutputDir = reader.requireString( "report_output_dir" );
		cfg.emitJunitXml = reader.requireBool( "emit_junit_xml" );
		cfg.emitJsonReport = reader.requireBool( "emit_json_report" );
		cfg.deterministicSeed = reader.requireUint( "deterministic_seed", 1u, 4294967295u );
		cfg.jsonRpcHandshakeTimeoutMs = reader.requireUint( "json_rpc_handshake_timeout_ms", 100u, 120000u );
		cfg.jsonRpcCallTimeoutMs = reader.requireUint( "json_rpc_call_timeout_ms", 100u, 600000u );
		cfg.unixSocketPollIntervalMs = reader.requireUint( "unix_socket_poll_interval_ms", 1u, 5000u );
		cfg.unixSocketReadyTimeoutMs = reader.requireUint( "unix_socket_ready_timeout_ms", 100u, 120000u );
		cfg.maxJsonRpcFrameBytes = reader.requireUint( "max_json_rpc_frame_bytes", 4096u, 134217728u );

		reader.requireObject( "mcp_contract", [&]( engine::core::ConfigReader& sub ) {
			cfg.mcpContract.binaryPath = sub.requireString( "binary_path" );
			cfg.mcpContract.modernProtocolVersion = sub.requireString( "modern_protocol_version" );
			cfg.mcpContract.legacyProtocolVersion = sub.requireString( "legacy_protocol_version" );
			cfg.mcpContract.expectedServerName = sub.requireString( "expected_server_name" );
			cfg.mcpContract.minStaticToolCount = sub.requireUint( "min_static_tool_count", 0u, 4096u );
			cfg.mcpContract.minPromptCount = sub.requireUint( "min_prompt_count", 0u, 4096u );
			cfg.mcpContract.minResourceCount = sub.requireUint( "min_resource_count", 0u, 4096u );
			cfg.mcpContract.requireStructuredContent = sub.requireBool( "require_structured_content" );
			cfg.mcpContract.requireZeroStrayStderr = sub.requireBool( "require_zero_stray_stderr" );
			cfg.mcpContract.verifyLegacyHandshake = sub.requireBool( "verify_legacy_handshake" );
			cfg.mcpContract.verifyErrorCodes = sub.requireBool( "verify_error_codes" );
		} );

		reader.requireObject( "bench_contract", [&]( engine::core::ConfigReader& sub ) {
			cfg.benchContract.binaryPath = sub.requireString( "binary_path" );
			cfg.benchContract.expectedServerTag = sub.requireString( "expected_server_tag", true );
			cfg.benchContract.minLabCount = sub.requireUint( "min_lab_count", 0u, 4096u );
			cfg.benchContract.verifyInvalidParamCode = sub.requireBool( "verify_invalid_param_code" );
			cfg.benchContract.invalidParamErrorCode = sub.requireInt( "invalid_param_error_code", -32768, -32000 );
		} );

		reader.requireObject( "stage_contract", [&]( engine::core::ConfigReader& sub ) {
			cfg.stageContract.binaryPath = sub.requireString( "binary_path" );
			cfg.stageContract.expectedServerTag = sub.requireString( "expected_server_tag", true );
			cfg.stageContract.minKindCount = sub.requireUint( "min_kind_count", 0u, 4096u );
			cfg.stageContract.minShowParamCount = sub.requireUint( "min_show_param_count", 0u, 65536u );
			cfg.stageContract.verifyDeterminism = sub.requireBool( "verify_determinism" );
			cfg.stageContract.verifyWcagSafetyGate = sub.requireBool( "verify_wcag_safety_gate" );
			cfg.stageContract.wcagFlashHzThreshold = sub.requireDouble( "wcag_flash_hz_threshold", 0.5, 60.0 );
		} );

		reader.requireObject( "bind_contract", [&]( engine::core::ConfigReader& sub ) {
			cfg.bindContract.binaryPath = sub.requireString( "binary_path" );
			cfg.bindContract.minBindingCount = sub.requireUint( "min_binding_count", 0u, 65536u );
			cfg.bindContract.maxSingleRunMs = sub.requireUint( "max_single_run_ms", 50u, 120000u );
			cfg.bindContract.verifyDeterminism = sub.requireBool( "verify_determinism" );
		} );

		reader.requireObject( "cli_contract", [&]( engine::core::ConfigReader& sub ) {
			cfg.cliContract.executablePath = sub.requireString( "executable_path" );
			cfg.cliContract.maxSubcommandLatencyMs = sub.requireUint( "max_subcommand_latency_ms", 100u, 300000u );
			cfg.cliContract.verifyStrictJson = sub.requireBool( "verify_strict_json" );
			cfg.cliContract.verifyNegativeErrorPaths = sub.requireBool( "verify_negative_error_paths" );
		} );

		if ( auto status = reader.finishStrict(); !status )
			return engine::core::configErr<OrraTestRunnerConfig>( std::move( status ).error() );
		return engine::core::configOk<OrraTestRunnerConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OrraTestRunnerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OrraTestRunnerConfig>( "Testing/OrraTestRunner" );
	}

	[[nodiscard]] static engine::core::ConfigResult<OrraTestRunnerConfig>
	loadFromFile( const std::filesystem::path& filePath ) {
		auto doc = engine::core::parseConfigFile( filePath );
		if ( !doc )
			return engine::core::configErr<OrraTestRunnerConfig>( std::move( doc ).error() );
		if ( !doc.value().isObject() ) {
			return engine::core::configErr<OrraTestRunnerConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::TypeMismatch,
				filePath.string(),
				{},
				doc.value().line(),
				doc.value().column(),
				"test runner config root JSON value must be an object",
			} );
		}
		return fromConfig( doc.value().asObject(), filePath.string() );
	}

	[[nodiscard]] McpContractSpec makeMcpContractSpec() const {
		McpContractSpec spec{};
		spec.binaryPath = mcpContract.binaryPath;
		spec.modernProtocolVersion = mcpContract.modernProtocolVersion;
		spec.legacyProtocolVersion = mcpContract.legacyProtocolVersion;
		spec.expectedServerName = mcpContract.expectedServerName;
		spec.handshakeTimeoutMs = jsonRpcHandshakeTimeoutMs;
		spec.callTimeoutMs = jsonRpcCallTimeoutMs;
		spec.gracefulShutdownMs = gracefulShutdownMs;
		spec.maxFrameBytes = maxJsonRpcFrameBytes;
		spec.minToolCount = mcpContract.minStaticToolCount;
		spec.minPromptCount = mcpContract.minPromptCount;
		spec.minResourceCount = mcpContract.minResourceCount;
		spec.requireStructuredContent = mcpContract.requireStructuredContent;
		spec.requireZeroStrayStderr = mcpContract.requireZeroStrayStderr;
		spec.verifyLegacyHandshake = mcpContract.verifyLegacyHandshake;
		spec.verifyErrorCodes = mcpContract.verifyErrorCodes;
		return spec;
	}

	[[nodiscard]] UnixRpcContractSpec makeBenchContractSpec() const {
		UnixRpcContractSpec spec{};
		spec.suiteName = "BenchUnixRpcContract";
		spec.binaryPath = benchContract.binaryPath;
		spec.expectedServerTag = benchContract.expectedServerTag;
		spec.quitMethod = "bench.quit";
		spec.readyTimeoutMs = unixSocketReadyTimeoutMs;
		spec.pollIntervalMs = unixSocketPollIntervalMs;
		spec.callTimeoutMs = jsonRpcCallTimeoutMs;
		spec.gracefulShutdownMs = gracefulShutdownMs;
		spec.maxFrameBytes = maxJsonRpcFrameBytes;
		spec.minCatalogCount = benchContract.minLabCount;
		spec.verifyInvalidParamError = benchContract.verifyInvalidParamCode;
		spec.expectedInvalidParamCode = benchContract.invalidParamErrorCode;
		spec.invalidParamMethod = "bench.labs";
		return spec;
	}

	[[nodiscard]] UnixRpcContractSpec makeStageContractSpec() const {
		UnixRpcContractSpec spec{};
		spec.suiteName = "StageUnixRpcContract";
		spec.binaryPath = stageContract.binaryPath;
		spec.expectedServerTag = stageContract.expectedServerTag;
		spec.quitMethod = "stage.quit";
		spec.readyTimeoutMs = unixSocketReadyTimeoutMs;
		spec.pollIntervalMs = unixSocketPollIntervalMs;
		spec.callTimeoutMs = jsonRpcCallTimeoutMs;
		spec.gracefulShutdownMs = gracefulShutdownMs;
		spec.maxFrameBytes = maxJsonRpcFrameBytes;
		spec.minCatalogCount = stageContract.minKindCount;
		spec.minParamCount = stageContract.minShowParamCount;
		spec.verifyDeterminism = stageContract.verifyDeterminism;
		spec.verifyWcagSafetyGate = stageContract.verifyWcagSafetyGate;
		spec.wcagFlashHzThreshold = stageContract.wcagFlashHzThreshold;
		return spec;
	}

	[[nodiscard]] UnixRpcContractSpec makeBindContractSpec() const {
		UnixRpcContractSpec spec{};
		spec.suiteName = "BindUnixRpcContract";
		spec.binaryPath = bindContract.binaryPath;
		spec.readyTimeoutMs = unixSocketReadyTimeoutMs;
		spec.pollIntervalMs = unixSocketPollIntervalMs;
		spec.callTimeoutMs = jsonRpcCallTimeoutMs;
		spec.gracefulShutdownMs = gracefulShutdownMs;
		spec.maxFrameBytes = maxJsonRpcFrameBytes;
		spec.minCatalogCount = bindContract.minBindingCount;
		spec.maxSingleRunMs = bindContract.maxSingleRunMs;
		spec.verifyDeterminism = bindContract.verifyDeterminism;
		return spec;
	}

	[[nodiscard]] CliContractSpec makeCliContractSpec() const {
		CliContractSpec spec{};
		spec.executablePath = cliContract.executablePath;
		spec.defaultTimeoutMs = defaultTimeoutMs;
		spec.gracefulShutdownMs = gracefulShutdownMs;
		spec.maxSubcommandLatencyMs = cliContract.maxSubcommandLatencyMs;
		spec.verifyStrictJson = cliContract.verifyStrictJson;
		spec.verifyNegativeErrorPaths = cliContract.verifyNegativeErrorPaths;
		return spec;
	}
};

// ============================================================================
// Test Case Specifications, Results, and Structured Suite Reports
// ============================================================================

struct InlineCheckContext {
	std::vector<std::string> failures{};
	std::ostringstream logOut{};
	std::ostringstream logErr{};
	bool skipped = false;
	std::string skipReason{};

	void expect( bool condition, std::string_view message ) {
		if ( !condition )
			failures.emplace_back( message );
	}

	void fail( std::string message ) { failures.push_back( std::move( message ) ); }

	void skip( std::string reason ) {
		skipped = true;
		skipReason = std::move( reason );
	}

	void note( std::string_view line ) { logOut << line << '\n'; }
};

struct TestCaseSpec {
	std::string name{};
	std::string suite{ "default" };
	TestCaseKind kind = TestCaseKind::NativeBinary;
	TestExecutionClass executionClass = TestExecutionClass::SharedCpuOnly;
	std::vector<std::string> command{};
	std::filesystem::path workingDir{};
	std::vector<std::pair<std::string, std::string>> envOverrides{};
	std::vector<std::string> envUnset{};
	bool passJobFd = false;
	uint32_t timeoutMs = 0u;
	int expectedExitCode = 0;
	std::vector<std::string> expectedStdoutSubstrings{};
	std::vector<std::string> forbiddenStderrSubstrings{};
	std::function<void( InlineCheckContext& )> callback{};

	[[nodiscard]] static TestCaseSpec
	binary( std::string testName, std::string suiteName, std::vector<std::string> argv,
			TestExecutionClass execClass = TestExecutionClass::SharedCpuOnly, uint32_t timeoutMsOverride = 0u ) {
		TestCaseSpec spec{};
		spec.name = std::move( testName );
		spec.suite = std::move( suiteName );
		spec.kind = TestCaseKind::NativeBinary;
		spec.executionClass = execClass;
		spec.command = std::move( argv );
		spec.timeoutMs = timeoutMsOverride;
		return spec;
	}

	[[nodiscard]] static TestCaseSpec
	inlineCheck( std::string testName, std::string suiteName, std::function<void( InlineCheckContext& )> fn,
				 TestExecutionClass execClass = TestExecutionClass::SharedCpuOnly ) {
		TestCaseSpec spec{};
		spec.name = std::move( testName );
		spec.suite = std::move( suiteName );
		spec.kind = TestCaseKind::InlineCallback;
		spec.executionClass = execClass;
		spec.callback = std::move( fn );
		return spec;
	}
};

struct TestCaseResult {
	std::string name{};
	std::string suite{};
	TestExecutionClass executionClass = TestExecutionClass::SharedCpuOnly;
	TestCaseOutcome outcome = TestCaseOutcome::Failed;
	double durationMs = 0.0;
	int exitCode = 0;
	int terminationSignal = 0;
	bool timedOut = false;
	bool crashed = false;
	std::string stdoutTail{};
	std::string stderrTail{};
	std::vector<std::string> assertionFailures{};

	[[nodiscard]] bool passed() const noexcept { return outcome == TestCaseOutcome::Passed; }
};

struct TestSuiteReport {
	std::string suiteName{ "OrraTestSuite" };
	uint32_t deterministicSeed = 1337u;
	size_t totalCount = 0u;
	size_t passedCount = 0u;
	size_t failedCount = 0u;
	size_t skippedCount = 0u;
	size_t timedOutCount = 0u;
	size_t crashedCount = 0u;
	double totalDurationMs = 0.0;
	std::vector<TestCaseResult> results{};

	void addResult( TestCaseResult result ) {
		++totalCount;
		switch ( result.outcome ) {
			case TestCaseOutcome::Passed:
				++passedCount;
				break;
			case TestCaseOutcome::Failed:
				++failedCount;
				break;
			case TestCaseOutcome::Skipped:
				++skippedCount;
				break;
			case TestCaseOutcome::TimedOut:
				++timedOutCount;
				break;
			case TestCaseOutcome::Crashed:
				++crashedCount;
				break;
		}
		if ( std::isfinite( result.durationMs ) && result.durationMs > 0.0 )
			totalDurationMs += result.durationMs;
		results.push_back( std::move( result ) );
	}

	void merge( const TestSuiteReport& other ) {
		for ( const auto& res : other.results )
			addResult( res );
	}

	void recomputeCounts() noexcept {
		totalCount = results.size();
		passedCount = 0u;
		failedCount = 0u;
		skippedCount = 0u;
		timedOutCount = 0u;
		crashedCount = 0u;
		double sumMs = 0.0;
		for ( const auto& r : results ) {
			switch ( r.outcome ) {
				case TestCaseOutcome::Passed:
					++passedCount;
					break;
				case TestCaseOutcome::Failed:
					++failedCount;
					break;
				case TestCaseOutcome::Skipped:
					++skippedCount;
					break;
				case TestCaseOutcome::TimedOut:
					++timedOutCount;
					break;
				case TestCaseOutcome::Crashed:
					++crashedCount;
					break;
			}
			if ( std::isfinite( r.durationMs ) && r.durationMs > 0.0 )
				sumMs += r.durationMs;
		}
		if ( totalDurationMs <= 0.0 )
			totalDurationMs = sumMs;
	}

	[[nodiscard]] bool allPassed() const noexcept {
		return failedCount == 0u && timedOutCount == 0u && crashedCount == 0u;
	}

	[[nodiscard]] std::string toJunitXml() const {
		std::ostringstream xml;
		xml.imbue( std::locale::classic() );
		const size_t failureTotal = failedCount + timedOutCount;
		const double totalSec = std::isfinite( totalDurationMs ) ? ( totalDurationMs / 1000.0 ) : 0.0;
		xml << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
		xml << "<testsuites name=\"" << runner_detail::escapeXmlText( suiteName ) << "\" tests=\"" << totalCount
			<< "\" failures=\"" << failureTotal << "\" errors=\"" << crashedCount << "\" skipped=\""
			<< skippedCount << "\" time=\"" << std::fixed << std::setprecision( 6 ) << totalSec << "\">\n";
		xml << "  <testsuite name=\"" << runner_detail::escapeXmlText( suiteName ) << "\" tests=\"" << totalCount
			<< "\" failures=\"" << failureTotal << "\" errors=\"" << crashedCount << "\" skipped=\""
			<< skippedCount << "\" time=\"" << std::fixed << std::setprecision( 6 ) << totalSec << "\">\n";
		xml << "    <properties>\n";
		xml << "      <property name=\"deterministic_seed\" value=\"" << deterministicSeed << "\"/>\n";
		xml << "    </properties>\n";

		for ( const auto& tc : results ) {
			const double caseSec = std::isfinite( tc.durationMs ) ? ( tc.durationMs / 1000.0 ) : 0.0;
			xml << "    <testcase classname=\""
				<< runner_detail::escapeXmlText( tc.suite.empty() ? suiteName : tc.suite ) << "\" name=\""
				<< runner_detail::escapeXmlText( tc.name ) << "\" time=\"" << std::fixed << std::setprecision( 6 )
				<< caseSec << "\">\n";

			if ( tc.outcome == TestCaseOutcome::Skipped ) {
				const std::string msg =
					tc.assertionFailures.empty() ? std::string( "skipped" ) : tc.assertionFailures.front();
				xml << "      <skipped message=\"" << runner_detail::escapeXmlText( msg ) << "\"/>\n";
			} else if ( tc.outcome == TestCaseOutcome::Crashed ) {
				const std::string msg = tc.assertionFailures.empty()
											? ( "process crashed with signal " + std::to_string( tc.terminationSignal ) )
											: tc.assertionFailures.front();
				xml << "      <error type=\"crashed\" message=\"" << runner_detail::escapeXmlText( msg ) << "\">";
				for ( size_t i = 0u; i < tc.assertionFailures.size(); ++i ) {
					if ( i > 0u )
						xml << '\n';
					xml << runner_detail::escapeXmlText( tc.assertionFailures[i] );
				}
				xml << "</error>\n";
			} else if ( tc.outcome == TestCaseOutcome::Failed || tc.outcome == TestCaseOutcome::TimedOut ) {
				const char* failType = ( tc.outcome == TestCaseOutcome::TimedOut ) ? "timeout" : "assertion";
				const std::string msg = tc.assertionFailures.empty()
											? ( tc.outcome == TestCaseOutcome::TimedOut
													? std::string( "test case timed out" )
													: ( "exit code " + std::to_string( tc.exitCode ) ) )
											: tc.assertionFailures.front();
				xml << "      <failure type=\"" << failType << "\" message=\""
					<< runner_detail::escapeXmlText( msg ) << "\">";
				for ( size_t i = 0u; i < tc.assertionFailures.size(); ++i ) {
					if ( i > 0u )
						xml << '\n';
					xml << runner_detail::escapeXmlText( tc.assertionFailures[i] );
				}
				xml << "</failure>\n";
			}

			if ( !tc.stdoutTail.empty() ) {
				xml << "      <system-out>" << runner_detail::escapeXmlText( tc.stdoutTail ) << "</system-out>\n";
			}
			if ( !tc.stderrTail.empty() ) {
				xml << "      <system-err>" << runner_detail::escapeXmlText( tc.stderrTail ) << "</system-err>\n";
			}
			xml << "    </testcase>\n";
		}

		xml << "  </testsuite>\n";
		xml << "</testsuites>\n";
		return xml.str();
	}

	[[nodiscard]] std::string toJson() const {
		std::string out;
		out.reserve( 512u + results.size() * 256u );
		out.append( "{\n" );
		out.append( "  \"schema_version\": 1,\n" );
		out.append( "  \"suite_name\": " );
		out.append( runner_detail::quoteJsonString( suiteName ) );
		out.append( ",\n" );
		out.append( "  \"ok\": " );
		out.append( allPassed() ? "true" : "false" );
		out.append( ",\n" );
		out.append( "  \"deterministic_seed\": " );
		out.append( std::to_string( deterministicSeed ) );
		out.append( ",\n" );
		out.append( "  \"total\": " );
		out.append( std::to_string( totalCount ) );
		out.append( ",\n" );
		out.append( "  \"passed\": " );
		out.append( std::to_string( passedCount ) );
		out.append( ",\n" );
		out.append( "  \"failed\": " );
		out.append( std::to_string( failedCount ) );
		out.append( ",\n" );
		out.append( "  \"skipped\": " );
		out.append( std::to_string( skippedCount ) );
		out.append( ",\n" );
		out.append( "  \"timed_out\": " );
		out.append( std::to_string( timedOutCount ) );
		out.append( ",\n" );
		out.append( "  \"crashed\": " );
		out.append( std::to_string( crashedCount ) );
		out.append( ",\n" );
		out.append( "  \"total_duration_ms\": " );
		out.append( runner_detail::formatJsonDouble( std::isfinite( totalDurationMs ) ? totalDurationMs : 0.0 ) );
		out.append( ",\n" );
		out.append( "  \"results\": [\n" );

		for ( size_t i = 0u; i < results.size(); ++i ) {
			const auto& tc = results[i];
			out.append( "    {\n" );
			out.append( "      \"name\": " );
			out.append( runner_detail::quoteJsonString( tc.name ) );
			out.append( ",\n" );
			out.append( "      \"suite\": " );
			out.append( runner_detail::quoteJsonString( tc.suite ) );
			out.append( ",\n" );
			out.append( "      \"execution_class\": " );
			out.append( runner_detail::quoteJsonString( testExecutionClassName( tc.executionClass ) ) );
			out.append( ",\n" );
			out.append( "      \"outcome\": " );
			out.append( runner_detail::quoteJsonString( testCaseOutcomeName( tc.outcome ) ) );
			out.append( ",\n" );
			out.append( "      \"duration_ms\": " );
			out.append( runner_detail::formatJsonDouble( std::isfinite( tc.durationMs ) ? tc.durationMs : 0.0 ) );
			out.append( ",\n" );
			out.append( "      \"exit_code\": " );
			out.append( std::to_string( tc.exitCode ) );
			out.append( ",\n" );
			out.append( "      \"termination_signal\": " );
			out.append( std::to_string( tc.terminationSignal ) );
			out.append( ",\n" );
			out.append( "      \"timed_out\": " );
			out.append( tc.timedOut ? "true" : "false" );
			out.append( ",\n" );
			out.append( "      \"crashed\": " );
			out.append( tc.crashed ? "true" : "false" );
			out.append( ",\n" );
			out.append( "      \"stdout_tail\": " );
			out.append( runner_detail::quoteJsonString( tc.stdoutTail ) );
			out.append( ",\n" );
			out.append( "      \"stderr_tail\": " );
			out.append( runner_detail::quoteJsonString( tc.stderrTail ) );
			out.append( ",\n" );
			out.append( "      \"assertion_failures\": [" );
			for ( size_t j = 0u; j < tc.assertionFailures.size(); ++j ) {
				if ( j > 0u )
					out.append( ", " );
				out.append( runner_detail::quoteJsonString( tc.assertionFailures[j] ) );
			}
			out.append( "]\n" );
			out.append( i + 1u < results.size() ? "    },\n" : "    }\n" );
		}

		out.append( "  ]\n" );
		out.append( "}\n" );
		return out;
	}

	[[nodiscard]] std::string formatConsoleSummary() const {
		std::ostringstream oss;
		oss.imbue( std::locale::classic() );
		oss << "=== " << suiteName << " ===\n";
		for ( const auto& tc : results ) {
			const char* tag = "FAIL";
			switch ( tc.outcome ) {
				case TestCaseOutcome::Passed:
					tag = "PASS";
					break;
				case TestCaseOutcome::Failed:
					tag = "FAIL";
					break;
				case TestCaseOutcome::Skipped:
					tag = "SKIP";
					break;
				case TestCaseOutcome::TimedOut:
					tag = "TIME";
					break;
				case TestCaseOutcome::Crashed:
					tag = "CRSH";
					break;
			}
			oss << "  [" << tag << "] " << tc.suite << "::" << tc.name << " (" << std::fixed
				<< std::setprecision( 1 ) << tc.durationMs << " ms, "
				<< testExecutionClassName( tc.executionClass ) << ")\n";
			for ( const auto& failMsg : tc.assertionFailures )
				oss << "         -> " << failMsg << '\n';
		}
		oss << "Summary: " << passedCount << " passed, " << failedCount << " failed, " << skippedCount
			<< " skipped, " << timedOutCount << " timed_out, " << crashedCount << " crashed (total " << totalCount
			<< ", " << std::fixed << std::setprecision( 1 ) << totalDurationMs << " ms, seed=" << deterministicSeed
			<< ")\n";
		return oss.str();
	}

	[[nodiscard]] bool writeReports( const std::filesystem::path& outputDir, const std::string& baseName,
									 bool writeJunit = true, bool writeJson = true,
									 std::string* errorOut = nullptr ) const {
		std::error_code ec;
		std::filesystem::create_directories( outputDir, ec );
		if ( ec ) {
			if ( errorOut != nullptr )
				*errorOut = "failed to create report directory '" + outputDir.string() + "': " + ec.message();
			return false;
		}
		if ( writeJunit ) {
			const std::filesystem::path xmlPath = outputDir / ( baseName + ".junit.xml" );
			std::ofstream ofs( xmlPath, std::ios::binary | std::ios::trunc );
			if ( !ofs ) {
				if ( errorOut != nullptr )
					*errorOut = "failed to open JUnit report file '" + xmlPath.string() + "'";
				return false;
			}
			const std::string xml = toJunitXml();
			ofs.write( xml.data(), static_cast<std::streamsize>( xml.size() ) );
			ofs.flush();
			if ( !ofs ) {
				if ( errorOut != nullptr )
					*errorOut = "failed to write JUnit report file '" + xmlPath.string() + "'";
				return false;
			}
		}
		if ( writeJson ) {
			const std::filesystem::path jsonPath = outputDir / ( baseName + ".report.json" );
			std::ofstream ofs( jsonPath, std::ios::binary | std::ios::trunc );
			if ( !ofs ) {
				if ( errorOut != nullptr )
					*errorOut = "failed to open JSON report file '" + jsonPath.string() + "'";
				return false;
			}
			const std::string js = toJson();
			ofs.write( js.data(), static_cast<std::streamsize>( js.size() ) );
			ofs.flush();
			if ( !ofs ) {
				if ( errorOut != nullptr )
					*errorOut = "failed to write JSON report file '" + jsonPath.string() + "'";
				return false;
			}
		}
		return true;
	}
};

} // namespace engine::testing
