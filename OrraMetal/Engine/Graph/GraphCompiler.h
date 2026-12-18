#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Extensibility/CrossPlatformI18nReflectionAndScripting.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Graph/Blend.hpp"
#include "Engine/Graph/Program.hpp"
#include "Engine/Graph/Spring.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <limits>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine::graph {

// ============================================================================
// Pure C++20 Typed Graph Compiler, SSA IR & Authoring Contracts
//
// Mirrored Engine Config:
//   Engine/Config/Graph/graph_compiler_config.json  (schema_version: 1)
//
// Invariants:
//   - Only typed values, ports, and validated operators occur in a graph.
//   - Zero host-code fragments, paths, includes, or free-form strings from
//     a graph are ever emitted into generated C++20 or Metal 3.1 MSL.
//   - 100% engine-generic (zero game-specific paths or symbols).
// ============================================================================

inline constexpr std::array<uint8_t, 16> kGraphFamilyUuidBytes = {
	0x97u, 0x59u, 0x93u, 0xeeu, 0xf0u, 0x05u, 0x46u, 0xfbu,
	0xa4u, 0xf0u, 0x60u, 0xd1u, 0x92u, 0x5eu, 0x0bu, 0xcbu,
};

inline constexpr uint32_t kCompilerDylibAbiMagic = 0x4F524744u; // 'ORGD'
inline constexpr uint32_t kCompilerDylibAbiVersion = 1u;

// ============================================================================
// Strict Mirrored Engine Config (Graph/graph_compiler_config.json)
// ============================================================================

struct GraphCompilerConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;
	uint32_t maxGraphBytes = 1048576u;
	uint32_t maxInputs = 128u;
	uint32_t maxOutputs = 128u;
	uint32_t maxNodes = 512u;
	uint32_t maxStates = 64u;
	uint32_t maxSprings = 64u;
	uint32_t maxEvents = 32u;
	uint32_t maxDependencyDepth = 128u;
	uint32_t maxIdentifierLength = 63u;
	uint32_t maxOptimizerIterations = 16u;
	bool enableConstantFolding = true;
	bool enableAlgebraicSimplification = true;
	bool enableCse = true;
	bool enableReciprocalCse = true;
	bool enableFmaFusion = true;
	bool enableDce = true;
	bool emitNeonBatch = true;
	bool emitSoaBatch = true;
	bool emitForwardAd = true;
	bool emitReverseAd = true;
	bool emitDylibAbi = true;
	std::string defaultNamespace = "engine::graph";
	uint32_t previewSampleCount = 121u;
	uint32_t previewSampleHz = 60u;
	uint32_t stateSubstepsPerSample = 2u;
	float springSettleEps = 1e-5f;
	uint32_t interpreterUlpTolerance = 2u;
	uint32_t maxPreviewKeys = 4096u;
	uint32_t traceCacheCapacity = 64u;
	uint32_t keptPreviewBinaries = 400u;
	uint32_t compileTimeoutSec = 60u;
	uint32_t previewExecTimeoutSec = 5u;

	[[nodiscard]] bool operator==( const GraphCompilerConfig& ) const = default;

	[[nodiscard]] static engine::core::ConfigResult<GraphCompilerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		GraphCompilerConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.maxGraphBytes = r.requireUint( "max_graph_bytes", 1024u, 64u * 1024u * 1024u );
		cfg.maxInputs = r.requireUint( "max_inputs", 1u, 1024u );
		cfg.maxOutputs = r.requireUint( "max_outputs", 1u, 1024u );
		cfg.maxNodes = r.requireUint( "max_nodes", 1u, 16384u );
		cfg.maxStates = r.requireUint( "max_states", 1u, 64u );
		cfg.maxSprings = r.requireUint( "max_springs", 1u, 64u );
		cfg.maxEvents = r.requireUint( "max_events", 1u, 256u );
		cfg.maxDependencyDepth = r.requireUint( "max_dependency_depth", 1u, 1024u );
		cfg.maxIdentifierLength = r.requireUint( "max_identifier_length", 8u, 128u );
		cfg.maxOptimizerIterations = r.requireUint( "max_optimizer_iterations", 1u, 128u );
		cfg.enableConstantFolding = r.requireBool( "enable_constant_folding" );
		cfg.enableAlgebraicSimplification = r.requireBool( "enable_algebraic_simplification" );
		cfg.enableCse = r.requireBool( "enable_cse" );
		cfg.enableReciprocalCse = r.requireBool( "enable_reciprocal_cse" );
		cfg.enableFmaFusion = r.requireBool( "enable_fma_fusion" );
		cfg.enableDce = r.requireBool( "enable_dce" );
		cfg.emitNeonBatch = r.requireBool( "emit_neon_batch" );
		cfg.emitSoaBatch = r.requireBool( "emit_soa_batch" );
		cfg.emitForwardAd = r.requireBool( "emit_forward_ad" );
		cfg.emitReverseAd = r.requireBool( "emit_reverse_ad" );
		cfg.emitDylibAbi = r.requireBool( "emit_dylib_abi" );
		cfg.defaultNamespace = r.requireString( "default_namespace" );
		cfg.previewSampleCount = r.requireUint( "preview_sample_count", 1u, 65536u );
		cfg.previewSampleHz = r.requireUint( "preview_sample_hz", 1u, 1000u );
		cfg.stateSubstepsPerSample = r.requireUint( "state_substeps_per_sample", 1u, 32u );
		cfg.springSettleEps = r.requireFloat( "spring_settle_eps", 1e-7f, 0.1f );
		cfg.interpreterUlpTolerance = r.requireUint( "interpreter_ulp_tolerance", 0u, 64u );
		cfg.maxPreviewKeys = r.requireUint( "max_preview_keys", 1u, 65536u );
		cfg.traceCacheCapacity = r.requireUint( "trace_cache_capacity", 1u, 4096u );
		cfg.keptPreviewBinaries = r.requireUint( "kept_preview_binaries", 1u, 16384u );
		cfg.compileTimeoutSec = r.requireUint( "compile_timeout_sec", 1u, 3600u );
		cfg.previewExecTimeoutSec = r.requireUint( "preview_exec_timeout_sec", 1u, 600u );

		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<GraphCompilerConfig>( std::move( st ).error() );
		return engine::core::configOk<GraphCompilerConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const GraphCompilerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<GraphCompilerConfig>( "Graph/GraphCompiler" );
	}
};

// ============================================================================
// Graph Domain, Value Type & Operator Definitions
// ============================================================================

enum class GraphDomain : uint8_t {
	Gameplay = 0u,
	Ai,
	Animation,
	Audio,
	Shader,
	Lighting,
	Vfx,
	Physics,
	Combat,
	Environment,
	Placement,
	Behavior,
};

inline constexpr std::array<GraphDomain, 12> kAllGraphDomains = {
	GraphDomain::Gameplay, GraphDomain::Ai,          GraphDomain::Animation, GraphDomain::Audio,
	GraphDomain::Shader,   GraphDomain::Lighting,    GraphDomain::Vfx,       GraphDomain::Physics,
	GraphDomain::Combat,   GraphDomain::Environment, GraphDomain::Placement, GraphDomain::Behavior,
};

[[nodiscard]] constexpr std::string_view graphDomainName( GraphDomain d ) noexcept {
	switch ( d ) {
		case GraphDomain::Gameplay:
			return "gameplay";
		case GraphDomain::Ai:
			return "ai";
		case GraphDomain::Animation:
			return "animation";
		case GraphDomain::Audio:
			return "audio";
		case GraphDomain::Shader:
			return "shader";
		case GraphDomain::Lighting:
			return "lighting";
		case GraphDomain::Vfx:
			return "vfx";
		case GraphDomain::Physics:
			return "physics";
		case GraphDomain::Combat:
			return "combat";
		case GraphDomain::Environment:
			return "environment";
		case GraphDomain::Placement:
			return "placement";
		case GraphDomain::Behavior:
			return "behavior";
	}
	return "gameplay";
}

[[nodiscard]] constexpr bool isGameplayExecDomain( GraphDomain d ) noexcept {
	return d == GraphDomain::Gameplay || d == GraphDomain::Behavior;
}

[[nodiscard]] constexpr std::optional<GraphDomain> parseGraphDomain( std::string_view s ) noexcept {
	for ( const GraphDomain d : kAllGraphDomains ) {
		if ( graphDomainName( d ) == s )
			return d;
	}
	return std::nullopt;
}

[[nodiscard]] constexpr bool isDefaultGpuDomain( GraphDomain d ) noexcept {
	return d == GraphDomain::Shader || d == GraphDomain::Lighting || d == GraphDomain::Vfx;
}

[[nodiscard]] constexpr bool isGpuOptInDomain( GraphDomain d ) noexcept {
	return d == GraphDomain::Placement || d == GraphDomain::Environment || d == GraphDomain::Physics ||
		   d == GraphDomain::Ai;
}

enum class ValueType : uint8_t {
	Float = 0u,
	Float3,
	Uint,
	Bool,
};

inline constexpr std::array<ValueType, 4> kAllValueTypes = {
	ValueType::Float,
	ValueType::Float3,
	ValueType::Uint,
	ValueType::Bool,
};

[[nodiscard]] constexpr std::string_view valueTypeName( ValueType t ) noexcept {
	switch ( t ) {
		case ValueType::Float:
			return "float";
		case ValueType::Float3:
			return "float3";
		case ValueType::Uint:
			return "uint";
		case ValueType::Bool:
			return "bool";
	}
	return "float";
}

[[nodiscard]] constexpr std::optional<ValueType> parseValueType( std::string_view s ) noexcept {
	if ( s == "float" )
		return ValueType::Float;
	if ( s == "float3" )
		return ValueType::Float3;
	if ( s == "uint" )
		return ValueType::Uint;
	if ( s == "bool" )
		return ValueType::Bool;
	return std::nullopt;
}

[[nodiscard]] constexpr std::string_view cppTypeName( ValueType t ) noexcept {
	switch ( t ) {
		case ValueType::Float:
			return "float";
		case ValueType::Float3:
			return "simd_float3";
		case ValueType::Uint:
			return "uint32_t";
		case ValueType::Bool:
			return "bool";
	}
	return "float";
}

[[nodiscard]] constexpr std::string_view metalTypeName( ValueType t ) noexcept {
	switch ( t ) {
		case ValueType::Float:
			return "float";
		case ValueType::Float3:
			return "float3";
		case ValueType::Uint:
			return "uint";
		case ValueType::Bool:
			return "bool";
	}
	return "float";
}

enum class NodeOp : uint8_t {
	// Unary (15)
	Sat = 0u,
	Abs,
	Neg,
	Sqrt,
	Exp,
	Log,
	Sin,
	Cos,
	Not,
	X,
	Y,
	Z,
	Floor,
	Ceil,
	Round,
	// Binary (16)
	Add,
	Sub,
	Mul,
	Div,
	Min,
	Max,
	Pow,
	Dot,
	Lt,
	Le,
	Gt,
	Ge,
	Eq,
	Ne,
	And,
	Or,
	// Ternary authored (5)
	Mix,
	Clamp,
	Smoothstep,
	Select,
	Vec3,
	// Optimizer-synthesized ternary IR ops (5)
	Fma,
	Fms,
	Fnma,
	MixConst,
	SmoothstepConst,
	// Gameplay control-flow & stateful nodes (7)
	Branch,
	Sequence,
	ForLoop,
	Gate,
	DoOnce,
	Delay,
	Counter,
	// Gameplay ECS & engine action nodes (7)
	GetComponent,
	SetComponent,
	EmitEvent,
	ApplyImpulse,
	RaycastQuery,
	PlayAnimTrigger,
	CallScript,
};

inline constexpr std::array<NodeOp, 50> kAuthoredNodeOps = {
	NodeOp::Sat,         NodeOp::Abs,          NodeOp::Neg,             NodeOp::Sqrt,         NodeOp::Exp,
	NodeOp::Log,         NodeOp::Sin,          NodeOp::Cos,             NodeOp::Not,          NodeOp::X,
	NodeOp::Y,           NodeOp::Z,            NodeOp::Floor,           NodeOp::Ceil,         NodeOp::Round,
	NodeOp::Add,         NodeOp::Sub,          NodeOp::Mul,             NodeOp::Div,          NodeOp::Min,
	NodeOp::Max,         NodeOp::Pow,          NodeOp::Dot,             NodeOp::Lt,           NodeOp::Le,
	NodeOp::Gt,          NodeOp::Ge,           NodeOp::Eq,              NodeOp::Ne,           NodeOp::And,
	NodeOp::Or,          NodeOp::Mix,          NodeOp::Clamp,           NodeOp::Smoothstep,   NodeOp::Select,
	NodeOp::Vec3,        NodeOp::Branch,       NodeOp::Sequence,        NodeOp::ForLoop,      NodeOp::Gate,
	NodeOp::DoOnce,      NodeOp::Delay,        NodeOp::Counter,         NodeOp::GetComponent, NodeOp::SetComponent,
	NodeOp::EmitEvent,   NodeOp::ApplyImpulse, NodeOp::RaycastQuery,    NodeOp::PlayAnimTrigger, NodeOp::CallScript,
};

[[nodiscard]] constexpr std::string_view nodeOpName( NodeOp op ) noexcept {
	switch ( op ) {
		case NodeOp::Sat:
			return "sat";
		case NodeOp::Abs:
			return "abs";
		case NodeOp::Neg:
			return "neg";
		case NodeOp::Sqrt:
			return "sqrt";
		case NodeOp::Exp:
			return "exp";
		case NodeOp::Log:
			return "log";
		case NodeOp::Sin:
			return "sin";
		case NodeOp::Cos:
			return "cos";
		case NodeOp::Not:
			return "not";
		case NodeOp::X:
			return "x";
		case NodeOp::Y:
			return "y";
		case NodeOp::Z:
			return "z";
		case NodeOp::Floor:
			return "floor";
		case NodeOp::Ceil:
			return "ceil";
		case NodeOp::Round:
			return "round";
		case NodeOp::Add:
			return "add";
		case NodeOp::Sub:
			return "sub";
		case NodeOp::Mul:
			return "mul";
		case NodeOp::Div:
			return "div";
		case NodeOp::Min:
			return "min";
		case NodeOp::Max:
			return "max";
		case NodeOp::Pow:
			return "pow";
		case NodeOp::Dot:
			return "dot";
		case NodeOp::Lt:
			return "lt";
		case NodeOp::Le:
			return "le";
		case NodeOp::Gt:
			return "gt";
		case NodeOp::Ge:
			return "ge";
		case NodeOp::Eq:
			return "eq";
		case NodeOp::Ne:
			return "ne";
		case NodeOp::And:
			return "and";
		case NodeOp::Or:
			return "or";
		case NodeOp::Mix:
			return "mix";
		case NodeOp::Clamp:
			return "clamp";
		case NodeOp::Smoothstep:
			return "smoothstep";
		case NodeOp::Select:
			return "select";
		case NodeOp::Vec3:
			return "vec3";
		case NodeOp::Fma:
			return "fma";
		case NodeOp::Fms:
			return "fms";
		case NodeOp::Fnma:
			return "fnma";
		case NodeOp::MixConst:
			return "mix_const";
		case NodeOp::SmoothstepConst:
			return "smoothstep_const";
		case NodeOp::Branch:
			return "branch";
		case NodeOp::Sequence:
			return "sequence";
		case NodeOp::ForLoop:
			return "for_loop";
		case NodeOp::Gate:
			return "gate";
		case NodeOp::DoOnce:
			return "do_once";
		case NodeOp::Delay:
			return "delay";
		case NodeOp::Counter:
			return "counter";
		case NodeOp::GetComponent:
			return "get_component";
		case NodeOp::SetComponent:
			return "set_component";
		case NodeOp::EmitEvent:
			return "emit_event";
		case NodeOp::ApplyImpulse:
			return "apply_impulse";
		case NodeOp::RaycastQuery:
			return "raycast_query";
		case NodeOp::PlayAnimTrigger:
			return "play_anim_trigger";
		case NodeOp::CallScript:
			return "call_script";
	}
	return "unknown";
}

[[nodiscard]] constexpr bool isGameplayNodeOp( NodeOp op ) noexcept {
	switch ( op ) {
		case NodeOp::Branch:
		case NodeOp::Sequence:
		case NodeOp::ForLoop:
		case NodeOp::Gate:
		case NodeOp::DoOnce:
		case NodeOp::Delay:
		case NodeOp::Counter:
		case NodeOp::GetComponent:
		case NodeOp::SetComponent:
		case NodeOp::EmitEvent:
		case NodeOp::ApplyImpulse:
		case NodeOp::RaycastQuery:
		case NodeOp::PlayAnimTrigger:
		case NodeOp::CallScript:
			return true;
		default:
			return false;
	}
}

[[nodiscard]] constexpr bool isStatefulGameplayOp( NodeOp op ) noexcept {
	return op == NodeOp::Gate || op == NodeOp::DoOnce || op == NodeOp::Delay || op == NodeOp::Counter ||
		   op == NodeOp::RaycastQuery;
}

[[nodiscard]] constexpr uint8_t nodeOpArity( NodeOp op ) noexcept {
	switch ( op ) {
		case NodeOp::Sat:
		case NodeOp::Abs:
		case NodeOp::Neg:
		case NodeOp::Sqrt:
		case NodeOp::Exp:
		case NodeOp::Log:
		case NodeOp::Sin:
		case NodeOp::Cos:
		case NodeOp::Not:
		case NodeOp::X:
		case NodeOp::Y:
		case NodeOp::Z:
		case NodeOp::Floor:
		case NodeOp::Ceil:
		case NodeOp::Round:
		case NodeOp::GetComponent:
			return 1u;
		case NodeOp::Add:
		case NodeOp::Sub:
		case NodeOp::Mul:
		case NodeOp::Div:
		case NodeOp::Min:
		case NodeOp::Max:
		case NodeOp::Pow:
		case NodeOp::Dot:
		case NodeOp::Lt:
		case NodeOp::Le:
		case NodeOp::Gt:
		case NodeOp::Ge:
		case NodeOp::Eq:
		case NodeOp::Ne:
		case NodeOp::And:
		case NodeOp::Or:
		case NodeOp::Sequence:
		case NodeOp::DoOnce:
		case NodeOp::CallScript:
			return 2u;
		case NodeOp::Mix:
		case NodeOp::Clamp:
		case NodeOp::Smoothstep:
		case NodeOp::Select:
		case NodeOp::Vec3:
		case NodeOp::Fma:
		case NodeOp::Fms:
		case NodeOp::Fnma:
		case NodeOp::MixConst:
		case NodeOp::SmoothstepConst:
		case NodeOp::Branch:
		case NodeOp::Gate:
		case NodeOp::Delay:
		case NodeOp::Counter:
		case NodeOp::SetComponent:
		case NodeOp::EmitEvent:
		case NodeOp::ApplyImpulse:
		case NodeOp::RaycastQuery:
		case NodeOp::PlayAnimTrigger:
			return 3u;
		case NodeOp::ForLoop:
			return 4u;
	}
	return 0u;
}

[[nodiscard]] constexpr uint8_t nodeOpMinArity( NodeOp op ) noexcept {
	switch ( op ) {
		case NodeOp::Branch:
			return 2u;
		case NodeOp::Sequence:
			return 2u;
		case NodeOp::ForLoop:
			return 3u;
		case NodeOp::Counter:
			return 2u;
		case NodeOp::CallScript:
			return 1u;
		default:
			return nodeOpArity( op );
	}
}

[[nodiscard]] constexpr uint8_t nodeOpMaxArity( NodeOp op ) noexcept {
	switch ( op ) {
		case NodeOp::Branch:
			return 3u;
		case NodeOp::Sequence:
			return 16u;
		case NodeOp::ForLoop:
			return 4u;
		case NodeOp::Counter:
			return 3u;
		case NodeOp::CallScript:
			return 8u;
		default:
			return nodeOpArity( op );
	}
}

[[nodiscard]] constexpr bool isOptimizerOnlyOp( NodeOp op ) noexcept {
	return op == NodeOp::Fma || op == NodeOp::Fms || op == NodeOp::Fnma || op == NodeOp::MixConst ||
		   op == NodeOp::SmoothstepConst;
}

[[nodiscard]] constexpr bool isCommutativeOp( NodeOp op ) noexcept {
	switch ( op ) {
		case NodeOp::Add:
		case NodeOp::Mul:
		case NodeOp::Min:
		case NodeOp::Max:
		case NodeOp::Dot:
		case NodeOp::Eq:
		case NodeOp::Ne:
		case NodeOp::And:
		case NodeOp::Or:
			return true;
		default:
			return false;
	}
}

[[nodiscard]] constexpr std::optional<NodeOp> parseAuthoredNodeOp( std::string_view s ) noexcept {
	for ( const NodeOp op : kAuthoredNodeOps ) {
		if ( nodeOpName( op ) == s )
			return op;
	}
	return std::nullopt;
}

// ============================================================================
// Declarative Typed EventBus Schemas (Mirrored to Engine/Core/EventBus.hpp)
// ============================================================================

struct EventFieldSchema {
	std::string_view fieldName{};
	ValueType graphType = ValueType::Float;
	std::string_view cStorageKind{}; // "float" | "float3_arr" | "uint16_t" | "uint32_t" | "uint8_t"
};

struct EventTypeSchema {
	std::string_view eventTypeName{};
	std::span<const EventFieldSchema> fields{};
};

inline constexpr std::array<EventFieldSchema, 4> kHtnAlertEventFields = { {
	{ "alertPosCm", ValueType::Float3, "float3_arr" },
	{ "threatLevel", ValueType::Float, "float" },
	{ "alertKind", ValueType::Uint, "uint16_t" },
	{ "groupId", ValueType::Uint, "uint16_t" },
} };

inline constexpr std::array<EventFieldSchema, 8> kCombatImpactEventFields = { {
	{ "worldPosCm", ValueType::Float3, "float3_arr" },
	{ "normal", ValueType::Float3, "float3_arr" },
	{ "impulseNs", ValueType::Float, "float" },
	{ "energyJ", ValueType::Float, "float" },
	{ "materialId", ValueType::Uint, "uint16_t" },
	{ "parried", ValueType::Bool, "uint8_t" },
	{ "hitZone", ValueType::Uint, "uint8_t" },
	{ "modality", ValueType::Uint, "uint8_t" },
} };

inline constexpr std::array<EventFieldSchema, 7> kFootstepContactEventFields = { {
	{ "worldPosCm", ValueType::Float3, "float3_arr" },
	{ "normal", ValueType::Float3, "float3_arr" },
	{ "loadN", ValueType::Float, "float" },
	{ "slipMps", ValueType::Float, "float" },
	{ "surfaceMaterialId", ValueType::Uint, "uint16_t" },
	{ "footSide", ValueType::Uint, "uint8_t" },
	{ "wetSurface", ValueType::Bool, "uint8_t" },
} };

inline constexpr std::array<EventFieldSchema, 7> kWeatherTransitionEventFields = { {
	{ "rainIntensity", ValueType::Float, "float" },
	{ "windMps", ValueType::Float3, "float3_arr" },
	{ "airTempC", ValueType::Float, "float" },
	{ "humidity", ValueType::Float, "float" },
	{ "timeOfDayHours", ValueType::Float, "float" },
	{ "lightningFlash", ValueType::Bool, "uint8_t" },
	{ "stormActive", ValueType::Bool, "uint8_t" },
} };

inline constexpr std::array<EventFieldSchema, 2> kCheckpointDirtyEventFields = { {
	{ "reasonFlags", ValueType::Uint, "uint32_t" },
	{ "playerPosCm", ValueType::Float3, "float3_arr" },
} };

inline constexpr std::array<EventTypeSchema, 5> kBuiltinEventSchemas = { {
	{ "HtnAlertEvent", kHtnAlertEventFields },
	{ "CombatImpactEvent", kCombatImpactEventFields },
	{ "FootstepContactEvent", kFootstepContactEventFields },
	{ "WeatherTransitionEvent", kWeatherTransitionEventFields },
	{ "CheckpointDirtyEvent", kCheckpointDirtyEventFields },
} };

[[nodiscard]] inline const EventTypeSchema* findEventSchema( std::string_view eventType ) noexcept {
	for ( const auto& schema : kBuiltinEventSchemas ) {
		if ( schema.eventTypeName == eventType )
			return &schema;
	}
	return nullptr;
}

[[nodiscard]] inline const EventFieldSchema* findEventFieldSchema( const EventTypeSchema& schema,
																   std::string_view fieldName ) noexcept {
	for ( const auto& f : schema.fields ) {
		if ( f.fieldName == fieldName )
			return &f;
	}
	return nullptr;
}

// ============================================================================
// Structured Diagnostics & Error Model
// ============================================================================

enum class DiagnosticSeverity : uint8_t {
	Info = 0u,
	Warning,
	Error,
};

[[nodiscard]] constexpr std::string_view diagnosticSeverityName( DiagnosticSeverity s ) noexcept {
	switch ( s ) {
		case DiagnosticSeverity::Info:
			return "info";
		case DiagnosticSeverity::Warning:
			return "warning";
		case DiagnosticSeverity::Error:
			return "error";
	}
	return "error";
}

enum class CompileErrorCode : uint16_t {
	None = 0u,
	InputTooLarge,
	JsonParseError,
	SchemaError,
	InvalidIdentifier,
	ReservedIdentifier,
	HostCodeInjection,
	InvalidUuid,
	UnknownDomain,
	GpuNotSupported,
	InvalidType,
	TypeMismatch,
	UnitMismatch,
	UnknownOperator,
	ArityMismatch,
	DuplicatePort,
	MissingSource,
	CycleDetected,
	DependencyDepthExceeded,
	UnconnectedNode,
	InvalidRange,
	ZeroDivisor,
	FloatOverflowOrUnderflow,
	InvalidEventSchema,
	LimitExceeded,
	NonFiniteValue,
	ConflictDetected,
	ShaderCheckFailed,
	SecurityViolation,
	IoError,
	Disabled,
};

[[nodiscard]] constexpr std::string_view compileErrorCodeName( CompileErrorCode c ) noexcept {
	switch ( c ) {
		case CompileErrorCode::None:
			return "OK";
		case CompileErrorCode::InputTooLarge:
			return "INPUT_TOO_LARGE";
		case CompileErrorCode::JsonParseError:
			return "JSON_PARSE_ERROR";
		case CompileErrorCode::SchemaError:
			return "SCHEMA_ERROR";
		case CompileErrorCode::InvalidIdentifier:
			return "INVALID_IDENTIFIER";
		case CompileErrorCode::ReservedIdentifier:
			return "RESERVED_IDENTIFIER";
		case CompileErrorCode::HostCodeInjection:
			return "HOST_CODE_INJECTION";
		case CompileErrorCode::InvalidUuid:
			return "INVALID_UUID";
		case CompileErrorCode::UnknownDomain:
			return "UNKNOWN_DOMAIN";
		case CompileErrorCode::GpuNotSupported:
			return "GPU_NOT_SUPPORTED";
		case CompileErrorCode::InvalidType:
			return "INVALID_TYPE";
		case CompileErrorCode::TypeMismatch:
			return "TYPE_MISMATCH";
		case CompileErrorCode::UnitMismatch:
			return "UNIT_MISMATCH";
		case CompileErrorCode::UnknownOperator:
			return "UNKNOWN_OPERATOR";
		case CompileErrorCode::ArityMismatch:
			return "ARITY_MISMATCH";
		case CompileErrorCode::DuplicatePort:
			return "DUPLICATE_PORT";
		case CompileErrorCode::MissingSource:
			return "MISSING_SOURCE";
		case CompileErrorCode::CycleDetected:
			return "CYCLE_DETECTED";
		case CompileErrorCode::DependencyDepthExceeded:
			return "DEPENDENCY_DEPTH_EXCEEDED";
		case CompileErrorCode::UnconnectedNode:
			return "UNCONNECTED_NODE";
		case CompileErrorCode::InvalidRange:
			return "INVALID_RANGE";
		case CompileErrorCode::ZeroDivisor:
			return "ZERO_DIVISOR";
		case CompileErrorCode::FloatOverflowOrUnderflow:
			return "FLOAT_OVERFLOW_OR_UNDERFLOW";
		case CompileErrorCode::InvalidEventSchema:
			return "INVALID_EVENT_SCHEMA";
		case CompileErrorCode::LimitExceeded:
			return "LIMIT_EXCEEDED";
		case CompileErrorCode::NonFiniteValue:
			return "NON_FINITE_VALUE";
		case CompileErrorCode::ConflictDetected:
			return "CONFLICT_DETECTED";
		case CompileErrorCode::ShaderCheckFailed:
			return "SHADER_CHECK_FAILED";
		case CompileErrorCode::SecurityViolation:
			return "SECURITY_VIOLATION";
		case CompileErrorCode::IoError:
			return "IO_ERROR";
		case CompileErrorCode::Disabled:
			return "COMPILER_DISABLED";
	}
	return "UNKNOWN";
}

struct CompileDiagnostic {
	DiagnosticSeverity severity = DiagnosticSeverity::Error;
	CompileErrorCode code = CompileErrorCode::None;
	std::string nodeId{};
	std::string fieldPath{};
	uint32_t line = 0u;
	uint32_t column = 0u;
	std::string message{};

	[[nodiscard]] bool operator==( const CompileDiagnostic& ) const = default;
};

struct CompileError {
	CompileErrorCode code = CompileErrorCode::SchemaError;
	std::string message{};
	std::vector<CompileDiagnostic> diagnostics{};
	bool conflict = false;

	[[nodiscard]] static CompileError make( CompileErrorCode c, std::string msg, std::string nodeId = {},
											std::string fieldPath = {}, uint32_t line = 0u, uint32_t col = 0u,
											bool isConflict = false ) {
		CompileError err{};
		err.code = c;
		err.message = msg;
		err.conflict = isConflict || ( c == CompileErrorCode::ConflictDetected );
		err.diagnostics.push_back( CompileDiagnostic{
			DiagnosticSeverity::Error,
			c,
			std::move( nodeId ),
			std::move( fieldPath ),
			line,
			col,
			std::move( msg ),
		} );
		return err;
	}

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		oss << '[' << compileErrorCodeName( code ) << "] " << message;
		return oss.str();
	}
};

template <class T> using GraphResult = engine::fx::Result<T, CompileError>;

template <class T> [[nodiscard]] inline GraphResult<T> graphOk( T value ) {
	return GraphResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline GraphResult<T> graphErr( CompileError err ) {
	return GraphResult<T>::failure( std::move( err ) );
}

// ============================================================================
// Strongly-Typed Literal Values & AST Nodes
// ============================================================================

struct LiteralValue {
	ValueType type = ValueType::Float;
	float f32 = 0.0f;
	std::array<float, 3> f32x3{ 0.0f, 0.0f, 0.0f };
	uint32_t u32 = 0u;
	bool b = false;

	[[nodiscard]] static LiteralValue makeFloat( float v ) noexcept {
		LiteralValue lv{};
		lv.type = ValueType::Float;
		lv.f32 = ( v == 0.0f ) ? 0.0f : v;
		return lv;
	}

	[[nodiscard]] static LiteralValue makeFloat3( float x, float y, float z ) noexcept {
		LiteralValue lv{};
		lv.type = ValueType::Float3;
		lv.f32x3 = {
			( x == 0.0f ) ? 0.0f : x,
			( y == 0.0f ) ? 0.0f : y,
			( z == 0.0f ) ? 0.0f : z,
		};
		return lv;
	}

	[[nodiscard]] static LiteralValue makeUint( uint32_t v ) noexcept {
		LiteralValue lv{};
		lv.type = ValueType::Uint;
		lv.u32 = v;
		return lv;
	}

	[[nodiscard]] static LiteralValue makeBool( bool v ) noexcept {
		LiteralValue lv{};
		lv.type = ValueType::Bool;
		lv.b = v;
		return lv;
	}

	[[nodiscard]] static uint32_t floatBitsNormalized( float v ) noexcept {
		const float clean = ( v == 0.0f ) ? 0.0f : v;
		uint32_t bits = 0u;
		std::memcpy( &bits, &clean, sizeof( bits ) );
		return bits;
	}

	[[nodiscard]] bool bitEquals( const LiteralValue& other ) const noexcept {
		if ( type != other.type )
			return false;
		switch ( type ) {
			case ValueType::Float:
				return floatBitsNormalized( f32 ) == floatBitsNormalized( other.f32 );
			case ValueType::Float3:
				return floatBitsNormalized( f32x3[0] ) == floatBitsNormalized( other.f32x3[0] ) &&
					   floatBitsNormalized( f32x3[1] ) == floatBitsNormalized( other.f32x3[1] ) &&
					   floatBitsNormalized( f32x3[2] ) == floatBitsNormalized( other.f32x3[2] );
			case ValueType::Uint:
				return u32 == other.u32;
			case ValueType::Bool:
				return b == other.b;
		}
		return false;
	}

	[[nodiscard]] bool bitLess( const LiteralValue& other ) const noexcept {
		if ( type != other.type )
			return static_cast<uint8_t>( type ) < static_cast<uint8_t>( other.type );
		switch ( type ) {
			case ValueType::Float:
				return floatBitsNormalized( f32 ) < floatBitsNormalized( other.f32 );
			case ValueType::Float3:
				for ( size_t i = 0u; i < 3u; ++i ) {
					const uint32_t a = floatBitsNormalized( f32x3[i] );
					const uint32_t c = floatBitsNormalized( other.f32x3[i] );
					if ( a != c )
						return a < c;
				}
				return false;
			case ValueType::Uint:
				return u32 < other.u32;
			case ValueType::Bool:
				return static_cast<uint8_t>( b ) < static_cast<uint8_t>( other.b );
		}
		return false;
	}
};

struct PortArg {
	bool isPortRef = false;
	std::string portName{};
	LiteralValue literal{};
	double rawNumericValue = 0.0; // exact authored double for range checks
	bool isNumericLiteral = false;
};

struct StateDecl {
	std::string id{};
	float enterSec = 0.0f;
	float exitSec = 0.0f;
	bool initial = false;
	std::optional<std::array<float, 2>> xy{};
};

struct SpringDecl {
	std::string id{};
	float omega = 10.0f;
	float zeta = 1.0f;
	float initial = 0.0f;
	std::optional<std::array<float, 2>> xy{};
};

struct GameplayNodeParams {
	std::string component{};
	std::string field{};
	std::string eventName{};
	std::string triggerName{};
	std::string functionName{};
	uint32_t maxIterations = 1024u;
	bool startOpen = false;
	bool startClosed = false;

	[[nodiscard]] bool operator==( const GameplayNodeParams& ) const = default;
};

// Zero-allocation POD callback table shared by generated C++20 gameplay graphs
// and SandboxedScriptVm gameplay graph execution.
struct GameplayHostBridge {
	void* userData = nullptr;
	bool ( *getComponent )( void* userData, uint32_t entityId, std::string_view component,
							std::string_view field, float& outValue ) noexcept = nullptr;
	bool ( *setComponent )( void* userData, uint32_t entityId, std::string_view component,
							std::string_view field, float value ) noexcept = nullptr;
	bool ( *emitEvent )( void* userData, std::string_view eventName, uint32_t entityId,
						 float payload ) noexcept = nullptr;
	bool ( *applyImpulse )( void* userData, uint32_t entityId, float x, float y, float z ) noexcept = nullptr;
	bool ( *raycastQuery )( void* userData, float ox, float oy, float oz, float dx, float dy, float dz,
							float maxDist, float& outHitDist, uint32_t& outHitEntity ) noexcept = nullptr;
	bool ( *playAnimTrigger )( void* userData, uint32_t entityId, std::string_view triggerName,
							   float blendSec ) noexcept = nullptr;
	bool ( *callScript )( void* userData, std::string_view functionName, const float* args, uint32_t argCount,
						  float& outResult ) noexcept = nullptr;
	engine::core::extensibility::EcsAccessStatus ( *getComponentChecked )(
		void* userData, uint32_t entityId, std::string_view component, std::string_view field,
		float& outValue ) noexcept = nullptr;
	engine::core::extensibility::EcsAccessStatus ( *setComponentChecked )(
		void* userData, uint32_t entityId, std::string_view component, std::string_view field,
		float value ) noexcept = nullptr;
	bool ( *hasComponent )( void* userData, uint32_t entityId, std::string_view component,
							std::string_view field ) noexcept = nullptr;
	const engine::events::EventRuntime* eventRuntime = nullptr;
};
static_assert( std::is_trivially_copyable_v<GameplayHostBridge> );

// Persistent per-node stateful execution slot (trivially copyable 8-byte-aligned POD
// mapped directly into SandboxedScriptVm linear memory).
struct GameplayNodeState {
	bool gateOpen = false;
	bool doOnceFired = false;
	bool delayActive = false;
	uint8_t pad0 = 0u;
	uint32_t counterValue = 0u;
	double delayElapsedSec = 0.0;
	double delayTargetSec = 0.0;
	double delayResidualSec = 0.0;
	double lastRayHitDist = 0.0;
	uint32_t lastRayHitEntity = 0u;
	uint32_t pad1 = 0u;
};
static_assert( std::is_trivially_copyable_v<GameplayNodeState> );
static_assert( sizeof( GameplayNodeState ) == 48u );

struct NodeDecl {
	std::string id{};
	NodeOp op = NodeOp::Add;
	std::vector<PortArg> args{};
	GameplayNodeParams params{};
	bool hasParams = false;
	std::optional<std::array<float, 2>> xy{};
	std::string note{};
	uint32_t line = 0u;
	uint32_t column = 0u;
};

struct EventDecl {
	std::string id{};
	std::string typeName{};
	PortArg when{};
	std::vector<std::pair<std::string, PortArg>> fields{};
	std::string note{};
};

struct GraphAst {
	int32_t version = 1;
	std::string name{};
	std::vector<std::string> namespaceParts{ "engine", "graph" };
	engine::core::Uuid uuid{};
	std::string uuidString{};
	GraphDomain domain = GraphDomain::Gameplay;
	bool gpuFlag = false;
	bool gpuEnabled = false;
	bool hasGameplayExecNodes = false;
	std::vector<std::pair<std::string, ValueType>> inputs{};
	std::vector<std::pair<std::string, PortArg>> outputs{};
	std::vector<std::pair<std::string, ValueType>> outputTypes{};
	std::vector<StateDecl> states{};
	std::vector<SpringDecl> springs{};
	std::vector<NodeDecl> nodes{};
	std::vector<EventDecl> events{};
	std::unordered_map<std::string, size_t> nodeIndexById{};
	std::unordered_map<std::string, ValueType> allPortTypes{};
	std::unordered_map<std::string, std::string> portUnits{};
	std::vector<std::string> topologicalOrder{};
	std::unordered_map<std::string, uint32_t> depth{};
	std::string contentDigestSha256{};
	uint64_t schemaHash = 0u;
	std::string about{};
	std::string canonicalPrettyJson{};

	[[nodiscard]] bool hasState() const noexcept { return !states.empty() || !springs.empty(); }

	[[nodiscard]] std::string namespacePrefix() const {
		std::string out;
		for ( size_t i = 0u; i < namespaceParts.size(); ++i ) {
			if ( i > 0u )
				out += "::";
			out += namespaceParts[i];
		}
		return out;
	}
};

// ============================================================================
// SSA Intermediate Representation & Wire Origin Mapping
// ============================================================================

enum class IrValKind : uint8_t {
	Const = 0u,
	Port,
	Ref,
};

enum class IrPortKind : uint8_t {
	Input = 0u,
	State,
	Spring,
};

struct IrVal {
	IrValKind kind = IrValKind::Const;
	ValueType type = ValueType::Float;
	LiteralValue constVal{};
	IrPortKind portKind = IrPortKind::Input;
	std::string portName{};
	int32_t portIndex = -1;
	uint32_t irId = 0u;

	[[nodiscard]] static IrVal makeConst( LiteralValue lv ) noexcept {
		IrVal v{};
		v.kind = IrValKind::Const;
		v.type = lv.type;
		v.constVal = lv;
		return v;
	}

	[[nodiscard]] static IrVal makePort( IrPortKind pk, std::string name, ValueType t, int32_t idx = -1 ) {
		IrVal v{};
		v.kind = IrValKind::Port;
		v.type = t;
		v.portKind = pk;
		v.portName = std::move( name );
		v.portIndex = idx;
		return v;
	}

	[[nodiscard]] static IrVal makeRef( uint32_t id, ValueType t ) noexcept {
		IrVal v{};
		v.kind = IrValKind::Ref;
		v.type = t;
		v.irId = id;
		return v;
	}

	[[nodiscard]] bool keyEquals( const IrVal& o ) const noexcept {
		if ( kind != o.kind )
			return false;
		switch ( kind ) {
			case IrValKind::Const:
				return constVal.bitEquals( o.constVal );
			case IrValKind::Port:
				return portKind == o.portKind && type == o.type && portIndex == o.portIndex &&
					   portName == o.portName;
			case IrValKind::Ref:
				return irId == o.irId;
		}
		return false;
	}

	[[nodiscard]] bool keyLess( const IrVal& o ) const noexcept {
		if ( kind != o.kind )
			return static_cast<uint8_t>( kind ) < static_cast<uint8_t>( o.kind );
		switch ( kind ) {
			case IrValKind::Const:
				return constVal.bitLess( o.constVal );
			case IrValKind::Port:
				if ( portKind != o.portKind )
					return static_cast<uint8_t>( portKind ) < static_cast<uint8_t>( o.portKind );
				if ( portName != o.portName )
					return portName < o.portName;
				if ( type != o.type )
					return static_cast<uint8_t>( type ) < static_cast<uint8_t>( o.type );
				return portIndex < o.portIndex;
			case IrValKind::Ref:
				return irId < o.irId;
		}
		return false;
	}
};

struct GameplayBranchGuard {
	bool hasGuard = false;
	bool expectTrue = true;
	IrVal condVal{};
	int32_t parentNodeId = -1;
};

struct IrNode {
	uint32_t irId = 0u;
	std::string name{};
	NodeOp op = NodeOp::Add;
	ValueType type = ValueType::Float;
	std::vector<IrVal> args{};
	GameplayNodeParams params{};
	uint32_t gameplayStateIndex = 0u;
	bool hasGameplayState = false;
};

struct IrEvent {
	std::string id{};
	std::string typeName{};
	IrVal when{};
	std::vector<std::pair<std::string, IrVal>> fields{};
};

struct IrOriginMap {
	std::vector<std::pair<std::string, IrVal>> wireOrder{};
	std::unordered_map<std::string, IrVal> byNodeName{};

	[[nodiscard]] const IrVal* find( std::string_view nodeName ) const noexcept {
		const auto it = byNodeName.find( std::string( nodeName ) );
		return it == byNodeName.end() ? nullptr : &it->second;
	}
};

struct IrOptStats {
	uint32_t originalNodes = 0u;
	uint32_t folded = 0u;
	uint32_t simplified = 0u;
	uint32_t cseEliminated = 0u;
	uint32_t rcpCse = 0u;
	uint32_t fused = 0u;
	uint32_t dceEliminated = 0u;
	uint32_t liveEvalNodes = 0u;
	uint32_t liveTraceNodes = 0u;

	[[nodiscard]] bool operator==( const IrOptStats& ) const noexcept = default;
};

struct SsaProgram {
	std::vector<IrNode> nodes{}; // indexed directly by irId (dense 0..N-1)
	std::vector<uint32_t> evalOrder{};
	std::vector<uint32_t> eventOrder{};
	std::vector<uint32_t> traceOnlyOrder{};
	IrOriginMap origin{};
	std::vector<std::pair<std::string, IrVal>> outputs{};
	std::vector<IrEvent> events{};
	IrOptStats stats{};
	bool hasGameplayExecNodes = false;
	uint32_t gameplayStateCount = 0u;
	std::vector<GameplayBranchGuard> branchGuards{};
};

// ============================================================================
// Multi-Target Codegen Outputs & Compiled Graph Bundle
// ============================================================================

struct CodegenOutputs {
	std::string cppHeader{};
	std::string metalSource{};
	std::string dylibWrapperCpp{};
	std::string previewDriverCpp{};
	std::string contentDigestSha256{};
	uint64_t schemaHash = 0u;
};

struct GameplayVmPortSlot {
	std::string name{};
	ValueType type = ValueType::Float;
	uint32_t byteOffset = 0u;
};

struct GameplayVmLayout {
	bool valid = false;
	uint32_t roDataEnd = 0u;
	uint32_t statesBase = 0u;
	uint32_t stateCount = 0u;
	uint32_t inputsBase = 0u;
	uint32_t blendSpringBase = 0u;
	uint32_t slotsBase = 0u;
	uint32_t outputsBase = 0u;
	uint32_t scratchBase = 0u;
	uint32_t requiredMemoryBytes = 65536u;
	std::vector<GameplayVmPortSlot> inputs{};
	std::vector<GameplayVmPortSlot> blendSprings{};
	std::vector<GameplayVmPortSlot> outputs{};
	std::vector<GameplayVmPortSlot> wires{};
	std::vector<std::string> stateNodeNames{};
	std::vector<uint32_t> stateNodeIndices{};
	std::vector<NodeOp> stateNodeOps{};
	std::vector<std::string> nodeNamesById{};
	std::vector<uint32_t> vmPcToNodeId{};
};

struct GameplayRuntimeError {
	engine::core::extensibility::VmStatus vmStatus = engine::core::extensibility::VmStatus::Ready;
	std::string graphName{};
	std::string nodeName{};
	uint32_t faultPc = 0u;
	std::string detail{};

	[[nodiscard]] std::string format() const {
		return graphName + "::" + nodeName + " (pc=" + std::to_string( faultPc ) + "): " + detail;
	}
};

struct CompiledGraph {
	GraphAst ast{};
	SsaProgram ssa{};
	CodegenOutputs codegen{};
	engine::core::extensibility::VmProgram gameplayVmProgram{};
	GameplayVmLayout gameplayVmLayout{};
	std::vector<CompileDiagnostic> diagnostics{};
};

struct CompileOptions {
	std::optional<std::string> namespaceOverride{};
	bool emitCode = true;
	bool emitDylibWrapper = false;
	bool emitPreviewDriver = false;
};

} // namespace engine::graph
