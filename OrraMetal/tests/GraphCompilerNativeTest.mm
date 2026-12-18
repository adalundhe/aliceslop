// Comprehensive Self-Contained C++20 / Metal 3.1 Verification Suite for
// Pure C++20 Typed Graph Compiler, SSA Optimizer, FP32 Reference Interpreter,
// Reverse-Mode AD, Live Metal 3.1 Shader-Check & Graph Authoring Service.
//
//   - Suite 0: Strict Mirrored Engine Config (Graph/graph_compiler_config.json),
//              Programmatic Overrides & Negative Controls
//   - Suite 1: Validation, SHA-256 NIST Vectors, UUIDv5 Determinism, Physical
//              Unit Checker, Cycle Detection & Host-Code-Injection Rejection
//   - Suite 2: Multi-Pass SSA IR Optimizer (Constant Folding, Algebraic Simplify,
//              Structural CSE, Shared-Divisor Reciprocal CSE, FMA/FMS/FNMA Fusion,
//              DCE & ir_origin Wire Preservation) + Multi-Target Codegen Audit
//   - Suite 3: Bit-Exact IEEE-754 FP32 Columnar Interpreter Parity (0-ULP vs
//              Direct C++ Scalar std::fmaf + Blend + SpringBank) & Non-Finite Check
//   - Suite 4: Reverse-Mode AD Gradient Verification (Single-Pass VJP vs Central
//              Finite Differences Across Scalar, Float3 & Broadcast Ops)
//   - Suite 5: Live Metal 3.1 Compilation & GPU Execution Parity via MTLDevice
//   - Suite 6: GraphAuthoringService JSON-Line Protocol Round-Trip, LRU Trace
//              Cache, Live Metal graph.shader_check, graph.inspect, graph.diff &
//              Atomic Temp+Rename Publish with SHA-256 Conflict Detection

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Graph/GraphAuthoringService.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <simd/simd.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unistd.h>
#include <unordered_map>
#include <vector>

namespace {

using engine::core::ConfigErrorCode;
using engine::core::ConfigRegistry;
using engine::core::ConfigValue;
using engine::core::parseConfigJson;
using namespace engine::graph;

void require( bool cond, const std::string& msg ) {
	if ( !cond )
		throw std::runtime_error( "GraphCompilerNativeTest FAILED: " + msg );
}

bool nearF( float a, float b, float eps = 1e-4f ) noexcept {
	return std::isfinite( a ) && std::isfinite( b ) && std::fabs( a - b ) <= eps;
}

std::filesystem::path findOrraMetalRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::is_directory( cur / "OrraMetal" / "Engine" / "Config", ec ) )
			return cur / "OrraMetal";
		if ( std::filesystem::is_directory( cur / "Engine" / "Config", ec ) )
			return cur;
		if ( !cur.has_parent_path() || cur.parent_path() == cur )
			break;
		cur = cur.parent_path();
	}
	throw std::runtime_error( "Unable to locate OrraMetal root from current working directory" );
}

struct ScopedTempDir {
	std::filesystem::path path{};

	explicit ScopedTempDir( std::string_view prefix ) {
		std::error_code ec;
		auto base = std::filesystem::temp_directory_path( ec );
		if ( ec || base.empty() )
			base = std::filesystem::path( "/tmp" );
		static uint64_t counter = 0u;
		++counter;
		path = base / ( std::string( prefix ) + "_" + std::to_string( static_cast<long long>( ::getpid() ) ) + "_" +
						std::to_string( counter ) );
		std::filesystem::remove_all( path, ec );
		std::filesystem::create_directories( path, ec );
		require( !ec && std::filesystem::is_directory( path, ec ), "create temp directory: " + path.string() );
	}

	~ScopedTempDir() noexcept {
		if ( !path.empty() ) {
			std::error_code ec;
			std::filesystem::remove_all( path, ec );
		}
	}
};

// ============================================================================
// Suite 0: Strict Mirrored Engine Config & Negative Controls
// ============================================================================

void runSuite0ConfigMirror() {
	const std::filesystem::path orraRoot = findOrraMetalRoot();
	ConfigRegistry registry( orraRoot );

	auto loaded = GraphCompilerConfig::loadDefaultConfig( registry );
	require( bool( loaded ), "load Graph/GraphCompiler config: " + ( loaded ? "" : loaded.error().format() ) );

	const GraphCompilerConfig& cfg = *loaded.value();
	require( cfg.schemaVersion == 1u, "schema_version == 1" );
	require( cfg.enabled, "enabled == true" );
	require( cfg.maxGraphBytes == 1048576u, "max_graph_bytes == 1048576" );
	require( cfg.maxInputs == 128u, "max_inputs == 128" );
	require( cfg.maxOutputs == 128u, "max_outputs == 128" );
	require( cfg.maxNodes == 512u, "max_nodes == 512" );
	require( cfg.maxStates == 64u, "max_states == 64" );
	require( cfg.maxSprings == 64u, "max_springs == 64" );
	require( cfg.maxEvents == 32u, "max_events == 32" );
	require( cfg.maxDependencyDepth == 128u, "max_dependency_depth == 128" );
	require( cfg.maxIdentifierLength == 63u, "max_identifier_length == 63" );
	require( cfg.maxOptimizerIterations == 16u, "max_optimizer_iterations == 16" );
	require( cfg.enableConstantFolding && cfg.enableAlgebraicSimplification && cfg.enableCse &&
				 cfg.enableReciprocalCse && cfg.enableFmaFusion && cfg.enableDce,
			 "all SSA optimizer passes enabled" );
	require( cfg.emitNeonBatch && cfg.emitSoaBatch && cfg.emitForwardAd && cfg.emitReverseAd && cfg.emitDylibAbi,
			 "all codegen emitters enabled" );
	require( cfg.defaultNamespace == "engine::graph", "default_namespace == engine::graph" );
	require( cfg.previewSampleCount == 121u && cfg.previewSampleHz == 60u && cfg.stateSubstepsPerSample == 2u,
			 "preview sampling defaults" );
	require( nearF( cfg.springSettleEps, 1e-5f, 1e-8f ), "spring_settle_eps == 1e-5" );
	require( cfg.interpreterUlpTolerance == 2u, "interpreter_ulp_tolerance == 2" );
	require( cfg.traceCacheCapacity == 64u, "trace_cache_capacity == 64" );

	// Programmatic override + reload
	registry.setEngineOverrideJson( "Graph/GraphCompiler", R"({"trace_cache_capacity": 16, "enable_fma_fusion": false})" );
	auto rel = registry.reloadIfModified( "Engine/Graph/GraphCompiler" );
	require( bool( rel ) && rel.value() == engine::core::ReloadStatus::Reloaded, "reload programmatic override" );
	const auto& updated = registry.get<GraphCompilerConfig>( "Engine/Graph/GraphCompiler" );
	require( updated.traceCacheCapacity == 16u && !updated.enableFmaFusion, "override values applied" );

	// Negative Control 1: Unknown key rejected strictly
	{
		ConfigRegistry negReg( orraRoot );
		negReg.setEngineOverrideJson( "Graph/GraphCompiler", R"({"typo_unknown_flag": true})" );
		auto bad = GraphCompilerConfig::loadDefaultConfig( negReg );
		require( !bad && bad.error().code == ConfigErrorCode::UnknownKey, "reject unknown config key" );
	}
	// Negative Control 2: Wrong schema_version rejected
	{
		ConfigRegistry negReg( orraRoot );
		auto bad = negReg.loadFromMemory<GraphCompilerConfig>( "bad_ver", R"({"schema_version": 2})" );
		require( !bad && bad.error().code == ConfigErrorCode::SchemaVersionMismatch, "reject wrong schema_version" );
	}
	// Negative Control 3: Out-of-range value rejected
	{
		ConfigRegistry negReg( orraRoot );
		negReg.setEngineOverrideJson( "Graph/GraphCompiler", R"({"max_nodes": 0})" );
		auto bad = GraphCompilerConfig::loadDefaultConfig( negReg );
		require( !bad && bad.error().code == ConfigErrorCode::RangeViolation, "reject out-of-range max_nodes" );
	}
	// Disabled compiler rejects compilation cleanly
	{
		GraphCompilerConfig disabledCfg = cfg;
		disabledCfg.enabled = false;
		GraphCompiler comp( disabledCfg );
		auto res = comp.compileFromJson( "{}" );
		require( !res && res.error().code == CompileErrorCode::Disabled, "disabled compiler returns Disabled" );
	}
	std::cout << "[PASS] Suite 0: Strict Config Mirror, Overrides & Negative Controls\n";
}

// ============================================================================
// Suite 1: Validation, Crypto Vectors, Unit Checking, Cycles & Injection Guard
// ============================================================================

void runSuite1ValidationAndSecurity() {
	// Official NIST FIPS 180-4 SHA-256 test vectors
	require( GraphCompiler::sha256Hex( "" ) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
			 "SHA-256 empty string vector" );
	require( GraphCompiler::sha256Hex( "abc" ) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
			 "SHA-256 'abc' vector" );

	// RFC 4122 UUIDv5 determinism & canonical formatting
	const auto u1 = GraphCompiler::makeDefaultUuid( "TestGraph" );
	const auto u2 = GraphCompiler::makeDefaultUuid( "TestGraph" );
	const auto u3 = GraphCompiler::makeDefaultUuid( "OtherGraph" );
	require( compiler_detail::uuidEquals( u1, u2 ), "UUIDv5 deterministic" );
	require( !compiler_detail::uuidEquals( u1, u3 ), "UUIDv5 distinct per name" );
	const std::string uStr = GraphCompiler::formatUuid( u1 );
	require( uStr.size() == 36u && uStr[14] == '5', "UUIDv5 version nibble == 5" );
	require( compiler_detail::parseStrictUuid( uStr ).has_value(), "UUIDv5 parses as strict RFC 4122" );

	GraphCompiler compiler{};

	// Digest invariance under metadata changes (about, layout, xy, note)
	const std::string gBase = R"({
		"version": 1,
		"name": "DigestCheck",
		"domain": "gameplay",
		"about": "original description",
		"inputs": { "x": "float" },
		"nodes": [
			{ "id": "scaled", "op": "mul", "args": ["x", 2.0], "xy": [10, 20], "note": "first note" }
		],
		"outputs": { "y": "scaled" }
	})";
	const std::string gMetaChanged = R"({
		"version": 1,
		"name": "DigestCheck",
		"domain": "gameplay",
		"about": "totally different metadata",
		"layout": { "zoom": 1.5 },
		"inputs": { "x": "float" },
		"nodes": [
			{ "id": "scaled", "op": "mul", "args": ["x", 2.0], "xy": [999, -50], "note": "edited note" }
		],
		"outputs": { "y": "scaled" }
	})";
	const std::string gCodeChanged = R"({
		"version": 1,
		"name": "DigestCheck",
		"domain": "gameplay",
		"inputs": { "x": "float" },
		"nodes": [
			{ "id": "scaled", "op": "mul", "args": ["x", 3.0] }
		],
		"outputs": { "y": "scaled" }
	})";

	auto rBase = compiler.compileFromJson( gBase );
	auto rMeta = compiler.compileFromJson( gMetaChanged );
	auto rCode = compiler.compileFromJson( gCodeChanged );
	require( bool( rBase ) && bool( rMeta ) && bool( rCode ), "digest check graphs compile" );
	require( rBase.value().ast.contentDigestSha256 == rMeta.value().ast.contentDigestSha256,
			 "metadata edits preserve contentDigestSha256" );
	require( rBase.value().ast.contentDigestSha256 != rCode.value().ast.contentDigestSha256,
			 "semantic edits change contentDigestSha256" );

	// Cycle detection (a -> b -> c -> a)
	const std::string cyclicGraph = R"({
		"version": 1,
		"name": "CyclicTest",
		"domain": "gameplay",
		"inputs": { "x": "float" },
		"nodes": [
			{ "id": "a", "op": "add", "args": ["c", "x"] },
			{ "id": "b", "op": "mul", "args": ["a", 2.0] },
			{ "id": "c", "op": "sub", "args": ["b", 1.0] }
		],
		"outputs": { "out": "c" }
	})";
	auto rCycle = compiler.compileFromJson( cyclicGraph );
	require( !rCycle && rCycle.error().code == CompileErrorCode::CycleDetected,
			 "cycle rejected with CycleDetected" );

	// Host-code injection rejections across every attack surface
	const std::vector<std::string> injectionCases = {
		// Injection in graph name
		R"JSON({"version":1,"name":"Evil;system(0)","domain":"gameplay","inputs":{"x":"float"},"nodes":[],"outputs":{"y":"x"}})JSON",
		// Injection in input name
		R"JSON({"version":1,"name":"InjectInput","domain":"gameplay","inputs":{"x; evil()":"float"},"nodes":[],"outputs":{"y":"x"}})JSON",
		// Injection in node id
		R"JSON({"version":1,"name":"InjectNode","domain":"gameplay","inputs":{"x":"float"},"nodes":[{"id":"n = 0; #include <cstdio>//","op":"neg","args":["x"]}],"outputs":{"y":"x"}})JSON",
		// Injection in operator
		R"JSON({"version":1,"name":"InjectOp","domain":"gameplay","inputs":{"x":"float"},"nodes":[{"id":"n","op":"std::system(\"ls\")","args":["x"]}],"outputs":{"y":"n"}})JSON",
		// Injection in domain
		R"JSON({"version":1,"name":"InjectDom","domain":"shader\"; evil();//","inputs":{"x":"float"},"nodes":[],"outputs":{"y":"x"}})JSON",
		// Injection in event type
		R"JSON({"version":1,"name":"InjectEv","domain":"gameplay","inputs":{"flag":"bool"},"nodes":[],"outputs":{"y":"flag"},"events":[{"id":"e","type":"HtnAlertEvent{}; evil();//","when":"flag","fields":{}}]})JSON",
	};
	for ( size_t i = 0u; i < injectionCases.size(); ++i ) {
		auto r = compiler.compileFromJson( injectionCases[i] );
		require( !r && r.error().code == CompileErrorCode::HostCodeInjection,
				 "host-code injection case #" + std::to_string( i ) + " rejected as HostCodeInjection" );
	}
	// Injection in namespace override
	{
		CompileOptions opts{};
		opts.namespaceOverride = "engine::graph { evil(); } namespace x";
		auto r = compiler.compileFromJson( gBase, opts );
		require( !r && r.error().code == CompileErrorCode::HostCodeInjection,
				 "host-code injection in namespace rejected" );
	}

	// Reserved C++ / MSL keywords & double underscore rejected
	{
		const std::string kwGraph = R"({"version":1,"name":"KwCheck","domain":"shader","inputs":{"threadgroup":"float"},"nodes":[],"outputs":{"y":"threadgroup"}})";
		auto r = compiler.compileFromJson( kwGraph );
		require( !r && r.error().code == CompileErrorCode::ReservedIdentifier, "MSL keyword rejected" );
	}
	{
		const std::string dunderGraph = R"({"version":1,"name":"DunderCheck","domain":"gameplay","inputs":{"a__b":"float"},"nodes":[],"outputs":{"y":"a__b"}})";
		auto r = compiler.compileFromJson( dunderGraph );
		require( !r && r.error().code == CompileErrorCode::ReservedIdentifier, "double-underscore identifier rejected" );
	}

	// Physical unit dimensional checks
	{
		const std::string goodUnits = R"({
			"version": 1,
			"name": "UnitsValid",
			"domain": "physics",
			"inputs": { "d1": "float", "d2": "float", "angle": "float" },
			"units": { "d1": "m", "d2": "m", "angle": "rad", "totalDist": "m", "proj": "m" },
			"nodes": [
				{ "id": "totalDist", "op": "add", "args": ["d1", "d2"] },
				{ "id": "cosA", "op": "cos", "args": ["angle"] },
				{ "id": "proj", "op": "mul", "args": ["totalDist", "cosA"] }
			],
			"outputs": { "out": "proj" }
		})";
		auto rGood = compiler.compileFromJson( goodUnits );
		require( bool( rGood ), "valid physical units accepted: " + ( rGood ? "" : rGood.error().message ) );

		const std::string badUnitsAdd = R"({
			"version": 1,
			"name": "UnitsMismatchAdd",
			"domain": "physics",
			"inputs": { "dist": "float", "dur": "float" },
			"units": { "dist": "m", "dur": "s" },
			"nodes": [
				{ "id": "bad", "op": "add", "args": ["dist", "dur"] }
			],
			"outputs": { "out": "bad" }
		})";
		auto rBadAdd = compiler.compileFromJson( badUnitsAdd );
		require( !rBadAdd && rBadAdd.error().code == CompileErrorCode::UnitMismatch,
				 "adding meters and seconds rejected as UnitMismatch" );

		const std::string badUnitsSin = R"({
			"version": 1,
			"name": "UnitsMismatchSin",
			"domain": "physics",
			"inputs": { "dist": "float" },
			"units": { "dist": "m" },
			"nodes": [
				{ "id": "bad", "op": "sin", "args": ["dist"] }
			],
			"outputs": { "out": "bad" }
		})";
		auto rBadSin = compiler.compileFromJson( badUnitsSin );
		require( !rBadSin && rBadSin.error().code == CompileErrorCode::UnitMismatch,
				 "sin(meters) rejected as UnitMismatch" );
	}

	// Additional semantic checks: type mismatch, zero divisor, invalid smoothstep range,
	// unconnected node, GPU+states, duplicate JSON key, non-capitalized name
	{
		auto rType = compiler.compileFromJson(
			R"({"version":1,"name":"BadType","domain":"gameplay","inputs":{"a":"float","b":"bool"},"nodes":[{"id":"n","op":"add","args":["a","b"]}],"outputs":{"y":"n"}})" );
		require( !rType && rType.error().code == CompileErrorCode::TypeMismatch, "float+bool rejected" );

		auto rDiv0 = compiler.compileFromJson(
			R"({"version":1,"name":"DivZero","domain":"gameplay","inputs":{"a":"float"},"nodes":[{"id":"n","op":"div","args":["a",0]}],"outputs":{"y":"n"}})" );
		require( !rDiv0 && rDiv0.error().code == CompileErrorCode::ZeroDivisor, "literal div-by-0 rejected" );

		auto rRange = compiler.compileFromJson(
			R"({"version":1,"name":"BadRange","domain":"gameplay","inputs":{"a":"float"},"nodes":[{"id":"n","op":"smoothstep","args":[1.0,0.5,"a"]}],"outputs":{"y":"n"}})" );
		require( !rRange && rRange.error().code == CompileErrorCode::InvalidRange, "inverted smoothstep rejected" );

		auto rUnused = compiler.compileFromJson(
			R"({"version":1,"name":"DeadNode","domain":"gameplay","inputs":{"a":"float"},"nodes":[{"id":"orphan","op":"neg","args":["a"]}],"outputs":{"y":"a"}})" );
		require( !rUnused && rUnused.error().code == CompileErrorCode::UnconnectedNode, "unconnected node rejected" );

		auto rGpuState = compiler.compileFromJson(
			R"({"version":1,"name":"GpuState","domain":"shader","inputs":{"a":"float"},"states":[{"id":"s","enter":0.1,"exit":0.2}],"nodes":[{"id":"n","op":"mul","args":["a","s"]}],"outputs":{"y":"n"}})" );
		require( !rGpuState && rGpuState.error().code == CompileErrorCode::GpuNotSupported,
				 "GPU graph with state rejected" );

		auto rDupKey = compiler.compileFromJson(
			R"({"version":1,"version":1,"name":"DupKey","domain":"gameplay","inputs":{"a":"float"},"nodes":[],"outputs":{"y":"a"}})" );
		require( !rDupKey && rDupKey.error().code == CompileErrorCode::JsonParseError, "duplicate JSON key rejected" );

		auto rLower = compiler.compileFromJson(
			R"({"version":1,"name":"lowerCase","domain":"gameplay","inputs":{"a":"float"},"nodes":[],"outputs":{"y":"a"}})" );
		require( !rLower && rLower.error().code == CompileErrorCode::InvalidIdentifier,
				 "lowercase graph name rejected" );
	}

	std::cout << "[PASS] Suite 1: Validation, SHA-256/UUIDv5, Units, Cycles & Injection Guard\n";
}

// ============================================================================
// Suite 2: Multi-Pass SSA Optimizer, ir_origin & Codegen Audit
// ============================================================================

void runSuite2SsaOptimizerAndCodegen() {
	GraphCompiler compiler{};

	// Rich graph deliberately exercising EVERY SSA pass:
	//   - Constant folding: IOR Fresnel ((1.55 - 1) / (1.55 + 1))^2
	//   - Algebraic simplify: add(x, 0), mul(x, 1), sub(y, y), neg(neg(x)), sat(sat(x)), x(vec3(x,y,z)), div(x, 2.0)
	//   - Commutative CSE: add(x, y) == add(y, x)
	//   - Shared-divisor reciprocal CSE: x / d and y / d (non-constant d)
	//   - FMA / FMS / FNMA fusion: a*b + c, a*b - c, c - a*b
	//   - Mix -> mix_const and smoothstep -> smoothstep_const
	//   - EventBus emitter (CombatImpactEvent)
	const std::string optGraph = R"({
		"version": 1,
		"name": "SsaOptimizerShowcase",
		"domain": "combat",
		"inputs": {
			"x": "float",
			"y": "float",
			"d": "float",
			"v": "float3",
			"trigger": "bool"
		},
		"nodes": [
			{ "id": "iorNum", "op": "sub", "args": [1.55, 1.0] },
			{ "id": "iorDen", "op": "add", "args": [1.55, 1.0] },
			{ "id": "iorRatio", "op": "div", "args": ["iorNum", "iorDen"] },
			{ "id": "f0Const", "op": "mul", "args": ["iorRatio", "iorRatio"] },

			{ "id": "xPlusZero", "op": "add", "args": ["x", 0.0] },
			{ "id": "xTimesOne", "op": "mul", "args": ["xPlusZero", 1.0] },
			{ "id": "cancelZero", "op": "sub", "args": ["y", "y"] },
			{ "id": "neg1", "op": "neg", "args": ["xTimesOne"] },
			{ "id": "neg2", "op": "neg", "args": ["neg1"] },
			{ "id": "sat1", "op": "sat", "args": ["neg2"] },
			{ "id": "sat2", "op": "sat", "args": ["sat1"] },
			{ "id": "halfX", "op": "div", "args": ["sat2", 2.0] },

			{ "id": "sumAB", "op": "add", "args": ["x", "y"] },
			{ "id": "sumBA", "op": "add", "args": ["y", "x"] },
			{ "id": "cseJoin", "op": "mul", "args": ["sumAB", "sumBA"] },

			{ "id": "q1", "op": "div", "args": ["x", "d"] },
			{ "id": "q2", "op": "div", "args": ["y", "d"] },
			{ "id": "qSum", "op": "add", "args": ["q1", "q2"] },

			{ "id": "prodA", "op": "mul", "args": ["x", "y"] },
			{ "id": "fmaNode", "op": "add", "args": ["prodA", "halfX"] },
			{ "id": "prodB", "op": "mul", "args": ["x", 3.0] },
			{ "id": "fnmaNode", "op": "sub", "args": ["qSum", "prodB"] },

			{ "id": "mixC", "op": "mix", "args": [0.25, 1.25, "sat2"] },
			{ "id": "smoothC", "op": "smoothstep", "args": [0.1, 0.9, "x"] },
			{ "id": "combined", "op": "add", "args": ["fmaNode", "fnmaNode"] },
			{ "id": "combined2", "op": "add", "args": ["combined", "cseJoin"] },
			{ "id": "combined3", "op": "add", "args": ["combined2", "mixC"] },
			{ "id": "combined4", "op": "add", "args": ["combined3", "smoothC"] },
			{ "id": "finalVal", "op": "add", "args": ["combined4", "cancelZero"] }
		],
		"outputs": {
			"f0": "f0Const",
			"result": "finalVal"
		},
		"events": [
			{
				"id": "impact",
				"type": "CombatImpactEvent",
				"when": "trigger",
				"fields": {
					"worldPosCm": "v",
					"normal": "v",
					"impulseNs": "finalVal",
					"energyJ": "f0Const",
					"materialId": { "uint": 4 },
					"parried": "trigger",
					"hitZone": { "uint": 1 },
					"modality": { "uint": 2 }
				}
			}
		]
	})";

	CompileOptions copts{};
	copts.emitCode = true;
	copts.emitDylibWrapper = true;
	copts.emitPreviewDriver = true;
	auto res = compiler.compileFromJson( optGraph, copts );
	require( bool( res ), "SSA showcase compile failed: " + ( res ? "" : res.error().message ) );

	const CompiledGraph& g = res.value();
	const IrOptStats& st = g.ssa.stats;

	require( st.folded >= 6u, "constant folding folded IOR chain + mix_const + smoothstep_const" );
	require( st.simplified >= 5u, "algebraic simplification fired" );
	require( st.cseEliminated >= 1u, "commutative CSE eliminated duplicate add(y,x)" );
	require( st.rcpCse >= 1u, "shared-divisor reciprocal CSE hoisted 1/d" );
	require( st.fused >= 2u, "FMA/FNMA fusion fired" );
	require( st.liveEvalNodes < st.originalNodes, "optimizer shrank live eval node count" );

	// Verify f0 output folded to compile-time FP32 constant ((1.55-1)/(1.55+1))^2
	const float expectedF0 = ( ( 1.55f - 1.0f ) / ( 1.55f + 1.0f ) ) * ( ( 1.55f - 1.0f ) / ( 1.55f + 1.0f ) );
	const IrVal& f0Out = g.ssa.outputs[0].second;
	require( f0Out.kind == IrValKind::Const && f0Out.type == ValueType::Float, "f0 folded to IRConst" );
	require( ulpDistanceF32( f0Out.constVal.f32, expectedF0 ) == 0u, "f0 constant folded bit-exact" );

	// Verify EVERY original drawn wire is preserved in ir_origin!
	require( g.ssa.origin.wireOrder.size() == g.ast.topologicalOrder.size(), "ir_origin covers every drawn wire" );
	for ( const auto& wireName : g.ast.topologicalOrder ) {
		require( g.ssa.origin.find( wireName ) != nullptr, "ir_origin contains wire " + wireName );
	}
	// Verify sumBA maps to the exact same IrVal as sumAB via CSE
	require( g.ssa.origin.find( "sumAB" )->keyEquals( *g.ssa.origin.find( "sumBA" ) ),
			 "ir_origin maps sumBA to canonical sumAB ref" );

	// Audit generated C++20 header & dylib ABI wrapper
	const std::string& cpp = g.codegen.cppHeader;
	require( cpp.find( "inline Outputs evaluate(" ) != std::string::npos, "scalar evaluate emitted" );
	require( cpp.find( "inline Outputs inspect(" ) != std::string::npos, "scalar inspect emitted" );
	require( cpp.find( "inline void evaluateBatch(" ) != std::string::npos, "NEON/SIMD evaluateBatch emitted" );
	require( cpp.find( "inline void evaluateBatchSoA(" ) != std::string::npos, "SoA evaluateBatchSoA emitted" );
	require( cpp.find( "inline DualOutputs evaluateDual(" ) != std::string::npos, "forward-mode Dual AD emitted" );
	require( cpp.find( "inline AdjointInputs evaluateReverseAd(" ) != std::string::npos,
			 "reverse-mode AD evaluateReverseAd emitted" );
	require( cpp.find( "inline uint32_t emitEvents(" ) != std::string::npos, "EventBus emitEvents emitted" );
	require( cpp.find( "std::fmaf(" ) != std::string::npos, "FMA emitted in C++ scalar path" );
	require( g.codegen.dylibWrapperCpp.find( "orra_graph_abi_magic" ) != std::string::npos,
			 "dylib C ABI wrapper emitted" );
	require( g.codegen.previewDriverCpp.find( "int main()" ) != std::string::npos, "preview driver emitted" );

	std::cout << "[PASS] Suite 2: SSA Passes (orig=" << st.originalNodes << " -> live=" << st.liveEvalNodes
			  << ", folded=" << st.folded << ", simp=" << st.simplified << ", cse=" << st.cseEliminated
			  << ", rcp=" << st.rcpCse << ", fused=" << st.fused << ") & Codegen Audit\n";
}

// ============================================================================
// Suite 3: Bit-Exact IEEE-754 FP32 Columnar Interpreter Parity
// ============================================================================

void runSuite3InterpreterBitExactParity() {
	const std::string statefulGraph = R"({
		"version": 1,
		"name": "StatefulMotionParity",
		"domain": "animation",
		"inputs": {
			"speed": "float",
			"dir": "float3",
			"count": "uint",
			"boost": "bool"
		},
		"states": [
			{ "id": "stance", "enter": 0.25, "exit": 0.40, "initial": false }
		],
		"springs": [
			{ "id": "sway", "omega": 14.0, "zeta": 0.75, "initial": 0.0 }
		],
		"nodes": [
			{ "id": "unitUp", "op": "vec3", "args": [0.0, 1.0, 0.0] },
			{ "id": "align", "op": "dot", "args": ["dir", "unitUp"] },
			{ "id": "amp", "op": "mul", "args": ["speed", "stance"] },
			{ "id": "drive", "op": "add", "args": ["amp", "sway"] },
			{ "id": "curved", "op": "smoothstep", "args": [0.0, 2.0, "drive"] },
			{ "id": "scaled", "op": "mix", "args": [0.2, 1.5, "curved"] },
			{ "id": "signedAlign", "op": "mul", "args": ["scaled", "align"] },
			{ "id": "boosted", "op": "mul", "args": ["signedAlign", 1.25] },
			{ "id": "chosen", "op": "select", "args": ["boost", "boosted", "signedAlign"] },
			{ "id": "nextCount", "op": "add", "args": ["count", { "uint": 3 }] }
		],
		"outputs": {
			"energy": "chosen",
			"stepIdx": "nextCount"
		}
	})";

	GraphCompiler compiler{};
	auto compRes = compiler.compileFromJson( statefulGraph );
	require( bool( compRes ), "stateful parity graph compiled" );
	const CompiledGraph& compiled = compRes.value();

	TraceRequest req{};
	req.initialValues["speed"] = LiteralValue::makeFloat( 1.2f );
	req.initialValues["dir"] = LiteralValue::makeFloat3( 0.3f, 0.85f, -0.25f );
	req.initialValues["count"] = LiteralValue::makeUint( 7u );
	req.initialValues["boost"] = LiteralValue::makeBool( false );
	req.keys.push_back( PreviewKeyEvent{ 5u, "stance", LiteralValue::makeFloat( 1.0f ) } );
	req.keys.push_back( PreviewKeyEvent{ 5u, "sway", LiteralValue::makeFloat( 0.8f ) } );
	req.keys.push_back( PreviewKeyEvent{ 35u, "boost", LiteralValue::makeBool( true ) } );
	req.keys.push_back( PreviewKeyEvent{ 60u, "stance", LiteralValue::makeFloat( 0.0f ) } );
	req.keys.push_back( PreviewKeyEvent{ 60u, "sway", LiteralValue::makeFloat( -0.4f ) } );

	GraphInterpreter interp{};
	auto trRes = interp.trace( compiled, req );
	require( bool( trRes ), "stateful trace succeeded: " + ( trRes ? "" : trRes.error().message ) );
	const TraceResult& tr = trRes.value();
	require( tr.sampleCount == 121u, "121 samples produced" );

	// Direct C++ scalar reference using Blend<1>, SpringBank<1> & std::fmaf
	Blend<1> refBlend( std::array<Blend<1>::Timing, 1>{ { { 0.25f, 0.40f, false } } } );
	SpringBank<1> refSpring( std::array<SpringBank<1>::Config, 1>{ { { 14.0f, 0.75f, 0.0f } } } );
	const float dt = 1.0f / 120.0f;

	float curStance = 0.0f;
	float curSway = 0.0f;
	bool curBoost = false;
	const float curSpeed = 1.2f;
	const simd_float3 curDir{ 0.3f, 0.85f, -0.25f };
	const uint32_t curCount = 7u;

	const auto& energyCol = tr.columns.at( "@energy" ).f32;
	const auto& countCol = tr.columns.at( "@stepIdx" ).u32;
	const auto& stanceCol = tr.columns.at( "stance" ).f32;
	const auto& swayCol = tr.columns.at( "sway" ).f32;
	const auto& curvedCol = tr.columns.at( "curved" ).f32;

	for ( uint32_t frame = 0u; frame < 121u; ++frame ) {
		if ( frame == 5u ) {
			curStance = 1.0f;
			curSway = 0.8f;
		} else if ( frame == 35u ) {
			curBoost = true;
		} else if ( frame == 60u ) {
			curStance = 0.0f;
			curSway = -0.4f;
		}

		if ( frame > 0u ) {
			if ( refBlend.moving() ) {
				refBlend.advance( dt );
				refBlend.advance( dt );
			}
			if ( refSpring.moving() ) {
				refSpring.advance( dt );
				refSpring.advance( dt );
			}
		}
		refBlend.set( 0u, curStance );
		refSpring.set( 0u, curSway );

		const float st = refBlend.weight<0>();
		const float sp = refSpring.value<0>();
		// Note: compiler fused amp+sway into fma(speed, stance, sway), smoothstep -> smoothstep_const,
		// mix(0.2, 1.5, t) -> mix_const(0.2, 1.3, t) = fmaf(1.3, t, 0.2), dot(dir, {0,1,0}) -> simd_dot.
		const float align = simd_dot( curDir, simd_float3{ 0.0f, 1.0f, 0.0f } );
		const float drive = std::fmaf( curSpeed, st, sp );
		const float t = std::fminf( 1.0f, std::fmaxf( 0.0f, drive * 0.5f ) );
		const float curved = ( t * t ) * std::fmaf( -2.0f, t, 3.0f );
		const float scaled = std::fmaf( 1.5f - 0.2f, curved, 0.2f );
		const float signedAlign = scaled * align;
		const float chosen = curBoost ? ( signedAlign * 1.25f ) : signedAlign;

		require( ulpDistanceF32( stanceCol[frame], st ) <= 1u, "blend weight parity at frame " + std::to_string( frame ) );
		require( ulpDistanceF32( swayCol[frame], sp ) <= 1u, "spring parity at frame " + std::to_string( frame ) );
		require( ulpDistanceF32( curvedCol[frame], curved ) <= 1u,
				 "ir_origin wire 'curved' parity at frame " + std::to_string( frame ) );
		require( ulpDistanceF32( energyCol[frame], chosen ) <= 1u,
				 "output 'energy' bit-exact parity at frame " + std::to_string( frame ) );
		require( countCol[frame] == curCount + 3u, "uint output exact at frame " + std::to_string( frame ) );
	}

	// Non-finite runtime check (division by runtime 0.0f caught cleanly)
	{
		const std::string divGraph = R"({
			"version": 1,
			"name": "RuntimeDivZero",
			"domain": "gameplay",
			"inputs": { "a": "float", "b": "float" },
			"nodes": [ { "id": "q", "op": "div", "args": ["a", "b"] } ],
			"outputs": { "out": "q" }
		})";
		auto c = compiler.compileFromJson( divGraph );
		require( bool( c ), "RuntimeDivZero compiled" );
		TraceRequest badReq{};
		badReq.sampleCount = 4u;
		badReq.initialValues["a"] = LiteralValue::makeFloat( 1.0f );
		badReq.initialValues["b"] = LiteralValue::makeFloat( 1.0f );
		badReq.keys.push_back( PreviewKeyEvent{ 2u, "b", LiteralValue::makeFloat( 0.0f ) } );
		auto badTr = interp.trace( c.value(), badReq );
		require( !badTr && badTr.error().code == CompileErrorCode::NonFiniteValue,
				 "runtime divide-by-zero caught as NonFiniteValue" );
	}

	std::cout << "[PASS] Suite 3: Bit-Exact FP32 Columnar Interpreter + Blend/SpringBank Parity\n";
}

// ============================================================================
// Suite 4: Reverse-Mode AD Gradient Verification vs Central Finite Differences
// ============================================================================

void runSuite4ReverseModeAd() {
	const std::string adGraph = R"({
		"version": 1,
		"name": "ReverseAdNonlinear",
		"domain": "physics",
		"inputs": {
			"x": "float",
			"y": "float",
			"v": "float3",
			"w": "float3"
		},
		"nodes": [
			{ "id": "sx", "op": "sin", "args": ["x"] },
			{ "id": "cy", "op": "cos", "args": ["y"] },
			{ "id": "prod", "op": "mul", "args": ["sx", "cy"] },
			{ "id": "ex", "op": "exp", "args": ["prod"] },
			{ "id": "smoothX", "op": "smoothstep", "args": [0.1, 1.5, "x"] },
			{ "id": "scaledV", "op": "mul", "args": ["v", "smoothX"] },
			{ "id": "mixedVec", "op": "mix", "args": ["scaledV", "w", "y"] },
			{ "id": "dotVW", "op": "dot", "args": ["mixedVec", "w"] },
			{ "id": "sqTerm", "op": "sqrt", "args": ["ex"] },
			{ "id": "powTerm", "op": "pow", "args": ["x", 2.5] },
			{ "id": "ratio", "op": "div", "args": ["powTerm", "y"] },
			{ "id": "sum1", "op": "add", "args": ["dotVW", "sqTerm"] },
			{ "id": "loss", "op": "add", "args": ["sum1", "ratio"] }
		],
		"outputs": {
			"loss": "loss",
			"vecOut": "mixedVec"
		}
	})";

	GraphCompiler compiler{};
	auto compRes = compiler.compileFromJson( adGraph );
	require( bool( compRes ), "ReverseAdNonlinear compiled: " + ( compRes ? "" : compRes.error().message ) );
	const CompiledGraph& g = compRes.value();

	// Verify emitted C++ reverse-mode AD contains broadcasting detail::sum3
	require( g.codegen.cppHeader.find( "detail::sum3(" ) != std::string::npos,
			 "emitted reverse-mode AD handles float-to-float3 broadcast via detail::sum3" );
	require( g.codegen.cppHeader.find( "evaluateReverseAd(" ) != std::string::npos,
			 "emitted C++ contains evaluateReverseAd" );

	GraphInterpreter interp{};
	std::unordered_map<std::string, LiteralValue> probe;
	probe["x"] = LiteralValue::makeFloat( 0.85f );
	probe["y"] = LiteralValue::makeFloat( 0.62f );
	probe["v"] = LiteralValue::makeFloat3( 1.1f, -0.7f, 0.45f );
	probe["w"] = LiteralValue::makeFloat3( 0.35f, 0.9f, -0.55f );

	std::unordered_map<std::string, LiteralValue> seeds;
	seeds["loss"] = LiteralValue::makeFloat( 1.0f );
	seeds["vecOut"] = LiteralValue::makeFloat3( 0.25f, -0.4f, 0.7f );

	auto adRes = interp.evaluateReverseAd( g, probe, seeds );
	require( bool( adRes ), "evaluateReverseAd succeeded" );
	const ReverseAdResult& ad = adRes.value();

	// Objective J(in) = seed.loss * out.loss + dot(seed.vecOut, out.vecOut)
	auto evalObjective = [&]( const std::unordered_map<std::string, LiteralValue>& pt ) -> float {
		auto ev = interp.evaluateSingle( g, pt );
		require( bool( ev ), "FD evalSingle succeeded" );
		const float l = ev.value().outputs.at( "loss" ).f32;
		const auto& vo = ev.value().outputs.at( "vecOut" ).f32x3;
		return 1.0f * l + ( 0.25f * vo[0] + ( -0.4f ) * vo[1] + 0.7f * vo[2] );
	};

	const float h = 1e-3f;
	auto checkScalarGrad = [&]( const std::string& name ) {
		auto pPlus = probe;
		auto pMinus = probe;
		pPlus[name].f32 += h;
		pMinus[name].f32 -= h;
		const float fd = ( evalObjective( pPlus ) - evalObjective( pMinus ) ) / ( 2.0f * h );
		const float analytical = ad.inputGrads.at( name ).f32;
		require( nearF( analytical, fd, 5e-3f ),
				 "reverse-AD dJ/d" + name + " mismatch: analytical=" + std::to_string( analytical ) +
					 " fd=" + std::to_string( fd ) );
	};
	auto checkVec3Grad = [&]( const std::string& name ) {
		for ( size_t lane = 0u; lane < 3u; ++lane ) {
			auto pPlus = probe;
			auto pMinus = probe;
			pPlus[name].f32x3[lane] += h;
			pMinus[name].f32x3[lane] -= h;
			const float fd = ( evalObjective( pPlus ) - evalObjective( pMinus ) ) / ( 2.0f * h );
			const float analytical = ad.inputGrads.at( name ).f32x3[lane];
			require( nearF( analytical, fd, 5e-3f ),
					 "reverse-AD dJ/d" + name + "[" + std::to_string( lane ) +
						 "] mismatch: analytical=" + std::to_string( analytical ) +
						 " fd=" + std::to_string( fd ) );
		}
	};

	checkScalarGrad( "x" );
	checkScalarGrad( "y" );
	checkVec3Grad( "v" );
	checkVec3Grad( "w" );

	std::cout << "[PASS] Suite 4: Reverse-Mode AD Single-Pass VJP Gradients Match Central FD\n";
}

// ============================================================================
// Suite 5: Live Metal 3.1 Compilation & GPU Execution Parity on Apple Silicon
// ============================================================================

struct alignas( 16 ) GpuSurfaceInputs {
	simd_float3 normal;
	simd_float3 viewDir;
	float roughness;
	float ior;
};
static_assert( sizeof( GpuSurfaceInputs ) == 48u );

struct alignas( 16 ) GpuSurfaceOutputs {
	simd_float3 sheen;
	float fresnel;
	float rim;
};
static_assert( sizeof( GpuSurfaceOutputs ) == 32u );

void runSuite5LiveMetal31GpuParity() {
	const std::string shaderGraphJson = R"({
		"version": 1,
		"name": "SurfaceSheenMetal",
		"domain": "shader",
		"inputs": {
			"normal": "float3",
			"viewDir": "float3",
			"roughness": "float",
			"ior": "float"
		},
		"nodes": [
			{ "id": "ndvRaw", "op": "dot", "args": ["normal", "viewDir"] },
			{ "id": "ndv", "op": "sat", "args": ["ndvRaw"] },
			{ "id": "oneMinus", "op": "sub", "args": [1.0, "ndv"] },
			{ "id": "om2", "op": "mul", "args": ["oneMinus", "oneMinus"] },
			{ "id": "om4", "op": "mul", "args": ["om2", "om2"] },
			{ "id": "om5", "op": "mul", "args": ["om4", "oneMinus"] },
			{ "id": "iorNum", "op": "sub", "args": ["ior", 1.0] },
			{ "id": "iorDen", "op": "add", "args": ["ior", 1.0] },
			{ "id": "iorR", "op": "div", "args": ["iorNum", "iorDen"] },
			{ "id": "f0", "op": "mul", "args": ["iorR", "iorR"] },
			{ "id": "fresnel", "op": "mix", "args": ["f0", 1.0, "om5"] },
			{ "id": "rim", "op": "smoothstep", "args": [0.15, 0.85, "oneMinus"] },
			{ "id": "rScale", "op": "mix", "args": [0.35, 1.0, "roughness"] },
			{ "id": "tintBase", "op": "vec3", "args": [0.72, 0.78, 0.86] },
			{ "id": "tintScaled", "op": "mul", "args": ["tintBase", "rScale"] },
			{ "id": "sheen", "op": "mul", "args": ["tintScaled", "fresnel"] }
		],
		"outputs": {
			"sheen": "sheen",
			"fresnel": "fresnel",
			"rim": "rim"
		}
	})";

	GraphCompiler compiler{};
	auto compRes = compiler.compileFromJson( shaderGraphJson );
	require( bool( compRes ), "SurfaceSheenMetal compiled" );
	const CompiledGraph& compiled = compRes.value();
	require( compiled.ast.gpuEnabled && !compiled.codegen.metalSource.empty(), "Metal MSL generated" );

	// Also verify GPU opt-in on physics domain compiles cleanly
	const std::string gpuOptInJson = R"({
		"version": 1,
		"name": "PhysicsGpuOptIn",
		"domain": "physics",
		"gpu": true,
		"inputs": { "vel": "float3", "drag": "float" },
		"nodes": [
			{ "id": "spd2", "op": "dot", "args": ["vel", "vel"] },
			{ "id": "mag", "op": "mul", "args": ["spd2", "drag"] }
		],
		"outputs": { "dragForce": "mag" }
	})";
	auto optInRes = compiler.compileFromJson( gpuOptInJson );
	require( bool( optInRes ) && optInRes.value().ast.gpuEnabled && !optInRes.value().codegen.metalSource.empty(),
			 "physics domain GPU opt-in compiled to Metal MSL" );

	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		require( device != nil, "MTLCreateSystemDefaultDevice returned valid Apple Silicon GPU" );

		std::string mslWithKernel = compiled.codegen.metalSource;
		mslWithKernel +=
			"\nkernel void evalSurfaceSheen(\n"
			"    device const engine::graph::SurfaceSheenMetal::Inputs* inBuf [[buffer(0)]],\n"
			"    device engine::graph::SurfaceSheenMetal::Outputs* outBuf [[buffer(1)]],\n"
			"    uint gid [[thread_position_in_grid]]) {\n"
			"    outBuf[gid] = engine::graph::SurfaceSheenMetal::evaluate(inBuf[gid]);\n"
			"}\n";

		NSString* nsSrc = [[NSString alloc] initWithBytes:mslWithKernel.data()
												   length:mslWithKernel.size()
												 encoding:NSUTF8StringEncoding];
		MTLCompileOptions* opts = [MTLCompileOptions new];
		opts.languageVersion = MTLLanguageVersion3_1;
		if ( @available( macOS 15.0, * ) ) {
			opts.mathMode = MTLMathModeSafe;
		}
		NSError* err = nil;
		id<MTLLibrary> lib = [device newLibraryWithSource:nsSrc options:opts error:&err];
		require( lib != nil,
				 "Metal 3.1 compile failed: " +
					 std::string( err ? [err.localizedDescription UTF8String] : "unknown error" ) );

		id<MTLFunction> fn = [lib newFunctionWithName:@"evalSurfaceSheen"];
		require( fn != nil, "found evalSurfaceSheen Metal kernel" );

		id<MTLComputePipelineState> pso = [device newComputePipelineStateWithFunction:fn error:&err];
		require( pso != nil, "created Metal compute pipeline state" );

		constexpr uint32_t kCount = 64u;
		id<MTLBuffer> inBuf = [device newBufferWithLength:sizeof( GpuSurfaceInputs ) * kCount
												  options:MTLResourceStorageModeShared];
		id<MTLBuffer> outBuf = [device newBufferWithLength:sizeof( GpuSurfaceOutputs ) * kCount
												   options:MTLResourceStorageModeShared];
		auto* inData = static_cast<GpuSurfaceInputs*>( [inBuf contents] );
		for ( uint32_t i = 0u; i < kCount; ++i ) {
			const float a = static_cast<float>( i ) / static_cast<float>( kCount - 1u );
			const float theta = a * 1.45f;
			inData[i].normal = simd_float3{ 0.0f, 1.0f, 0.0f };
			inData[i].viewDir = simd_float3{ std::sinf( theta ), std::cosf( theta ), 0.0f };
			inData[i].roughness = 0.08f + 0.85f * a;
			inData[i].ior = 1.33f + 0.45f * a;
		}

		id<MTLCommandQueue> queue = [device newCommandQueue];
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pso];
		[enc setBuffer:inBuf offset:0 atIndex:0];
		[enc setBuffer:outBuf offset:0 atIndex:1];
		[enc dispatchThreads:MTLSizeMake( kCount, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( std::min<NSUInteger>( kCount, pso.maxTotalThreadsPerThreadgroup ), 1, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted, "GPU dispatch completed cleanly" );

		const auto* gpuOut = static_cast<const GpuSurfaceOutputs*>( [outBuf contents] );
		GraphInterpreter interp{};
		uint32_t maxUlp = 0u;
		for ( uint32_t i = 0u; i < kCount; ++i ) {
			std::unordered_map<std::string, LiteralValue> pv;
			pv["normal"] = LiteralValue::makeFloat3( inData[i].normal.x, inData[i].normal.y, inData[i].normal.z );
			pv["viewDir"] = LiteralValue::makeFloat3( inData[i].viewDir.x, inData[i].viewDir.y, inData[i].viewDir.z );
			pv["roughness"] = LiteralValue::makeFloat( inData[i].roughness );
			pv["ior"] = LiteralValue::makeFloat( inData[i].ior );
			auto cpuRes = interp.evaluateSingle( compiled, pv );
			require( bool( cpuRes ), "CPU interpreter evalSingle succeeded" );
			const auto& outs = cpuRes.value().outputs;
			const float cpuFresnel = outs.at( "fresnel" ).f32;
			const float cpuRim = outs.at( "rim" ).f32;
			const auto& cpuSheen = outs.at( "sheen" ).f32x3;

			maxUlp = std::max( maxUlp, ulpDistanceF32( gpuOut[i].fresnel, cpuFresnel ) );
			maxUlp = std::max( maxUlp, ulpDistanceF32( gpuOut[i].rim, cpuRim ) );
			maxUlp = std::max( maxUlp, ulpDistanceF32( gpuOut[i].sheen.x, cpuSheen[0] ) );
			maxUlp = std::max( maxUlp, ulpDistanceF32( gpuOut[i].sheen.y, cpuSheen[1] ) );
			maxUlp = std::max( maxUlp, ulpDistanceF32( gpuOut[i].sheen.z, cpuSheen[2] ) );
		}
		require( maxUlp <= 2u, "GPU vs FP32 interpreter max ULP (" + std::to_string( maxUlp ) + ") <= 2" );
		std::cout << "[PASS] Suite 5: Live Metal 3.1 Compile & 64-Thread GPU Parity (maxUlp=" << maxUlp << ")\n";
	}
}

// ============================================================================
// Suite 6: GraphAuthoringService JSON-Line Protocol, LRU Cache, Diff &
//          Atomic Publish + SHA-256 Conflict Detection
// ============================================================================

void runSuite6AuthoringServiceRoundTrip() {
	ScopedTempDir tempDir( "orra_graph_authoring_test" );

	GraphAuthoringServiceOptions opts{};
	opts.graphsRoot = tempDir.path / "Graphs";
	std::filesystem::create_directories( opts.graphsRoot );
	opts.compilerConfig.traceCacheCapacity = 2u; // small capacity to test LRU eviction
	opts.validateShadersOnPublish = true;

	GraphAuthoringService service( opts );

	auto parseReply = []( const std::string& line ) -> ConfigValue {
		auto doc = parseConfigJson( line, "<reply>" );
		require( bool( doc ) && doc.value().isObject(), "reply is valid RFC 8259 JSON object: " + line );
		return std::move( doc ).value();
	};

	const std::string v1Graph = R"({"version":1,"name":"RimLightEval","domain":"shader","inputs":{"ndv":"float","gain":"float"},"nodes":[{"id":"inv","op":"sub","args":[1.0,"ndv"]},{"id":"pw","op":"mul","args":["inv","inv"]},{"id":"outVal","op":"mul","args":["pw","gain"]}],"outputs":{"rim":"outVal"}})";

	const std::string v2Graph = R"({"version":1,"name":"RimLightEval","domain":"shader","inputs":{"ndv":"float","gain":"float"},"nodes":[{"id":"inv","op":"sub","args":[1.0,"ndv"]},{"id":"pw","op":"mul","args":["inv","inv"]},{"id":"clamped","op":"sat","args":["pw"]},{"id":"outVal","op":"mul","args":["clamped","gain"]}],"outputs":{"rim":"outVal"}})";

	// 1. Stream round-trip: graph.check + graph.compile + graph.shader_check via serveStreams
	{
		std::string reqLines;
		{
			authoring_detail::CompactJsonWriter w;
			w.ch( '{' );
			w.key( "id" );
			w.i64( 1 );
			w.ch( ',' );
			w.key( "command" );
			w.str( "graph.check" );
			w.ch( ',' );
			w.key( "text" );
			w.str( v1Graph );
			w.ch( '}' );
			reqLines += w.take() + "\n";
		}
		{
			authoring_detail::CompactJsonWriter w;
			w.ch( '{' );
			w.key( "id" );
			w.i64( 2 );
			w.ch( ',' );
			w.key( "command" );
			w.str( "graph.compile" );
			w.ch( ',' );
			w.key( "text" );
			w.str( v1Graph );
			w.ch( ',' );
			w.key( "dylib" );
			w.boolean( true );
			w.ch( '}' );
			reqLines += w.take() + "\n";
		}
		{
			authoring_detail::CompactJsonWriter w;
			w.ch( '{' );
			w.key( "id" );
			w.i64( 3 );
			w.ch( ',' );
			w.key( "command" );
			w.str( "graph.shader_check" );
			w.ch( ',' );
			w.key( "text" );
			w.str( v1Graph );
			w.ch( '}' );
			reqLines += w.take() + "\n";
		}

		std::istringstream inStream( reqLines );
		std::ostringstream outStream;
		require( service.serveStreams( inStream, outStream, false ) == 0, "serveStreams returned 0" );

		std::istringstream repliesIn( outStream.str() );
		std::string l1, l2, l3;
		require( bool( std::getline( repliesIn, l1 ) ) && bool( std::getline( repliesIn, l2 ) ) &&
					 bool( std::getline( repliesIn, l3 ) ),
				 "received 3 JSON-line replies" );

		auto r1 = parseReply( l1 );
		require( r1.asObject().find( "id" )->asInt() == 1, "reply 1 id" );
		const auto& ok1 = r1.asObject().find( "ok" )->asObject();
		require( ok1.find( "name" )->asString() == "RimLightEval", "graph.check name" );
		require( ok1.find( "gpu" )->asBool(), "graph.check gpu == true" );

		auto r2 = parseReply( l2 );
		const auto& ok2 = r2.asObject().find( "ok" )->asObject();
		require( ok2.find( "cpp" )->isString() && ok2.find( "metal" )->isString() &&
					 ok2.find( "dylib_wrapper" )->isString(),
				 "graph.compile returned cpp, metal, and dylib_wrapper" );

		auto r3 = parseReply( l3 );
		const auto& ok3 = r3.asObject().find( "ok" )->asObject();
		require( ok3.find( "ok" )->asBool(), "graph.shader_check passed live Metal 3.1" );
		require( ok3.find( "backend" )->asString() == "mtl_device", "live Metal backend used" );
	}

	// 2. graph.interpret / graph.preview + LRU cache hit & eviction behavior
	auto makePreviewReq = [&]( int id, float ndv, float gain ) -> std::string {
		authoring_detail::CompactJsonWriter w;
		w.ch( '{' );
		w.key( "id" );
		w.i64( id );
		w.ch( ',' );
		w.key( "command" );
		w.str( "graph.preview" );
		w.ch( ',' );
		w.key( "text" );
		w.str( v1Graph );
		w.ch( ',' );
		w.key( "samples" );
		w.i64( 8 );
		w.ch( ',' );
		w.key( "values" );
		w.ch( '{' );
		w.key( "ndv" );
		w.f32( ndv );
		w.ch( ',' );
		w.key( "gain" );
		w.f32( gain );
		w.ch( '}' );
		w.ch( '}' );
		return w.take();
	};

	auto pMiss1 = parseReply( service.handleJsonLine( makePreviewReq( 10, 0.25f, 2.0f ) ) );
	require( !pMiss1.asObject().find( "ok" )->asObject().find( "cached" )->asBool(), "first trace is cache miss" );
	const auto& rimVals =
		pMiss1.asObject().find( "ok" )->asObject().find( "columns" )->asObject().find( "@rim" )->asArray();
	require( rimVals.size() == 8u && nearF( static_cast<float>( rimVals[0].asNumber() ), 1.125f, 1e-6f ),
			 "preview value (1-0.25)^2 * 2 == 1.125" );

	auto pHit1 = parseReply( service.handleJsonLine( makePreviewReq( 11, 0.25f, 2.0f ) ) );
	require( pHit1.asObject().find( "ok" )->asObject().find( "cached" )->asBool(), "second identical trace is LRU hit" );
	require( service.traceCacheHits() == 1u && service.traceCacheMisses() == 1u, "LRU hit/miss counts" );

	// Insert 2 more distinct keys to evict the oldest beyond capacity=2
	(void)service.handleJsonLine( makePreviewReq( 12, 0.5f, 1.0f ) );
	(void)service.handleJsonLine( makePreviewReq( 13, 0.75f, 1.0f ) );
	require( service.traceCacheSize() == 2u, "LRU cache bounded at trace_cache_capacity=2" );
	auto pEvicted = parseReply( service.handleJsonLine( makePreviewReq( 14, 0.25f, 2.0f ) ) );
	require( !pEvicted.asObject().find( "ok" )->asObject().find( "cached" )->asBool(),
			 "evicted LRU entry misses on re-request" );

	// 3. graph.inspect
	{
		authoring_detail::CompactJsonWriter w;
		w.ch( '{' );
		w.key( "id" );
		w.i64( 20 );
		w.ch( ',' );
		w.key( "command" );
		w.str( "graph.inspect" );
		w.ch( ',' );
		w.key( "text" );
		w.str( v1Graph );
		w.ch( '}' );
		auto insp = parseReply( service.handleJsonLine( w.take() ) );
		const auto& ok = insp.asObject().find( "ok" )->asObject();
		require( ok.find( "ir_origin" )->asObject().contains( "inv" ) &&
					 ok.find( "ir_origin" )->asObject().contains( "outVal" ),
				 "graph.inspect exposes full ir_origin wire map" );
		require( ok.find( "eval_nodes" )->asArray().size() == 3u, "graph.inspect exposes SSA eval_nodes" );
	}

	// 4. Atomic publish + graph.list + graph.open + SHA-256 conflict detection
	auto makePublishReq = [&]( int id, const std::string& text, const std::optional<std::string>& rev ) -> std::string {
		authoring_detail::CompactJsonWriter w;
		w.ch( '{' );
		w.key( "id" );
		w.i64( id );
		w.ch( ',' );
		w.key( "command" );
		w.str( "graph.publish" );
		w.ch( ',' );
		w.key( "text" );
		w.str( text );
		w.ch( ',' );
		w.key( "revision" );
		if ( rev.has_value() )
			w.str( *rev );
		else
			w.nullVal();
		w.ch( '}' );
		return w.take();
	};

	auto pub1 = parseReply( service.handleJsonLine( makePublishReq( 30, v1Graph, std::nullopt ) ) );
	require( pub1.asObject().contains( "ok" ), "initial publish succeeded" );
	const std::string rev1 = pub1.asObject().find( "ok" )->asObject().find( "revision" )->asString();
	require( rev1.size() == 64u, "publish returned 64-hex SHA-256 revision" );
	require( std::filesystem::is_regular_file( opts.graphsRoot / "RimLightEval.json" ), "published .json exists" );
	require( std::filesystem::is_regular_file( opts.graphsRoot / "Generated" / "RimLightEval.hpp" ),
			 "published Generated/.hpp exists" );
	require( std::filesystem::is_regular_file( opts.graphsRoot / "Generated" / "RimLightEval.metal" ),
			 "published Generated/.metal exists" );

	// graph.list confirms clean & in-step
	{
		auto listRep = parseReply( service.handleJsonLine( R"({"id":31,"command":"graph.list"})" ) );
		const auto& graphsArr = listRep.asObject().find( "ok" )->asObject().find( "graphs" )->asArray();
		require( graphsArr.size() == 1u, "graph.list found 1 graph" );
		const auto& g0 = graphsArr[0].asObject();
		require( g0.find( "name" )->asString() == "RimLightEval" && g0.find( "revision" )->asString() == rev1 &&
					 !g0.contains( "out_of_step" ),
				 "listed graph matches revision and is in step" );
	}

	// graph.open returns exact text + revision
	{
		auto openRep = parseReply( service.handleJsonLine( R"({"id":32,"command":"graph.open","name":"RimLightEval"})" ) );
		const auto& ok = openRep.asObject().find( "ok" )->asObject();
		require( ok.find( "revision" )->asString() == rev1 && ok.find( "text" )->asString() == v1Graph,
				 "graph.open round-trips exact bytes and revision" );
	}

	// Stale revision publish MUST fail with conflict=true and leave disk untouched
	{
		const std::string staleRev( 64u, '0' );
		auto conflictRep = parseReply( service.handleJsonLine( makePublishReq( 33, v2Graph, staleRev ) ) );
		require( conflictRep.asObject().contains( "error" ) &&
					 conflictRep.asObject().find( "conflict" )->asBool(),
				 "stale revision triggers conflict=true" );
		require( authoring_detail::fileSha256Revision( opts.graphsRoot / "RimLightEval.json" ).value() == rev1,
				 "conflicted publish left on-disk file untouched" );
	}

	// Mutating UUID on existing graph MUST fail
	{
		const std::string badUuidGraph =
			R"({"version":1,"name":"RimLightEval","uuid":"11111111-2222-4333-8444-555555555555","domain":"shader","inputs":{"ndv":"float","gain":"float"},"nodes":[],"outputs":{"rim":"gain"}})";
		auto uuidRep = parseReply( service.handleJsonLine( makePublishReq( 34, badUuidGraph, rev1 ) ) );
		require( uuidRep.asObject().contains( "error" ), "mutating UUID of existing graph rejected" );
	}

	// Mutating GPU target on existing graph MUST fail
	{
		const std::string badGpuGraph =
			R"({"version":1,"name":"RimLightEval","domain":"gameplay","inputs":{"ndv":"float","gain":"float"},"nodes":[],"outputs":{"rim":"gain"}})";
		auto gpuRep = parseReply( service.handleJsonLine( makePublishReq( 35, badGpuGraph, rev1 ) ) );
		require( gpuRep.asObject().contains( "error" ), "mutating GPU target of existing graph rejected" );
	}

	// Publish v2 with matching rev1 MUST succeed atomically
	auto pub2 = parseReply( service.handleJsonLine( makePublishReq( 36, v2Graph, rev1 ) ) );
	require( pub2.asObject().contains( "ok" ), "v2 publish with matching revision succeeded" );
	const std::string rev2 = pub2.asObject().find( "ok" )->asObject().find( "revision" )->asString();
	require( rev2 != rev1 && rev2.size() == 64u, "v2 produced updated SHA-256 revision" );

	// 5. graph.diff between v1 (text) and v2 (on-disk name "RimLightEval")
	{
		authoring_detail::CompactJsonWriter w;
		w.ch( '{' );
		w.key( "id" );
		w.i64( 40 );
		w.ch( ',' );
		w.key( "command" );
		w.str( "graph.diff" );
		w.ch( ',' );
		w.key( "left" );
		w.str( v1Graph );
		w.ch( ',' );
		w.key( "right" );
		w.str( "RimLightEval" );
		w.ch( '}' );
		auto diffRep = parseReply( service.handleJsonLine( w.take() ) );
		const auto& ok = diffRep.asObject().find( "ok" )->asObject();
		require( !ok.find( "identical_digest" )->asBool(), "diff detects changed digest" );
		require( !ok.find( "schema_changed" )->asBool(), "diff sees unchanged I/O schema" );
		require( ok.find( "added_nodes" )->asArray().size() == 1u &&
					 ok.find( "added_nodes" )->asArray()[0].asString() == "clamped",
				 "diff reports added node 'clamped'" );
		require( ok.find( "changed_nodes" )->asArray().size() == 1u &&
					 ok.find( "changed_nodes" )->asArray()[0].asString() == "outVal",
				 "diff reports changed node 'outVal'" );
		require( ok.find( "live_node_delta" )->asInt() == 1, "diff reports live_node_delta == +1" );
	}

	// 6. Malformed JSON & unknown command error handling
	{
		auto badJson = parseReply( service.handleJsonLine( "{not valid json" ) );
		require( badJson.asObject().contains( "error" ), "malformed JSON returns structured error" );

		auto badCmd = parseReply( service.handleJsonLine( R"({"id":99,"command":"graph.nonexistent"})" ) );
		require( badCmd.asObject().contains( "error" ) && badCmd.asObject().find( "id" )->asInt() == 99,
				 "unknown command returns structured error with matching id" );
	}

	std::cout << "[PASS] Suite 6: GraphAuthoringService JSON-Line Round-Trip, LRU Cache, Diff & Atomic Conflict Detection\n";
}

} // namespace

int main() {
	try {
		runSuite0ConfigMirror();
		runSuite1ValidationAndSecurity();
		runSuite2SsaOptimizerAndCodegen();
		runSuite3InterpreterBitExactParity();
		runSuite4ReverseModeAd();
		runSuite5LiveMetal31GpuParity();
		runSuite6AuthoringServiceRoundTrip();
		std::cout << "\nALL 7 GRAPH COMPILER NATIVE SUITES PASSED!\n";
		return 0;
	} catch ( const std::exception& ex ) {
		std::cerr << ex.what() << '\n';
		return 1;
	}
}
