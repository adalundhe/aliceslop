#pragma once
#ifndef ORRA_ENGINE_AI_HTN_HTN_COMPILER_H_INCLUDED
#define ORRA_ENGINE_AI_HTN_HTN_COMPILER_H_INCLUDED

// Pure C++20 Decima HGN/HTN AOT Compiler Configuration, AST, Diagnostics, and
// Studio/MCP Dry-Run Evaluator Data Model.
//
// Zero external third-party dependencies; reuses Engine/Core/Config.hpp and
// Engine/AI/HTN/{WorldState,Trace}.hpp. 100% engine-generic.

#include "Engine/AI/HTN/Trace.hpp"
#include "Engine/AI/HTN/WorldState.hpp"
#include "Engine/Core/Config.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace engine::ai::htn {

inline constexpr uint32_t kHtnDomainSchemaVersion = 1u;
inline constexpr uint32_t kHtnCompilerConfigSchemaVersion = 1u;
inline constexpr uint16_t kInvalidMethodIndex = 0xFFFFu;
inline constexpr uint16_t kInvalidTaskId = 0xFFFFu;

// ============================================================================
// Pure ASCII Identifier & C++ Namespace Validators
// ============================================================================

[[nodiscard]] inline constexpr bool isAsciiAlpha( char c ) noexcept {
	return ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' );
}

[[nodiscard]] inline constexpr bool isAsciiUpper( char c ) noexcept {
	return c >= 'A' && c <= 'Z';
}

[[nodiscard]] inline constexpr bool isAsciiDigit( char c ) noexcept {
	return c >= '0' && c <= '9';
}

[[nodiscard]] inline constexpr bool isAsciiAlnum( char c ) noexcept {
	return isAsciiAlpha( c ) || isAsciiDigit( c );
}

[[nodiscard]] inline constexpr bool isReservedHtnIdentifier( std::string_view name ) noexcept {
	constexpr std::array<std::string_view, 23u> kReserved = {
		"world",   "plan",		   "trace",			 "utility",		"depth",	"entryPlanSize",
		"entryBranchCount",		   "fail_method",	 "Action",		"Relation", "Symbol",
		"TaskId",  "Plan",		   "PlanStep",		 "BranchSpan",	"UtilityContext",
		"default", "return",	   "goto",			 "if",			"else",		"for",
		"while",
	};
	for ( const std::string_view r : kReserved ) {
		if ( name == r )
			return true;
	}
	return false;
}

[[nodiscard]] inline constexpr bool isValidHtnIdentifier( std::string_view name,
														  uint32_t maxLength = 63u ) noexcept {
	if ( name.empty() || name.size() > static_cast<size_t>( maxLength ) )
		return false;
	if ( !isAsciiAlpha( name.front() ) )
		return false;
	for ( size_t i = 1u; i < name.size(); ++i ) {
		const char c = name[i];
		if ( !isAsciiAlnum( c ) && c != '_' )
			return false;
		if ( c == '_' && name[i - 1u] == '_' )
			return false;
	}
	return !isReservedHtnIdentifier( name );
}

[[nodiscard]] inline constexpr bool isValidCppNamespace( std::string_view ns ) noexcept {
	if ( ns.empty() )
		return false;
	size_t pos = 0u;
	while ( pos < ns.size() ) {
		const size_t sep = ns.find( "::", pos );
		const std::string_view seg =
			( sep == std::string_view::npos ) ? ns.substr( pos ) : ns.substr( pos, sep - pos );
		if ( seg.empty() )
			return false;
		const char first = seg.front();
		if ( !isAsciiAlpha( first ) && first != '_' )
			return false;
		for ( size_t i = 0u; i < seg.size(); ++i ) {
			const char c = seg[i];
			if ( !isAsciiAlnum( c ) && c != '_' )
				return false;
			if ( i > 0u && c == '_' && seg[i - 1u] == '_' )
				return false;
		}
		if ( sep == std::string_view::npos )
			break;
		pos = sep + 2u;
		if ( pos >= ns.size() )
			return false;
	}
	return true;
}

// ============================================================================
// Compiler Configuration (Mirrors Engine/Config/AI/HTN/htn_compiler_config.json)
// ============================================================================

struct HtnCompilerConfig {
	std::string defaultNamespace = "engine::ai::htn::generated";
	uint32_t maxSourceBytes = 1048576u;
	uint32_t defaultMaxPlanSteps = 64u;
	uint32_t minPlanSteps = 4u;
	uint32_t maxPlanStepsLimit = 256u;
	uint32_t defaultMaxDepth = 16u;
	uint32_t minDepth = 2u;
	uint32_t maxDepthLimit = 64u;
	uint32_t defaultMaxBranches = 16u;
	uint32_t minBranches = 2u;
	uint32_t maxBranchesLimit = 64u;
	uint32_t maxMethodsPerTask = 16u;
	uint32_t maxTupleArity = 4u;
	uint32_t maxIdentifierLength = 63u;
	uint32_t maxKeyedDispatchCases = 32u;
	uint32_t maxEvaluatorSteps = 8192u;
	bool enableKeyedDispatch = true;
	bool rejectCycles = true;
	bool allowGuardedSelfRecursion = false;
	bool emitProvenanceHeader = true;
	bool emitByrdTraceHooks = true;

	[[nodiscard]] static engine::core::ConfigResult<HtnCompilerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		HtnCompilerConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( kHtnCompilerConfigSchemaVersion );
		cfg.defaultNamespace = r.requireString( "default_namespace" );
		if ( r.ok() && !isValidCppNamespace( cfg.defaultNamespace ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_namespace",
					"invalid C++ namespace syntax '" + cfg.defaultNamespace + "'" );
		}
		cfg.maxSourceBytes = r.requireUint( "max_source_bytes", 1024u, 67108864u );
		cfg.defaultMaxPlanSteps = r.requireUint( "default_max_plan_steps", 1u, 4096u );
		cfg.minPlanSteps = r.requireUint( "min_plan_steps", 1u, 4096u );
		cfg.maxPlanStepsLimit = r.requireUint( "max_plan_steps_limit", 1u, 4096u );
		cfg.defaultMaxDepth = r.requireUint( "default_max_depth", 1u, 256u );
		cfg.minDepth = r.requireUint( "min_depth", 1u, 256u );
		cfg.maxDepthLimit = r.requireUint( "max_depth_limit", 1u, 256u );
		cfg.defaultMaxBranches = r.requireUint( "default_max_branches", 1u, 512u );
		cfg.minBranches = r.requireUint( "min_branches", 1u, 512u );
		cfg.maxBranchesLimit = r.requireUint( "max_branches_limit", 1u, 512u );
		cfg.maxMethodsPerTask = r.requireUint( "max_methods_per_task", 1u, 64u );
		cfg.maxTupleArity = r.requireUint( "max_tuple_arity", 1u, static_cast<uint32_t>( kMaxTupleArity ) );
		cfg.maxIdentifierLength = r.requireUint( "max_identifier_length", 8u, 255u );
		cfg.maxKeyedDispatchCases = r.requireUint( "max_keyed_dispatch_cases", 2u, 32u );
		cfg.maxEvaluatorSteps = r.requireUint( "max_evaluator_steps", 64u, 1000000u );
		cfg.enableKeyedDispatch = r.requireBool( "enable_keyed_dispatch" );
		cfg.rejectCycles = r.requireBool( "reject_cycles" );
		cfg.allowGuardedSelfRecursion = r.requireBool( "allow_guarded_self_recursion" );
		cfg.emitProvenanceHeader = r.requireBool( "emit_provenance_header" );
		cfg.emitByrdTraceHooks = r.requireBool( "emit_byrd_trace_hooks" );

		if ( r.ok() && ( cfg.minPlanSteps > cfg.defaultMaxPlanSteps ||
						 cfg.defaultMaxPlanSteps > cfg.maxPlanStepsLimit ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_max_plan_steps",
					"requires min_plan_steps <= default_max_plan_steps <= max_plan_steps_limit" );
		}
		if ( r.ok() && ( cfg.minDepth > cfg.defaultMaxDepth || cfg.defaultMaxDepth > cfg.maxDepthLimit ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_max_depth",
					"requires min_depth <= default_max_depth <= max_depth_limit" );
		}
		if ( r.ok() &&
			 ( cfg.minBranches > cfg.defaultMaxBranches || cfg.defaultMaxBranches > cfg.maxBranchesLimit ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_max_branches",
					"requires min_branches <= default_max_branches <= max_branches_limit" );
		}

		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<HtnCompilerConfig>( std::move( status ).error() );
		return engine::core::configOk<HtnCompilerConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<HtnCompilerConfig>
	loadFromFile( const std::filesystem::path& filePath ) {
		auto doc = engine::core::parseConfigFile( filePath );
		if ( !doc )
			return engine::core::configErr<HtnCompilerConfig>( std::move( doc ).error() );
		if ( !doc.value().isObject() ) {
			return engine::core::configErr<HtnCompilerConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::TypeMismatch,
				filePath.string(),
				{},
				doc.value().line(),
				doc.value().column(),
				"HTN compiler config root must be a JSON object",
			} );
		}
		return fromConfig( doc.value().asObject(), filePath.string() );
	}

	[[nodiscard]] static engine::core::ConfigResult<HtnCompilerConfig>
	loadEngineDefault( const std::filesystem::path& explicitRoot = {} ) {
		engine::core::ConfigRegistry registry( explicitRoot );
		auto loaded = registry.loadEngine<HtnCompilerConfig>( "AI/HTN/HtnCompiler" );
		if ( !loaded )
			return engine::core::configErr<HtnCompilerConfig>( std::move( loaded ).error() );
		return engine::core::configOk<HtnCompilerConfig>( *loaded.value() );
	}
};

// ============================================================================
// Diagnostics & Provenance
// ============================================================================

struct HtnSourceLoc {
	uint32_t line = 0u;
	uint32_t column = 0u;
};

enum class HtnDiagnosticSeverity : uint8_t {
	Note = 0u,
	Warning = 1u,
	Error = 2u,
};

enum class HtnDiagnosticCode : uint16_t {
	None = 0u,
	SourceTooLarge,
	IoError,
	JsonParseError,
	SchemaVersionMismatch,
	MissingRequiredField,
	UnknownField,
	TypeMismatch,
	RangeViolation,
	InvalidIdentifier,
	InvalidNamespace,
	DuplicateSymbol,
	DuplicateRelation,
	DuplicateField,
	DuplicatePrimitive,
	DuplicateTask,
	DuplicateParameter,
	DuplicateMethod,
	DuplicateEntryPoint,
	UndefinedRelation,
	UndefinedSymbol,
	UndefinedVariable,
	UndefinedTask,
	ArityMismatch,
	InvalidExpressionOp,
	ExpressionTypeMismatch,
	ShadowedParameter,
	InvalidBinding,
	InvalidUtilityFeature,
	InvalidSubjectParam,
	InvalidZoneVar,
	RecursiveCycle,
	AmbiguousMethodBody,
	UnknownStepOp,
};

[[nodiscard]] constexpr std::string_view htnDiagnosticCodeName( HtnDiagnosticCode code ) noexcept {
	switch ( code ) {
		case HtnDiagnosticCode::None:
			return "None";
		case HtnDiagnosticCode::SourceTooLarge:
			return "SourceTooLarge";
		case HtnDiagnosticCode::IoError:
			return "IoError";
		case HtnDiagnosticCode::JsonParseError:
			return "JsonParseError";
		case HtnDiagnosticCode::SchemaVersionMismatch:
			return "SchemaVersionMismatch";
		case HtnDiagnosticCode::MissingRequiredField:
			return "MissingRequiredField";
		case HtnDiagnosticCode::UnknownField:
			return "UnknownField";
		case HtnDiagnosticCode::TypeMismatch:
			return "TypeMismatch";
		case HtnDiagnosticCode::RangeViolation:
			return "RangeViolation";
		case HtnDiagnosticCode::InvalidIdentifier:
			return "InvalidIdentifier";
		case HtnDiagnosticCode::InvalidNamespace:
			return "InvalidNamespace";
		case HtnDiagnosticCode::DuplicateSymbol:
			return "DuplicateSymbol";
		case HtnDiagnosticCode::DuplicateRelation:
			return "DuplicateRelation";
		case HtnDiagnosticCode::DuplicateField:
			return "DuplicateField";
		case HtnDiagnosticCode::DuplicatePrimitive:
			return "DuplicatePrimitive";
		case HtnDiagnosticCode::DuplicateTask:
			return "DuplicateTask";
		case HtnDiagnosticCode::DuplicateParameter:
			return "DuplicateParameter";
		case HtnDiagnosticCode::DuplicateMethod:
			return "DuplicateMethod";
		case HtnDiagnosticCode::DuplicateEntryPoint:
			return "DuplicateEntryPoint";
		case HtnDiagnosticCode::UndefinedRelation:
			return "UndefinedRelation";
		case HtnDiagnosticCode::UndefinedSymbol:
			return "UndefinedSymbol";
		case HtnDiagnosticCode::UndefinedVariable:
			return "UndefinedVariable";
		case HtnDiagnosticCode::UndefinedTask:
			return "UndefinedTask";
		case HtnDiagnosticCode::ArityMismatch:
			return "ArityMismatch";
		case HtnDiagnosticCode::InvalidExpressionOp:
			return "InvalidExpressionOp";
		case HtnDiagnosticCode::ExpressionTypeMismatch:
			return "ExpressionTypeMismatch";
		case HtnDiagnosticCode::ShadowedParameter:
			return "ShadowedParameter";
		case HtnDiagnosticCode::InvalidBinding:
			return "InvalidBinding";
		case HtnDiagnosticCode::InvalidUtilityFeature:
			return "InvalidUtilityFeature";
		case HtnDiagnosticCode::InvalidSubjectParam:
			return "InvalidSubjectParam";
		case HtnDiagnosticCode::InvalidZoneVar:
			return "InvalidZoneVar";
		case HtnDiagnosticCode::RecursiveCycle:
			return "RecursiveCycle";
		case HtnDiagnosticCode::AmbiguousMethodBody:
			return "AmbiguousMethodBody";
		case HtnDiagnosticCode::UnknownStepOp:
			return "UnknownStepOp";
	}
	return "Unknown";
}

struct HtnDiagnostic {
	HtnDiagnosticSeverity severity = HtnDiagnosticSeverity::Error;
	HtnDiagnosticCode code = HtnDiagnosticCode::None;
	std::string sourcePath{};
	std::string jsonPath{};
	uint32_t line = 0u;
	uint32_t column = 0u;
	std::string message{};

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		switch ( severity ) {
			case HtnDiagnosticSeverity::Note:
				oss << "[NOTE:";
				break;
			case HtnDiagnosticSeverity::Warning:
				oss << "[WARN:";
				break;
			case HtnDiagnosticSeverity::Error:
				oss << "[ERROR:";
				break;
		}
		oss << htnDiagnosticCodeName( code ) << "] ";
		if ( !sourcePath.empty() ) {
			oss << sourcePath;
			if ( line > 0u ) {
				oss << ':' << line;
				if ( column > 0u )
					oss << ':' << column;
			}
			oss << ": ";
		} else if ( line > 0u ) {
			oss << "line " << line;
			if ( column > 0u )
				oss << ':' << column;
			oss << ": ";
		}
		if ( !jsonPath.empty() )
			oss << '(' << jsonPath << ") ";
		oss << message;
		return oss.str();
	}
};

// ============================================================================
// HTN Expression, State Variable, Condition, Effect, Utility & Domain AST
// ============================================================================

enum class HtnValueType : uint8_t {
	Uint32 = 0u,
	Bool = 1u,
};

enum class HtnExprKind : uint8_t {
	LiteralU32 = 0u,
	VarRef,
	SymbolRef,
	UnaryOp,
	BinaryOp,
};

enum class HtnExprOp : uint8_t {
	None = 0u,
	Eq,
	Ne,
	Lt,
	Le,
	Gt,
	Ge,
	And,
	Or,
	Not,
	Add,
	SubSat,
	Mul,
	Min,
	Max,
};

[[nodiscard]] constexpr std::string_view htnExprOpName( HtnExprOp op ) noexcept {
	switch ( op ) {
		case HtnExprOp::None:
			return "none";
		case HtnExprOp::Eq:
			return "eq";
		case HtnExprOp::Ne:
			return "ne";
		case HtnExprOp::Lt:
			return "lt";
		case HtnExprOp::Le:
			return "le";
		case HtnExprOp::Gt:
			return "gt";
		case HtnExprOp::Ge:
			return "ge";
		case HtnExprOp::And:
			return "and";
		case HtnExprOp::Or:
			return "or";
		case HtnExprOp::Not:
			return "not";
		case HtnExprOp::Add:
			return "add";
		case HtnExprOp::SubSat:
			return "sub_sat";
		case HtnExprOp::Mul:
			return "mul";
		case HtnExprOp::Min:
			return "min";
		case HtnExprOp::Max:
			return "max";
	}
	return "unknown";
}

struct HtnExpr {
	HtnExprKind kind = HtnExprKind::LiteralU32;
	HtnExprOp op = HtnExprOp::None;
	HtnValueType valueType = HtnValueType::Uint32;
	uint32_t literalValue = 0u; // Resolved uint32 value for LiteralU32 and SymbolRef
	int32_t varSlot = -1;		// Resolved frame slot for VarRef (0..P-1 params, P.. locals)
	std::string name{};			// Variable name (without '$') or Symbol name
	std::vector<HtnExpr> args{};
	std::string emittedCpp{};
	HtnSourceLoc loc{};
};

struct HtnSymbol {
	std::string name{};
	uint32_t value = 0u;
	HtnSourceLoc loc{};
};

enum class HtnStateVarKind : uint8_t {
	Relation = 0u,
	SymbolConstant = 1u,
	Parameter = 2u,
	LocalBinding = 3u,
};

// Relational state schema descriptor corresponding to `.htn.json` `relations`
// entries stored as 1..4-ary uint32 tuples in WorldState.
struct HtnStateVar {
	uint16_t id = 0u;
	uint8_t arity = 0u;
	HtnStateVarKind kind = HtnStateVarKind::Relation;
	std::string name{};
	std::vector<std::string> fields{};
	std::string note{};
	HtnSourceLoc loc{};
};

struct HtnPrimitiveTask {
	uint16_t id = 0u; // 1-based Action enum ID (Action::None == 0u)
	std::string name{};
	std::vector<std::string> params{};
	std::string graph{};
	std::string message{};
	std::string note{};
	HtnSourceLoc loc{};
};

enum class HtnConditionKind : uint8_t {
	Query = 0u,
	NotExists = 1u,
	Guard = 2u,
};

enum class HtnQueryArgKind : uint8_t {
	Wildcard = 0u,
	BindNewVar = 1u,
	BindDuplicateVar = 2u, // Same ?var repeated within one tuple -> extraEq check
	Expr = 3u,			   // Ground literal, symbol, $var, or unified already-bound ?var
};

struct HtnQueryArg {
	HtnQueryArgKind kind = HtnQueryArgKind::Wildcard;
	uint8_t fieldIndex = 0u;
	int32_t varSlot = -1;
	std::string varName{};
	HtnExpr expr{};
	std::string patternCpp = "::engine::ai::htn::kAny";
	HtnSourceLoc loc{};
};

struct HtnQueryBinding {
	uint8_t fieldIndex = 0u;
	int32_t varSlot = -1;
	std::string varName{};
};

struct HtnCondition {
	HtnConditionKind kind = HtnConditionKind::Query;
	std::string relationName{};
	uint16_t relationId = 0u;
	uint8_t arity = 0u;
	int32_t queryIndex = -1; // >= 0 for cursor-allocating binding queries
	bool isGround = false;
	bool isExistsOnly = false;
	std::vector<HtnQueryArg> queryArgs{};
	std::array<std::string, kMaxTupleArity> patternsCpp{
		"::engine::ai::htn::kAny",
		"::engine::ai::htn::kAny",
		"::engine::ai::htn::kAny",
		"::engine::ai::htn::kAny",
	};
	std::vector<HtnQueryBinding> bindings{};
	std::vector<HtnQueryBinding> extraEq{};
	HtnExpr guardExpr{};
	HtnSourceLoc loc{};
};

enum class HtnEffectKind : uint8_t {
	LetBinding = 0u, // Stateless future-state computation threaded through params
	ZoneBind = 1u,	 // Captures bound zone variable onto Plan::lastBoundZone for repair
};

struct HtnEffect {
	HtnEffectKind kind = HtnEffectKind::LetBinding;
	int32_t varSlot = -1;
	std::string varName{};
	HtnExpr expr{};
	HtnSourceLoc loc{};
};

enum class HtnSubtaskKind : uint8_t {
	Primitive = 0u,
	Compound = 1u,
};

struct HtnSubtaskCall {
	HtnSubtaskKind kind = HtnSubtaskKind::Primitive;
	std::string targetName{};
	uint16_t targetId = 0u; // Primitive Action id (1-based) or Compound TaskId (0-based)
	std::vector<HtnExpr> args{};
	HtnSourceLoc loc{};
};

enum class HtnStepKind : uint8_t {
	Condition = 0u,
	Effect = 1u,
	Subtask = 2u,
};

struct HtnMethodStep {
	HtnStepKind kind = HtnStepKind::Condition;
	HtnCondition condition{};
	HtnEffect effect{};
	HtnSubtaskCall subtask{};
	HtnSourceLoc loc{};
};

enum class HtnUtilityFeature : uint8_t {
	ThreatPressure = 0u,
	Fatigue = 1u,
	StaminaRatio = 2u,
	SpacingCrowding = 3u,
	RoleAffinity = 4u,
	AlertLevel = 5u,
};

[[nodiscard]] constexpr std::string_view htnUtilityFeatureName( HtnUtilityFeature feat ) noexcept {
	switch ( feat ) {
		case HtnUtilityFeature::ThreatPressure:
			return "threat_pressure";
		case HtnUtilityFeature::Fatigue:
			return "fatigue";
		case HtnUtilityFeature::StaminaRatio:
			return "stamina_ratio";
		case HtnUtilityFeature::SpacingCrowding:
			return "spacing_crowding";
		case HtnUtilityFeature::RoleAffinity:
			return "role_affinity";
		case HtnUtilityFeature::AlertLevel:
			return "alert_level";
	}
	return "unknown";
}

struct HtnUtilityTerm {
	float weight = 0.0f;
	HtnUtilityFeature feature = HtnUtilityFeature::ThreatPressure;
	std::string symbolName{};
	uint32_t symbolValue = 0u;
	HtnSourceLoc loc{};
};

struct HtnUtilityExpr {
	bool present = false;
	float base = 0.0f;
	float hysteresis = 0.0f;
	std::vector<HtnUtilityTerm> terms{};
	HtnSourceLoc loc{};
};

struct HtnMethod {
	uint16_t index = 0u;
	std::string name{};
	std::string note{};
	std::vector<HtnCondition> preconditions{};
	std::vector<HtnEffect> effects{};
	std::vector<HtnSubtaskCall> subtasks{};
	std::vector<HtnMethodStep> steps{}; // Canonical lowered execution order
	std::vector<std::string> localVars{};
	std::vector<uint8_t> localVarRead{}; // 1 if localVars[i] is read in any downstream expr/zone_var
	uint32_t queryCount = 0u;
	HtnUtilityExpr utility{};
	std::optional<std::string> zoneVar{};
	int32_t zoneVarSlot = -1;
	HtnSourceLoc loc{};
};

struct HtnCompoundTask {
	uint16_t id = 0u;
	std::string name{};
	std::vector<std::string> params{};
	std::vector<HtnMethod> methods{};
	bool utilityOrdered = false;
	bool repairable = false;
	std::optional<std::string> subjectParam{};
	int32_t subjectParamIndex = -1;
	std::string note{};
	HtnSourceLoc loc{};
};

struct HtnEntryPoint {
	std::string name{};
	std::string taskName{};
	uint16_t taskId = 0u;
	uint8_t tier = 1u;
	std::string note{};
	HtnSourceLoc loc{};
};

struct HtnDomain {
	uint32_t schemaVersion = kHtnDomainSchemaVersion;
	std::string name{};
	std::string about{};
	std::string cppNamespace{};
	uint32_t maxPlanSteps = 64u;
	uint32_t maxDepth = 16u;
	uint32_t maxBranches = 16u;
	std::string canonicalJson{};
	std::string sha256Hex{};
	std::vector<HtnSymbol> symbols{};
	std::vector<HtnStateVar> stateVars{}; // Declared relational world-state tables
	std::vector<HtnPrimitiveTask> primitives{};
	std::vector<HtnCompoundTask> tasks{};
	std::vector<HtnEntryPoint> entryPoints{};

	[[nodiscard]] const std::vector<HtnStateVar>& relations() const noexcept { return stateVars; }

	[[nodiscard]] const HtnSymbol* findSymbol( std::string_view n ) const noexcept {
		for ( const auto& s : symbols ) {
			if ( s.name == n )
				return &s;
		}
		return nullptr;
	}

	[[nodiscard]] const HtnStateVar* findStateVar( std::string_view n ) const noexcept {
		for ( const auto& sv : stateVars ) {
			if ( sv.name == n )
				return &sv;
		}
		return nullptr;
	}

	[[nodiscard]] const HtnPrimitiveTask* findPrimitive( std::string_view n ) const noexcept {
		for ( const auto& p : primitives ) {
			if ( p.name == n )
				return &p;
		}
		return nullptr;
	}

	[[nodiscard]] const HtnCompoundTask* findTask( std::string_view n ) const noexcept {
		for ( const auto& t : tasks ) {
			if ( t.name == n )
				return &t;
		}
		return nullptr;
	}

	[[nodiscard]] const HtnEntryPoint* findEntryPoint( std::string_view n ) const noexcept {
		for ( const auto& ep : entryPoints ) {
			if ( ep.name == n )
				return &ep;
		}
		return nullptr;
	}
};

// ============================================================================
// Compilation Options & Result
// ============================================================================

enum class HtnWriteStatus : uint8_t {
	Unchanged = 0u,
	Written = 1u,
	Stale = 2u,
	Error = 3u,
};

struct HtnCompileOptions {
	std::string sourcePath = "<memory>";
	std::optional<std::string> namespaceOverride{};
	std::string generatorTag = "AI/HTN/HtnCompiler";
	bool emitCpp = true;
};

struct HtnCompileResult {
	bool ok = false;
	HtnDomain domain{};
	std::string generatedCpp{};
	std::string sha256Hex{};
	std::vector<HtnDiagnostic> diagnostics{};

	[[nodiscard]] bool hasErrors() const noexcept {
		for ( const auto& d : diagnostics ) {
			if ( d.severity == HtnDiagnosticSeverity::Error )
				return true;
		}
		return false;
	}

	[[nodiscard]] bool hasDiagnostic( HtnDiagnosticCode code ) const noexcept {
		for ( const auto& d : diagnostics ) {
			if ( d.code == code )
				return true;
		}
		return false;
	}

	[[nodiscard]] std::string formatDiagnostics() const {
		std::ostringstream oss;
		for ( size_t i = 0u; i < diagnostics.size(); ++i ) {
			if ( i > 0u )
				oss << '\n';
			oss << diagnostics[i].format();
		}
		return oss.str();
	}
};

// ============================================================================
// In-Memory Evaluator Data Model (Studio/MCP Dry-Run & Step-Tracing)
// ============================================================================

struct HtnEvalUtilityContext {
	float threatPressure = 0.0f;
	float fatigue = 0.0f;
	float spacingCrowding = 0.0f;
	float alertLevel = 0.0f;
	uint32_t activeRole = 0u;
	uint16_t previousMethod = kInvalidMethodIndex;
};

struct HtnEvalPlanStep {
	uint16_t actionId = 0u;
	std::string actionName{};
	std::string graph{};
	std::string message{};
	uint8_t arity = 0u;
	uint16_t sourceTaskId = 0u;
	uint16_t sourceMethod = 0u;
	uint32_t ownerEntityId = 0u;
	std::array<uint32_t, kMaxTupleArity> args{ 0u, 0u, 0u, 0u };
};

struct HtnEvalBranchSpan {
	uint16_t taskId = 0u;
	uint16_t methodIndex = 0u;
	uint16_t startStep = 0u;
	uint16_t stepCount = 0u;
	uint32_t subjectId = 0u;
	uint32_t zoneId = kAny;
	uint8_t paramArity = 0u;
	bool valid = false;
	uint16_t depth = 0u;
	std::array<uint32_t, kMaxTupleArity> params{ 0u, 0u, 0u, 0u };
};

enum class HtnEvalEventKind : uint8_t {
	TaskCall = 0u,
	TaskExit,
	TaskFail,
	MethodCall,
	MethodExit,
	MethodRedo,
	MethodFail,
	QueryMatch,
	QueryMiss,
	NotExistsPass,
	NotExistsFail,
	GuardPass,
	GuardFail,
	LetAssign,
	PrimitivePush,
	PrimitiveFail,
	UtilityRank,
	RepairCall,
	RepairExit,
	RepairFail,
};

[[nodiscard]] constexpr std::string_view htnEvalEventKindName( HtnEvalEventKind k ) noexcept {
	switch ( k ) {
		case HtnEvalEventKind::TaskCall:
			return "TaskCall";
		case HtnEvalEventKind::TaskExit:
			return "TaskExit";
		case HtnEvalEventKind::TaskFail:
			return "TaskFail";
		case HtnEvalEventKind::MethodCall:
			return "MethodCall";
		case HtnEvalEventKind::MethodExit:
			return "MethodExit";
		case HtnEvalEventKind::MethodRedo:
			return "MethodRedo";
		case HtnEvalEventKind::MethodFail:
			return "MethodFail";
		case HtnEvalEventKind::QueryMatch:
			return "QueryMatch";
		case HtnEvalEventKind::QueryMiss:
			return "QueryMiss";
		case HtnEvalEventKind::NotExistsPass:
			return "NotExistsPass";
		case HtnEvalEventKind::NotExistsFail:
			return "NotExistsFail";
		case HtnEvalEventKind::GuardPass:
			return "GuardPass";
		case HtnEvalEventKind::GuardFail:
			return "GuardFail";
		case HtnEvalEventKind::LetAssign:
			return "LetAssign";
		case HtnEvalEventKind::PrimitivePush:
			return "PrimitivePush";
		case HtnEvalEventKind::PrimitiveFail:
			return "PrimitiveFail";
		case HtnEvalEventKind::UtilityRank:
			return "UtilityRank";
		case HtnEvalEventKind::RepairCall:
			return "RepairCall";
		case HtnEvalEventKind::RepairExit:
			return "RepairExit";
		case HtnEvalEventKind::RepairFail:
			return "RepairFail";
	}
	return "Unknown";
}

struct HtnEvalStepRecord {
	uint32_t sequence = 0u;
	HtnEvalEventKind event = HtnEvalEventKind::TaskCall;
	uint16_t taskId = 0u;
	uint16_t methodIndex = kInvalidMethodIndex;
	uint16_t depth = 0u;
	uint16_t planSize = 0u;
	std::string label{};
	std::array<uint32_t, kMaxTupleArity> args{ 0u, 0u, 0u, 0u };
	uint8_t arity = 0u;
	float utilityScore = 0.0f;
};

struct HtnEvalPlan {
	std::vector<HtnEvalPlanStep> steps{};
	std::vector<HtnEvalBranchSpan> branches{};
	std::vector<uint16_t> chosenMethod{};
	uint32_t lastBoundZone = kAny;
	uint32_t repairCount = 0u;
	uint32_t executedEvalSteps = 0u;
	bool hitStepBudget = false;
	std::vector<HtnEvalStepRecord> stepTrace{};

	void clear( size_t compoundTaskCount = 0u ) {
		steps.clear();
		branches.clear();
		chosenMethod.assign( compoundTaskCount, kInvalidMethodIndex );
		lastBoundZone = kAny;
		repairCount = 0u;
		executedEvalSteps = 0u;
		hitStepBudget = false;
		stepTrace.clear();
	}

	[[nodiscard]] bool empty() const noexcept { return steps.empty(); }
	[[nodiscard]] size_t size() const noexcept { return steps.size(); }
};

} // namespace engine::ai::htn

#endif // ORRA_ENGINE_AI_HTN_HTN_COMPILER_H_INCLUDED
