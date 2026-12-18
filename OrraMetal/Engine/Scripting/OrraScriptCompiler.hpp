#pragma once
#ifndef ORRA_ENGINE_SCRIPTING_ORRA_SCRIPT_COMPILER_HPP_INCLUDED
#define ORRA_ENGINE_SCRIPTING_ORRA_SCRIPT_COMPILER_HPP_INCLUDED

// ============================================================================
// OrraScript: Pure C++20 Scripting Language Compiler, Optimizer & Zero-Alloc VM
//
// Mirrored Engine Config:
//   Engine/Config/Scripting/orra_script_compiler_config.json  (schema_version: 1)
//
// Features:
//   - Complete Lexer with exact file:line:col source spans & // /* */ comments.
//   - Recursive-Descent + Pratt Expression Parser & Arena-Indexed AST.
//   - Static Type & Scope Checker with structured CompileDiagnostic reporting
//     (undeclared variables, immutability violations, type mismatches, wrong
//     argument counts, non-boolean conditions, break/continue outside loops,
//     invalid struct fields).
//   - Constant Folding + Jump Threading + Dead-Jump Elimination optimizer passes.
//   - Zero-steady-state-allocation, lockless bytecode runtime (OrraScriptRuntime)
//     supporting recursion, structs, arrays, vec3/math/ECS host intrinsics,
//     deterministic instruction-budget sandboxing, cooperative coroutines
//     (yield / wait_sec), state-preserving hot-reload, reflected ECS Registry
//     binding (Reflect<T> + engine::ecs::Registry), and direct lowering to
//     engine::core::extensibility::SandboxedScriptVm bytecode (VmProgram).
//
// Strictly engine-generic C++20 (-std=c++20 -Wall -Wextra -Werror).
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Extensibility/CrossPlatformI18nReflectionAndScripting.hpp"
#include "Engine/Core/SystemScheduler.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine::scripting {

inline constexpr uint32_t kInvalidAstNode = std::numeric_limits<uint32_t>::max();
inline constexpr uint32_t kInvalidCoroutineId = std::numeric_limits<uint32_t>::max();
inline constexpr uint32_t kGlobalArenaBit = 0x80000000u;

// Trivially-copyable typed EventBus payload emitted by scripts & gameplay graphs.
struct ScriptSignalEvent {
	static constexpr size_t kRingCapacity = 256u;
	static constexpr size_t kMaxNameBytes = 40u;

	uint64_t nameHash = 0ull;
	int64_t entityId = 0;
	double payload = 0.0;
	uint8_t nameLen = 0u;
	std::array<char, kMaxNameBytes> name{};

	[[nodiscard]] static constexpr uint64_t hashName( std::string_view sv ) noexcept {
		uint64_t h = 14695981039346656037ull;
		for ( const char c : sv ) {
			h ^= static_cast<uint64_t>( static_cast<unsigned char>( c ) );
			h *= 1099511628211ull;
		}
		return h;
	}

	[[nodiscard]] static ScriptSignalEvent make( std::string_view evName, int64_t entId = 0,
												 double pay = 0.0 ) noexcept {
		ScriptSignalEvent ev{};
		ev.nameHash = hashName( evName );
		ev.entityId = entId;
		ev.payload = pay;
		const size_t n = std::min<size_t>( evName.size(), kMaxNameBytes );
		ev.nameLen = static_cast<uint8_t>( n );
		if ( n > 0u ) {
			std::memcpy( ev.name.data(), evName.data(), n );
		}
		return ev;
	}

	[[nodiscard]] std::string_view eventName() const noexcept {
		return std::string_view( name.data(), nameLen );
	}
};
static_assert( std::is_trivially_copyable_v<ScriptSignalEvent> );

// ============================================================================
// 1. Strict Mirrored Engine Configuration
// ============================================================================

struct OrraScriptCompilerConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;
	uint64_t maxInstructionsPerCall = 100000ull;
	uint32_t maxCallDepth = 128u;
	uint32_t initialStackCapacity = 2048u;
	uint32_t initialHeapSlots = 1024u;
	uint32_t maxAstDepth = 256u;
	bool enableConstantFolding = true;
	bool enableDeadJumpElimination = true;
	bool trapOnNonFiniteFloat = true;
	bool preserveLiveStateOnHotReload = true;

	[[nodiscard]] bool operator==( const OrraScriptCompilerConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<OrraScriptCompilerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		OrraScriptCompilerConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.maxInstructionsPerCall =
			static_cast<uint64_t>( r.requireInt64AtLeast( "max_instructions_per_call", 1 ) );
		cfg.maxCallDepth = r.requireUintAtLeast( "max_call_depth", 1u );
		cfg.initialStackCapacity = r.requireUintAtLeast( "initial_stack_capacity", 16u );
		cfg.initialHeapSlots = r.requireUintAtLeast( "initial_heap_slots", 16u );
		cfg.maxAstDepth = r.requireUintAtLeast( "max_ast_depth", 8u );
		cfg.enableConstantFolding = r.requireBool( "enable_constant_folding" );
		cfg.enableDeadJumpElimination = r.requireBool( "enable_dead_jump_elimination" );
		cfg.trapOnNonFiniteFloat = r.requireBool( "trap_on_non_finite_float" );
		cfg.preserveLiveStateOnHotReload = r.requireBool( "preserve_live_state_on_hot_reload" );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<OrraScriptCompilerConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<OrraScriptCompilerConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OrraScriptCompilerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OrraScriptCompilerConfig>( "Scripting/OrraScriptCompiler" );
	}
};

// ============================================================================
// 2. Source Spans & Structured Diagnostics
// ============================================================================

struct SourceSpan {
	uint32_t line = 1u;
	uint32_t col = 1u;
	uint32_t offset = 0u;
	uint32_t length = 0u;

	[[nodiscard]] constexpr bool operator==( const SourceSpan& ) const noexcept = default;
};

enum class DiagnosticCode : uint16_t {
	None = 0u,
	CompilerDisabled,
	LexUnterminatedString,
	LexUnterminatedComment,
	LexInvalidToken,
	ParseUnexpectedToken,
	ParseInvalidAssignmentTarget,
	ParseDepthExceeded,
	DuplicateSymbol,
	UndeclaredVariable,
	UndeclaredFunction,
	UndeclaredType,
	ImmutabilityViolation,
	TypeMismatch,
	WrongArgumentCount,
	NonBooleanCondition,
	BreakOutsideLoop,
	ContinueOutsideLoop,
	InvalidFieldName,
	InvalidFieldCount,
	MissingReturn,
	InvalidIndexTarget,
	NotCallable,
};

[[nodiscard]] constexpr std::string_view diagnosticCodeName( DiagnosticCode c ) noexcept {
	switch ( c ) {
		case DiagnosticCode::None:
			return "OK";
		case DiagnosticCode::CompilerDisabled:
			return "COMPILER_DISABLED";
		case DiagnosticCode::LexUnterminatedString:
			return "LEX_UNTERMINATED_STRING";
		case DiagnosticCode::LexUnterminatedComment:
			return "LEX_UNTERMINATED_COMMENT";
		case DiagnosticCode::LexInvalidToken:
			return "LEX_INVALID_TOKEN";
		case DiagnosticCode::ParseUnexpectedToken:
			return "PARSE_UNEXPECTED_TOKEN";
		case DiagnosticCode::ParseInvalidAssignmentTarget:
			return "PARSE_INVALID_ASSIGNMENT_TARGET";
		case DiagnosticCode::ParseDepthExceeded:
			return "PARSE_DEPTH_EXCEEDED";
		case DiagnosticCode::DuplicateSymbol:
			return "DUPLICATE_SYMBOL";
		case DiagnosticCode::UndeclaredVariable:
			return "UNDECLARED_VARIABLE";
		case DiagnosticCode::UndeclaredFunction:
			return "UNDECLARED_FUNCTION";
		case DiagnosticCode::UndeclaredType:
			return "UNDECLARED_TYPE";
		case DiagnosticCode::ImmutabilityViolation:
			return "IMMUTABILITY_VIOLATION";
		case DiagnosticCode::TypeMismatch:
			return "TYPE_MISMATCH";
		case DiagnosticCode::WrongArgumentCount:
			return "WRONG_ARGUMENT_COUNT";
		case DiagnosticCode::NonBooleanCondition:
			return "NON_BOOLEAN_CONDITION";
		case DiagnosticCode::BreakOutsideLoop:
			return "BREAK_OUTSIDE_LOOP";
		case DiagnosticCode::ContinueOutsideLoop:
			return "CONTINUE_OUTSIDE_LOOP";
		case DiagnosticCode::InvalidFieldName:
			return "INVALID_FIELD_NAME";
		case DiagnosticCode::InvalidFieldCount:
			return "INVALID_FIELD_COUNT";
		case DiagnosticCode::MissingReturn:
			return "MISSING_RETURN";
		case DiagnosticCode::InvalidIndexTarget:
			return "INVALID_INDEX_TARGET";
		case DiagnosticCode::NotCallable:
			return "NOT_CALLABLE";
	}
	return "UNKNOWN";
}

struct CompileDiagnostic {
	std::string file{};
	uint32_t line = 1u;
	uint32_t col = 1u;
	DiagnosticCode code = DiagnosticCode::None;
	std::string message{};

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		oss << ( file.empty() ? "<script>" : file ) << ':' << line << ':' << col << ": ["
			<< diagnosticCodeName( code ) << "] " << message;
		return oss.str();
	}

	[[nodiscard]] bool operator==( const CompileDiagnostic& ) const = default;
};

// ============================================================================
// 3. Value & Type System (Zero-Alloc 16-Byte POD ScriptValue)
// ============================================================================

enum class ValueKind : uint8_t {
	Void = 0u,
	Int,
	Float,
	Bool,
	String,
	Struct,
	Array,
};

[[nodiscard]] constexpr std::string_view valueKindName( ValueKind k ) noexcept {
	switch ( k ) {
		case ValueKind::Void:
			return "void";
		case ValueKind::Int:
			return "int";
		case ValueKind::Float:
			return "float";
		case ValueKind::Bool:
			return "bool";
		case ValueKind::String:
			return "string";
		case ValueKind::Struct:
			return "struct";
		case ValueKind::Array:
			return "array";
	}
	return "void";
}

struct ScriptType {
	ValueKind kind = ValueKind::Void;
	ValueKind elemKind = ValueKind::Void;
	uint32_t structTypeId = 0u;
	uint32_t elemStructTypeId = 0u;
	uint32_t fixedArrayLen = 0u; // 0 => unsized slice [T]

	[[nodiscard]] static constexpr ScriptType makeVoid() noexcept {
		ScriptType t{};
		t.kind = ValueKind::Void;
		return t;
	}
	[[nodiscard]] static constexpr ScriptType makeInt() noexcept {
		ScriptType t{};
		t.kind = ValueKind::Int;
		return t;
	}
	[[nodiscard]] static constexpr ScriptType makeFloat() noexcept {
		ScriptType t{};
		t.kind = ValueKind::Float;
		return t;
	}
	[[nodiscard]] static constexpr ScriptType makeBool() noexcept {
		ScriptType t{};
		t.kind = ValueKind::Bool;
		return t;
	}
	[[nodiscard]] static constexpr ScriptType makeString() noexcept {
		ScriptType t{};
		t.kind = ValueKind::String;
		return t;
	}

	[[nodiscard]] static constexpr ScriptType makeStruct( uint32_t id ) noexcept {
		ScriptType t{};
		t.kind = ValueKind::Struct;
		t.structTypeId = id;
		return t;
	}

	[[nodiscard]] static constexpr ScriptType makeArray( ValueKind elem, uint32_t elemStruct = 0u,
														 uint32_t fixedLen = 0u ) noexcept {
		ScriptType t{};
		t.kind = ValueKind::Array;
		t.elemKind = elem;
		t.elemStructTypeId = elemStruct;
		t.fixedArrayLen = fixedLen;
		return t;
	}

	[[nodiscard]] constexpr bool exactEquals( const ScriptType& o ) const noexcept {
		return kind == o.kind && elemKind == o.elemKind && structTypeId == o.structTypeId &&
			   elemStructTypeId == o.elemStructTypeId && fixedArrayLen == o.fixedArrayLen;
	}

	// Allows [T; N] to bind to parameter/annotation [T] seamlessly.
	[[nodiscard]] constexpr bool assignableTo( const ScriptType& dst ) const noexcept {
		if ( kind != dst.kind ) {
			return false;
		}
		if ( kind == ValueKind::Struct ) {
			return structTypeId == dst.structTypeId;
		}
		if ( kind == ValueKind::Array ) {
			if ( elemKind != dst.elemKind ) {
				return false;
			}
			if ( elemKind == ValueKind::Struct && elemStructTypeId != dst.elemStructTypeId ) {
				return false;
			}
			return dst.fixedArrayLen == 0u || fixedArrayLen == 0u || fixedArrayLen == dst.fixedArrayLen;
		}
		return true;
	}

	[[nodiscard]] constexpr bool operator==( const ScriptType& ) const noexcept = default;
};

struct ScriptValue {
	ValueKind kind = ValueKind::Void;
	uint8_t pad0 = 0u;
	uint16_t pad1 = 0u;
	uint32_t aux = 0u;
	uint64_t bits = 0ull;

	[[nodiscard]] static constexpr ScriptValue makeVoid() noexcept { return ScriptValue{}; }

	[[nodiscard]] static constexpr ScriptValue makeInt( int64_t v ) noexcept {
		ScriptValue sv{};
		sv.kind = ValueKind::Int;
		sv.bits = static_cast<uint64_t>( v );
		return sv;
	}

	[[nodiscard]] static constexpr ScriptValue makeFloat( double v ) noexcept {
		ScriptValue sv{};
		sv.kind = ValueKind::Float;
		sv.bits = std::bit_cast<uint64_t>( v == 0.0 ? 0.0 : v );
		return sv;
	}

	[[nodiscard]] static constexpr ScriptValue makeBool( bool v ) noexcept {
		ScriptValue sv{};
		sv.kind = ValueKind::Bool;
		sv.bits = v ? 1ull : 0ull;
		return sv;
	}

	[[nodiscard]] static constexpr ScriptValue makeString( uint32_t stringId, uint32_t byteLen = 0u ) noexcept {
		ScriptValue sv{};
		sv.kind = ValueKind::String;
		sv.aux = byteLen;
		sv.bits = static_cast<uint64_t>( stringId );
		return sv;
	}

	[[nodiscard]] static constexpr ScriptValue makeStruct( uint32_t typeId, uint32_t arenaOffset ) noexcept {
		ScriptValue sv{};
		sv.kind = ValueKind::Struct;
		sv.aux = typeId;
		sv.bits = static_cast<uint64_t>( arenaOffset );
		return sv;
	}

	[[nodiscard]] static constexpr ScriptValue makeArray( uint32_t length, uint32_t arenaOffset,
														  ValueKind elemKind = ValueKind::Void,
														  uint16_t elemStructId = 0u ) noexcept {
		ScriptValue sv{};
		sv.kind = ValueKind::Array;
		sv.pad0 = static_cast<uint8_t>( elemKind );
		sv.pad1 = elemStructId;
		sv.aux = length;
		sv.bits = static_cast<uint64_t>( arenaOffset );
		return sv;
	}

	[[nodiscard]] constexpr int64_t asInt() const noexcept { return static_cast<int64_t>( bits ); }
	[[nodiscard]] constexpr double asFloat() const noexcept { return std::bit_cast<double>( bits ); }
	[[nodiscard]] constexpr bool asBool() const noexcept { return bits != 0ull; }
	[[nodiscard]] constexpr uint32_t asStringId() const noexcept { return static_cast<uint32_t>( bits ); }
	[[nodiscard]] constexpr uint32_t asArenaOffset() const noexcept { return static_cast<uint32_t>( bits ); }
	[[nodiscard]] constexpr uint32_t structTypeId() const noexcept { return aux; }
	[[nodiscard]] constexpr uint32_t arrayLength() const noexcept { return aux; }
	[[nodiscard]] constexpr ValueKind arrayElemKind() const noexcept { return static_cast<ValueKind>( pad0 ); }
	[[nodiscard]] constexpr uint32_t arrayElemStructId() const noexcept { return static_cast<uint32_t>( pad1 ); }

	[[nodiscard]] constexpr bool operator==( const ScriptValue& ) const noexcept = default;
};
static_assert( sizeof( ScriptValue ) == 16u );
static_assert( std::is_trivially_copyable_v<ScriptValue> );

// ============================================================================
// 4. Bytecode ISA, Module Metadata & Host Callbacks
// ============================================================================

enum class BuiltinId : uint8_t {
	None = 0u,
	Sin,
	Cos,
	Sqrt,
	AbsF,
	AbsI,
	MinF,
	MaxF,
	FloorF,
	CeilF,
	ClampF,
	LerpF,
	ToFloat,
	ToInt,
	ArrayLen,
	Dot3Struct,
	Dot3Scalars,
	Len3Struct,
	Len3Scalars,
	EcsHasComponent2,
	EcsHasComponent3,
	EcsGet2,
	EcsGet3,
	EcsSet3,
	EcsSet4,
	EmitEvent1,
	EmitEvent2,
	EmitEvent3,
	WaitSec,
};

enum class ScriptOpcode : uint8_t {
	Nop = 0u,
	Halt,
	Pop,
	Dup,
	Dup2,
	PushVoid,
	PushInt,
	PushFloat,
	PushBool,
	PushString,
	LoadLocal,
	StoreLocal,
	LoadGlobal,
	StoreGlobal,
	AddI,
	SubI,
	MulI,
	DivI,
	ModI,
	NegI,
	CmpEqI,
	CmpNeI,
	CmpLtI,
	CmpLeI,
	CmpGtI,
	CmpGeI,
	AddF,
	SubF,
	MulF,
	DivF,
	ModF,
	NegF,
	CmpEqF,
	CmpNeF,
	CmpLtF,
	CmpLeF,
	CmpGtF,
	CmpGeF,
	NotB,
	CmpEqB,
	CmpNeB,
	CmpEqS,
	CmpNeS,
	StructNew,
	StructClone,
	StructGet,
	StructSet,
	ArrayNew,
	ArrayClone,
	ArrayGet,
	ArraySet,
	Jump,
	JumpIfFalse,
	JumpIfTrue,
	Call,
	RetVal,
	RetVoid,
	Intrinsic,
	HostCall,
	Yield,
	WaitSec,
};

struct ScriptInstruction {
	ScriptOpcode op = ScriptOpcode::Nop;
	uint8_t flags = 0u;
	uint16_t b = 0u;
	uint32_t a = 0u;
	int64_t imm = 0;

	[[nodiscard]] constexpr bool operator==( const ScriptInstruction& ) const noexcept = default;
};
static_assert( sizeof( ScriptInstruction ) == 16u );
static_assert( std::is_trivially_copyable_v<ScriptInstruction> );

struct StructFieldLayout {
	std::string name{};
	ScriptType type{};
	uint32_t fieldIndex = 0u;
};

struct StructLayout {
	std::string name{};
	uint32_t typeId = 0u;
	bool isBuiltin = false;
	std::vector<StructFieldLayout> fields{};

	[[nodiscard]] std::optional<uint32_t> findField( std::string_view fieldName ) const noexcept {
		for ( const auto& f : fields ) {
			if ( f.name == fieldName ) {
				return f.fieldIndex;
			}
		}
		return std::nullopt;
	}
};

struct CompiledFunctionInfo {
	std::string name{};
	uint32_t fnIndex = 0u;
	uint32_t entryPc = 0u;
	uint32_t paramCount = 0u;
	uint32_t localSlotCount = 0u;
	std::vector<ScriptType> paramTypes{};
	ScriptType returnType{};
	bool isExported = false;
};

struct CompiledGlobalInfo {
	std::string name{};
	uint32_t slot = 0u;
	ScriptType type{};
	bool isMutable = false;
	bool isConst = false;
	bool isExported = false;
	ScriptValue constDefault{};
};

struct ScriptOptStats {
	uint32_t constantsFolded = 0u;
	uint32_t jumpsThreaded = 0u;
	uint32_t deadJumpsEliminated = 0u;
	uint32_t instructionsBeforeOpt = 0u;
	uint32_t instructionsAfterOpt = 0u;

	[[nodiscard]] bool operator==( const ScriptOptStats& ) const noexcept = default;
};

struct VmYieldMeta {
	uint32_t resumePc = 0u;
	ScriptType type{};
};

struct CompiledScriptModule {
	std::string fileName{};
	std::vector<ScriptInstruction> code{};
	std::vector<uint32_t> lineMap{};
	std::vector<SourceSpan> spanMap{};
	std::vector<std::string> stringPool{};
	std::vector<StructLayout> structs{};
	std::vector<CompiledFunctionInfo> functions{};
	std::vector<CompiledGlobalInfo> globals{};
	uint32_t initEntryPc = 0u;
	bool hasInitCode = false;
	ScriptOptStats optStats{};

	// Canonical unified SandboxedScriptVm bytecode & linear-memory layout (compiled directly for every module).
	engine::core::extensibility::VmProgram vmProgram{};
	std::vector<SourceSpan> vmPcToSpan{};
	uint32_t vmInitPc = 0u;
	uint32_t vmInitSubPc = 0u;
	std::vector<uint32_t> vmFuncCallEntryPcs{};
	std::vector<uint32_t> vmFuncBodyEntryPcs{};
	std::vector<uint64_t> vmStringSlices{};
	std::vector<VmYieldMeta> vmYieldMetas{};
	uint32_t vmRoDataEnd = 0u;
	uint32_t vmMetaBase = 0u;
	uint32_t vmArgPassBase = 0u;
	uint32_t vmGlobalsBase = 0u;
	uint32_t vmGlobalHeapBase = 0u;
	uint32_t vmFrameStackBase = 0u;
	uint32_t vmLocalHeapBase = 0u;
	uint32_t vmRequiredMemoryBytes = 65536u;

	[[nodiscard]] std::optional<uint32_t> findFunction( std::string_view name ) const noexcept {
		for ( const auto& fn : functions ) {
			if ( fn.name == name ) {
				return fn.fnIndex;
			}
		}
		return std::nullopt;
	}

	[[nodiscard]] std::optional<uint32_t> findGlobal( std::string_view name ) const noexcept {
		for ( const auto& g : globals ) {
			if ( g.name == name ) {
				return g.slot;
			}
		}
		return std::nullopt;
	}

	[[nodiscard]] std::optional<uint32_t> findStruct( std::string_view name ) const noexcept {
		for ( const auto& st : structs ) {
			if ( st.name == name ) {
				return st.typeId;
			}
		}
		return std::nullopt;
	}
};

struct ScriptCompileResult {
	bool ok = false;
	CompiledScriptModule module{};
	std::vector<CompileDiagnostic> diagnostics{};

	[[nodiscard]] explicit operator bool() const noexcept { return ok; }
};

// Zero-allocation host callback table (flat C function pointers, zero std::function).
struct ScriptHostBridge {
	void* userData = nullptr;
	bool ( *ecsGet )( void* userData, int64_t entityId, std::string_view component, std::string_view field,
					  double& outValue ) noexcept = nullptr;
	bool ( *ecsSet )( void* userData, int64_t entityId, std::string_view component, std::string_view field,
					  double value ) noexcept = nullptr;
	bool ( *emitEvent )( void* userData, std::string_view eventName, int64_t entityId,
						 double payload ) noexcept = nullptr;
	engine::core::extensibility::EcsAccessStatus ( *ecsGetChecked )(
		void* userData, int64_t entityId, std::string_view component, std::string_view field,
		double& outValue ) noexcept = nullptr;
	engine::core::extensibility::EcsAccessStatus ( *ecsSetChecked )(
		void* userData, int64_t entityId, std::string_view component, std::string_view field,
		double value ) noexcept = nullptr;
	bool ( *ecsHasComponent )( void* userData, int64_t entityId, std::string_view component,
							   std::string_view field ) noexcept = nullptr;
	const engine::events::EventRuntime* eventRuntime = nullptr;
};

using CustomHostFnCallback = bool ( * )( void* userData, const ScriptValue* args, uint32_t argCount,
										 ScriptValue& outResult ) noexcept;

struct CustomHostFunctionDecl {
	std::string name{};
	std::vector<ScriptType> paramTypes{};
	ScriptType returnType{};
	CustomHostFnCallback callback = nullptr;
	void* userData = nullptr;
};

// ============================================================================
// 5. Internal Lexer, Arena AST, Parser, Type Checker, Optimizer & Codegen
// ============================================================================

namespace detail {

enum class TokenKind : uint8_t {
	Eof = 0u,
	Invalid,
	IntLit,
	FloatLit,
	StringLit,
	True,
	False,
	Ident,
	KwFn,
	KwStruct,
	KwLet,
	KwMut,
	KwConst,
	KwExport,
	KwIf,
	KwElse,
	KwWhile,
	KwFor,
	KwIn,
	KwBreak,
	KwContinue,
	KwReturn,
	KwYield,
	Plus,
	Minus,
	Star,
	Slash,
	Percent,
	Assign,
	PlusEq,
	MinusEq,
	StarEq,
	SlashEq,
	EqEq,
	BangEq,
	Lt,
	LtEq,
	Gt,
	GtEq,
	AmpAmp,
	PipePipe,
	Bang,
	Arrow,
	DotDot,
	DotDotEq,
	LParen,
	RParen,
	LBrace,
	RBrace,
	LBracket,
	RBracket,
	Comma,
	Colon,
	Semi,
	Dot,
};

struct Token {
	TokenKind kind = TokenKind::Eof;
	SourceSpan span{};
	std::string text{};
	int64_t intVal = 0;
	double floatVal = 0.0;
};

[[nodiscard]] inline std::string formatTypeName( const ScriptType& t, const std::vector<StructLayout>& structs ) {
	if ( t.kind == ValueKind::Struct ) {
		if ( t.structTypeId < structs.size() ) {
			return structs[t.structTypeId].name;
		}
		return "struct#" + std::to_string( t.structTypeId );
	}
	if ( t.kind == ValueKind::Array ) {
		std::string elem = ( t.elemKind == ValueKind::Struct && t.elemStructTypeId < structs.size() )
							   ? structs[t.elemStructTypeId].name
							   : std::string( valueKindName( t.elemKind ) );
		if ( t.fixedArrayLen > 0u ) {
			return "[" + elem + "; " + std::to_string( t.fixedArrayLen ) + "]";
		}
		return "[" + elem + "]";
	}
	return std::string( valueKindName( t.kind ) );
}

class Lexer {
	std::string_view src_;
	std::string file_;
	size_t pos_ = 0u;
	uint32_t line_ = 1u;
	uint32_t col_ = 1u;
	std::vector<CompileDiagnostic>& diags_;

	[[nodiscard]] bool eof() const noexcept { return pos_ >= src_.size(); }
	[[nodiscard]] char peek( size_t ahead = 0u ) const noexcept {
		return ( pos_ + ahead < src_.size() ) ? src_[pos_ + ahead] : '\0';
	}

	char advance() noexcept {
		const char c = src_[pos_++];
		if ( c == '\n' ) {
			++line_;
			col_ = 1u;
		} else {
			++col_;
		}
		return c;
	}

	void emitError( DiagnosticCode code, uint32_t line, uint32_t col, std::string msg ) {
		diags_.push_back( CompileDiagnostic{ file_, line, col, code, std::move( msg ) } );
	}

	void skipWhitespaceAndComments() {
		while ( !eof() ) {
			const char c = peek();
			if ( c == ' ' || c == '\t' || c == '\r' || c == '\n' ) {
				advance();
				continue;
			}
			if ( c == '/' && peek( 1u ) == '/' ) {
				advance();
				advance();
				while ( !eof() && peek() != '\n' ) {
					advance();
				}
				continue;
			}
			if ( c == '/' && peek( 1u ) == '*' ) {
				const uint32_t sLine = line_;
				const uint32_t sCol = col_;
				advance();
				advance();
				bool closed = false;
				while ( !eof() ) {
					if ( peek() == '*' && peek( 1u ) == '/' ) {
						advance();
						advance();
						closed = true;
						break;
					}
					advance();
				}
				if ( !closed ) {
					emitError( DiagnosticCode::LexUnterminatedComment, sLine, sCol, "unterminated block comment" );
				}
				continue;
			}
			break;
		}
	}

public:
	Lexer( std::string_view src, std::string file, std::vector<CompileDiagnostic>& diags )
		: src_( src ), file_( std::move( file ) ), diags_( diags ) {}

	[[nodiscard]] std::vector<Token> tokenize() {
		std::vector<Token> out;
		out.reserve( src_.size() / 4u + 16u );

		for ( ;; ) {
			skipWhitespaceAndComments();
			const uint32_t startLine = line_;
			const uint32_t startCol = col_;
			const uint32_t startOff = static_cast<uint32_t>( pos_ );

			if ( eof() ) {
				out.push_back( Token{ TokenKind::Eof, SourceSpan{ startLine, startCol, startOff, 0u }, {}, 0, 0.0 } );
				break;
			}

			const char c = peek();

			// Identifiers and keywords
			if ( std::isalpha( static_cast<unsigned char>( c ) ) || c == '_' ) {
				while ( !eof() && ( std::isalnum( static_cast<unsigned char>( peek() ) ) || peek() == '_' ) ) {
					advance();
				}
				const std::string_view sv = src_.substr( startOff, pos_ - startOff );
				Token tok{};
				tok.span = SourceSpan{ startLine, startCol, startOff, static_cast<uint32_t>( sv.size() ) };
				tok.text = std::string( sv );
				if ( sv == "fn" )
					tok.kind = TokenKind::KwFn;
				else if ( sv == "struct" )
					tok.kind = TokenKind::KwStruct;
				else if ( sv == "let" )
					tok.kind = TokenKind::KwLet;
				else if ( sv == "mut" )
					tok.kind = TokenKind::KwMut;
				else if ( sv == "const" )
					tok.kind = TokenKind::KwConst;
				else if ( sv == "export" )
					tok.kind = TokenKind::KwExport;
				else if ( sv == "if" )
					tok.kind = TokenKind::KwIf;
				else if ( sv == "else" )
					tok.kind = TokenKind::KwElse;
				else if ( sv == "while" )
					tok.kind = TokenKind::KwWhile;
				else if ( sv == "for" )
					tok.kind = TokenKind::KwFor;
				else if ( sv == "in" )
					tok.kind = TokenKind::KwIn;
				else if ( sv == "break" )
					tok.kind = TokenKind::KwBreak;
				else if ( sv == "continue" )
					tok.kind = TokenKind::KwContinue;
				else if ( sv == "return" )
					tok.kind = TokenKind::KwReturn;
				else if ( sv == "yield" )
					tok.kind = TokenKind::KwYield;
				else if ( sv == "true" )
					tok.kind = TokenKind::True;
				else if ( sv == "false" )
					tok.kind = TokenKind::False;
				else
					tok.kind = TokenKind::Ident;
				out.push_back( std::move( tok ) );
				continue;
			}

			// Numbers (carefully preserving `0..n` as Int + DotDot!)
			if ( std::isdigit( static_cast<unsigned char>( c ) ) ) {
				bool isHex = false;
				if ( c == '0' && ( peek( 1u ) == 'x' || peek( 1u ) == 'X' ) ) {
					isHex = true;
					advance();
					advance();
					while ( !eof() && std::isxdigit( static_cast<unsigned char>( peek() ) ) ) {
						advance();
					}
				} else {
					while ( !eof() && std::isdigit( static_cast<unsigned char>( peek() ) ) ) {
						advance();
					}
				}
				bool isFloat = false;
				if ( !isHex ) {
					if ( peek() == '.' && std::isdigit( static_cast<unsigned char>( peek( 1u ) ) ) ) {
						isFloat = true;
						advance();
						while ( !eof() && std::isdigit( static_cast<unsigned char>( peek() ) ) ) {
							advance();
						}
					}
					if ( peek() == 'e' || peek() == 'E' ) {
						isFloat = true;
						advance();
						if ( peek() == '+' || peek() == '-' ) {
							advance();
						}
						while ( !eof() && std::isdigit( static_cast<unsigned char>( peek() ) ) ) {
							advance();
						}
					}
				}
				const size_t numEnd = pos_;
				if ( !isHex && ( peek() == 'f' || peek() == 'F' ) ) {
					isFloat = true;
					advance();
				}
				const std::string_view rawNum = src_.substr( startOff, numEnd - startOff );
				Token tok{};
				tok.span = SourceSpan{ startLine, startCol, startOff, static_cast<uint32_t>( pos_ - startOff ) };
				tok.text = std::string( src_.substr( startOff, pos_ - startOff ) );
				if ( isFloat ) {
					tok.kind = TokenKind::FloatLit;
					std::string tmp( rawNum );
					char* endPtr = nullptr;
					tok.floatVal = std::strtod( tmp.c_str(), &endPtr );
					if ( endPtr != tmp.c_str() + tmp.size() || !std::isfinite( tok.floatVal ) ) {
						emitError( DiagnosticCode::LexInvalidToken, startLine, startCol,
								   "invalid float literal '" + tok.text + "'" );
						tok.kind = TokenKind::Invalid;
					}
				} else {
					tok.kind = TokenKind::IntLit;
					int64_t val = 0;
					const char* pStart = rawNum.data() + ( isHex ? 2u : 0u );
					const char* pEnd = rawNum.data() + rawNum.size();
					const auto [ptr, ec] = std::from_chars( pStart, pEnd, val, isHex ? 16 : 10 );
					if ( ec != std::errc{} || ptr != pEnd ) {
						emitError( DiagnosticCode::LexInvalidToken, startLine, startCol,
								   "invalid integer literal '" + tok.text + "'" );
						tok.kind = TokenKind::Invalid;
					} else {
						tok.intVal = val;
					}
				}
				out.push_back( std::move( tok ) );
				continue;
			}

			// String literals
			if ( c == '"' ) {
				advance();
				std::string decoded;
				bool terminated = false;
				while ( !eof() ) {
					const char sc = advance();
					if ( sc == '"' ) {
						terminated = true;
						break;
					}
					if ( sc == '\n' ) {
						emitError( DiagnosticCode::LexUnterminatedString, startLine, startCol,
								   "unterminated string literal" );
						break;
					}
					if ( sc == '\\' ) {
						if ( eof() ) {
							emitError( DiagnosticCode::LexUnterminatedString, startLine, startCol,
									   "unterminated string escape sequence" );
							break;
						}
						const char esc = advance();
						switch ( esc ) {
							case 'n':
								decoded.push_back( '\n' );
								break;
							case 'r':
								decoded.push_back( '\r' );
								break;
							case 't':
								decoded.push_back( '\t' );
								break;
							case '\\':
								decoded.push_back( '\\' );
								break;
							case '"':
								decoded.push_back( '"' );
								break;
							case '0':
								decoded.push_back( '\0' );
								break;
							default:
								decoded.push_back( esc );
								break;
						}
					} else {
						decoded.push_back( sc );
					}
				}
				if ( !terminated ) {
					if ( eof() ) {
						emitError( DiagnosticCode::LexUnterminatedString, startLine, startCol,
								   "unterminated string literal at end of file" );
					}
					out.push_back( Token{ TokenKind::Invalid,
										  SourceSpan{ startLine, startCol, startOff,
													  static_cast<uint32_t>( pos_ - startOff ) },
										  std::move( decoded ), 0, 0.0 } );
				} else {
					out.push_back( Token{ TokenKind::StringLit,
										  SourceSpan{ startLine, startCol, startOff,
													  static_cast<uint32_t>( pos_ - startOff ) },
										  std::move( decoded ), 0, 0.0 } );
				}
				continue;
			}

			// Operators & punctuation
			advance();
			TokenKind kind = TokenKind::Invalid;
			switch ( c ) {
				case '+':
					if ( peek() == '=' ) {
						advance();
						kind = TokenKind::PlusEq;
					} else {
						kind = TokenKind::Plus;
					}
					break;
				case '-':
					if ( peek() == '>' ) {
						advance();
						kind = TokenKind::Arrow;
					} else if ( peek() == '=' ) {
						advance();
						kind = TokenKind::MinusEq;
					} else {
						kind = TokenKind::Minus;
					}
					break;
				case '*':
					if ( peek() == '=' ) {
						advance();
						kind = TokenKind::StarEq;
					} else {
						kind = TokenKind::Star;
					}
					break;
				case '/':
					if ( peek() == '=' ) {
						advance();
						kind = TokenKind::SlashEq;
					} else {
						kind = TokenKind::Slash;
					}
					break;
				case '%':
					kind = TokenKind::Percent;
					break;
				case '=':
					if ( peek() == '=' ) {
						advance();
						kind = TokenKind::EqEq;
					} else {
						kind = TokenKind::Assign;
					}
					break;
				case '!':
					if ( peek() == '=' ) {
						advance();
						kind = TokenKind::BangEq;
					} else {
						kind = TokenKind::Bang;
					}
					break;
				case '<':
					if ( peek() == '=' ) {
						advance();
						kind = TokenKind::LtEq;
					} else {
						kind = TokenKind::Lt;
					}
					break;
				case '>':
					if ( peek() == '=' ) {
						advance();
						kind = TokenKind::GtEq;
					} else {
						kind = TokenKind::Gt;
					}
					break;
				case '&':
					if ( peek() == '&' ) {
						advance();
						kind = TokenKind::AmpAmp;
					} else {
						emitError( DiagnosticCode::LexInvalidToken, startLine, startCol,
								   "unexpected '&' (did you mean '&&'?)" );
					}
					break;
				case '|':
					if ( peek() == '|' ) {
						advance();
						kind = TokenKind::PipePipe;
					} else {
						emitError( DiagnosticCode::LexInvalidToken, startLine, startCol,
								   "unexpected '|' (did you mean '||'?)" );
					}
					break;
				case '.':
					if ( peek() == '.' ) {
						advance();
						if ( peek() == '=' ) {
							advance();
							kind = TokenKind::DotDotEq;
						} else {
							kind = TokenKind::DotDot;
						}
					} else {
						kind = TokenKind::Dot;
					}
					break;
				case '(':
					kind = TokenKind::LParen;
					break;
				case ')':
					kind = TokenKind::RParen;
					break;
				case '{':
					kind = TokenKind::LBrace;
					break;
				case '}':
					kind = TokenKind::RBrace;
					break;
				case '[':
					kind = TokenKind::LBracket;
					break;
				case ']':
					kind = TokenKind::RBracket;
					break;
				case ',':
					kind = TokenKind::Comma;
					break;
				case ':':
					kind = TokenKind::Colon;
					break;
				case ';':
					kind = TokenKind::Semi;
					break;
				default:
					emitError( DiagnosticCode::LexInvalidToken, startLine, startCol,
							   std::string( "unexpected character '" ) + c + "'" );
					break;
			}

			out.push_back( Token{ kind,
								  SourceSpan{ startLine, startCol, startOff,
											  static_cast<uint32_t>( pos_ - startOff ) },
								  std::string( src_.substr( startOff, pos_ - startOff ) ), 0, 0.0 } );
		}
		return out;
	}
};

// ============================================================================
// Arena-Indexed AST Nodes
// ============================================================================

struct TypeAnnotation {
	SourceSpan span{};
	std::string name{};
	bool isArray = false;
	bool hasFixedLen = false;
	uint32_t fixedLen = 0u;
};

enum class ExprKind : uint8_t {
	IntLit = 0u,
	FloatLit,
	BoolLit,
	StringLit,
	Ident,
	Unary,
	Binary,
	Call,
	FieldAccess,
	IndexAccess,
	ArrayLit,
	StructLit,
};

struct ExprNode {
	ExprKind kind = ExprKind::IntLit;
	SourceSpan span{};
	TokenKind op = TokenKind::Eof;
	int64_t intVal = 0;
	double floatVal = 0.0;
	bool boolVal = false;
	std::string strVal{};
	uint32_t lhs = kInvalidAstNode;
	uint32_t rhs = kInvalidAstNode;
	std::vector<uint32_t> args{};
	std::vector<std::string> fieldNames{};
	std::vector<SourceSpan> fieldSpans{};

	// Semantic checker results
	ScriptType resolvedType{};
	bool isConstFolded = false;
	ScriptValue foldedVal{};
	int32_t resolvedSlot = -1;
	bool resolvedIsGlobal = false;
	uint32_t resolvedFieldIdx = 0u;
	uint32_t resolvedStructTypeId = 0u;
	int32_t resolvedFnIndex = -1;
	int32_t resolvedHostFnIndex = -1;
	BuiltinId resolvedBuiltin = BuiltinId::None;
	uint32_t resolvedStringId = 0u;
};

enum class StmtKind : uint8_t {
	Block = 0u,
	VarDecl,
	Assign,
	ExprStmt,
	If,
	While,
	ForRange,
	Break,
	Continue,
	Return,
	Yield,
};

struct StmtNode {
	StmtKind kind = StmtKind::Block;
	SourceSpan span{};
	std::string name{};
	bool isMutable = false;
	bool isConst = false;
	bool isExported = false;
	bool hasTypeAnn = false;
	TypeAnnotation typeAnn{};
	TokenKind assignOp = TokenKind::Assign;
	uint32_t targetExpr = kInvalidAstNode;
	uint32_t expr = kInvalidAstNode;
	uint32_t endExpr = kInvalidAstNode;
	bool rangeInclusive = false;
	uint32_t thenStmt = kInvalidAstNode;
	uint32_t elseStmt = kInvalidAstNode;
	std::vector<uint32_t> stmts{};

	// Semantic checker results
	ScriptType resolvedType{};
	int32_t resolvedSlot = -1;
	int32_t resolvedEndSlot = -1;
};

struct StructFieldAst {
	std::string name{};
	TypeAnnotation typeAnn{};
	SourceSpan span{};
};

struct StructDeclAst {
	std::string name{};
	SourceSpan span{};
	bool isExported = false;
	std::vector<StructFieldAst> fields{};
};

struct ParamDeclAst {
	std::string name{};
	bool isMutable = false;
	TypeAnnotation typeAnn{};
	SourceSpan span{};
};

struct FnDeclAst {
	std::string name{};
	SourceSpan span{};
	bool isExported = false;
	bool hasReturnType = false;
	TypeAnnotation returnTypeAnn{};
	std::vector<ParamDeclAst> params{};
	uint32_t bodyStmt = kInvalidAstNode;

	// Semantic checker results
	uint32_t fnIndex = 0u;
	uint32_t localSlotCount = 0u;
	std::vector<ScriptType> paramTypes{};
	ScriptType returnType{};
};

struct GlobalDeclAst {
	std::string name{};
	SourceSpan span{};
	bool isMutable = false;
	bool isConst = false;
	bool isExported = false;
	bool hasTypeAnn = false;
	TypeAnnotation typeAnn{};
	uint32_t initExpr = kInvalidAstNode;

	// Semantic checker results
	uint32_t slot = 0u;
	ScriptType resolvedType{};
	bool isCompileConst = false;
	ScriptValue constVal{};
};

struct ScriptAst {
	std::vector<ExprNode> exprs{};
	std::vector<StmtNode> stmts{};
	std::vector<StructDeclAst> structs{};
	std::vector<FnDeclAst> functions{};
	std::vector<GlobalDeclAst> globals{};

	[[nodiscard]] uint32_t addExpr( ExprNode node ) {
		const uint32_t id = static_cast<uint32_t>( exprs.size() );
		exprs.push_back( std::move( node ) );
		return id;
	}

	[[nodiscard]] uint32_t addStmt( StmtNode node ) {
		const uint32_t id = static_cast<uint32_t>( stmts.size() );
		stmts.push_back( std::move( node ) );
		return id;
	}
};

// ============================================================================
// Recursive-Descent + Pratt Expression Parser
// ============================================================================

class Parser {
	const std::vector<Token>& toks_;
	std::string file_;
	uint32_t maxDepth_;
	uint32_t depth_ = 0u;
	size_t idx_ = 0u;
	ScriptAst& ast_;
	std::vector<CompileDiagnostic>& diags_;

	[[nodiscard]] const Token& peek( size_t ahead = 0u ) const noexcept {
		const size_t k = idx_ + ahead;
		return ( k < toks_.size() ) ? toks_[k] : toks_.back();
	}

	[[nodiscard]] bool atEnd() const noexcept { return peek().kind == TokenKind::Eof; }
	[[nodiscard]] bool check( TokenKind k ) const noexcept { return peek().kind == k; }

	const Token& advance() noexcept {
		if ( idx_ + 1u < toks_.size() ) {
			return toks_[idx_++];
		}
		return toks_.back();
	}

	bool match( TokenKind k ) noexcept {
		if ( check( k ) ) {
			advance();
			return true;
		}
		return false;
	}

	void errorAt( const SourceSpan& sp, DiagnosticCode code, std::string msg ) {
		diags_.push_back( CompileDiagnostic{ file_, sp.line, sp.col, code, std::move( msg ) } );
	}

	bool expect( TokenKind k, std::string_view expectedDesc ) {
		if ( check( k ) ) {
			advance();
			return true;
		}
		const Token& cur = peek();
		errorAt( cur.span, DiagnosticCode::ParseUnexpectedToken,
				 "expected " + std::string( expectedDesc ) + ", got '" +
					 ( cur.kind == TokenKind::Eof ? std::string( "EOF" ) : cur.text ) + "'" );
		return false;
	}

	void synchronizeStmt() noexcept {
		while ( !atEnd() ) {
			const TokenKind k = peek().kind;
			if ( k == TokenKind::Semi ) {
				advance();
				return;
			}
			if ( k == TokenKind::RBrace || k == TokenKind::KwFn || k == TokenKind::KwStruct ||
				 k == TokenKind::KwLet || k == TokenKind::KwConst || k == TokenKind::KwIf ||
				 k == TokenKind::KwWhile || k == TokenKind::KwFor || k == TokenKind::KwReturn ) {
				return;
			}
			advance();
		}
	}

	[[nodiscard]] static int binaryPrecedence( TokenKind k ) noexcept {
		switch ( k ) {
			case TokenKind::PipePipe:
				return 1;
			case TokenKind::AmpAmp:
				return 2;
			case TokenKind::EqEq:
			case TokenKind::BangEq:
				return 3;
			case TokenKind::Lt:
			case TokenKind::LtEq:
			case TokenKind::Gt:
			case TokenKind::GtEq:
				return 4;
			case TokenKind::Plus:
			case TokenKind::Minus:
				return 5;
			case TokenKind::Star:
			case TokenKind::Slash:
			case TokenKind::Percent:
				return 6;
			default:
				return 0;
		}
	}

	[[nodiscard]] static bool isAssignOp( TokenKind k ) noexcept {
		return k == TokenKind::Assign || k == TokenKind::PlusEq || k == TokenKind::MinusEq ||
			   k == TokenKind::StarEq || k == TokenKind::SlashEq;
	}

	[[nodiscard]] bool looksLikeStructLiteral() const noexcept {
		if ( peek( 0u ).kind != TokenKind::LBrace ) {
			return false;
		}
		if ( peek( 1u ).kind == TokenKind::RBrace ) {
			return true;
		}
		return peek( 1u ).kind == TokenKind::Ident && peek( 2u ).kind == TokenKind::Colon;
	}

	[[nodiscard]] bool parseTypeAnnotation( TypeAnnotation& out ) {
		out = TypeAnnotation{};
		out.span = peek().span;
		if ( match( TokenKind::LBracket ) ) {
			out.isArray = true;
			if ( !check( TokenKind::Ident ) ) {
				errorAt( peek().span, DiagnosticCode::ParseUnexpectedToken, "expected array element type name" );
				return false;
			}
			out.name = advance().text;
			if ( match( TokenKind::Semi ) ) {
				if ( !check( TokenKind::IntLit ) || peek().intVal <= 0 ) {
					errorAt( peek().span, DiagnosticCode::ParseUnexpectedToken,
							 "expected positive integer array length" );
					return false;
				}
				out.hasFixedLen = true;
				out.fixedLen = static_cast<uint32_t>( advance().intVal );
			}
			return expect( TokenKind::RBracket, "']'" );
		}
		if ( !check( TokenKind::Ident ) ) {
			errorAt( peek().span, DiagnosticCode::ParseUnexpectedToken, "expected type name" );
			return false;
		}
		out.name = advance().text;
		return true;
	}

	[[nodiscard]] uint32_t parsePrimary( bool allowStructLiteral ) {
		if ( depth_ >= maxDepth_ ) {
			errorAt( peek().span, DiagnosticCode::ParseDepthExceeded, "maximum AST nesting depth exceeded" );
			return kInvalidAstNode;
		}
		++depth_;
		struct DepthGuard {
			uint32_t& d;
			~DepthGuard() noexcept { --d; }
		} guard{ depth_ };

		const Token cur = peek();

		if ( cur.kind == TokenKind::IntLit ) {
			advance();
			ExprNode n{};
			n.kind = ExprKind::IntLit;
			n.span = cur.span;
			n.intVal = cur.intVal;
			return ast_.addExpr( std::move( n ) );
		}
		if ( cur.kind == TokenKind::FloatLit ) {
			advance();
			ExprNode n{};
			n.kind = ExprKind::FloatLit;
			n.span = cur.span;
			n.floatVal = cur.floatVal;
			return ast_.addExpr( std::move( n ) );
		}
		if ( cur.kind == TokenKind::True || cur.kind == TokenKind::False ) {
			advance();
			ExprNode n{};
			n.kind = ExprKind::BoolLit;
			n.span = cur.span;
			n.boolVal = ( cur.kind == TokenKind::True );
			return ast_.addExpr( std::move( n ) );
		}
		if ( cur.kind == TokenKind::StringLit ) {
			advance();
			ExprNode n{};
			n.kind = ExprKind::StringLit;
			n.span = cur.span;
			n.strVal = cur.text;
			return ast_.addExpr( std::move( n ) );
		}
		if ( cur.kind == TokenKind::LParen ) {
			advance();
			const uint32_t inner = parseExpr( 1, true );
			(void)expect( TokenKind::RParen, "')'" );
			return inner;
		}
		if ( cur.kind == TokenKind::LBracket ) {
			advance();
			std::vector<uint32_t> elems;
			if ( !check( TokenKind::RBracket ) ) {
				for ( ;; ) {
					const uint32_t e = parseExpr( 1, true );
					if ( e != kInvalidAstNode ) {
						elems.push_back( e );
					}
					if ( !match( TokenKind::Comma ) ) {
						break;
					}
					if ( check( TokenKind::RBracket ) ) {
						break;
					}
				}
			}
			(void)expect( TokenKind::RBracket, "']'" );
			ExprNode n{};
			n.kind = ExprKind::ArrayLit;
			n.span = cur.span;
			n.args = std::move( elems );
			return ast_.addExpr( std::move( n ) );
		}
		if ( cur.kind == TokenKind::Ident ) {
			advance();
			if ( allowStructLiteral && looksLikeStructLiteral() ) {
				advance(); // '{'
				std::vector<std::string> fieldNames;
				std::vector<SourceSpan> fieldSpans;
				std::vector<uint32_t> fieldVals;
				if ( !check( TokenKind::RBrace ) ) {
					for ( ;; ) {
						if ( !check( TokenKind::Ident ) ) {
							errorAt( peek().span, DiagnosticCode::ParseUnexpectedToken,
									 "expected struct field name" );
							break;
						}
						const Token ft = advance();
						if ( !expect( TokenKind::Colon, "':'" ) ) {
							break;
						}
						const uint32_t fv = parseExpr( 1, true );
						fieldNames.push_back( ft.text );
						fieldSpans.push_back( ft.span );
						fieldVals.push_back( fv );
						if ( !match( TokenKind::Comma ) ) {
							break;
						}
						if ( check( TokenKind::RBrace ) ) {
							break;
						}
					}
				}
				(void)expect( TokenKind::RBrace, "'}'" );
				ExprNode n{};
				n.kind = ExprKind::StructLit;
				n.span = cur.span;
				n.strVal = cur.text;
				n.args = std::move( fieldVals );
				n.fieldNames = std::move( fieldNames );
				n.fieldSpans = std::move( fieldSpans );
				return ast_.addExpr( std::move( n ) );
			}
			ExprNode n{};
			n.kind = ExprKind::Ident;
			n.span = cur.span;
			n.strVal = cur.text;
			return ast_.addExpr( std::move( n ) );
		}

		errorAt( cur.span, DiagnosticCode::ParseUnexpectedToken,
				 "expected expression, got '" +
					 ( cur.kind == TokenKind::Eof ? std::string( "EOF" ) : cur.text ) + "'" );
		if ( !atEnd() ) {
			advance();
		}
		return kInvalidAstNode;
	}

	[[nodiscard]] uint32_t parsePostfix( bool allowStructLiteral ) {
		uint32_t exprId = parsePrimary( allowStructLiteral );
		if ( exprId == kInvalidAstNode ) {
			return kInvalidAstNode;
		}
		for ( ;; ) {
			if ( check( TokenKind::LParen ) ) {
				const SourceSpan sp = advance().span;
				std::vector<uint32_t> callArgs;
				if ( !check( TokenKind::RParen ) ) {
					for ( ;; ) {
						const uint32_t arg = parseExpr( 1, true );
						if ( arg != kInvalidAstNode ) {
							callArgs.push_back( arg );
						}
						if ( !match( TokenKind::Comma ) ) {
							break;
						}
						if ( check( TokenKind::RParen ) ) {
							break;
						}
					}
				}
				(void)expect( TokenKind::RParen, "')'" );
				ExprNode callNode{};
				callNode.kind = ExprKind::Call;
				callNode.span = sp;
				callNode.lhs = exprId;
				callNode.args = std::move( callArgs );
				exprId = ast_.addExpr( std::move( callNode ) );
				continue;
			}
			if ( check( TokenKind::Dot ) ) {
				advance();
				if ( !check( TokenKind::Ident ) ) {
					errorAt( peek().span, DiagnosticCode::ParseUnexpectedToken, "expected field name after '.'" );
					return exprId;
				}
				const Token fieldTok = advance();
				ExprNode fieldNode{};
				fieldNode.kind = ExprKind::FieldAccess;
				fieldNode.span = fieldTok.span;
				fieldNode.lhs = exprId;
				fieldNode.strVal = fieldTok.text;
				exprId = ast_.addExpr( std::move( fieldNode ) );
				continue;
			}
			if ( check( TokenKind::LBracket ) ) {
				const SourceSpan sp = advance().span;
				const uint32_t idxExpr = parseExpr( 1, true );
				(void)expect( TokenKind::RBracket, "']'" );
				ExprNode idxNode{};
				idxNode.kind = ExprKind::IndexAccess;
				idxNode.span = sp;
				idxNode.lhs = exprId;
				idxNode.rhs = idxExpr;
				exprId = ast_.addExpr( std::move( idxNode ) );
				continue;
			}
			break;
		}
		return exprId;
	}

	[[nodiscard]] uint32_t parseUnary( bool allowStructLiteral ) {
		if ( check( TokenKind::Minus ) || check( TokenKind::Bang ) ) {
			if ( depth_ >= maxDepth_ ) {
				errorAt( peek().span, DiagnosticCode::ParseDepthExceeded, "maximum AST nesting depth exceeded" );
				return kInvalidAstNode;
			}
			++depth_;
			const Token opTok = advance();
			const uint32_t operand = parseUnary( allowStructLiteral );
			--depth_;
			ExprNode n{};
			n.kind = ExprKind::Unary;
			n.span = opTok.span;
			n.op = opTok.kind;
			n.lhs = operand;
			return ast_.addExpr( std::move( n ) );
		}
		return parsePostfix( allowStructLiteral );
	}

	[[nodiscard]] uint32_t parseExpr( int minPrec, bool allowStructLiteral ) {
		uint32_t lhs = parseUnary( allowStructLiteral );
		if ( lhs == kInvalidAstNode ) {
			return kInvalidAstNode;
		}
		for ( ;; ) {
			const Token opTok = peek();
			const int prec = binaryPrecedence( opTok.kind );
			if ( prec < minPrec ) {
				break;
			}
			advance();
			const uint32_t rhs = parseExpr( prec + 1, allowStructLiteral );
			ExprNode bin{};
			bin.kind = ExprKind::Binary;
			bin.span = opTok.span;
			bin.op = opTok.kind;
			bin.lhs = lhs;
			bin.rhs = rhs;
			lhs = ast_.addExpr( std::move( bin ) );
		}
		return lhs;
	}

	[[nodiscard]] uint32_t parseBlock() {
		if ( depth_ >= maxDepth_ ) {
			errorAt( peek().span, DiagnosticCode::ParseDepthExceeded, "maximum AST nesting depth exceeded" );
			return kInvalidAstNode;
		}
		++depth_;
		struct DepthGuard {
			uint32_t& d;
			~DepthGuard() noexcept { --d; }
		} guard{ depth_ };

		const SourceSpan sp = peek().span;
		if ( !expect( TokenKind::LBrace, "'{'" ) ) {
			return kInvalidAstNode;
		}
		std::vector<uint32_t> body;
		while ( !atEnd() && !check( TokenKind::RBrace ) ) {
			const size_t before = idx_;
			const uint32_t st = parseStmt();
			if ( st != kInvalidAstNode ) {
				body.push_back( st );
			}
			if ( idx_ == before && !atEnd() ) {
				advance();
			}
		}
		(void)expect( TokenKind::RBrace, "'}'" );
		StmtNode blk{};
		blk.kind = StmtKind::Block;
		blk.span = sp;
		blk.stmts = std::move( body );
		return ast_.addStmt( std::move( blk ) );
	}

	[[nodiscard]] uint32_t parseStmt() {
		const Token cur = peek();

		if ( cur.kind == TokenKind::LBrace ) {
			return parseBlock();
		}

		if ( cur.kind == TokenKind::KwLet || cur.kind == TokenKind::KwConst ) {
			advance();
			const bool isConst = ( cur.kind == TokenKind::KwConst );
			const bool isMut = !isConst && match( TokenKind::KwMut );
			if ( !check( TokenKind::Ident ) ) {
				errorAt( peek().span, DiagnosticCode::ParseUnexpectedToken, "expected variable name" );
				synchronizeStmt();
				return kInvalidAstNode;
			}
			const Token nameTok = advance();
			bool hasType = false;
			TypeAnnotation tann{};
			if ( match( TokenKind::Colon ) ) {
				hasType = parseTypeAnnotation( tann );
			}
			if ( !expect( TokenKind::Assign, "'='" ) ) {
				synchronizeStmt();
				return kInvalidAstNode;
			}
			const uint32_t initId = parseExpr( 1, true );
			(void)expect( TokenKind::Semi, "';'" );
			StmtNode s{};
			s.kind = StmtKind::VarDecl;
			s.span = nameTok.span;
			s.name = nameTok.text;
			s.isMutable = isMut;
			s.isConst = isConst;
			s.hasTypeAnn = hasType;
			s.typeAnn = std::move( tann );
			s.expr = initId;
			return ast_.addStmt( std::move( s ) );
		}

		if ( cur.kind == TokenKind::KwIf ) {
			advance();
			const uint32_t condId = parseExpr( 1, false );
			const uint32_t thenId = parseBlock();
			uint32_t elseId = kInvalidAstNode;
			if ( match( TokenKind::KwElse ) ) {
				if ( check( TokenKind::KwIf ) ) {
					elseId = parseStmt();
				} else {
					elseId = parseBlock();
				}
			}
			StmtNode s{};
			s.kind = StmtKind::If;
			s.span = cur.span;
			s.expr = condId;
			s.thenStmt = thenId;
			s.elseStmt = elseId;
			return ast_.addStmt( std::move( s ) );
		}

		if ( cur.kind == TokenKind::KwWhile ) {
			advance();
			const uint32_t condId = parseExpr( 1, false );
			const uint32_t bodyId = parseBlock();
			StmtNode s{};
			s.kind = StmtKind::While;
			s.span = cur.span;
			s.expr = condId;
			s.thenStmt = bodyId;
			return ast_.addStmt( std::move( s ) );
		}

		if ( cur.kind == TokenKind::KwFor ) {
			advance();
			if ( !check( TokenKind::Ident ) ) {
				errorAt( peek().span, DiagnosticCode::ParseUnexpectedToken, "expected loop variable name after 'for'" );
				synchronizeStmt();
				return kInvalidAstNode;
			}
			const Token varTok = advance();
			if ( !expect( TokenKind::KwIn, "'in'" ) ) {
				synchronizeStmt();
				return kInvalidAstNode;
			}
			const uint32_t startId = parseExpr( 1, false );
			bool inclusive = false;
			if ( match( TokenKind::DotDotEq ) ) {
				inclusive = true;
			} else if ( !expect( TokenKind::DotDot, "'..'" ) ) {
				synchronizeStmt();
				return kInvalidAstNode;
			}
			const uint32_t endId = parseExpr( 1, false );
			const uint32_t bodyId = parseBlock();
			StmtNode s{};
			s.kind = StmtKind::ForRange;
			s.span = cur.span;
			s.name = varTok.text;
			s.expr = startId;
			s.endExpr = endId;
			s.rangeInclusive = inclusive;
			s.thenStmt = bodyId;
			return ast_.addStmt( std::move( s ) );
		}

		if ( cur.kind == TokenKind::KwBreak ) {
			advance();
			(void)expect( TokenKind::Semi, "';'" );
			StmtNode s{};
			s.kind = StmtKind::Break;
			s.span = cur.span;
			return ast_.addStmt( std::move( s ) );
		}

		if ( cur.kind == TokenKind::KwContinue ) {
			advance();
			(void)expect( TokenKind::Semi, "';'" );
			StmtNode s{};
			s.kind = StmtKind::Continue;
			s.span = cur.span;
			return ast_.addStmt( std::move( s ) );
		}

		if ( cur.kind == TokenKind::KwReturn ) {
			advance();
			uint32_t valId = kInvalidAstNode;
			if ( !check( TokenKind::Semi ) ) {
				valId = parseExpr( 1, true );
			}
			(void)expect( TokenKind::Semi, "';'" );
			StmtNode s{};
			s.kind = StmtKind::Return;
			s.span = cur.span;
			s.expr = valId;
			return ast_.addStmt( std::move( s ) );
		}

		if ( cur.kind == TokenKind::KwYield ) {
			advance();
			uint32_t valId = kInvalidAstNode;
			if ( !check( TokenKind::Semi ) ) {
				valId = parseExpr( 1, true );
			}
			(void)expect( TokenKind::Semi, "';'" );
			StmtNode s{};
			s.kind = StmtKind::Yield;
			s.span = cur.span;
			s.expr = valId;
			return ast_.addStmt( std::move( s ) );
		}

		// Expression statement or assignment statement
		const uint32_t lhsId = parseExpr( 1, true );
		if ( lhsId == kInvalidAstNode ) {
			synchronizeStmt();
			return kInvalidAstNode;
		}
		if ( isAssignOp( peek().kind ) ) {
			const Token opTok = advance();
			const ExprKind lhsKind = ast_.exprs[lhsId].kind;
			if ( lhsKind != ExprKind::Ident && lhsKind != ExprKind::FieldAccess &&
				 lhsKind != ExprKind::IndexAccess ) {
				errorAt( ast_.exprs[lhsId].span, DiagnosticCode::ParseInvalidAssignmentTarget,
						 "left-hand side of assignment is not assignable" );
			}
			const uint32_t rhsId = parseExpr( 1, true );
			(void)expect( TokenKind::Semi, "';'" );
			StmtNode s{};
			s.kind = StmtKind::Assign;
			s.span = opTok.span;
			s.assignOp = opTok.kind;
			s.targetExpr = lhsId;
			s.expr = rhsId;
			return ast_.addStmt( std::move( s ) );
		}

		(void)expect( TokenKind::Semi, "';'" );
		StmtNode s{};
		s.kind = StmtKind::ExprStmt;
		s.span = cur.span;
		s.expr = lhsId;
		return ast_.addStmt( std::move( s ) );
	}

	void parseStructDecl( bool isExported ) {
		advance(); // 'struct'
		if ( !check( TokenKind::Ident ) ) {
			errorAt( peek().span, DiagnosticCode::ParseUnexpectedToken, "expected struct name" );
			return;
		}
		const Token nameTok = advance();
		if ( !expect( TokenKind::LBrace, "'{'" ) ) {
			return;
		}
		StructDeclAst sd{};
		sd.name = nameTok.text;
		sd.span = nameTok.span;
		sd.isExported = isExported;
		while ( !atEnd() && !check( TokenKind::RBrace ) ) {
			if ( !check( TokenKind::Ident ) ) {
				errorAt( peek().span, DiagnosticCode::ParseUnexpectedToken, "expected struct field name" );
				break;
			}
			const Token ft = advance();
			if ( !expect( TokenKind::Colon, "':'" ) ) {
				break;
			}
			TypeAnnotation ta{};
			if ( !parseTypeAnnotation( ta ) ) {
				break;
			}
			sd.fields.push_back( StructFieldAst{ ft.text, std::move( ta ), ft.span } );
			if ( !match( TokenKind::Comma ) ) {
				break;
			}
		}
		(void)expect( TokenKind::RBrace, "'}'" );
		ast_.structs.push_back( std::move( sd ) );
	}

	void parseFnDecl( bool isExported ) {
		advance(); // 'fn'
		if ( !check( TokenKind::Ident ) ) {
			errorAt( peek().span, DiagnosticCode::ParseUnexpectedToken, "expected function name" );
			return;
		}
		const Token nameTok = advance();
		if ( !expect( TokenKind::LParen, "'('" ) ) {
			return;
		}
		FnDeclAst fn{};
		fn.name = nameTok.text;
		fn.span = nameTok.span;
		fn.isExported = isExported;

		if ( !check( TokenKind::RParen ) ) {
			for ( ;; ) {
				const bool pMut = match( TokenKind::KwMut );
				if ( !check( TokenKind::Ident ) ) {
					errorAt( peek().span, DiagnosticCode::ParseUnexpectedToken, "expected parameter name" );
					break;
				}
				const Token pt = advance();
				if ( !expect( TokenKind::Colon, "':'" ) ) {
					break;
				}
				TypeAnnotation ta{};
				if ( !parseTypeAnnotation( ta ) ) {
					break;
				}
				fn.params.push_back( ParamDeclAst{ pt.text, pMut, std::move( ta ), pt.span } );
				if ( !match( TokenKind::Comma ) ) {
					break;
				}
				if ( check( TokenKind::RParen ) ) {
					break;
				}
			}
		}
		(void)expect( TokenKind::RParen, "')'" );
		if ( match( TokenKind::Arrow ) ) {
			fn.hasReturnType = parseTypeAnnotation( fn.returnTypeAnn );
		}
		fn.bodyStmt = parseBlock();
		ast_.functions.push_back( std::move( fn ) );
	}

	void parseGlobalDecl( bool isExported ) {
		const Token kw = advance(); // 'let' or 'const'
		const bool isConst = ( kw.kind == TokenKind::KwConst );
		const bool isMut = !isConst && match( TokenKind::KwMut );
		if ( !check( TokenKind::Ident ) ) {
			errorAt( peek().span, DiagnosticCode::ParseUnexpectedToken, "expected global variable name" );
			synchronizeStmt();
			return;
		}
		const Token nameTok = advance();
		bool hasType = false;
		TypeAnnotation tann{};
		if ( match( TokenKind::Colon ) ) {
			hasType = parseTypeAnnotation( tann );
		}
		if ( !expect( TokenKind::Assign, "'='" ) ) {
			synchronizeStmt();
			return;
		}
		const uint32_t initId = parseExpr( 1, true );
		(void)expect( TokenKind::Semi, "';'" );
		GlobalDeclAst gd{};
		gd.name = nameTok.text;
		gd.span = nameTok.span;
		gd.isMutable = isMut;
		gd.isConst = isConst;
		gd.isExported = isExported;
		gd.hasTypeAnn = hasType;
		gd.typeAnn = std::move( tann );
		gd.initExpr = initId;
		ast_.globals.push_back( std::move( gd ) );
	}

public:
	Parser( const std::vector<Token>& toks, std::string file, uint32_t maxDepth, ScriptAst& ast,
			std::vector<CompileDiagnostic>& diags )
		: toks_( toks ), file_( std::move( file ) ), maxDepth_( maxDepth ), ast_( ast ), diags_( diags ) {}

	void parseProgram() {
		while ( !atEnd() ) {
			const size_t before = idx_;
			const bool isExported = match( TokenKind::KwExport );
			const Token cur = peek();
			if ( cur.kind == TokenKind::KwStruct ) {
				parseStructDecl( isExported );
			} else if ( cur.kind == TokenKind::KwFn ) {
				parseFnDecl( isExported );
			} else if ( cur.kind == TokenKind::KwLet || cur.kind == TokenKind::KwConst ) {
				parseGlobalDecl( isExported );
			} else {
				errorAt( cur.span, DiagnosticCode::ParseUnexpectedToken,
						 "expected top-level declaration ('fn', 'struct', 'let', or 'const'), got '" + cur.text + "'" );
				advance();
			}
			if ( idx_ == before && !atEnd() ) {
				advance();
			}
		}
	}
};

// ============================================================================
// Static Type & Scope Checker + AST Constant Folder
// ============================================================================

class TypeChecker {
	ScriptAst& ast_;
	std::string file_;
	const OrraScriptCompilerConfig& cfg_;
	const std::vector<CustomHostFunctionDecl>& customHosts_;
	std::vector<StructLayout>& structs_;
	std::vector<std::string>& stringPool_;
	std::unordered_map<std::string, uint32_t> stringIndex_{};
	std::vector<CompileDiagnostic>& diags_;
	ScriptOptStats& optStats_;

	struct VarSymbol {
		std::string name{};
		ScriptType type{};
		int32_t slot = -1;
		bool isMutable = false;
		bool isGlobal = false;
		bool isConst = false;
		bool hasConstVal = false;
		ScriptValue constVal{};
	};

	std::vector<std::vector<VarSymbol>> scopes_{};
	std::unordered_map<std::string, uint32_t> structMap_{};
	std::unordered_map<std::string, uint32_t> fnMap_{};
	std::unordered_map<std::string, uint32_t> customHostMap_{};
	uint32_t nextLocalSlot_ = 0u;
	uint32_t loopDepth_ = 0u;
	ScriptType currentFnReturnType_{};
	bool currentFnSawReturn_ = false;

	void emitError( const SourceSpan& sp, DiagnosticCode code, std::string msg ) {
		diags_.push_back( CompileDiagnostic{ file_, sp.line, sp.col, code, std::move( msg ) } );
	}

	uint32_t internString( const std::string& s ) {
		if ( const auto it = stringIndex_.find( s ); it != stringIndex_.end() ) {
			return it->second;
		}
		const uint32_t id = static_cast<uint32_t>( stringPool_.size() );
		stringPool_.push_back( s );
		stringIndex_.emplace( s, id );
		return id;
	}

	[[nodiscard]] bool isVec3LikeStruct( const ScriptType& t ) const noexcept {
		if ( t.kind != ValueKind::Struct || t.structTypeId >= structs_.size() ) {
			return false;
		}
		const auto& st = structs_[t.structTypeId];
		if ( st.fields.size() != 3u ) {
			return false;
		}
		return st.fields[0].name == "x" && st.fields[0].type.kind == ValueKind::Float && st.fields[1].name == "y" &&
			   st.fields[1].type.kind == ValueKind::Float && st.fields[2].name == "z" &&
			   st.fields[2].type.kind == ValueKind::Float;
	}

	[[nodiscard]] std::optional<ScriptType> resolveTypeAnn( const TypeAnnotation& ta ) {
		auto resolveScalarOrStruct = [&]( const std::string& nm ) -> std::optional<ScriptType> {
			if ( nm == "void" )
				return ScriptType::makeVoid();
			if ( nm == "int" )
				return ScriptType::makeInt();
			if ( nm == "float" )
				return ScriptType::makeFloat();
			if ( nm == "bool" )
				return ScriptType::makeBool();
			if ( nm == "string" )
				return ScriptType::makeString();
			if ( const auto it = structMap_.find( nm ); it != structMap_.end() ) {
				return ScriptType::makeStruct( it->second );
			}
			return std::nullopt;
		};

		const auto base = resolveScalarOrStruct( ta.name );
		if ( !base.has_value() ) {
			emitError( ta.span, DiagnosticCode::UndeclaredType, "undeclared type '" + ta.name + "'" );
			return std::nullopt;
		}
		if ( ta.isArray ) {
			if ( base->kind == ValueKind::Void || base->kind == ValueKind::Array ) {
				emitError( ta.span, DiagnosticCode::TypeMismatch,
						   "invalid array element type '" + ta.name + "'" );
				return std::nullopt;
			}
			return ScriptType::makeArray( base->kind, base->structTypeId, ta.hasFixedLen ? ta.fixedLen : 0u );
		}
		return base;
	}

	void pushScope() { scopes_.emplace_back(); }
	void popScope() {
		if ( !scopes_.empty() ) {
			scopes_.pop_back();
		}
	}

	[[nodiscard]] const VarSymbol* lookupVar( std::string_view name ) const noexcept {
		for ( auto it = scopes_.rbegin(); it != scopes_.rend(); ++it ) {
			for ( const auto& sym : *it ) {
				if ( sym.name == name ) {
					return &sym;
				}
			}
		}
		return nullptr;
	}

	[[nodiscard]] bool declareVar( VarSymbol sym, const SourceSpan& sp ) {
		if ( scopes_.empty() ) {
			pushScope();
		}
		auto& cur = scopes_.back();
		for ( const auto& existing : cur ) {
			if ( existing.name == sym.name ) {
				emitError( sp, DiagnosticCode::DuplicateSymbol, "duplicate symbol '" + sym.name + "'" );
				return false;
			}
		}
		cur.push_back( std::move( sym ) );
		return true;
	}

	// Checks root identifier mutability for lvalue chains (`x`, `v.x`, `arr[i]`, `pts[i].x`).
	void checkLvalueMutable( uint32_t exprId, const SourceSpan& assignSpan ) {
		if ( exprId == kInvalidAstNode ) {
			return;
		}
		uint32_t cur = exprId;
		while ( cur != kInvalidAstNode ) {
			const ExprNode& e = ast_.exprs[cur];
			if ( e.kind == ExprKind::Ident ) {
				const VarSymbol* sym = lookupVar( e.strVal );
				if ( sym == nullptr ) {
					return; // already reported as UndeclaredVariable
				}
				if ( !sym->isMutable ) {
					emitError( assignSpan, DiagnosticCode::ImmutabilityViolation,
							   "cannot mutate immutable variable '" + sym->name + "' (declare with 'let mut')" );
				}
				return;
			}
			if ( e.kind == ExprKind::FieldAccess || e.kind == ExprKind::IndexAccess ) {
				cur = e.lhs;
				continue;
			}
			emitError( assignSpan, DiagnosticCode::ParseInvalidAssignmentTarget, "target is not assignable" );
			return;
		}
	}

	[[nodiscard]] ScriptType checkBuiltinCall( uint32_t callId, std::string_view fnName,
											   const std::vector<ScriptType>& argTypes, const SourceSpan& sp ) {
		auto wrongArity = [&]( std::string_view expected ) -> ScriptType {
			emitError( sp, DiagnosticCode::WrongArgumentCount,
					   "builtin '" + std::string( fnName ) + "' expects " + std::string( expected ) +
						   " argument(s), got " + std::to_string( argTypes.size() ) );
			return ScriptType::makeVoid();
		};
		auto expectArg = [&]( size_t i, ValueKind k ) -> bool {
			if ( argTypes[i].kind != k ) {
				emitError( sp, DiagnosticCode::TypeMismatch,
						   "argument " + std::to_string( i + 1u ) + " of '" + std::string( fnName ) +
							   "' expects " + std::string( valueKindName( k ) ) + ", got " +
							   formatTypeName( argTypes[i], structs_ ) );
				return false;
			}
			return true;
		};

		auto tryFoldUnaryFloat = [&]( BuiltinId bid, double ( *fn )( double ) ) -> ScriptType {
			if ( argTypes.size() != 1u ) {
				return wrongArity( "1" );
			}
			if ( !expectArg( 0u, ValueKind::Float ) ) {
				return ScriptType::makeFloat();
			}
			ast_.exprs[callId].resolvedBuiltin = bid;
			const uint32_t a0 = ast_.exprs[callId].args[0];
			if ( cfg_.enableConstantFolding && ast_.exprs[a0].isConstFolded ) {
				const double v = fn( ast_.exprs[a0].foldedVal.asFloat() );
				if ( std::isfinite( v ) ) {
					ast_.exprs[callId].isConstFolded = true;
					ast_.exprs[callId].foldedVal = ScriptValue::makeFloat( v );
					++optStats_.constantsFolded;
				}
			}
			return ScriptType::makeFloat();
		};

		if ( fnName == "sin" ) {
			return tryFoldUnaryFloat( BuiltinId::Sin, []( double x ) { return std::sin( x ); } );
		}
		if ( fnName == "cos" ) {
			return tryFoldUnaryFloat( BuiltinId::Cos, []( double x ) { return std::cos( x ); } );
		}
		if ( fnName == "sqrt" ) {
			return tryFoldUnaryFloat( BuiltinId::Sqrt, []( double x ) {
				return ( x >= 0.0 ) ? std::sqrt( x ) : std::numeric_limits<double>::quiet_NaN();
			} );
		}
		if ( fnName == "floor" ) {
			return tryFoldUnaryFloat( BuiltinId::FloorF, []( double x ) { return std::floor( x ); } );
		}
		if ( fnName == "ceil" ) {
			return tryFoldUnaryFloat( BuiltinId::CeilF, []( double x ) { return std::ceil( x ); } );
		}
		if ( fnName == "abs" ) {
			if ( argTypes.size() != 1u ) {
				return wrongArity( "1" );
			}
			if ( argTypes[0].kind == ValueKind::Int ) {
				ast_.exprs[callId].resolvedBuiltin = BuiltinId::AbsI;
				const uint32_t a0 = ast_.exprs[callId].args[0];
				if ( cfg_.enableConstantFolding && ast_.exprs[a0].isConstFolded ) {
					const int64_t v = ast_.exprs[a0].foldedVal.asInt();
					if ( v != std::numeric_limits<int64_t>::min() ) {
						ast_.exprs[callId].isConstFolded = true;
						ast_.exprs[callId].foldedVal = ScriptValue::makeInt( v < 0 ? -v : v );
						++optStats_.constantsFolded;
					}
				}
				return ScriptType::makeInt();
			}
			if ( expectArg( 0u, ValueKind::Float ) ) {
				return tryFoldUnaryFloat( BuiltinId::AbsF, []( double x ) { return std::fabs( x ); } );
			}
			return ScriptType::makeFloat();
		}
		if ( fnName == "min" || fnName == "max" ) {
			if ( argTypes.size() != 2u ) {
				return wrongArity( "2" );
			}
			(void)expectArg( 0u, ValueKind::Float );
			(void)expectArg( 1u, ValueKind::Float );
			ast_.exprs[callId].resolvedBuiltin = ( fnName == "min" ) ? BuiltinId::MinF : BuiltinId::MaxF;
			const uint32_t a0 = ast_.exprs[callId].args[0];
			const uint32_t a1 = ast_.exprs[callId].args[1];
			if ( cfg_.enableConstantFolding && ast_.exprs[a0].isConstFolded && ast_.exprs[a1].isConstFolded ) {
				const double x = ast_.exprs[a0].foldedVal.asFloat();
				const double y = ast_.exprs[a1].foldedVal.asFloat();
				ast_.exprs[callId].isConstFolded = true;
				ast_.exprs[callId].foldedVal = ScriptValue::makeFloat( fnName == "min" ? std::min( x, y ) : std::max( x, y ) );
				++optStats_.constantsFolded;
			}
			return ScriptType::makeFloat();
		}
		if ( fnName == "clamp" ) {
			if ( argTypes.size() != 3u ) {
				return wrongArity( "3" );
			}
			(void)expectArg( 0u, ValueKind::Float );
			(void)expectArg( 1u, ValueKind::Float );
			(void)expectArg( 2u, ValueKind::Float );
			ast_.exprs[callId].resolvedBuiltin = BuiltinId::ClampF;
			const uint32_t a0 = ast_.exprs[callId].args[0];
			const uint32_t a1 = ast_.exprs[callId].args[1];
			const uint32_t a2 = ast_.exprs[callId].args[2];
			if ( cfg_.enableConstantFolding && ast_.exprs[a0].isConstFolded && ast_.exprs[a1].isConstFolded &&
				 ast_.exprs[a2].isConstFolded ) {
				const double x = ast_.exprs[a0].foldedVal.asFloat();
				const double lo = ast_.exprs[a1].foldedVal.asFloat();
				const double hi = ast_.exprs[a2].foldedVal.asFloat();
				ast_.exprs[callId].isConstFolded = true;
				ast_.exprs[callId].foldedVal = ScriptValue::makeFloat( std::min( std::max( x, lo ), hi ) );
				++optStats_.constantsFolded;
			}
			return ScriptType::makeFloat();
		}
		if ( fnName == "lerp" ) {
			if ( argTypes.size() != 3u ) {
				return wrongArity( "3" );
			}
			(void)expectArg( 0u, ValueKind::Float );
			(void)expectArg( 1u, ValueKind::Float );
			(void)expectArg( 2u, ValueKind::Float );
			ast_.exprs[callId].resolvedBuiltin = BuiltinId::LerpF;
			const uint32_t a0 = ast_.exprs[callId].args[0];
			const uint32_t a1 = ast_.exprs[callId].args[1];
			const uint32_t a2 = ast_.exprs[callId].args[2];
			if ( cfg_.enableConstantFolding && ast_.exprs[a0].isConstFolded && ast_.exprs[a1].isConstFolded &&
				 ast_.exprs[a2].isConstFolded ) {
				const double a = ast_.exprs[a0].foldedVal.asFloat();
				const double b = ast_.exprs[a1].foldedVal.asFloat();
				const double t = ast_.exprs[a2].foldedVal.asFloat();
				ast_.exprs[callId].isConstFolded = true;
				ast_.exprs[callId].foldedVal = ScriptValue::makeFloat( a + ( b - a ) * t );
				++optStats_.constantsFolded;
			}
			return ScriptType::makeFloat();
		}
		if ( fnName == "to_float" ) {
			if ( argTypes.size() != 1u ) {
				return wrongArity( "1" );
			}
			(void)expectArg( 0u, ValueKind::Int );
			ast_.exprs[callId].resolvedBuiltin = BuiltinId::ToFloat;
			return ScriptType::makeFloat();
		}
		if ( fnName == "to_int" ) {
			if ( argTypes.size() != 1u ) {
				return wrongArity( "1" );
			}
			(void)expectArg( 0u, ValueKind::Float );
			ast_.exprs[callId].resolvedBuiltin = BuiltinId::ToInt;
			return ScriptType::makeInt();
		}
		if ( fnName == "len" ) {
			if ( argTypes.size() != 1u ) {
				return wrongArity( "1" );
			}
			if ( argTypes[0].kind != ValueKind::Array ) {
				emitError( sp, DiagnosticCode::TypeMismatch, "len() expects an array argument" );
				return ScriptType::makeInt();
			}
			ast_.exprs[callId].resolvedBuiltin = BuiltinId::ArrayLen;
			return ScriptType::makeInt();
		}
		if ( fnName == "dot3" ) {
			if ( argTypes.size() == 2u ) {
				if ( !isVec3LikeStruct( argTypes[0] ) || !isVec3LikeStruct( argTypes[1] ) ) {
					emitError( sp, DiagnosticCode::TypeMismatch,
							   "dot3(a, b) expects two Vec3 structs with float fields x, y, z" );
				}
				ast_.exprs[callId].resolvedBuiltin = BuiltinId::Dot3Struct;
				return ScriptType::makeFloat();
			}
			if ( argTypes.size() == 6u ) {
				for ( size_t i = 0u; i < 6u; ++i ) {
					(void)expectArg( i, ValueKind::Float );
				}
				ast_.exprs[callId].resolvedBuiltin = BuiltinId::Dot3Scalars;
				return ScriptType::makeFloat();
			}
			return wrongArity( "2 (Vec3, Vec3) or 6 (float...)" );
		}
		if ( fnName == "len3" ) {
			if ( argTypes.size() == 1u ) {
				if ( !isVec3LikeStruct( argTypes[0] ) ) {
					emitError( sp, DiagnosticCode::TypeMismatch,
							   "len3(v) expects a Vec3 struct with float fields x, y, z" );
				}
				ast_.exprs[callId].resolvedBuiltin = BuiltinId::Len3Struct;
				return ScriptType::makeFloat();
			}
			if ( argTypes.size() == 3u ) {
				for ( size_t i = 0u; i < 3u; ++i ) {
					(void)expectArg( i, ValueKind::Float );
				}
				ast_.exprs[callId].resolvedBuiltin = BuiltinId::Len3Scalars;
				return ScriptType::makeFloat();
			}
			return wrongArity( "1 (Vec3) or 3 (float, float, float)" );
		}
		if ( fnName == "has_component" ) {
			if ( argTypes.size() == 2u ) {
				(void)expectArg( 0u, ValueKind::Int );
				(void)expectArg( 1u, ValueKind::String );
				ast_.exprs[callId].resolvedBuiltin = BuiltinId::EcsHasComponent2;
				return ScriptType::makeBool();
			}
			if ( argTypes.size() == 3u ) {
				(void)expectArg( 0u, ValueKind::Int );
				(void)expectArg( 1u, ValueKind::String );
				(void)expectArg( 2u, ValueKind::String );
				ast_.exprs[callId].resolvedBuiltin = BuiltinId::EcsHasComponent3;
				return ScriptType::makeBool();
			}
			return wrongArity( "2 or 3" );
		}
		if ( fnName == "ecs_get" ) {
			if ( argTypes.size() == 2u ) {
				(void)expectArg( 0u, ValueKind::Int );
				(void)expectArg( 1u, ValueKind::String );
				ast_.exprs[callId].resolvedBuiltin = BuiltinId::EcsGet2;
				return ScriptType::makeFloat();
			}
			if ( argTypes.size() == 3u ) {
				(void)expectArg( 0u, ValueKind::Int );
				(void)expectArg( 1u, ValueKind::String );
				(void)expectArg( 2u, ValueKind::String );
				ast_.exprs[callId].resolvedBuiltin = BuiltinId::EcsGet3;
				return ScriptType::makeFloat();
			}
			return wrongArity( "2 or 3" );
		}
		if ( fnName == "ecs_set" ) {
			if ( argTypes.size() == 3u ) {
				(void)expectArg( 0u, ValueKind::Int );
				(void)expectArg( 1u, ValueKind::String );
				(void)expectArg( 2u, ValueKind::Float );
				ast_.exprs[callId].resolvedBuiltin = BuiltinId::EcsSet3;
				return ScriptType::makeBool();
			}
			if ( argTypes.size() == 4u ) {
				(void)expectArg( 0u, ValueKind::Int );
				(void)expectArg( 1u, ValueKind::String );
				(void)expectArg( 2u, ValueKind::String );
				(void)expectArg( 3u, ValueKind::Float );
				ast_.exprs[callId].resolvedBuiltin = BuiltinId::EcsSet4;
				return ScriptType::makeBool();
			}
			return wrongArity( "3 or 4" );
		}
		if ( fnName == "emit_event" ) {
			if ( argTypes.size() == 1u ) {
				(void)expectArg( 0u, ValueKind::String );
				ast_.exprs[callId].resolvedBuiltin = BuiltinId::EmitEvent1;
				return ScriptType::makeBool();
			}
			if ( argTypes.size() == 2u ) {
				(void)expectArg( 0u, ValueKind::String );
				(void)expectArg( 1u, ValueKind::Float );
				ast_.exprs[callId].resolvedBuiltin = BuiltinId::EmitEvent2;
				return ScriptType::makeBool();
			}
			if ( argTypes.size() == 3u ) {
				(void)expectArg( 0u, ValueKind::String );
				(void)expectArg( 1u, ValueKind::Int );
				(void)expectArg( 2u, ValueKind::Float );
				ast_.exprs[callId].resolvedBuiltin = BuiltinId::EmitEvent3;
				return ScriptType::makeBool();
			}
			return wrongArity( "1, 2, or 3" );
		}
		if ( fnName == "wait_sec" ) {
			if ( argTypes.size() != 1u ) {
				return wrongArity( "1" );
			}
			(void)expectArg( 0u, ValueKind::Float );
			ast_.exprs[callId].resolvedBuiltin = BuiltinId::WaitSec;
			return ScriptType::makeVoid();
		}

		emitError( sp, DiagnosticCode::UndeclaredFunction, "undeclared function '" + std::string( fnName ) + "'" );
		return ScriptType::makeVoid();
	}

	[[nodiscard]] ScriptType checkExpr( uint32_t exprId ) {
		if ( exprId == kInvalidAstNode ) {
			return ScriptType::makeVoid();
		}
		const ExprKind kind = ast_.exprs[exprId].kind;
		const SourceSpan sp = ast_.exprs[exprId].span;

		switch ( kind ) {
			case ExprKind::IntLit: {
				auto& e = ast_.exprs[exprId];
				e.resolvedType = ScriptType::makeInt();
				e.isConstFolded = true;
				e.foldedVal = ScriptValue::makeInt( e.intVal );
				return e.resolvedType;
			}
			case ExprKind::FloatLit: {
				auto& e = ast_.exprs[exprId];
				e.resolvedType = ScriptType::makeFloat();
				e.isConstFolded = true;
				e.foldedVal = ScriptValue::makeFloat( e.floatVal );
				return e.resolvedType;
			}
			case ExprKind::BoolLit: {
				auto& e = ast_.exprs[exprId];
				e.resolvedType = ScriptType::makeBool();
				e.isConstFolded = true;
				e.foldedVal = ScriptValue::makeBool( e.boolVal );
				return e.resolvedType;
			}
			case ExprKind::StringLit: {
				const uint32_t sid = internString( ast_.exprs[exprId].strVal );
				const uint32_t slen = static_cast<uint32_t>( ast_.exprs[exprId].strVal.size() );
				auto& e = ast_.exprs[exprId];
				e.resolvedStringId = sid;
				e.resolvedType = ScriptType::makeString();
				e.isConstFolded = true;
				e.foldedVal = ScriptValue::makeString( sid, slen );
				return e.resolvedType;
			}
			case ExprKind::Ident: {
				const std::string name = ast_.exprs[exprId].strVal;
				const VarSymbol* sym = lookupVar( name );
				if ( sym == nullptr ) {
					emitError( sp, DiagnosticCode::UndeclaredVariable, "undeclared variable '" + name + "'" );
					ast_.exprs[exprId].resolvedType = ScriptType::makeVoid();
					return ScriptType::makeVoid();
				}
				auto& e = ast_.exprs[exprId];
				e.resolvedType = sym->type;
				e.resolvedSlot = sym->slot;
				e.resolvedIsGlobal = sym->isGlobal;
				if ( cfg_.enableConstantFolding && sym->isConst && sym->hasConstVal ) {
					e.isConstFolded = true;
					e.foldedVal = sym->constVal;
				}
				return sym->type;
			}
			case ExprKind::Unary: {
				const TokenKind op = ast_.exprs[exprId].op;
				const uint32_t child = ast_.exprs[exprId].lhs;
				const ScriptType ct = checkExpr( child );
				if ( op == TokenKind::Minus ) {
					if ( ct.kind != ValueKind::Int && ct.kind != ValueKind::Float ) {
						emitError( sp, DiagnosticCode::TypeMismatch,
								   "unary '-' requires int or float, got " + formatTypeName( ct, structs_ ) );
						return ScriptType::makeVoid();
					}
					ast_.exprs[exprId].resolvedType = ct;
					if ( cfg_.enableConstantFolding && child != kInvalidAstNode && ast_.exprs[child].isConstFolded ) {
						if ( ct.kind == ValueKind::Int ) {
							const int64_t v = ast_.exprs[child].foldedVal.asInt();
							if ( v != std::numeric_limits<int64_t>::min() ) {
								ast_.exprs[exprId].isConstFolded = true;
								ast_.exprs[exprId].foldedVal = ScriptValue::makeInt( -v );
								++optStats_.constantsFolded;
							}
						} else {
							ast_.exprs[exprId].isConstFolded = true;
							ast_.exprs[exprId].foldedVal =
								ScriptValue::makeFloat( -ast_.exprs[child].foldedVal.asFloat() );
							++optStats_.constantsFolded;
						}
					}
					return ct;
				}
				if ( op == TokenKind::Bang ) {
					if ( ct.kind != ValueKind::Bool ) {
						emitError( sp, DiagnosticCode::TypeMismatch,
								   "unary '!' requires bool, got " + formatTypeName( ct, structs_ ) );
						return ScriptType::makeBool();
					}
					ast_.exprs[exprId].resolvedType = ScriptType::makeBool();
					if ( cfg_.enableConstantFolding && child != kInvalidAstNode && ast_.exprs[child].isConstFolded ) {
						ast_.exprs[exprId].isConstFolded = true;
						ast_.exprs[exprId].foldedVal = ScriptValue::makeBool( !ast_.exprs[child].foldedVal.asBool() );
						++optStats_.constantsFolded;
					}
					return ScriptType::makeBool();
				}
				return ScriptType::makeVoid();
			}
			case ExprKind::Binary: {
				const TokenKind op = ast_.exprs[exprId].op;
				const uint32_t lhsId = ast_.exprs[exprId].lhs;
				const uint32_t rhsId = ast_.exprs[exprId].rhs;
				const ScriptType lt = checkExpr( lhsId );
				const ScriptType rt = checkExpr( rhsId );

				if ( op == TokenKind::AmpAmp || op == TokenKind::PipePipe ) {
					if ( lt.kind != ValueKind::Bool || rt.kind != ValueKind::Bool ) {
						emitError( sp, DiagnosticCode::TypeMismatch,
								   "logical operator requires bool operands, got " + formatTypeName( lt, structs_ ) +
									   " and " + formatTypeName( rt, structs_ ) );
					}
					ast_.exprs[exprId].resolvedType = ScriptType::makeBool();
					if ( cfg_.enableConstantFolding && lhsId != kInvalidAstNode && rhsId != kInvalidAstNode &&
						 ast_.exprs[lhsId].isConstFolded && ast_.exprs[rhsId].isConstFolded ) {
						const bool lv = ast_.exprs[lhsId].foldedVal.asBool();
						const bool rv = ast_.exprs[rhsId].foldedVal.asBool();
						ast_.exprs[exprId].isConstFolded = true;
						ast_.exprs[exprId].foldedVal =
							ScriptValue::makeBool( op == TokenKind::AmpAmp ? ( lv && rv ) : ( lv || rv ) );
						++optStats_.constantsFolded;
					}
					return ScriptType::makeBool();
				}

				if ( op == TokenKind::EqEq || op == TokenKind::BangEq ) {
					const bool validScalar =
						lt.kind == rt.kind && ( lt.kind == ValueKind::Int || lt.kind == ValueKind::Float ||
												lt.kind == ValueKind::Bool || lt.kind == ValueKind::String );
					if ( !validScalar ) {
						emitError( sp, DiagnosticCode::TypeMismatch,
								   "cannot compare " + formatTypeName( lt, structs_ ) + " and " +
									   formatTypeName( rt, structs_ ) );
					}
					ast_.exprs[exprId].resolvedType = ScriptType::makeBool();
					if ( validScalar && cfg_.enableConstantFolding && lhsId != kInvalidAstNode &&
						 rhsId != kInvalidAstNode && ast_.exprs[lhsId].isConstFolded &&
						 ast_.exprs[rhsId].isConstFolded ) {
						bool eq = false;
						if ( lt.kind == ValueKind::Int )
							eq = ast_.exprs[lhsId].foldedVal.asInt() == ast_.exprs[rhsId].foldedVal.asInt();
						else if ( lt.kind == ValueKind::Float )
							eq = ast_.exprs[lhsId].foldedVal.asFloat() == ast_.exprs[rhsId].foldedVal.asFloat();
						else if ( lt.kind == ValueKind::Bool )
							eq = ast_.exprs[lhsId].foldedVal.asBool() == ast_.exprs[rhsId].foldedVal.asBool();
						else
							eq = ast_.exprs[lhsId].foldedVal.asStringId() == ast_.exprs[rhsId].foldedVal.asStringId();
						ast_.exprs[exprId].isConstFolded = true;
						ast_.exprs[exprId].foldedVal = ScriptValue::makeBool( op == TokenKind::EqEq ? eq : !eq );
						++optStats_.constantsFolded;
					}
					return ScriptType::makeBool();
				}

				if ( op == TokenKind::Lt || op == TokenKind::LtEq || op == TokenKind::Gt || op == TokenKind::GtEq ) {
					const bool validOrd =
						lt.kind == rt.kind && ( lt.kind == ValueKind::Int || lt.kind == ValueKind::Float );
					if ( !validOrd ) {
						emitError( sp, DiagnosticCode::TypeMismatch,
								   "relational comparison requires matching int or float operands, got " +
									   formatTypeName( lt, structs_ ) + " and " + formatTypeName( rt, structs_ ) );
					}
					ast_.exprs[exprId].resolvedType = ScriptType::makeBool();
					if ( validOrd && cfg_.enableConstantFolding && lhsId != kInvalidAstNode &&
						 rhsId != kInvalidAstNode && ast_.exprs[lhsId].isConstFolded &&
						 ast_.exprs[rhsId].isConstFolded ) {
						auto cmp = [op]( auto a, auto b ) noexcept {
							if ( op == TokenKind::Lt )
								return a < b;
							if ( op == TokenKind::LtEq )
								return a <= b;
							if ( op == TokenKind::Gt )
								return a > b;
							return a >= b;
						};
						const bool r = ( lt.kind == ValueKind::Int )
										   ? cmp( ast_.exprs[lhsId].foldedVal.asInt(),
												  ast_.exprs[rhsId].foldedVal.asInt() )
										   : cmp( ast_.exprs[lhsId].foldedVal.asFloat(),
												  ast_.exprs[rhsId].foldedVal.asFloat() );
						ast_.exprs[exprId].isConstFolded = true;
						ast_.exprs[exprId].foldedVal = ScriptValue::makeBool( r );
						++optStats_.constantsFolded;
					}
					return ScriptType::makeBool();
				}

				// Arithmetic: + - * / %
				const bool validArith =
					lt.kind == rt.kind && ( lt.kind == ValueKind::Int || lt.kind == ValueKind::Float );
				if ( !validArith ) {
					emitError( sp, DiagnosticCode::TypeMismatch,
							   "arithmetic requires matching int or float operands, got " +
								   formatTypeName( lt, structs_ ) + " and " + formatTypeName( rt, structs_ ) );
					ast_.exprs[exprId].resolvedType = ScriptType::makeVoid();
					return ScriptType::makeVoid();
				}
				ast_.exprs[exprId].resolvedType = lt;
				if ( cfg_.enableConstantFolding && lhsId != kInvalidAstNode && rhsId != kInvalidAstNode &&
					 ast_.exprs[lhsId].isConstFolded && ast_.exprs[rhsId].isConstFolded ) {
					if ( lt.kind == ValueKind::Int ) {
						const int64_t a = ast_.exprs[lhsId].foldedVal.asInt();
						const int64_t b = ast_.exprs[rhsId].foldedVal.asInt();
						bool okFold = true;
						int64_t r = 0;
						if ( op == TokenKind::Plus )
							r = static_cast<int64_t>( static_cast<uint64_t>( a ) + static_cast<uint64_t>( b ) );
						else if ( op == TokenKind::Minus )
							r = static_cast<int64_t>( static_cast<uint64_t>( a ) - static_cast<uint64_t>( b ) );
						else if ( op == TokenKind::Star )
							r = static_cast<int64_t>( static_cast<uint64_t>( a ) * static_cast<uint64_t>( b ) );
						else if ( op == TokenKind::Slash ) {
							if ( b == 0 || ( a == std::numeric_limits<int64_t>::min() && b == -1 ) )
								okFold = false;
							else
								r = a / b;
						} else if ( op == TokenKind::Percent ) {
							if ( b == 0 || ( a == std::numeric_limits<int64_t>::min() && b == -1 ) )
								okFold = false;
							else
								r = a % b;
						}
						if ( okFold ) {
							ast_.exprs[exprId].isConstFolded = true;
							ast_.exprs[exprId].foldedVal = ScriptValue::makeInt( r );
							++optStats_.constantsFolded;
						}
					} else {
						const double a = ast_.exprs[lhsId].foldedVal.asFloat();
						const double b = ast_.exprs[rhsId].foldedVal.asFloat();
						bool okFold = true;
						double r = 0.0;
						if ( op == TokenKind::Plus )
							r = a + b;
						else if ( op == TokenKind::Minus )
							r = a - b;
						else if ( op == TokenKind::Star )
							r = a * b;
						else if ( op == TokenKind::Slash ) {
							if ( b == 0.0 )
								okFold = false;
							else
								r = a / b;
						} else if ( op == TokenKind::Percent ) {
							if ( b == 0.0 )
								okFold = false;
							else
								r = std::fmod( a, b );
						}
						if ( okFold && std::isfinite( r ) ) {
							ast_.exprs[exprId].isConstFolded = true;
							ast_.exprs[exprId].foldedVal = ScriptValue::makeFloat( r );
							++optStats_.constantsFolded;
						}
					}
				}
				return lt;
			}
			case ExprKind::Call: {
				const uint32_t calleeId = ast_.exprs[exprId].lhs;
				const std::vector<uint32_t> argIds = ast_.exprs[exprId].args;
				std::vector<ScriptType> argTypes;
				argTypes.reserve( argIds.size() );
				for ( const uint32_t aid : argIds ) {
					argTypes.push_back( checkExpr( aid ) );
				}
				if ( calleeId == kInvalidAstNode || ast_.exprs[calleeId].kind != ExprKind::Ident ) {
					emitError( sp, DiagnosticCode::NotCallable, "call target must be a function name" );
					return ScriptType::makeVoid();
				}
				const std::string fnName = ast_.exprs[calleeId].strVal;

				// 1. User-defined function
				if ( const auto it = fnMap_.find( fnName ); it != fnMap_.end() ) {
					const FnDeclAst& fn = ast_.functions[it->second];
					if ( argTypes.size() != fn.paramTypes.size() ) {
						emitError( sp, DiagnosticCode::WrongArgumentCount,
								   "function '" + fnName + "' expects " + std::to_string( fn.paramTypes.size() ) +
									   " argument(s), got " + std::to_string( argTypes.size() ) );
					} else {
						for ( size_t i = 0u; i < argTypes.size(); ++i ) {
							if ( !argTypes[i].assignableTo( fn.paramTypes[i] ) ) {
								emitError( ast_.exprs[argIds[i]].span, DiagnosticCode::TypeMismatch,
										   "argument " + std::to_string( i + 1u ) + " of '" + fnName + "' expects " +
											   formatTypeName( fn.paramTypes[i], structs_ ) + ", got " +
											   formatTypeName( argTypes[i], structs_ ) );
							}
						}
					}
					ast_.exprs[exprId].resolvedFnIndex = static_cast<int32_t>( fn.fnIndex );
					ast_.exprs[exprId].resolvedType = fn.returnType;
					return fn.returnType;
				}

				// 2. Registered custom host function
				if ( const auto hit = customHostMap_.find( fnName ); hit != customHostMap_.end() ) {
					const auto& hf = customHosts_[hit->second];
					if ( argTypes.size() != hf.paramTypes.size() ) {
						emitError( sp, DiagnosticCode::WrongArgumentCount,
								   "host function '" + fnName + "' expects " + std::to_string( hf.paramTypes.size() ) +
									   " argument(s), got " + std::to_string( argTypes.size() ) );
					} else {
						for ( size_t i = 0u; i < argTypes.size(); ++i ) {
							if ( !argTypes[i].assignableTo( hf.paramTypes[i] ) ) {
								emitError( ast_.exprs[argIds[i]].span, DiagnosticCode::TypeMismatch,
										   "host argument " + std::to_string( i + 1u ) + " type mismatch" );
							}
						}
					}
					ast_.exprs[exprId].resolvedHostFnIndex = static_cast<int32_t>( hit->second );
					ast_.exprs[exprId].resolvedType = hf.returnType;
					return hf.returnType;
				}

				// 3. Built-in math / vec3 / ECS / coroutine intrinsics
				const ScriptType ret = checkBuiltinCall( exprId, fnName, argTypes, sp );
				ast_.exprs[exprId].resolvedType = ret;
				return ret;
			}
			case ExprKind::FieldAccess: {
				const uint32_t baseId = ast_.exprs[exprId].lhs;
				const std::string fieldName = ast_.exprs[exprId].strVal;
				const ScriptType baseType = checkExpr( baseId );
				if ( baseType.kind != ValueKind::Struct || baseType.structTypeId >= structs_.size() ) {
					emitError( sp, DiagnosticCode::InvalidFieldName,
							   "cannot access field '" + fieldName + "' on non-struct type " +
								   formatTypeName( baseType, structs_ ) );
					ast_.exprs[exprId].resolvedType = ScriptType::makeVoid();
					return ScriptType::makeVoid();
				}
				const StructLayout& st = structs_[baseType.structTypeId];
				const auto fIdx = st.findField( fieldName );
				if ( !fIdx.has_value() ) {
					emitError( sp, DiagnosticCode::InvalidFieldName,
							   "struct '" + st.name + "' has no field named '" + fieldName + "'" );
					ast_.exprs[exprId].resolvedType = ScriptType::makeVoid();
					return ScriptType::makeVoid();
				}
				ast_.exprs[exprId].resolvedStructTypeId = baseType.structTypeId;
				ast_.exprs[exprId].resolvedFieldIdx = *fIdx;
				ast_.exprs[exprId].resolvedType = st.fields[*fIdx].type;
				return st.fields[*fIdx].type;
			}
			case ExprKind::IndexAccess: {
				const uint32_t baseId = ast_.exprs[exprId].lhs;
				const uint32_t idxId = ast_.exprs[exprId].rhs;
				const ScriptType baseType = checkExpr( baseId );
				const ScriptType idxType = checkExpr( idxId );
				if ( baseType.kind != ValueKind::Array ) {
					emitError( sp, DiagnosticCode::InvalidIndexTarget,
							   "cannot index non-array type " + formatTypeName( baseType, structs_ ) );
					ast_.exprs[exprId].resolvedType = ScriptType::makeVoid();
					return ScriptType::makeVoid();
				}
				if ( idxType.kind != ValueKind::Int ) {
					emitError( sp, DiagnosticCode::TypeMismatch,
							   "array index must be int, got " + formatTypeName( idxType, structs_ ) );
				}
				ScriptType elemT{};
				elemT.kind = baseType.elemKind;
				elemT.structTypeId = baseType.elemStructTypeId;
				ast_.exprs[exprId].resolvedType = elemT;
				return elemT;
			}
			case ExprKind::ArrayLit: {
				const std::vector<uint32_t> elemIds = ast_.exprs[exprId].args;
				if ( elemIds.empty() ) {
					const ScriptType emptyArr = ScriptType::makeArray( ValueKind::Void, 0u, 0u );
					ast_.exprs[exprId].resolvedType = emptyArr;
					return emptyArr;
				}
				const ScriptType firstT = checkExpr( elemIds[0] );
				for ( size_t i = 1u; i < elemIds.size(); ++i ) {
					const ScriptType et = checkExpr( elemIds[i] );
					if ( !et.assignableTo( firstT ) ) {
						emitError( ast_.exprs[elemIds[i]].span, DiagnosticCode::TypeMismatch,
								   "array element " + std::to_string( i ) + " has type " +
									   formatTypeName( et, structs_ ) + ", expected " +
									   formatTypeName( firstT, structs_ ) );
					}
				}
				const ScriptType arrT = ScriptType::makeArray(
					firstT.kind, firstT.structTypeId, static_cast<uint32_t>( elemIds.size() ) );
				ast_.exprs[exprId].resolvedType = arrT;
				return arrT;
			}
			case ExprKind::StructLit: {
				const std::string stName = ast_.exprs[exprId].strVal;
				const auto stIt = structMap_.find( stName );
				if ( stIt == structMap_.end() ) {
					emitError( sp, DiagnosticCode::UndeclaredType, "undeclared struct type '" + stName + "'" );
					ast_.exprs[exprId].resolvedType = ScriptType::makeVoid();
					return ScriptType::makeVoid();
				}
				const uint32_t stId = stIt->second;
				const StructLayout& layout = structs_[stId];
				const std::vector<std::string> fNames = ast_.exprs[exprId].fieldNames;
				const std::vector<SourceSpan> fSpans = ast_.exprs[exprId].fieldSpans;
				const std::vector<uint32_t> fVals = ast_.exprs[exprId].args;

				std::vector<uint32_t> orderedArgs( layout.fields.size(), kInvalidAstNode );
				std::vector<uint8_t> seen( layout.fields.size(), 0u );
				for ( size_t i = 0u; i < fNames.size(); ++i ) {
					const ScriptType valT = checkExpr( fVals[i] );
					const auto fIdx = layout.findField( fNames[i] );
					if ( !fIdx.has_value() ) {
						emitError( fSpans[i], DiagnosticCode::InvalidFieldName,
								   "struct '" + stName + "' has no field named '" + fNames[i] + "'" );
						continue;
					}
					if ( seen[*fIdx] != 0u ) {
						emitError( fSpans[i], DiagnosticCode::DuplicateSymbol,
								   "duplicate initializer for field '" + fNames[i] + "'" );
						continue;
					}
					if ( !valT.assignableTo( layout.fields[*fIdx].type ) ) {
						emitError( fSpans[i], DiagnosticCode::TypeMismatch,
								   "field '" + fNames[i] + "' expects " +
									   formatTypeName( layout.fields[*fIdx].type, structs_ ) + ", got " +
									   formatTypeName( valT, structs_ ) );
					}
					seen[*fIdx] = 1u;
					orderedArgs[*fIdx] = fVals[i];
				}
				for ( size_t i = 0u; i < layout.fields.size(); ++i ) {
					if ( seen[i] == 0u ) {
						emitError( sp, DiagnosticCode::InvalidFieldCount,
								   "missing initializer for field '" + layout.fields[i].name + "' in struct '" +
									   stName + "'" );
					}
				}
				ast_.exprs[exprId].args = std::move( orderedArgs );
				ast_.exprs[exprId].resolvedStructTypeId = stId;
				const ScriptType stType = ScriptType::makeStruct( stId );
				ast_.exprs[exprId].resolvedType = stType;
				return stType;
			}
		}
		return ScriptType::makeVoid();
	}

	void checkStmt( uint32_t stmtId ) {
		if ( stmtId == kInvalidAstNode ) {
			return;
		}
		const StmtKind kind = ast_.stmts[stmtId].kind;
		const SourceSpan sp = ast_.stmts[stmtId].span;

		switch ( kind ) {
			case StmtKind::Block: {
				pushScope();
				const std::vector<uint32_t> children = ast_.stmts[stmtId].stmts;
				for ( const uint32_t cid : children ) {
					checkStmt( cid );
				}
				popScope();
				break;
			}
			case StmtKind::VarDecl: {
				const uint32_t initId = ast_.stmts[stmtId].expr;
				const bool hasAnn = ast_.stmts[stmtId].hasTypeAnn;
				const TypeAnnotation ta = ast_.stmts[stmtId].typeAnn;
				const bool isMut = ast_.stmts[stmtId].isMutable;
				const bool isConst = ast_.stmts[stmtId].isConst;
				const std::string nm = ast_.stmts[stmtId].name;

				const ScriptType initType = checkExpr( initId );
				ScriptType finalType = initType;
				if ( hasAnn ) {
					const auto declT = resolveTypeAnn( ta );
					if ( declT.has_value() ) {
						finalType = *declT;
						const bool emptyArrInit = ( initType.kind == ValueKind::Array &&
													initType.elemKind == ValueKind::Void &&
													finalType.kind == ValueKind::Array );
						if ( !emptyArrInit && !initType.assignableTo( finalType ) ) {
							emitError( sp, DiagnosticCode::TypeMismatch,
									   "cannot initialize '" + nm + "' of type " +
										   formatTypeName( finalType, structs_ ) + " with " +
										   formatTypeName( initType, structs_ ) );
						}
					}
				} else if ( initType.kind == ValueKind::Void ) {
					emitError( sp, DiagnosticCode::TypeMismatch,
							   "cannot initialize variable '" + nm + "' with void expression" );
				}

				const int32_t slot = static_cast<int32_t>( nextLocalSlot_++ );
				ast_.stmts[stmtId].resolvedType = finalType;
				ast_.stmts[stmtId].resolvedSlot = slot;

				VarSymbol sym{};
				sym.name = nm;
				sym.type = finalType;
				sym.slot = slot;
				sym.isMutable = isMut;
				sym.isGlobal = false;
				sym.isConst = isConst;
				if ( isConst && initId != kInvalidAstNode && ast_.exprs[initId].isConstFolded ) {
					sym.hasConstVal = true;
					sym.constVal = ast_.exprs[initId].foldedVal;
				}
				(void)declareVar( std::move( sym ), sp );
				break;
			}
			case StmtKind::Assign: {
				const uint32_t targetId = ast_.stmts[stmtId].targetExpr;
				const uint32_t rhsId = ast_.stmts[stmtId].expr;
				const TokenKind op = ast_.stmts[stmtId].assignOp;
				const ScriptType lhsType = checkExpr( targetId );
				const ScriptType rhsType = checkExpr( rhsId );
				checkLvalueMutable( targetId, sp );
				if ( op == TokenKind::Assign ) {
					if ( !rhsType.assignableTo( lhsType ) ) {
						emitError( sp, DiagnosticCode::TypeMismatch,
								   "cannot assign " + formatTypeName( rhsType, structs_ ) + " to " +
									   formatTypeName( lhsType, structs_ ) );
					}
				} else {
					if ( lhsType.kind != rhsType.kind ||
						 ( lhsType.kind != ValueKind::Int && lhsType.kind != ValueKind::Float ) ) {
						emitError( sp, DiagnosticCode::TypeMismatch,
								   "compound assignment requires matching int or float types, got " +
									   formatTypeName( lhsType, structs_ ) + " and " +
									   formatTypeName( rhsType, structs_ ) );
					}
				}
				ast_.stmts[stmtId].resolvedType = lhsType;
				break;
			}
			case StmtKind::ExprStmt: {
				(void)checkExpr( ast_.stmts[stmtId].expr );
				break;
			}
			case StmtKind::If: {
				const uint32_t condId = ast_.stmts[stmtId].expr;
				const ScriptType ct = checkExpr( condId );
				if ( ct.kind != ValueKind::Bool ) {
					emitError( condId != kInvalidAstNode ? ast_.exprs[condId].span : sp,
							   DiagnosticCode::NonBooleanCondition,
							   "'if' condition must be bool, got " + formatTypeName( ct, structs_ ) );
				}
				checkStmt( ast_.stmts[stmtId].thenStmt );
				if ( ast_.stmts[stmtId].elseStmt != kInvalidAstNode ) {
					checkStmt( ast_.stmts[stmtId].elseStmt );
				}
				break;
			}
			case StmtKind::While: {
				const uint32_t condId = ast_.stmts[stmtId].expr;
				const ScriptType ct = checkExpr( condId );
				if ( ct.kind != ValueKind::Bool ) {
					emitError( condId != kInvalidAstNode ? ast_.exprs[condId].span : sp,
							   DiagnosticCode::NonBooleanCondition,
							   "'while' condition must be bool, got " + formatTypeName( ct, structs_ ) );
				}
				++loopDepth_;
				checkStmt( ast_.stmts[stmtId].thenStmt );
				--loopDepth_;
				break;
			}
			case StmtKind::ForRange: {
				const uint32_t startId = ast_.stmts[stmtId].expr;
				const uint32_t endId = ast_.stmts[stmtId].endExpr;
				const ScriptType st = checkExpr( startId );
				const ScriptType et = checkExpr( endId );
				if ( st.kind != ValueKind::Int ) {
					emitError( startId != kInvalidAstNode ? ast_.exprs[startId].span : sp,
							   DiagnosticCode::TypeMismatch,
							   "'for' range start must be int, got " + formatTypeName( st, structs_ ) );
				}
				if ( et.kind != ValueKind::Int ) {
					emitError( endId != kInvalidAstNode ? ast_.exprs[endId].span : sp,
							   DiagnosticCode::TypeMismatch,
							   "'for' range end must be int, got " + formatTypeName( et, structs_ ) );
				}
				const int32_t varSlot = static_cast<int32_t>( nextLocalSlot_++ );
				const int32_t endSlot = static_cast<int32_t>( nextLocalSlot_++ );
				ast_.stmts[stmtId].resolvedSlot = varSlot;
				ast_.stmts[stmtId].resolvedEndSlot = endSlot;

				pushScope();
				VarSymbol loopSym{};
				loopSym.name = ast_.stmts[stmtId].name;
				loopSym.type = ScriptType::makeInt();
				loopSym.slot = varSlot;
				loopSym.isMutable = false;
				(void)declareVar( std::move( loopSym ), sp );
				++loopDepth_;
				checkStmt( ast_.stmts[stmtId].thenStmt );
				--loopDepth_;
				popScope();
				break;
			}
			case StmtKind::Break: {
				if ( loopDepth_ == 0u ) {
					emitError( sp, DiagnosticCode::BreakOutsideLoop, "'break' statement outside of loop" );
				}
				break;
			}
			case StmtKind::Continue: {
				if ( loopDepth_ == 0u ) {
					emitError( sp, DiagnosticCode::ContinueOutsideLoop, "'continue' statement outside of loop" );
				}
				break;
			}
			case StmtKind::Return: {
				currentFnSawReturn_ = true;
				const uint32_t valId = ast_.stmts[stmtId].expr;
				if ( valId == kInvalidAstNode ) {
					if ( currentFnReturnType_.kind != ValueKind::Void ) {
						emitError( sp, DiagnosticCode::TypeMismatch,
								   "missing return value for function returning " +
									   formatTypeName( currentFnReturnType_, structs_ ) );
					}
				} else {
					const ScriptType rt = checkExpr( valId );
					if ( !rt.assignableTo( currentFnReturnType_ ) ) {
						emitError( sp, DiagnosticCode::TypeMismatch,
								   "return type mismatch: expected " +
									   formatTypeName( currentFnReturnType_, structs_ ) + ", got " +
									   formatTypeName( rt, structs_ ) );
					}
				}
				break;
			}
			case StmtKind::Yield: {
				const uint32_t valId = ast_.stmts[stmtId].expr;
				if ( valId != kInvalidAstNode ) {
					ast_.stmts[stmtId].resolvedType = checkExpr( valId );
				} else {
					ast_.stmts[stmtId].resolvedType = ScriptType::makeVoid();
				}
				break;
			}
		}
	}

public:
	TypeChecker( ScriptAst& ast, std::string file, const OrraScriptCompilerConfig& cfg,
				 const std::vector<CustomHostFunctionDecl>& customHosts, std::vector<StructLayout>& structs,
				 std::vector<std::string>& stringPool, std::vector<CompileDiagnostic>& diags,
				 ScriptOptStats& optStats )
		: ast_( ast ),
		  file_( std::move( file ) ),
		  cfg_( cfg ),
		  customHosts_( customHosts ),
		  structs_( structs ),
		  stringPool_( stringPool ),
		  diags_( diags ),
		  optStats_( optStats ) {}

	void checkProgram() {
		// Built-in Vec3 struct (may be cleanly overridden by user `struct Vec3 { ... }`).
		{
			StructLayout vec3{};
			vec3.name = "Vec3";
			vec3.typeId = 0u;
			vec3.isBuiltin = true;
			vec3.fields = {
				StructFieldLayout{ "x", ScriptType::makeFloat(), 0u },
				StructFieldLayout{ "y", ScriptType::makeFloat(), 1u },
				StructFieldLayout{ "z", ScriptType::makeFloat(), 2u },
			};
			structs_.push_back( std::move( vec3 ) );
			structMap_.emplace( "Vec3", 0u );
		}

		for ( size_t i = 0u; i < customHosts_.size(); ++i ) {
			customHostMap_.emplace( customHosts_[i].name, static_cast<uint32_t>( i ) );
		}

		// Pass 1: Register struct names
		for ( const auto& sd : ast_.structs ) {
			if ( const auto it = structMap_.find( sd.name ); it != structMap_.end() ) {
				if ( structs_[it->second].isBuiltin ) {
					structs_[it->second].isBuiltin = false;
					structs_[it->second].fields.clear();
					continue;
				}
				emitError( sd.span, DiagnosticCode::DuplicateSymbol, "duplicate struct '" + sd.name + "'" );
				continue;
			}
			const uint32_t id = static_cast<uint32_t>( structs_.size() );
			StructLayout lay{};
			lay.name = sd.name;
			lay.typeId = id;
			structs_.push_back( std::move( lay ) );
			structMap_.emplace( sd.name, id );
		}

		// Pass 2: Resolve struct fields
		for ( const auto& sd : ast_.structs ) {
			const auto it = structMap_.find( sd.name );
			if ( it == structMap_.end() ) {
				continue;
			}
			StructLayout& lay = structs_[it->second];
			if ( !lay.fields.empty() ) {
				continue;
			}
			for ( const auto& f : sd.fields ) {
				if ( lay.findField( f.name ).has_value() ) {
					emitError( f.span, DiagnosticCode::DuplicateSymbol,
							   "duplicate field '" + f.name + "' in struct '" + sd.name + "'" );
					continue;
				}
				const auto ft = resolveTypeAnn( f.typeAnn );
				const uint32_t fIdx = static_cast<uint32_t>( lay.fields.size() );
				lay.fields.push_back( StructFieldLayout{ f.name, ft.value_or( ScriptType::makeVoid() ), fIdx } );
			}
		}

		// Pass 3: Register function signatures
		for ( size_t i = 0u; i < ast_.functions.size(); ++i ) {
			FnDeclAst& fn = ast_.functions[i];
			fn.fnIndex = static_cast<uint32_t>( i );
			if ( !fnMap_.emplace( fn.name, fn.fnIndex ).second ) {
				emitError( fn.span, DiagnosticCode::DuplicateSymbol, "duplicate function '" + fn.name + "'" );
			}
			fn.paramTypes.reserve( fn.params.size() );
			for ( const auto& p : fn.params ) {
				const auto pt = resolveTypeAnn( p.typeAnn );
				fn.paramTypes.push_back( pt.value_or( ScriptType::makeVoid() ) );
			}
			if ( fn.hasReturnType ) {
				const auto rt = resolveTypeAnn( fn.returnTypeAnn );
				fn.returnType = rt.value_or( ScriptType::makeVoid() );
			} else {
				fn.returnType = ScriptType::makeVoid();
			}
		}

		// Pass 4: Global scope & global declarations
		pushScope();
		for ( size_t i = 0u; i < ast_.globals.size(); ++i ) {
			GlobalDeclAst& g = ast_.globals[i];
			g.slot = static_cast<uint32_t>( i );
			const ScriptType initType = checkExpr( g.initExpr );
			ScriptType finalType = initType;
			if ( g.hasTypeAnn ) {
				const auto dt = resolveTypeAnn( g.typeAnn );
				if ( dt.has_value() ) {
					finalType = *dt;
					const bool emptyArrInit = ( initType.kind == ValueKind::Array &&
												initType.elemKind == ValueKind::Void &&
												finalType.kind == ValueKind::Array );
					if ( !emptyArrInit && !initType.assignableTo( finalType ) ) {
						emitError( g.span, DiagnosticCode::TypeMismatch,
								   "cannot initialize global '" + g.name + "' of type " +
									   formatTypeName( finalType, structs_ ) + " with " +
									   formatTypeName( initType, structs_ ) );
					}
				}
			}
			g.resolvedType = finalType;
			if ( g.isConst && g.initExpr != kInvalidAstNode && ast_.exprs[g.initExpr].isConstFolded ) {
				g.isCompileConst = true;
				g.constVal = ast_.exprs[g.initExpr].foldedVal;
			}
			VarSymbol sym{};
			sym.name = g.name;
			sym.type = finalType;
			sym.slot = static_cast<int32_t>( g.slot );
			sym.isMutable = g.isMutable;
			sym.isGlobal = true;
			sym.isConst = g.isConst;
			sym.hasConstVal = g.isCompileConst;
			sym.constVal = g.constVal;
			(void)declareVar( std::move( sym ), g.span );
		}

		// Pass 5: Function bodies
		for ( auto& fn : ast_.functions ) {
			nextLocalSlot_ = 0u;
			loopDepth_ = 0u;
			currentFnReturnType_ = fn.returnType;
			currentFnSawReturn_ = false;
			pushScope();
			for ( size_t pi = 0u; pi < fn.params.size(); ++pi ) {
				VarSymbol ps{};
				ps.name = fn.params[pi].name;
				ps.type = fn.paramTypes[pi];
				ps.slot = static_cast<int32_t>( nextLocalSlot_++ );
				ps.isMutable = fn.params[pi].isMutable;
				(void)declareVar( std::move( ps ), fn.params[pi].span );
			}
			checkStmt( fn.bodyStmt );
			popScope();
			fn.localSlotCount = nextLocalSlot_;
			if ( fn.returnType.kind != ValueKind::Void && !currentFnSawReturn_ ) {
				emitError( fn.span, DiagnosticCode::MissingReturn,
						   "non-void function '" + fn.name + "' has no return statement" );
			}
		}

		popScope();
	}
};

// ============================================================================
// Bytecode Code Generator + Jump Threading & Dead-Jump Eliminator
// ============================================================================

class BytecodeCodegen {
	const ScriptAst& ast_;
	const OrraScriptCompilerConfig& cfg_;
	CompiledScriptModule& mod_;

	struct LoopFixups {
		uint32_t continuePc = 0u;
		bool continueBound = false;
		std::vector<uint32_t> breakPatches{};
		std::vector<uint32_t> continuePatches{};
	};

	std::vector<LoopFixups> loopStack_{};
	SourceSpan currentSpan_{};

	uint32_t emit( ScriptInstruction ins, uint32_t line ) {
		const uint32_t pc = static_cast<uint32_t>( mod_.code.size() );
		mod_.code.push_back( ins );
		mod_.lineMap.push_back( line );
		SourceSpan sp = currentSpan_;
		sp.line = line;
		if ( sp.col == 0u ) {
			sp.col = 1u;
		}
		mod_.spanMap.push_back( sp );
		return pc;
	}

	void patchJump( uint32_t jumpPc, uint32_t targetPc ) noexcept {
		if ( jumpPc < mod_.code.size() ) {
			mod_.code[jumpPc].a = targetPc;
		}
	}

	void emitPushConst( const ScriptValue& v, uint32_t line ) {
		switch ( v.kind ) {
			case ValueKind::Int:
				emit( ScriptInstruction{ ScriptOpcode::PushInt, 0u, 0u, 0u, v.asInt() }, line );
				break;
			case ValueKind::Float:
				emit( ScriptInstruction{ ScriptOpcode::PushFloat, 0u, 0u, 0u, static_cast<int64_t>( v.bits ) }, line );
				break;
			case ValueKind::Bool:
				emit( ScriptInstruction{ ScriptOpcode::PushBool, 0u, 0u, v.asBool() ? 1u : 0u, 0 }, line );
				break;
			case ValueKind::String:
				emit( ScriptInstruction{ ScriptOpcode::PushString, 0u, 0u, v.asStringId(), 0 }, line );
				break;
			default:
				emit( ScriptInstruction{ ScriptOpcode::PushVoid, 0u, 0u, 0u, 0 }, line );
				break;
		}
	}

	void emitCloneIfAggregate( const ScriptType& t, uint32_t line ) {
		if ( t.kind == ValueKind::Struct && t.structTypeId < mod_.structs.size() ) {
			const uint16_t fc = static_cast<uint16_t>( mod_.structs[t.structTypeId].fields.size() );
			emit( ScriptInstruction{ ScriptOpcode::StructClone, 0u, fc, t.structTypeId, 0 }, line );
		} else if ( t.kind == ValueKind::Array ) {
			emit( ScriptInstruction{ ScriptOpcode::ArrayClone, 0u, 0u, 0u, 0 }, line );
		}
	}

	void emitExpr( uint32_t exprId ) {
		if ( exprId == kInvalidAstNode ) {
			return;
		}
		const ExprNode& e = ast_.exprs[exprId];
		const SourceSpan prevSpan = currentSpan_;
		currentSpan_ = e.span;
		const uint32_t ln = e.span.line;

		if ( cfg_.enableConstantFolding && e.isConstFolded ) {
			emitPushConst( e.foldedVal, ln );
			currentSpan_ = prevSpan;
			return;
		}

		switch ( e.kind ) {
			case ExprKind::IntLit:
				emit( ScriptInstruction{ ScriptOpcode::PushInt, 0u, 0u, 0u, e.intVal }, ln );
				break;
			case ExprKind::FloatLit:
				emit( ScriptInstruction{ ScriptOpcode::PushFloat, 0u, 0u, 0u, std::bit_cast<int64_t>( e.floatVal ) },
					  ln );
				break;
			case ExprKind::BoolLit:
				emit( ScriptInstruction{ ScriptOpcode::PushBool, 0u, 0u, e.boolVal ? 1u : 0u, 0 }, ln );
				break;
			case ExprKind::StringLit:
				emit( ScriptInstruction{ ScriptOpcode::PushString, 0u, 0u, e.resolvedStringId, 0 }, ln );
				break;
			case ExprKind::Ident:
				if ( e.resolvedIsGlobal ) {
					emit( ScriptInstruction{ ScriptOpcode::LoadGlobal, 0u, 0u, static_cast<uint32_t>( e.resolvedSlot ),
											 0 },
						  ln );
				} else {
					emit( ScriptInstruction{ ScriptOpcode::LoadLocal, 0u, 0u, static_cast<uint32_t>( e.resolvedSlot ),
											 0 },
						  ln );
				}
				break;
			case ExprKind::Unary:
				emitExpr( e.lhs );
				if ( e.op == TokenKind::Minus ) {
					emit( ScriptInstruction{ e.resolvedType.kind == ValueKind::Int ? ScriptOpcode::NegI
																				   : ScriptOpcode::NegF,
											 0u, 0u, 0u, 0 },
						  ln );
				} else if ( e.op == TokenKind::Bang ) {
					emit( ScriptInstruction{ ScriptOpcode::NotB, 0u, 0u, 0u, 0 }, ln );
				}
				break;
			case ExprKind::Binary: {
				// Short-circuit && and ||
				if ( e.op == TokenKind::AmpAmp ) {
					emitExpr( e.lhs );
					emit( ScriptInstruction{ ScriptOpcode::Dup, 0u, 0u, 0u, 0 }, ln );
					const uint32_t skipJmp = emit( ScriptInstruction{ ScriptOpcode::JumpIfFalse, 0u, 0u, 0u, 0 }, ln );
					emit( ScriptInstruction{ ScriptOpcode::Pop, 0u, 0u, 0u, 0 }, ln );
					emitExpr( e.rhs );
					patchJump( skipJmp, static_cast<uint32_t>( mod_.code.size() ) );
					break;
				}
				if ( e.op == TokenKind::PipePipe ) {
					emitExpr( e.lhs );
					emit( ScriptInstruction{ ScriptOpcode::Dup, 0u, 0u, 0u, 0 }, ln );
					const uint32_t skipJmp = emit( ScriptInstruction{ ScriptOpcode::JumpIfTrue, 0u, 0u, 0u, 0 }, ln );
					emit( ScriptInstruction{ ScriptOpcode::Pop, 0u, 0u, 0u, 0 }, ln );
					emitExpr( e.rhs );
					patchJump( skipJmp, static_cast<uint32_t>( mod_.code.size() ) );
					break;
				}
				emitExpr( e.lhs );
				emitExpr( e.rhs );
				const ValueKind opKind = ast_.exprs[e.lhs].resolvedType.kind;
				ScriptOpcode opc = ScriptOpcode::Nop;
				if ( opKind == ValueKind::Int ) {
					switch ( e.op ) {
						case TokenKind::Plus:
							opc = ScriptOpcode::AddI;
							break;
						case TokenKind::Minus:
							opc = ScriptOpcode::SubI;
							break;
						case TokenKind::Star:
							opc = ScriptOpcode::MulI;
							break;
						case TokenKind::Slash:
							opc = ScriptOpcode::DivI;
							break;
						case TokenKind::Percent:
							opc = ScriptOpcode::ModI;
							break;
						case TokenKind::EqEq:
							opc = ScriptOpcode::CmpEqI;
							break;
						case TokenKind::BangEq:
							opc = ScriptOpcode::CmpNeI;
							break;
						case TokenKind::Lt:
							opc = ScriptOpcode::CmpLtI;
							break;
						case TokenKind::LtEq:
							opc = ScriptOpcode::CmpLeI;
							break;
						case TokenKind::Gt:
							opc = ScriptOpcode::CmpGtI;
							break;
						case TokenKind::GtEq:
							opc = ScriptOpcode::CmpGeI;
							break;
						default:
							break;
					}
				} else if ( opKind == ValueKind::Float ) {
					switch ( e.op ) {
						case TokenKind::Plus:
							opc = ScriptOpcode::AddF;
							break;
						case TokenKind::Minus:
							opc = ScriptOpcode::SubF;
							break;
						case TokenKind::Star:
							opc = ScriptOpcode::MulF;
							break;
						case TokenKind::Slash:
							opc = ScriptOpcode::DivF;
							break;
						case TokenKind::Percent:
							opc = ScriptOpcode::ModF;
							break;
						case TokenKind::EqEq:
							opc = ScriptOpcode::CmpEqF;
							break;
						case TokenKind::BangEq:
							opc = ScriptOpcode::CmpNeF;
							break;
						case TokenKind::Lt:
							opc = ScriptOpcode::CmpLtF;
							break;
						case TokenKind::LtEq:
							opc = ScriptOpcode::CmpLeF;
							break;
						case TokenKind::Gt:
							opc = ScriptOpcode::CmpGtF;
							break;
						case TokenKind::GtEq:
							opc = ScriptOpcode::CmpGeF;
							break;
						default:
							break;
					}
				} else if ( opKind == ValueKind::Bool ) {
					opc = ( e.op == TokenKind::EqEq ) ? ScriptOpcode::CmpEqB : ScriptOpcode::CmpNeB;
				} else if ( opKind == ValueKind::String ) {
					opc = ( e.op == TokenKind::EqEq ) ? ScriptOpcode::CmpEqS : ScriptOpcode::CmpNeS;
				}
				emit( ScriptInstruction{ opc, 0u, 0u, 0u, 0 }, ln );
				break;
			}
			case ExprKind::Call: {
				for ( const uint32_t aid : e.args ) {
					emitExpr( aid );
				}
				const uint16_t argc = static_cast<uint16_t>( e.args.size() );
				if ( e.resolvedFnIndex >= 0 ) {
					emit( ScriptInstruction{ ScriptOpcode::Call, 0u, argc, static_cast<uint32_t>( e.resolvedFnIndex ), 0 },
						  ln );
				} else if ( e.resolvedHostFnIndex >= 0 ) {
					emit( ScriptInstruction{ ScriptOpcode::HostCall, 0u, argc,
											 static_cast<uint32_t>( e.resolvedHostFnIndex ), 0 },
						  ln );
				} else if ( e.resolvedBuiltin == BuiltinId::WaitSec ) {
					emit( ScriptInstruction{ ScriptOpcode::WaitSec, 0u, 0u, 0u, 0 }, ln );
					emit( ScriptInstruction{ ScriptOpcode::PushVoid, 0u, 0u, 0u, 0 }, ln );
				} else {
					emit( ScriptInstruction{ ScriptOpcode::Intrinsic, 0u, argc,
											 static_cast<uint32_t>( e.resolvedBuiltin ), 0 },
						  ln );
				}
				break;
			}
			case ExprKind::FieldAccess:
				emitExpr( e.lhs );
				emit( ScriptInstruction{ ScriptOpcode::StructGet, 0u, 0u, e.resolvedFieldIdx, 0 }, ln );
				break;
			case ExprKind::IndexAccess:
				emitExpr( e.lhs );
				emitExpr( e.rhs );
				emit( ScriptInstruction{ ScriptOpcode::ArrayGet, 0u, 0u, 0u, 0 }, ln );
				break;
			case ExprKind::ArrayLit:
				for ( const uint32_t aid : e.args ) {
					emitExpr( aid );
				}
				emit( ScriptInstruction{ ScriptOpcode::ArrayNew, 0u, 0u, static_cast<uint32_t>( e.args.size() ), 0 },
					  ln );
				break;
			case ExprKind::StructLit:
				for ( const uint32_t aid : e.args ) {
					emitExpr( aid );
				}
				emit( ScriptInstruction{ ScriptOpcode::StructNew, 0u, static_cast<uint16_t>( e.args.size() ),
										 e.resolvedStructTypeId, 0 },
					  ln );
				break;
		}
		currentSpan_ = prevSpan;
	}

	[[nodiscard]] static ScriptOpcode compoundArithOpcode( TokenKind assignOp, ValueKind vk ) noexcept {
		if ( vk == ValueKind::Int ) {
			switch ( assignOp ) {
				case TokenKind::PlusEq:
					return ScriptOpcode::AddI;
				case TokenKind::MinusEq:
					return ScriptOpcode::SubI;
				case TokenKind::StarEq:
					return ScriptOpcode::MulI;
				case TokenKind::SlashEq:
					return ScriptOpcode::DivI;
				default:
					return ScriptOpcode::Nop;
			}
		}
		switch ( assignOp ) {
			case TokenKind::PlusEq:
				return ScriptOpcode::AddF;
			case TokenKind::MinusEq:
				return ScriptOpcode::SubF;
			case TokenKind::StarEq:
				return ScriptOpcode::MulF;
			case TokenKind::SlashEq:
				return ScriptOpcode::DivF;
			default:
				return ScriptOpcode::Nop;
		}
	}

	void emitStmt( uint32_t stmtId ) {
		if ( stmtId == kInvalidAstNode ) {
			return;
		}
		const StmtNode& s = ast_.stmts[stmtId];
		const SourceSpan prevSpan = currentSpan_;
		currentSpan_ = s.span;
		const uint32_t ln = s.span.line;

		switch ( s.kind ) {
			case StmtKind::Block:
				for ( const uint32_t cid : s.stmts ) {
					emitStmt( cid );
				}
				break;
			case StmtKind::VarDecl:
				emitExpr( s.expr );
				if ( ast_.exprs[s.expr].kind == ExprKind::Ident || ast_.exprs[s.expr].kind == ExprKind::FieldAccess ||
					 ast_.exprs[s.expr].kind == ExprKind::IndexAccess ) {
					emitCloneIfAggregate( s.resolvedType, ln );
				}
				emit( ScriptInstruction{ ScriptOpcode::StoreLocal, 0u, 0u, static_cast<uint32_t>( s.resolvedSlot ), 0 },
					  ln );
				break;
			case StmtKind::Assign: {
				const ExprNode& lhs = ast_.exprs[s.targetExpr];
				const bool isCompound = ( s.assignOp != TokenKind::Assign );
				const ScriptOpcode arithOp = compoundArithOpcode( s.assignOp, s.resolvedType.kind );

				if ( lhs.kind == ExprKind::Ident ) {
					if ( isCompound ) {
						emit( ScriptInstruction{ lhs.resolvedIsGlobal ? ScriptOpcode::LoadGlobal
																	  : ScriptOpcode::LoadLocal,
												 0u, 0u, static_cast<uint32_t>( lhs.resolvedSlot ), 0 },
							  ln );
						emitExpr( s.expr );
						emit( ScriptInstruction{ arithOp, 0u, 0u, 0u, 0 }, ln );
					} else {
						emitExpr( s.expr );
						if ( !lhs.resolvedIsGlobal && ( ast_.exprs[s.expr].kind == ExprKind::Ident ||
														ast_.exprs[s.expr].kind == ExprKind::FieldAccess ||
														ast_.exprs[s.expr].kind == ExprKind::IndexAccess ) ) {
							emitCloneIfAggregate( s.resolvedType, ln );
						}
					}
					emit( ScriptInstruction{ lhs.resolvedIsGlobal ? ScriptOpcode::StoreGlobal
																  : ScriptOpcode::StoreLocal,
											 0u, 0u, static_cast<uint32_t>( lhs.resolvedSlot ), 0 },
						  ln );
				} else if ( lhs.kind == ExprKind::FieldAccess ) {
					emitExpr( lhs.lhs );
					if ( isCompound ) {
						emit( ScriptInstruction{ ScriptOpcode::Dup, 0u, 0u, 0u, 0 }, ln );
						emit( ScriptInstruction{ ScriptOpcode::StructGet, 0u, 0u, lhs.resolvedFieldIdx, 0 }, ln );
						emitExpr( s.expr );
						emit( ScriptInstruction{ arithOp, 0u, 0u, 0u, 0 }, ln );
					} else {
						emitExpr( s.expr );
					}
					emit( ScriptInstruction{ ScriptOpcode::StructSet, 0u, 0u, lhs.resolvedFieldIdx, 0 }, ln );
				} else if ( lhs.kind == ExprKind::IndexAccess ) {
					emitExpr( lhs.lhs );
					emitExpr( lhs.rhs );
					if ( isCompound ) {
						emit( ScriptInstruction{ ScriptOpcode::Dup2, 0u, 0u, 0u, 0 }, ln );
						emit( ScriptInstruction{ ScriptOpcode::ArrayGet, 0u, 0u, 0u, 0 }, ln );
						emitExpr( s.expr );
						emit( ScriptInstruction{ arithOp, 0u, 0u, 0u, 0 }, ln );
					} else {
						emitExpr( s.expr );
					}
					emit( ScriptInstruction{ ScriptOpcode::ArraySet, 0u, 0u, 0u, 0 }, ln );
				}
				break;
			}
			case StmtKind::ExprStmt:
				emitExpr( s.expr );
				emit( ScriptInstruction{ ScriptOpcode::Pop, 0u, 0u, 0u, 0 }, ln );
				break;
			case StmtKind::If: {
				emitExpr( s.expr );
				const uint32_t jmpFalse = emit( ScriptInstruction{ ScriptOpcode::JumpIfFalse, 0u, 0u, 0u, 0 }, ln );
				emitStmt( s.thenStmt );
				if ( s.elseStmt != kInvalidAstNode ) {
					const uint32_t jmpEnd = emit( ScriptInstruction{ ScriptOpcode::Jump, 0u, 0u, 0u, 0 }, ln );
					patchJump( jmpFalse, static_cast<uint32_t>( mod_.code.size() ) );
					emitStmt( s.elseStmt );
					patchJump( jmpEnd, static_cast<uint32_t>( mod_.code.size() ) );
				} else {
					patchJump( jmpFalse, static_cast<uint32_t>( mod_.code.size() ) );
				}
				break;
			}
			case StmtKind::While: {
				const uint32_t condPc = static_cast<uint32_t>( mod_.code.size() );
				emitExpr( s.expr );
				const uint32_t jmpExit = emit( ScriptInstruction{ ScriptOpcode::JumpIfFalse, 0u, 0u, 0u, 0 }, ln );
				loopStack_.push_back( LoopFixups{ condPc, true, {}, {} } );
				emitStmt( s.thenStmt );
				const LoopFixups fx = std::move( loopStack_.back() );
				loopStack_.pop_back();
				emit( ScriptInstruction{ ScriptOpcode::Jump, 0u, 0u, condPc, 0 }, ln );
				const uint32_t exitPc = static_cast<uint32_t>( mod_.code.size() );
				patchJump( jmpExit, exitPc );
				for ( const uint32_t bp : fx.breakPatches ) {
					patchJump( bp, exitPc );
				}
				break;
			}
			case StmtKind::ForRange: {
				emitExpr( s.expr );
				emit( ScriptInstruction{ ScriptOpcode::StoreLocal, 0u, 0u, static_cast<uint32_t>( s.resolvedSlot ), 0 },
					  ln );
				emitExpr( s.endExpr );
				emit( ScriptInstruction{ ScriptOpcode::StoreLocal, 0u, 0u, static_cast<uint32_t>( s.resolvedEndSlot ),
										 0 },
					  ln );

				const uint32_t condPc = static_cast<uint32_t>( mod_.code.size() );
				emit( ScriptInstruction{ ScriptOpcode::LoadLocal, 0u, 0u, static_cast<uint32_t>( s.resolvedSlot ), 0 },
					  ln );
				emit( ScriptInstruction{ ScriptOpcode::LoadLocal, 0u, 0u, static_cast<uint32_t>( s.resolvedEndSlot ),
										 0 },
					  ln );
				emit( ScriptInstruction{ s.rangeInclusive ? ScriptOpcode::CmpLeI : ScriptOpcode::CmpLtI, 0u, 0u, 0u, 0 },
					  ln );
				const uint32_t jmpExit = emit( ScriptInstruction{ ScriptOpcode::JumpIfFalse, 0u, 0u, 0u, 0 }, ln );

				loopStack_.push_back( LoopFixups{ 0u, false, {}, {} } );
				emitStmt( s.thenStmt );
				const LoopFixups fx = std::move( loopStack_.back() );
				loopStack_.pop_back();

				const uint32_t stepPc = static_cast<uint32_t>( mod_.code.size() );
				for ( const uint32_t cp : fx.continuePatches ) {
					patchJump( cp, stepPc );
				}
				emit( ScriptInstruction{ ScriptOpcode::LoadLocal, 0u, 0u, static_cast<uint32_t>( s.resolvedSlot ), 0 },
					  ln );
				emit( ScriptInstruction{ ScriptOpcode::PushInt, 0u, 0u, 0u, 1 }, ln );
				emit( ScriptInstruction{ ScriptOpcode::AddI, 0u, 0u, 0u, 0 }, ln );
				emit( ScriptInstruction{ ScriptOpcode::StoreLocal, 0u, 0u, static_cast<uint32_t>( s.resolvedSlot ), 0 },
					  ln );
				emit( ScriptInstruction{ ScriptOpcode::Jump, 0u, 0u, condPc, 0 }, ln );

				const uint32_t exitPc = static_cast<uint32_t>( mod_.code.size() );
				patchJump( jmpExit, exitPc );
				for ( const uint32_t bp : fx.breakPatches ) {
					patchJump( bp, exitPc );
				}
				break;
			}
			case StmtKind::Break: {
				if ( !loopStack_.empty() ) {
					const uint32_t jp = emit( ScriptInstruction{ ScriptOpcode::Jump, 0u, 0u, 0u, 0 }, ln );
					loopStack_.back().breakPatches.push_back( jp );
				}
				break;
			}
			case StmtKind::Continue: {
				if ( !loopStack_.empty() ) {
					if ( loopStack_.back().continueBound ) {
						emit( ScriptInstruction{ ScriptOpcode::Jump, 0u, 0u, loopStack_.back().continuePc, 0 }, ln );
					} else {
						const uint32_t jp = emit( ScriptInstruction{ ScriptOpcode::Jump, 0u, 0u, 0u, 0 }, ln );
						loopStack_.back().continuePatches.push_back( jp );
					}
				}
				break;
			}
			case StmtKind::Return:
				if ( s.expr != kInvalidAstNode ) {
					emitExpr( s.expr );
					emit( ScriptInstruction{ ScriptOpcode::RetVal, 0u, 0u, 0u, 0 }, ln );
				} else {
					emit( ScriptInstruction{ ScriptOpcode::RetVoid, 0u, 0u, 0u, 0 }, ln );
				}
				break;
			case StmtKind::Yield: {
				if ( s.expr != kInvalidAstNode ) {
					emitExpr( s.expr );
				} else {
					emit( ScriptInstruction{ ScriptOpcode::PushVoid, 0u, 0u, 0u, 0 }, ln );
				}
				const uint8_t yKind = static_cast<uint8_t>( s.resolvedType.kind );
				const uint16_t yElem = static_cast<uint16_t>( s.resolvedType.elemKind );
				const uint32_t yStruct = ( s.resolvedType.kind == ValueKind::Struct )
											 ? s.resolvedType.structTypeId
											 : s.resolvedType.elemStructTypeId;
				emit( ScriptInstruction{ ScriptOpcode::Yield, yKind, yElem, yStruct, 0 }, ln );
				break;
			}
		}
		currentSpan_ = prevSpan;
	}

	void optimizeBytecode() {
		mod_.optStats.instructionsBeforeOpt = static_cast<uint32_t>( mod_.code.size() );
		if ( !cfg_.enableDeadJumpElimination || mod_.code.empty() ) {
			mod_.optStats.instructionsAfterOpt = static_cast<uint32_t>( mod_.code.size() );
			return;
		}

		const size_t n = mod_.code.size();

		// 1. Jump threading: resolve chains of unconditional Jump -> Jump
		auto resolveJumpTarget = [&]( uint32_t target ) noexcept -> uint32_t {
			uint32_t cur = target;
			for ( uint32_t hops = 0u; hops < 32u && cur < n; ++hops ) {
				if ( mod_.code[cur].op == ScriptOpcode::Jump && mod_.code[cur].a != cur ) {
					cur = mod_.code[cur].a;
				} else {
					break;
				}
			}
			return cur;
		};

		for ( size_t pc = 0u; pc < n; ++pc ) {
			auto& ins = mod_.code[pc];
			if ( ins.op == ScriptOpcode::Jump || ins.op == ScriptOpcode::JumpIfFalse ||
				 ins.op == ScriptOpcode::JumpIfTrue ) {
				const uint32_t threaded = resolveJumpTarget( ins.a );
				if ( threaded != ins.a ) {
					ins.a = threaded;
					++mod_.optStats.jumpsThreaded;
				}
			}
		}

		// 2. Replace unconditional Jump(pc + 1) with Nop and trace reachability
		std::vector<uint8_t> reachable( n, 0u );
		std::vector<uint32_t> work;
		work.reserve( 64u );
		auto seed = [&]( uint32_t pc ) {
			if ( pc < n && reachable[pc] == 0u ) {
				reachable[pc] = 1u;
				work.push_back( pc );
			}
		};
		if ( mod_.hasInitCode ) {
			seed( mod_.initEntryPc );
		}
		for ( const auto& fn : mod_.functions ) {
			seed( fn.entryPc );
		}

		while ( !work.empty() ) {
			const uint32_t pc = work.back();
			work.pop_back();
			const ScriptInstruction& ins = mod_.code[pc];
			if ( ins.op == ScriptOpcode::Jump ) {
				seed( ins.a );
			} else if ( ins.op == ScriptOpcode::JumpIfFalse || ins.op == ScriptOpcode::JumpIfTrue ) {
				seed( ins.a );
				seed( pc + 1u );
			} else if ( ins.op == ScriptOpcode::RetVal || ins.op == ScriptOpcode::RetVoid ||
						ins.op == ScriptOpcode::Halt ) {
				// No fallthrough
			} else {
				seed( pc + 1u );
			}
		}

		// 3. Compact live instructions (dropping unreachable code & redundant Jump(pc+1))
		std::vector<uint8_t> keep( n, 0u );
		for ( size_t pc = 0u; pc < n; ++pc ) {
			if ( reachable[pc] == 0u ) {
				++mod_.optStats.deadJumpsEliminated;
				continue;
			}
			if ( mod_.code[pc].op == ScriptOpcode::Jump && mod_.code[pc].a == static_cast<uint32_t>( pc + 1u ) ) {
				++mod_.optStats.deadJumpsEliminated;
				continue;
			}
			keep[pc] = 1u;
		}

		// Build oldPc -> newPc map (any dropped pc maps to the next kept pc so jumps stay valid)
		std::vector<uint32_t> remap( n + 1u, 0u );
		uint32_t nextNew = 0u;
		for ( size_t pc = 0u; pc < n; ++pc ) {
			remap[pc] = nextNew;
			if ( keep[pc] != 0u ) {
				++nextNew;
			}
		}
		remap[n] = nextNew;

		std::vector<ScriptInstruction> newCode;
		std::vector<uint32_t> newLines;
		std::vector<SourceSpan> newSpans;
		newCode.reserve( nextNew );
		newLines.reserve( nextNew );
		newSpans.reserve( nextNew );
		for ( size_t pc = 0u; pc < n; ++pc ) {
			if ( keep[pc] == 0u ) {
				continue;
			}
			ScriptInstruction ins = mod_.code[pc];
			if ( ins.op == ScriptOpcode::Jump || ins.op == ScriptOpcode::JumpIfFalse ||
				 ins.op == ScriptOpcode::JumpIfTrue ) {
				ins.a = remap[std::min<size_t>( ins.a, n )];
			}
			newCode.push_back( ins );
			newLines.push_back( mod_.lineMap[pc] );
			newSpans.push_back( pc < mod_.spanMap.size() ? mod_.spanMap[pc] : SourceSpan{ mod_.lineMap[pc], 1u, 0u, 0u } );
		}

		if ( mod_.hasInitCode ) {
			mod_.initEntryPc = remap[std::min<size_t>( mod_.initEntryPc, n )];
		}
		for ( auto& fn : mod_.functions ) {
			fn.entryPc = remap[std::min<size_t>( fn.entryPc, n )];
		}

		mod_.code = std::move( newCode );
		mod_.lineMap = std::move( newLines );
		mod_.spanMap = std::move( newSpans );
		mod_.optStats.instructionsAfterOpt = static_cast<uint32_t>( mod_.code.size() );
	}

public:
	BytecodeCodegen( const ScriptAst& ast, const OrraScriptCompilerConfig& cfg, CompiledScriptModule& mod )
		: ast_( ast ), cfg_( cfg ), mod_( mod ) {}

	void generate() {
		// 1. Metadata for globals
		mod_.globals.reserve( ast_.globals.size() );
		for ( const auto& g : ast_.globals ) {
			CompiledGlobalInfo gi{};
			gi.name = g.name;
			gi.slot = g.slot;
			gi.type = g.resolvedType;
			gi.isMutable = g.isMutable;
			gi.isConst = g.isConst;
			gi.isExported = g.isExported;
			gi.constDefault = g.constVal;
			mod_.globals.push_back( std::move( gi ) );
		}

		// 2. Module global initializer thunk
		if ( !ast_.globals.empty() ) {
			mod_.hasInitCode = true;
			mod_.initEntryPc = static_cast<uint32_t>( mod_.code.size() );
			for ( const auto& g : ast_.globals ) {
				currentSpan_ = g.span;
				emitExpr( g.initExpr );
				emit( ScriptInstruction{ ScriptOpcode::StoreGlobal, 0u, 0u, g.slot, 0 }, g.span.line );
			}
			emit( ScriptInstruction{ ScriptOpcode::Halt, 0u, 0u, 0u, 0 }, 1u );
		}

		// 3. Emit functions
		mod_.functions.resize( ast_.functions.size() );
		for ( size_t i = 0u; i < ast_.functions.size(); ++i ) {
			const FnDeclAst& fn = ast_.functions[i];
			CompiledFunctionInfo fi{};
			fi.name = fn.name;
			fi.fnIndex = fn.fnIndex;
			fi.entryPc = static_cast<uint32_t>( mod_.code.size() );
			fi.paramCount = static_cast<uint32_t>( fn.params.size() );
			fi.localSlotCount = fn.localSlotCount;
			fi.paramTypes = fn.paramTypes;
			fi.returnType = fn.returnType;
			fi.isExported = fn.isExported;
			mod_.functions[i] = std::move( fi );

			// Preserve value semantics for mutable struct/array parameters
			for ( size_t pi = 0u; pi < fn.params.size(); ++pi ) {
				if ( fn.params[pi].isMutable &&
					 ( fn.paramTypes[pi].kind == ValueKind::Struct || fn.paramTypes[pi].kind == ValueKind::Array ) ) {
					emit( ScriptInstruction{ ScriptOpcode::LoadLocal, 0u, 0u, static_cast<uint32_t>( pi ), 0 },
						  fn.params[pi].span.line );
					emitCloneIfAggregate( fn.paramTypes[pi], fn.params[pi].span.line );
					emit( ScriptInstruction{ ScriptOpcode::StoreLocal, 0u, 0u, static_cast<uint32_t>( pi ), 0 },
						  fn.params[pi].span.line );
				}
			}

			emitStmt( fn.bodyStmt );
			// Implicit void return at function end
			if ( fn.returnType.kind == ValueKind::Void ) {
				emit( ScriptInstruction{ ScriptOpcode::RetVoid, 0u, 0u, 0u, 0 }, fn.span.line );
			} else {
				emit( ScriptInstruction{ ScriptOpcode::PushVoid, 0u, 0u, 0u, 0 }, fn.span.line );
				emit( ScriptInstruction{ ScriptOpcode::RetVal, 0u, 0u, 0u, 0 }, fn.span.line );
			}
		}

		optimizeBytecode();
	}
};

// ============================================================================
// Unified Full-Language Lowering to engine::core::extensibility::VmProgram
// ============================================================================

inline void lowerModuleToVmProgram( CompiledScriptModule& mod, const OrraScriptCompilerConfig& cfg ) {
	using namespace engine::core::extensibility;

	mod.vmProgram = VmProgram{};
	mod.vmPcToSpan.clear();
	mod.vmYieldMetas.clear();
	mod.vmStringSlices.clear();
	mod.vmFuncCallEntryPcs.assign( mod.functions.size(), 0u );
	mod.vmFuncBodyEntryPcs.assign( mod.functions.size(), 0u );

	// 1. Pack read-only string pool + 16-byte metadata header into VmProgram::initialData
	std::vector<uint8_t> initialData;
	mod.vmStringSlices.reserve( mod.stringPool.size() );
	for ( const std::string& s : mod.stringPool ) {
		const uint32_t off = static_cast<uint32_t>( initialData.size() );
		const uint32_t len = static_cast<uint32_t>( s.size() );
		if ( len > 0u ) {
			initialData.insert( initialData.end(), reinterpret_cast<const uint8_t*>( s.data() ),
								reinterpret_cast<const uint8_t*>( s.data() ) + len );
		}
		mod.vmStringSlices.push_back( ( static_cast<uint64_t>( off ) << 32u ) | static_cast<uint64_t>( len ) );
	}
	while ( ( initialData.size() & 7u ) != 0u ) {
		initialData.push_back( 0u );
	}

	mod.vmRoDataEnd = static_cast<uint32_t>( initialData.size() );
	mod.vmMetaBase = mod.vmRoDataEnd;
	initialData.resize( initialData.size() + 16u, 0u );

	uint32_t maxArgSlots = 32u;
	uint32_t maxLocalsPerFn = 1u;
	for ( const auto& fn : mod.functions ) {
		maxArgSlots = std::max<uint32_t>( maxArgSlots, fn.paramCount );
		maxLocalsPerFn = std::max<uint32_t>( maxLocalsPerFn, std::max<uint32_t>( fn.localSlotCount, fn.paramCount ) );
	}

	mod.vmArgPassBase = mod.vmMetaBase + 16u;
	mod.vmGlobalsBase = mod.vmArgPassBase + maxArgSlots * 8u;
	mod.vmGlobalHeapBase = mod.vmGlobalsBase + static_cast<uint32_t>( mod.globals.size() ) * 8u;

	// Store initial globalHeapPtr directly in initialData[vmMetaBase .. vmMetaBase + 8)
	const uint64_t initGlobalHeapPtr = static_cast<uint64_t>( mod.vmGlobalHeapBase );
	std::memcpy( initialData.data() + mod.vmMetaBase, &initGlobalHeapPtr, 8u );

	const uint32_t globalHeapBytes = std::max<uint32_t>( 4096u, cfg.initialHeapSlots * 8u );
	mod.vmFrameStackBase = mod.vmGlobalHeapBase + globalHeapBytes;

	const uint64_t frameBytes64 =
		static_cast<uint64_t>( maxLocalsPerFn ) * static_cast<uint64_t>( cfg.maxCallDepth + 2u ) * 8ull;
	const uint32_t frameStackBytes = static_cast<uint32_t>(
		std::min<uint64_t>( frameBytes64, static_cast<uint64_t>( 16u * 1024u * 1024u ) ) );
	mod.vmLocalHeapBase = mod.vmFrameStackBase + frameStackBytes;

	const uint32_t localHeapBytes = std::max<uint32_t>( 8192u, cfg.initialHeapSlots * 8u );
	mod.vmRequiredMemoryBytes = std::max<uint32_t>( 65536u, mod.vmLocalHeapBase + localHeapBytes );

	// 2. Determine PC ranges for init code and each function
	std::vector<uint32_t> allEntries;
	if ( mod.hasInitCode ) {
		allEntries.push_back( mod.initEntryPc );
	}
	for ( const auto& fn : mod.functions ) {
		allEntries.push_back( fn.entryPc );
	}
	auto findRangeEnd = [&]( uint32_t startPc ) -> uint32_t {
		uint32_t endPc = static_cast<uint32_t>( mod.code.size() );
		for ( const uint32_t e : allEntries ) {
			if ( e > startPc && e < endPc ) {
				endPc = e;
			}
		}
		return endPc;
	};

	BytecodeBuilder b;
	SourceSpan curSpan{ 1u, 1u, 0u, 0u };
	auto recordSpans = [&]( uint32_t beforePc ) {
		const uint32_t afterPc = b.currentPc();
		for ( uint32_t p = beforePc; p < afterPc; ++p ) {
			mod.vmPcToSpan.push_back( curSpan );
		}
	};

	const BytecodeBuilder::LabelId initSubLabel = b.createLabel();
	std::vector<BytecodeBuilder::LabelId> fnEntryLabels( mod.functions.size() );
	for ( auto& lbl : fnEntryLabels ) {
		lbl = b.createLabel();
	}
	std::vector<BytecodeBuilder::LabelId> pcLabels( mod.code.size() + 1u );
	for ( auto& lbl : pcLabels ) {
		lbl = b.createLabel();
	}

	constexpr uint8_t kFpReg = 14u;
	constexpr uint8_t kHpReg = 15u;
	constexpr uint8_t kTmp1 = 10u;
	constexpr uint8_t kTmp2 = 11u;
	constexpr uint8_t kTmp3 = 12u;
	constexpr uint8_t kTmp4 = 13u;
	constexpr uint8_t kTmp5 = 8u;
	constexpr uint8_t kTmp6 = 9u;

	// 3. Emit module init entry thunk (at PC 0)
	{
		const uint32_t before = b.currentPc();
		mod.vmInitPc = before;
		if ( mod.hasInitCode ) {
			b.emitLoadImmI64( kFpReg, static_cast<int64_t>( mod.vmFrameStackBase ) );
			b.emitLoadImmI64( kHpReg, static_cast<int64_t>( mod.vmLocalHeapBase ) );
			b.emitCall( initSubLabel );
		}
		b.emitHalt();
		recordSpans( before );
	}

	// 4. Emit per-function external call entry thunks (reads args from vmArgPassBase, returns in r0)
	for ( size_t fi = 0u; fi < mod.functions.size(); ++fi ) {
		const uint32_t before = b.currentPc();
		mod.vmFuncCallEntryPcs[fi] = before;
		const CompiledFunctionInfo& fn = mod.functions[fi];
		b.emitLoadImmI64( kFpReg, static_cast<int64_t>( mod.vmFrameStackBase ) );
		b.emitLoadImmI64( kHpReg, static_cast<int64_t>( mod.vmLocalHeapBase ) );
		if ( fn.paramCount > 0u ) {
			b.emitLoadImmI64( kTmp2, 0 );
			for ( uint32_t p = 0u; p < fn.paramCount; ++p ) {
				b.emitMem( VmOpcode::LoadI64, kTmp1, kTmp2,
						   static_cast<int64_t>( mod.vmArgPassBase ) + static_cast<int64_t>( p ) * 8 );
				b.emitPush( kTmp1 );
			}
		}
		b.emitCall( fnEntryLabels[fi] );
		b.emitPop( 0u );
		b.emitHalt();
		recordSpans( before );
	}

	// Helper to lower a contiguous PC range of ScriptInstructions into VmInstructions
	auto emitRange = [&]( uint32_t startPc, uint32_t endPc, int64_t callerFrameBytes, bool isInitSub ) {
		for ( uint32_t pc = startPc; pc < endPc; ++pc ) {
			b.bindLabel( pcLabels[pc] );
			curSpan = ( pc < mod.spanMap.size() )
						  ? mod.spanMap[pc]
						  : SourceSpan{ pc < mod.lineMap.size() ? mod.lineMap[pc] : 1u, 1u, 0u, 0u };
			const uint32_t before = b.currentPc();
			const ScriptInstruction& ins = mod.code[pc];

			switch ( ins.op ) {
				case ScriptOpcode::Nop:
					b.emitNop();
					break;
				case ScriptOpcode::Halt:
					if ( isInitSub ) {
						b.emitRet();
					} else {
						b.emitHalt();
					}
					break;
				case ScriptOpcode::Pop:
					b.emitPop( kTmp1 );
					break;
				case ScriptOpcode::Dup:
					b.emitPop( kTmp1 );
					b.emitPush( kTmp1 );
					b.emitPush( kTmp1 );
					break;
				case ScriptOpcode::Dup2:
					b.emitPop( kTmp2 );
					b.emitPop( kTmp1 );
					b.emitPush( kTmp1 );
					b.emitPush( kTmp2 );
					b.emitPush( kTmp1 );
					b.emitPush( kTmp2 );
					break;
				case ScriptOpcode::PushVoid:
					b.emitLoadImmI64( kTmp1, 0 );
					b.emitPush( kTmp1 );
					break;
				case ScriptOpcode::PushInt:
					b.emitLoadImmI64( kTmp1, ins.imm );
					b.emitPush( kTmp1 );
					break;
				case ScriptOpcode::PushFloat:
					b.emitLoadImmF64( kTmp1, std::bit_cast<double>( ins.imm ) );
					b.emitPush( kTmp1 );
					break;
				case ScriptOpcode::PushBool:
					b.emitLoadImmI64( kTmp1, ins.a != 0u ? 1 : 0 );
					b.emitPush( kTmp1 );
					break;
				case ScriptOpcode::PushString: {
					const uint64_t slice =
						( ins.a < mod.vmStringSlices.size() ) ? mod.vmStringSlices[ins.a] : 0ull;
					b.emitLoadImmI64( kTmp1, static_cast<int64_t>( slice ) );
					b.emitPush( kTmp1 );
					break;
				}
				case ScriptOpcode::LoadLocal:
					b.emitMem( VmOpcode::LoadI64, kTmp1, kFpReg, static_cast<int64_t>( ins.a ) * 8 );
					b.emitPush( kTmp1 );
					break;
				case ScriptOpcode::StoreLocal:
					b.emitPop( kTmp1 );
					b.emitMem( VmOpcode::StoreI64, kTmp1, kFpReg, static_cast<int64_t>( ins.a ) * 8 );
					break;
				case ScriptOpcode::LoadGlobal:
					b.emitLoadImmI64( kTmp2, 0 );
					b.emitMem( VmOpcode::LoadI64, kTmp1, kTmp2,
							   static_cast<int64_t>( mod.vmGlobalsBase ) + static_cast<int64_t>( ins.a ) * 8 );
					b.emitPush( kTmp1 );
					break;
				case ScriptOpcode::StoreGlobal: {
					const int64_t gAddr =
						static_cast<int64_t>( mod.vmGlobalsBase ) + static_cast<int64_t>( ins.a ) * 8;
					const ScriptType gType =
						( ins.a < mod.globals.size() ) ? mod.globals[ins.a].type : ScriptType::makeVoid();
					if ( gType.kind == ValueKind::Struct && gType.structTypeId < mod.structs.size() ) {
						const uint32_t fc = static_cast<uint32_t>( mod.structs[gType.structTypeId].fields.size() );
						b.emitPop( kTmp1 ); // srcPtr
						if ( fc > 0u ) {
							const auto copyLbl = b.createLabel();
							b.emitLoadImmI64( kTmp5, 0 );
							b.emitMem( VmOpcode::LoadI64, kTmp2, kTmp5, gAddr ); // existing dstPtr
							b.emitJumpIfNonZero( kTmp2, copyLbl );
							b.emitMem( VmOpcode::LoadI64, kTmp2, kTmp5, static_cast<int64_t>( mod.vmMetaBase ) );
							b.emitLoadImmI64( kTmp3, static_cast<int64_t>( fc ) * 8 );
							b.emitAlu( VmOpcode::AddI64, kTmp3, kTmp2, kTmp3 );
							b.emitMem( VmOpcode::StoreI64, kTmp3, kTmp5, static_cast<int64_t>( mod.vmMetaBase ) );
							b.emitMem( VmOpcode::StoreI64, kTmp2, kTmp5, gAddr );
							b.bindLabel( copyLbl );
							for ( uint32_t f = 0u; f < fc; ++f ) {
								b.emitMem( VmOpcode::LoadI64, kTmp3, kTmp1, static_cast<int64_t>( f ) * 8 );
								b.emitMem( VmOpcode::StoreI64, kTmp3, kTmp2, static_cast<int64_t>( f ) * 8 );
							}
						}
					} else if ( gType.kind == ValueKind::Array ) {
						const auto allocLbl = b.createLabel();
						const auto copyLbl = b.createLabel();
						const auto loopHdr = b.createLabel();
						const auto doneLbl = b.createLabel();
						b.emitPop( kTmp1 );					// srcPtr
						b.emitMem( VmOpcode::LoadI64, kTmp3, kTmp1, 0 ); // srcLen
						b.emitLoadImmI64( kTmp5, 0 );
						b.emitMem( VmOpcode::LoadI64, kTmp2, kTmp5, gAddr ); // existing dstPtr
						b.emitJumpIfZero( kTmp2, allocLbl );
						b.emitMem( VmOpcode::LoadI64, kTmp4, kTmp2, 0 ); // existing dstLen
						b.emitAlu( VmOpcode::CmpEqI64, kTmp6, kTmp4, kTmp3 );
						b.emitJumpIfNonZero( kTmp6, copyLbl );
						b.bindLabel( allocLbl );
						b.emitMem( VmOpcode::LoadI64, kTmp2, kTmp5, static_cast<int64_t>( mod.vmMetaBase ) );
						b.emitLoadImmI64( kTmp6, 1 );
						b.emitAlu( VmOpcode::AddI64, kTmp4, kTmp3, kTmp6 );
						b.emitLoadImmI64( kTmp6, 8 );
						b.emitAlu( VmOpcode::MulI64, kTmp4, kTmp4, kTmp6 );
						b.emitAlu( VmOpcode::AddI64, kTmp4, kTmp2, kTmp4 );
						b.emitMem( VmOpcode::StoreI64, kTmp4, kTmp5, static_cast<int64_t>( mod.vmMetaBase ) );
						b.emitMem( VmOpcode::StoreI64, kTmp2, kTmp5, gAddr );
						b.emitMem( VmOpcode::StoreI64, kTmp3, kTmp2, 0 );
						b.bindLabel( copyLbl );
						b.emitLoadImmI64( kTmp5, 0 ); // k = 0
						b.bindLabel( loopHdr );
						b.emitAlu( VmOpcode::CmpLtI64, kTmp6, kTmp5, kTmp3 );
						b.emitJumpIfZero( kTmp6, doneLbl );
						b.emitLoadImmI64( kTmp6, 1 );
						b.emitAlu( VmOpcode::AddI64, kTmp6, kTmp5, kTmp6 );
						b.emitLoadImmI64( kTmp4, 8 );
						b.emitAlu( VmOpcode::MulI64, kTmp6, kTmp6, kTmp4 );
						b.emitAlu( VmOpcode::AddI64, kTmp4, kTmp1, kTmp6 );
						b.emitMem( VmOpcode::LoadI64, kTmp4, kTmp4, 0 );
						b.emitAlu( VmOpcode::AddI64, kTmp6, kTmp2, kTmp6 );
						b.emitMem( VmOpcode::StoreI64, kTmp4, kTmp6, 0 );
						b.emitLoadImmI64( kTmp6, 1 );
						b.emitAlu( VmOpcode::AddI64, kTmp5, kTmp5, kTmp6 );
						b.emitJump( loopHdr );
						b.bindLabel( doneLbl );
					} else {
						b.emitPop( kTmp1 );
						b.emitLoadImmI64( kTmp2, 0 );
						b.emitMem( VmOpcode::StoreI64, kTmp1, kTmp2, gAddr );
					}
					break;
				}
				case ScriptOpcode::AddI:
				case ScriptOpcode::SubI:
				case ScriptOpcode::MulI:
				case ScriptOpcode::DivI:
				case ScriptOpcode::ModI:
				case ScriptOpcode::CmpEqI:
				case ScriptOpcode::CmpNeI:
				case ScriptOpcode::CmpLtI:
				case ScriptOpcode::CmpLeI:
				case ScriptOpcode::CmpGtI:
				case ScriptOpcode::CmpGeI:
				case ScriptOpcode::AddF:
				case ScriptOpcode::SubF:
				case ScriptOpcode::MulF:
				case ScriptOpcode::DivF:
				case ScriptOpcode::ModF:
				case ScriptOpcode::CmpEqF:
				case ScriptOpcode::CmpLtF:
				case ScriptOpcode::CmpLeF:
				case ScriptOpcode::CmpGtF:
				case ScriptOpcode::CmpGeF:
				case ScriptOpcode::CmpEqB:
				case ScriptOpcode::CmpNeB:
				case ScriptOpcode::CmpEqS:
				case ScriptOpcode::CmpNeS: {
					b.emitPop( kTmp2 );
					b.emitPop( kTmp1 );
					VmOpcode vop = VmOpcode::AddI64;
					switch ( ins.op ) {
						case ScriptOpcode::AddI:
							vop = VmOpcode::AddI64;
							break;
						case ScriptOpcode::SubI:
							vop = VmOpcode::SubI64;
							break;
						case ScriptOpcode::MulI:
							vop = VmOpcode::MulI64;
							break;
						case ScriptOpcode::DivI:
							vop = VmOpcode::DivI64;
							break;
						case ScriptOpcode::ModI:
							vop = VmOpcode::ModI64;
							break;
						case ScriptOpcode::CmpEqI:
						case ScriptOpcode::CmpEqB:
						case ScriptOpcode::CmpEqS:
							vop = VmOpcode::CmpEqI64;
							break;
						case ScriptOpcode::CmpNeI:
						case ScriptOpcode::CmpNeB:
						case ScriptOpcode::CmpNeS:
							vop = VmOpcode::CmpNeI64;
							break;
						case ScriptOpcode::CmpLtI:
							vop = VmOpcode::CmpLtI64;
							break;
						case ScriptOpcode::CmpLeI:
							vop = VmOpcode::CmpLeI64;
							break;
						case ScriptOpcode::CmpGtI:
							vop = VmOpcode::CmpGtI64;
							break;
						case ScriptOpcode::CmpGeI:
							vop = VmOpcode::CmpGeI64;
							break;
						case ScriptOpcode::AddF:
							vop = VmOpcode::AddF64;
							break;
						case ScriptOpcode::SubF:
							vop = VmOpcode::SubF64;
							break;
						case ScriptOpcode::MulF:
							vop = VmOpcode::MulF64;
							break;
						case ScriptOpcode::DivF:
							vop = VmOpcode::DivF64;
							break;
						case ScriptOpcode::ModF:
							vop = VmOpcode::ModF64;
							break;
						case ScriptOpcode::CmpEqF:
							vop = VmOpcode::CmpEqF64;
							break;
						case ScriptOpcode::CmpLtF:
							vop = VmOpcode::CmpLtF64;
							break;
						case ScriptOpcode::CmpLeF:
							vop = VmOpcode::CmpLeF64;
							break;
						case ScriptOpcode::CmpGtF:
							vop = VmOpcode::CmpGtF64;
							break;
						case ScriptOpcode::CmpGeF:
							vop = VmOpcode::CmpGeF64;
							break;
						default:
							break;
					}
					b.emitAlu( vop, kTmp1, kTmp1, kTmp2 );
					b.emitPush( kTmp1 );
					break;
				}
				case ScriptOpcode::CmpNeF:
					b.emitPop( kTmp2 );
					b.emitPop( kTmp1 );
					b.emitAlu( VmOpcode::CmpEqF64, kTmp1, kTmp1, kTmp2 );
					b.emitLoadImmI64( kTmp2, 1 );
					b.emitAlu( VmOpcode::XorI64, kTmp1, kTmp1, kTmp2 );
					b.emitPush( kTmp1 );
					break;
				case ScriptOpcode::NegI:
					b.emitPop( kTmp1 );
					b.emitAlu( VmOpcode::NegI64, kTmp1, kTmp1 );
					b.emitPush( kTmp1 );
					break;
				case ScriptOpcode::NegF:
					b.emitPop( kTmp1 );
					b.emitAlu( VmOpcode::NegF64, kTmp1, kTmp1 );
					b.emitPush( kTmp1 );
					break;
				case ScriptOpcode::NotB:
					b.emitPop( kTmp1 );
					b.emitLoadImmI64( kTmp2, 0 );
					b.emitAlu( VmOpcode::CmpEqI64, kTmp1, kTmp1, kTmp2 );
					b.emitPush( kTmp1 );
					break;
				case ScriptOpcode::StructNew: {
					const uint32_t fc = static_cast<uint32_t>( ins.b );
					b.emitMov( kTmp1, kHpReg );
					if ( fc > 0u ) {
						b.emitLoadImmI64( kTmp2, static_cast<int64_t>( fc ) * 8 );
						b.emitAlu( VmOpcode::AddI64, kHpReg, kHpReg, kTmp2 );
						for ( int32_t f = static_cast<int32_t>( fc ) - 1; f >= 0; --f ) {
							b.emitPop( kTmp2 );
							b.emitMem( VmOpcode::StoreI64, kTmp2, kTmp1, static_cast<int64_t>( f ) * 8 );
						}
					}
					b.emitPush( kTmp1 );
					break;
				}
				case ScriptOpcode::StructClone: {
					const uint32_t fc = static_cast<uint32_t>( ins.b );
					b.emitPop( kTmp1 ); // srcPtr
					b.emitMov( kTmp2, kHpReg ); // dstPtr
					if ( fc > 0u ) {
						b.emitLoadImmI64( kTmp3, static_cast<int64_t>( fc ) * 8 );
						b.emitAlu( VmOpcode::AddI64, kHpReg, kHpReg, kTmp3 );
						for ( uint32_t f = 0u; f < fc; ++f ) {
							b.emitMem( VmOpcode::LoadI64, kTmp3, kTmp1, static_cast<int64_t>( f ) * 8 );
							b.emitMem( VmOpcode::StoreI64, kTmp3, kTmp2, static_cast<int64_t>( f ) * 8 );
						}
					}
					b.emitPush( kTmp2 );
					break;
				}
				case ScriptOpcode::StructGet:
					b.emitPop( kTmp1 );
					b.emitMem( VmOpcode::LoadI64, kTmp1, kTmp1, static_cast<int64_t>( ins.a ) * 8 );
					b.emitPush( kTmp1 );
					break;
				case ScriptOpcode::StructSet:
					b.emitPop( kTmp2 ); // value
					b.emitPop( kTmp1 ); // ptr
					b.emitMem( VmOpcode::StoreI64, kTmp2, kTmp1, static_cast<int64_t>( ins.a ) * 8 );
					break;
				case ScriptOpcode::ArrayNew: {
					const uint32_t len = ins.a;
					b.emitMov( kTmp1, kHpReg );
					b.emitLoadImmI64( kTmp2, static_cast<int64_t>( len + 1u ) * 8 );
					b.emitAlu( VmOpcode::AddI64, kHpReg, kHpReg, kTmp2 );
					b.emitLoadImmI64( kTmp2, static_cast<int64_t>( len ) );
					b.emitMem( VmOpcode::StoreI64, kTmp2, kTmp1, 0 );
					for ( int32_t i = static_cast<int32_t>( len ) - 1; i >= 0; --i ) {
						b.emitPop( kTmp2 );
						b.emitMem( VmOpcode::StoreI64, kTmp2, kTmp1, static_cast<int64_t>( i + 1 ) * 8 );
					}
					b.emitPush( kTmp1 );
					break;
				}
				case ScriptOpcode::ArrayClone: {
					const auto loopHdr = b.createLabel();
					const auto doneLbl = b.createLabel();
					b.emitPop( kTmp1 );					// srcPtr
					b.emitMem( VmOpcode::LoadI64, kTmp3, kTmp1, 0 ); // len
					b.emitMov( kTmp2, kHpReg );			// dstPtr
					b.emitLoadImmI64( kTmp6, 1 );
					b.emitAlu( VmOpcode::AddI64, kTmp4, kTmp3, kTmp6 );
					b.emitLoadImmI64( kTmp6, 8 );
					b.emitAlu( VmOpcode::MulI64, kTmp4, kTmp4, kTmp6 );
					b.emitAlu( VmOpcode::AddI64, kHpReg, kHpReg, kTmp4 );
					b.emitMem( VmOpcode::StoreI64, kTmp3, kTmp2, 0 );
					b.emitLoadImmI64( kTmp5, 0 );
					b.bindLabel( loopHdr );
					b.emitAlu( VmOpcode::CmpLtI64, kTmp6, kTmp5, kTmp3 );
					b.emitJumpIfZero( kTmp6, doneLbl );
					b.emitLoadImmI64( kTmp6, 1 );
					b.emitAlu( VmOpcode::AddI64, kTmp6, kTmp5, kTmp6 );
					b.emitLoadImmI64( kTmp4, 8 );
					b.emitAlu( VmOpcode::MulI64, kTmp6, kTmp6, kTmp4 );
					b.emitAlu( VmOpcode::AddI64, kTmp4, kTmp1, kTmp6 );
					b.emitMem( VmOpcode::LoadI64, kTmp4, kTmp4, 0 );
					b.emitAlu( VmOpcode::AddI64, kTmp6, kTmp2, kTmp6 );
					b.emitMem( VmOpcode::StoreI64, kTmp4, kTmp6, 0 );
					b.emitLoadImmI64( kTmp6, 1 );
					b.emitAlu( VmOpcode::AddI64, kTmp5, kTmp5, kTmp6 );
					b.emitJump( loopHdr );
					b.bindLabel( doneLbl );
					b.emitPush( kTmp2 );
					break;
				}
				case ScriptOpcode::ArrayGet: {
					const auto oobLbl = b.createLabel();
					const auto okLbl = b.createLabel();
					b.emitPop( kTmp2 );					// idx
					b.emitPop( kTmp1 );					// arrPtr
					b.emitMem( VmOpcode::LoadI64, kTmp3, kTmp1, 0 ); // len
					b.emitLoadImmI64( kTmp4, 0 );
					b.emitAlu( VmOpcode::CmpLtI64, kTmp5, kTmp2, kTmp4 );
					b.emitJumpIfNonZero( kTmp5, oobLbl );
					b.emitAlu( VmOpcode::CmpGeI64, kTmp5, kTmp2, kTmp3 );
					b.emitJumpIfNonZero( kTmp5, oobLbl );
					b.emitJump( okLbl );
					b.bindLabel( oobLbl );
					b.emitLoadImmI64( kTmp4, -1 );
					b.emitMem( VmOpcode::LoadI64, kTmp4, kTmp4, 0 ); // traps VmStatus::OutOfBounds at exact span
					b.bindLabel( okLbl );
					b.emitLoadImmI64( kTmp4, 1 );
					b.emitAlu( VmOpcode::AddI64, kTmp2, kTmp2, kTmp4 );
					b.emitLoadImmI64( kTmp4, 8 );
					b.emitAlu( VmOpcode::MulI64, kTmp2, kTmp2, kTmp4 );
					b.emitAlu( VmOpcode::AddI64, kTmp1, kTmp1, kTmp2 );
					b.emitMem( VmOpcode::LoadI64, kTmp1, kTmp1, 0 );
					b.emitPush( kTmp1 );
					break;
				}
				case ScriptOpcode::ArraySet: {
					const auto oobLbl = b.createLabel();
					const auto okLbl = b.createLabel();
					b.emitPop( kTmp3 );					// value
					b.emitPop( kTmp2 );					// idx
					b.emitPop( kTmp1 );					// arrPtr
					b.emitMem( VmOpcode::LoadI64, kTmp4, kTmp1, 0 ); // len
					b.emitLoadImmI64( kTmp5, 0 );
					b.emitAlu( VmOpcode::CmpLtI64, kTmp6, kTmp2, kTmp5 );
					b.emitJumpIfNonZero( kTmp6, oobLbl );
					b.emitAlu( VmOpcode::CmpGeI64, kTmp6, kTmp2, kTmp4 );
					b.emitJumpIfNonZero( kTmp6, oobLbl );
					b.emitJump( okLbl );
					b.bindLabel( oobLbl );
					b.emitLoadImmI64( kTmp4, -1 );
					b.emitMem( VmOpcode::LoadI64, kTmp4, kTmp4, 0 ); // traps VmStatus::OutOfBounds at exact span
					b.bindLabel( okLbl );
					b.emitLoadImmI64( kTmp4, 1 );
					b.emitAlu( VmOpcode::AddI64, kTmp2, kTmp2, kTmp4 );
					b.emitLoadImmI64( kTmp4, 8 );
					b.emitAlu( VmOpcode::MulI64, kTmp2, kTmp2, kTmp4 );
					b.emitAlu( VmOpcode::AddI64, kTmp1, kTmp1, kTmp2 );
					b.emitMem( VmOpcode::StoreI64, kTmp3, kTmp1, 0 );
					break;
				}
				case ScriptOpcode::Jump:
					b.emitJump( pcLabels[ins.a] );
					break;
				case ScriptOpcode::JumpIfFalse:
					b.emitPop( kTmp1 );
					b.emitJumpIfZero( kTmp1, pcLabels[ins.a] );
					break;
				case ScriptOpcode::JumpIfTrue:
					b.emitPop( kTmp1 );
					b.emitJumpIfNonZero( kTmp1, pcLabels[ins.a] );
					break;
				case ScriptOpcode::Call:
					if ( ins.a < mod.functions.size() ) {
						if ( callerFrameBytes > 0 ) {
							b.emitLoadImmI64( kTmp3, callerFrameBytes );
							b.emitAlu( VmOpcode::AddI64, kFpReg, kFpReg, kTmp3 );
						}
						b.emitCall( fnEntryLabels[ins.a] );
						if ( callerFrameBytes > 0 ) {
							b.emitLoadImmI64( kTmp3, callerFrameBytes );
							b.emitAlu( VmOpcode::SubI64, kFpReg, kFpReg, kTmp3 );
						}
					}
					break;
				case ScriptOpcode::RetVal:
					b.emitRet();
					break;
				case ScriptOpcode::RetVoid:
					b.emitLoadImmI64( kTmp1, 0 );
					b.emitPush( kTmp1 );
					b.emitRet();
					break;
				case ScriptOpcode::Intrinsic: {
					const BuiltinId bid = static_cast<BuiltinId>( ins.a );
					switch ( bid ) {
						case BuiltinId::Sin:
							b.emitPop( kTmp1 );
							b.emitAlu( VmOpcode::SinF64, kTmp1, kTmp1 );
							b.emitPush( kTmp1 );
							break;
						case BuiltinId::Cos:
							b.emitPop( kTmp1 );
							b.emitAlu( VmOpcode::CosF64, kTmp1, kTmp1 );
							b.emitPush( kTmp1 );
							break;
						case BuiltinId::Sqrt:
							b.emitPop( kTmp1 );
							b.emitAlu( VmOpcode::SqrtF64, kTmp1, kTmp1 );
							b.emitPush( kTmp1 );
							break;
						case BuiltinId::AbsF:
							b.emitPop( kTmp1 );
							b.emitAlu( VmOpcode::AbsF64, kTmp1, kTmp1 );
							b.emitPush( kTmp1 );
							break;
						case BuiltinId::AbsI: {
							const auto doneAbs = b.createLabel();
							b.emitPop( kTmp1 );
							b.emitLoadImmI64( kTmp2, 0 );
							b.emitAlu( VmOpcode::CmpLtI64, kTmp3, kTmp1, kTmp2 );
							b.emitJumpIfZero( kTmp3, doneAbs );
							b.emitAlu( VmOpcode::NegI64, kTmp1, kTmp1 );
							b.bindLabel( doneAbs );
							b.emitPush( kTmp1 );
							break;
						}
						case BuiltinId::MinF:
							b.emitPop( kTmp2 );
							b.emitPop( kTmp1 );
							b.emitAlu( VmOpcode::MinF64, kTmp1, kTmp1, kTmp2 );
							b.emitPush( kTmp1 );
							break;
						case BuiltinId::MaxF:
							b.emitPop( kTmp2 );
							b.emitPop( kTmp1 );
							b.emitAlu( VmOpcode::MaxF64, kTmp1, kTmp1, kTmp2 );
							b.emitPush( kTmp1 );
							break;
						case BuiltinId::FloorF:
							b.emitPop( kTmp1 );
							b.emitAlu( VmOpcode::FloorF64, kTmp1, kTmp1 );
							b.emitPush( kTmp1 );
							break;
						case BuiltinId::CeilF:
							b.emitPop( kTmp1 );
							b.emitAlu( VmOpcode::CeilF64, kTmp1, kTmp1 );
							b.emitPush( kTmp1 );
							break;
						case BuiltinId::ClampF:
							b.emitPop( kTmp3 ); // hi
							b.emitPop( kTmp2 ); // lo
							b.emitPop( kTmp1 ); // x
							b.emitAlu( VmOpcode::MaxF64, kTmp1, kTmp1, kTmp2 );
							b.emitAlu( VmOpcode::MinF64, kTmp1, kTmp1, kTmp3 );
							b.emitPush( kTmp1 );
							break;
						case BuiltinId::LerpF:
							b.emitPop( kTmp3 ); // t
							b.emitPop( kTmp2 ); // b
							b.emitPop( kTmp1 ); // a
							b.emitAlu( VmOpcode::SubF64, kTmp2, kTmp2, kTmp1 );
							b.emitAlu( VmOpcode::MulF64, kTmp2, kTmp2, kTmp3 );
							b.emitAlu( VmOpcode::AddF64, kTmp1, kTmp1, kTmp2 );
							b.emitPush( kTmp1 );
							break;
						case BuiltinId::ToFloat:
							b.emitPop( kTmp1 );
							b.emitAlu( VmOpcode::I64ToF64, kTmp1, kTmp1 );
							b.emitPush( kTmp1 );
							break;
						case BuiltinId::ToInt:
							b.emitPop( kTmp1 );
							b.emitAlu( VmOpcode::F64ToI64, kTmp1, kTmp1 );
							b.emitPush( kTmp1 );
							break;
						case BuiltinId::ArrayLen:
							b.emitPop( kTmp1 );
							b.emitMem( VmOpcode::LoadI64, kTmp1, kTmp1, 0 );
							b.emitPush( kTmp1 );
							break;
						case BuiltinId::Dot3Struct:
							b.emitPop( kTmp2 ); // bPtr
							b.emitPop( kTmp1 ); // aPtr
							b.emitMem( VmOpcode::LoadF64, 0u, kTmp1, 0 );
							b.emitMem( VmOpcode::LoadF64, 1u, kTmp2, 0 );
							b.emitAlu( VmOpcode::MulF64, 2u, 0u, 1u );
							b.emitMem( VmOpcode::LoadF64, 0u, kTmp1, 8 );
							b.emitMem( VmOpcode::LoadF64, 1u, kTmp2, 8 );
							b.emitAlu( VmOpcode::MulF64, 3u, 0u, 1u );
							b.emitAlu( VmOpcode::AddF64, 2u, 2u, 3u );
							b.emitMem( VmOpcode::LoadF64, 0u, kTmp1, 16 );
							b.emitMem( VmOpcode::LoadF64, 1u, kTmp2, 16 );
							b.emitAlu( VmOpcode::MulF64, 3u, 0u, 1u );
							b.emitAlu( VmOpcode::AddF64, 2u, 2u, 3u );
							b.emitPush( 2u );
							break;
						case BuiltinId::Dot3Scalars:
							b.emitPop( 5u );
							b.emitPop( 4u );
							b.emitPop( 3u );
							b.emitPop( 2u );
							b.emitPop( 1u );
							b.emitPop( 0u );
							b.emitAlu( VmOpcode::MulF64, 0u, 0u, 3u );
							b.emitAlu( VmOpcode::MulF64, 1u, 1u, 4u );
							b.emitAlu( VmOpcode::AddF64, 0u, 0u, 1u );
							b.emitAlu( VmOpcode::MulF64, 2u, 2u, 5u );
							b.emitAlu( VmOpcode::AddF64, 0u, 0u, 2u );
							b.emitPush( 0u );
							break;
						case BuiltinId::Len3Struct:
							b.emitPop( kTmp1 );
							b.emitMem( VmOpcode::LoadF64, 0u, kTmp1, 0 );
							b.emitAlu( VmOpcode::MulF64, 0u, 0u, 0u );
							b.emitMem( VmOpcode::LoadF64, 1u, kTmp1, 8 );
							b.emitAlu( VmOpcode::MulF64, 1u, 1u, 1u );
							b.emitAlu( VmOpcode::AddF64, 0u, 0u, 1u );
							b.emitMem( VmOpcode::LoadF64, 2u, kTmp1, 16 );
							b.emitAlu( VmOpcode::MulF64, 2u, 2u, 2u );
							b.emitAlu( VmOpcode::AddF64, 0u, 0u, 2u );
							b.emitAlu( VmOpcode::SqrtF64, 0u, 0u );
							b.emitPush( 0u );
							break;
						case BuiltinId::Len3Scalars:
							b.emitPop( 2u );
							b.emitPop( 1u );
							b.emitPop( 0u );
							b.emitAlu( VmOpcode::MulF64, 0u, 0u, 0u );
							b.emitAlu( VmOpcode::MulF64, 1u, 1u, 1u );
							b.emitAlu( VmOpcode::AddF64, 0u, 0u, 1u );
							b.emitAlu( VmOpcode::MulF64, 2u, 2u, 2u );
							b.emitAlu( VmOpcode::AddF64, 0u, 0u, 2u );
							b.emitAlu( VmOpcode::SqrtF64, 0u, 0u );
							b.emitPush( 0u );
							break;
						case BuiltinId::EcsHasComponent2:
						case BuiltinId::EcsHasComponent3:
							if ( bid == BuiltinId::EcsHasComponent3 ) {
								b.emitPop( 2u ); // field slice
							} else {
								b.emitLoadImmI64( 2u, 0 );
							}
							b.emitPop( 1u ); // component slice
							b.emitPop( 0u ); // entityId
							b.emitSyscall( gameplaySyscallId( GameplaySyscallId::EcsHasComponent ), 0u, 0u );
							b.emitPush( 0u );
							break;
						case BuiltinId::EcsGet2:
						case BuiltinId::EcsGet3:
							if ( bid == BuiltinId::EcsGet3 ) {
								b.emitPop( 2u ); // field slice
							} else {
								b.emitLoadImmI64( 2u, 0 );
							}
							b.emitPop( 1u ); // component slice
							b.emitPop( 0u ); // entityId
							b.emitSyscall( gameplaySyscallId( GameplaySyscallId::EcsGet ), 0u, 0u );
							b.emitPush( 0u );
							break;
						case BuiltinId::EcsSet3:
						case BuiltinId::EcsSet4:
							b.emitPop( 3u ); // float value
							if ( bid == BuiltinId::EcsSet4 ) {
								b.emitPop( 2u ); // field slice
							} else {
								b.emitLoadImmI64( 2u, 0 );
							}
							b.emitPop( 1u ); // component slice
							b.emitPop( 0u ); // entityId
							b.emitSyscall( gameplaySyscallId( GameplaySyscallId::EcsSet ), 0u, 0u );
							b.emitPush( 0u );
							break;
						case BuiltinId::EmitEvent1:
						case BuiltinId::EmitEvent2:
						case BuiltinId::EmitEvent3:
							if ( bid == BuiltinId::EmitEvent3 ) {
								b.emitPop( 2u ); // payload
								b.emitPop( 1u ); // entityId
								b.emitPop( 0u ); // eventName slice
							} else if ( bid == BuiltinId::EmitEvent2 ) {
								b.emitPop( 2u ); // payload
								b.emitLoadImmI64( 1u, 0 );
								b.emitPop( 0u ); // eventName slice
							} else {
								b.emitLoadImmF64( 2u, 0.0 );
								b.emitLoadImmI64( 1u, 0 );
								b.emitPop( 0u ); // eventName slice
							}
							b.emitSyscall( gameplaySyscallId( GameplaySyscallId::EventEmit ), 0u, 0u );
							b.emitPush( 0u );
							break;
						default:
							b.emitLoadImmI64( kTmp1, 0 );
							b.emitPush( kTmp1 );
							break;
					}
					break;
				}
				case ScriptOpcode::HostCall: {
					const uint32_t argc = static_cast<uint32_t>( ins.b );
					b.emitLoadImmI64( kTmp2, 0 );
					for ( int32_t i = static_cast<int32_t>( argc ) - 1; i >= 0; --i ) {
						b.emitPop( kTmp1 );
						b.emitMem( VmOpcode::StoreI64, kTmp1, kTmp2,
								   static_cast<int64_t>( mod.vmArgPassBase ) + static_cast<int64_t>( i ) * 8 );
					}
					b.emitLoadImmI64( 0u, static_cast<int64_t>( ins.a ) );
					b.emitLoadImmI64( 1u, static_cast<int64_t>( argc ) );
					b.emitLoadImmI64( 2u, static_cast<int64_t>( mod.vmArgPassBase ) );
					b.emitSyscall( gameplaySyscallId( GameplaySyscallId::CustomHost ), 0u, 0u );
					b.emitPush( 0u );
					break;
				}
				case ScriptOpcode::Yield: {
					b.emitPop( kTmp1 );
					b.emitYield( kTmp1 );
					ScriptType yt{};
					yt.kind = static_cast<ValueKind>( ins.flags );
					yt.elemKind = static_cast<ValueKind>( ins.b );
					if ( yt.kind == ValueKind::Struct ) {
						yt.structTypeId = ins.a;
					} else {
						yt.elemStructTypeId = ins.a;
					}
					mod.vmYieldMetas.push_back( VmYieldMeta{ b.currentPc(), yt } );
					break;
				}
				case ScriptOpcode::WaitSec:
					b.emitPop( kTmp1 );
					b.emitWaitSec( kTmp1 );
					break;
			}
			recordSpans( before );
		}
	};

	// 5. Lower init subroutine (if globals exist)
	if ( mod.hasInitCode ) {
		mod.vmInitSubPc = b.currentPc();
		b.bindLabel( initSubLabel );
		emitRange( mod.initEntryPc, findRangeEnd( mod.initEntryPc ), 0, true );
		const uint32_t beforeRet = b.currentPc();
		b.emitRet();
		recordSpans( beforeRet );
	} else {
		mod.vmInitSubPc = b.currentPc();
		b.bindLabel( initSubLabel );
		const uint32_t beforeRet = b.currentPc();
		b.emitRet();
		recordSpans( beforeRet );
	}

	// 6. Lower every function body
	for ( size_t fi = 0u; fi < mod.functions.size(); ++fi ) {
		const CompiledFunctionInfo& fn = mod.functions[fi];
		const uint32_t fnStart = fn.entryPc;
		const uint32_t fnEnd = findRangeEnd( fnStart );
		const int64_t frameBytes =
			static_cast<int64_t>( std::max<uint32_t>( 1u, std::max<uint32_t>( fn.localSlotCount, fn.paramCount ) ) ) * 8;

		mod.vmFuncBodyEntryPcs[fi] = b.currentPc();
		b.bindLabel( fnEntryLabels[fi] );
		curSpan = ( fnStart < mod.spanMap.size() ) ? mod.spanMap[fnStart] : SourceSpan{ 1u, 1u, 0u, 0u };
		const uint32_t beforePrologue = b.currentPc();
		for ( int32_t p = static_cast<int32_t>( fn.paramCount ) - 1; p >= 0; --p ) {
			b.emitPop( kTmp1 );
			b.emitMem( VmOpcode::StoreI64, kTmp1, kFpReg, static_cast<int64_t>( p ) * 8 );
		}
		recordSpans( beforePrologue );

		emitRange( fnStart, fnEnd, frameBytes, false );
	}

	// Bind past-the-end label cleanly
	b.bindLabel( pcLabels[mod.code.size()] );
	{
		const uint32_t before = b.currentPc();
		b.emitHalt();
		recordSpans( before );
	}

	if ( auto prog = b.finish( mod.vmInitPc, std::move( initialData ) ); prog.has_value() ) {
		mod.vmProgram = std::move( *prog );
	}
}

} // namespace detail

// ============================================================================
// 6. OrraScriptCompiler Public API + Unified SandboxedScriptVm Lowering
// ============================================================================

class OrraScriptCompiler {
	OrraScriptCompilerConfig cfg_{};
	std::vector<CustomHostFunctionDecl> customHosts_{};

public:
	explicit OrraScriptCompiler( OrraScriptCompilerConfig cfg = {} ) noexcept : cfg_( cfg ) {}

	void configure( OrraScriptCompilerConfig cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const OrraScriptCompilerConfig& config() const noexcept { return cfg_; }

	void registerHostFunction( CustomHostFunctionDecl decl ) {
		for ( auto& existing : customHosts_ ) {
			if ( existing.name == decl.name ) {
				existing = std::move( decl );
				return;
			}
		}
		customHosts_.push_back( std::move( decl ) );
	}

	[[nodiscard]] const std::vector<CustomHostFunctionDecl>& customHostFunctions() const noexcept {
		return customHosts_;
	}

	[[nodiscard]] ScriptCompileResult compile( std::string_view source,
											   std::string_view fileName = "<script>" ) const {
		ScriptCompileResult result{};
		if ( !cfg_.enabled ) {
			result.diagnostics.push_back( CompileDiagnostic{
				std::string( fileName ),
				1u,
				1u,
				DiagnosticCode::CompilerDisabled,
				"OrraScriptCompiler is disabled by configuration",
			} );
			return result;
		}

		const std::string fileStr( fileName );
		detail::Lexer lexer( source, fileStr, result.diagnostics );
		const std::vector<detail::Token> tokens = lexer.tokenize();
		if ( !result.diagnostics.empty() ) {
			return result;
		}

		detail::ScriptAst ast{};
		detail::Parser parser( tokens, fileStr, cfg_.maxAstDepth, ast, result.diagnostics );
		parser.parseProgram();
		if ( !result.diagnostics.empty() ) {
			return result;
		}

		result.module.fileName = fileStr;
		detail::TypeChecker checker( ast, fileStr, cfg_, customHosts_, result.module.structs,
									 result.module.stringPool, result.diagnostics, result.module.optStats );
		checker.checkProgram();
		if ( !result.diagnostics.empty() ) {
			return result;
		}

		detail::BytecodeCodegen codegen( ast, cfg_, result.module );
		codegen.generate();
		detail::lowerModuleToVmProgram( result.module, cfg_ );
		result.ok = !result.module.vmProgram.code.empty();
		return result;
	}

	// Composable typed Effect wrapper for compilation.
	[[nodiscard]] auto compileEffect( std::string source, std::string fileName = "<script>" ) const {
		return engine::fx::defer<CompiledScriptModule, std::vector<CompileDiagnostic>, engine::fx::Unit>(
			[this, src = std::move( source ), file = std::move( fileName )](
				const engine::fx::Unit& ) -> engine::fx::Result<CompiledScriptModule, std::vector<CompileDiagnostic>> {
				ScriptCompileResult cr = this->compile( src, file );
				if ( !cr.ok ) {
					return engine::fx::Result<CompiledScriptModule, std::vector<CompileDiagnostic>>::failure(
						std::move( cr.diagnostics ) );
				}
				return engine::fx::Result<CompiledScriptModule, std::vector<CompileDiagnostic>>::success(
					std::move( cr.module ) );
			} );
	}

	// Produces a standalone engine::core::extensibility::VmProgram targeting SandboxedScriptVm
	// for ANY OrraScript function (full language: structs, arrays, globals, math/vec3, ECS,
	// EventBus events, coroutines, and binary serialization via serializeVmProgram).
	// Entry arguments are passed in r0..r(paramCount-1); result is returned in r0.
	[[nodiscard]] static std::optional<engine::core::extensibility::VmProgram>
	lowerFunctionToSandboxedVm( const CompiledScriptModule& mod, std::string_view fnName ) {
		using namespace engine::core::extensibility;
		const auto fnOpt = mod.findFunction( fnName );
		if ( !fnOpt.has_value() || *fnOpt >= mod.vmFuncCallEntryPcs.size() || mod.vmProgram.code.empty() ) {
			return std::nullopt;
		}
		const CompiledFunctionInfo& entryFn = mod.functions[*fnOpt];
		if ( entryFn.paramCount > 10u ) {
			return std::nullopt;
		}

		// Entry stub:
		//   1. Push initial register args r0..r(argc-1) onto operand stack
		//   2. If module has global initializers, call vmInitSubPc
		//   3. Pop args into [vmArgPassBase + p*8]
		//   4. Jump to vmFuncCallEntryPcs[*fnOpt]
		std::vector<VmInstruction> stub;
		stub.reserve( 16u + entryFn.paramCount * 3u );
		for ( uint32_t p = 0u; p < entryFn.paramCount; ++p ) {
			stub.push_back( VmInstruction{ VmOpcode::Push, 0u, static_cast<uint8_t>( p ), 0u, 0u, 0 } );
		}
		size_t initCallPatchIdx = std::numeric_limits<size_t>::max();
		if ( mod.hasInitCode ) {
			stub.push_back( VmInstruction{ VmOpcode::LoadImmI64, 14u, 0u, 0u, 0u,
										   static_cast<int64_t>( mod.vmFrameStackBase ) } );
			stub.push_back( VmInstruction{ VmOpcode::LoadImmI64, 15u, 0u, 0u, 0u,
										   static_cast<int64_t>( mod.vmLocalHeapBase ) } );
			initCallPatchIdx = stub.size();
			stub.push_back( VmInstruction{ VmOpcode::Call, 0u, 0u, 0u, 0u, 0 } );
		}
		if ( entryFn.paramCount > 0u ) {
			stub.push_back( VmInstruction{ VmOpcode::LoadImmI64, 11u, 0u, 0u, 0u, 0 } );
			for ( int32_t p = static_cast<int32_t>( entryFn.paramCount ) - 1; p >= 0; --p ) {
				stub.push_back( VmInstruction{ VmOpcode::Pop, 10u, 0u, 0u, 0u, 0 } );
				stub.push_back( VmInstruction{ VmOpcode::StoreI64, 10u, 11u, 0u, 0u,
											   static_cast<int64_t>( mod.vmArgPassBase ) +
												   static_cast<int64_t>( p ) * 8 } );
			}
		}
		const size_t entryJumpPatchIdx = stub.size();
		stub.push_back( VmInstruction{ VmOpcode::Jump, 0u, 0u, 0u, 0u, 0 } );

		const uint32_t shift = static_cast<uint32_t>( stub.size() );
		if ( initCallPatchIdx != std::numeric_limits<size_t>::max() ) {
			stub[initCallPatchIdx].aux = mod.vmInitSubPc + shift;
		}
		stub[entryJumpPatchIdx].aux = mod.vmFuncCallEntryPcs[*fnOpt] + shift;

		VmProgram out{};
		out.entryPc = 0u;
		out.initialData = mod.vmProgram.initialData;
		out.code.reserve( stub.size() + mod.vmProgram.code.size() );
		out.code.insert( out.code.end(), stub.begin(), stub.end() );
		for ( VmInstruction ins : mod.vmProgram.code ) {
			if ( ins.op == VmOpcode::Jump || ins.op == VmOpcode::JumpIfZero ||
				 ins.op == VmOpcode::JumpIfNonZero || ins.op == VmOpcode::Call ) {
				ins.aux += shift;
			}
			out.code.push_back( ins );
		}
		return out;
	}
};

// ============================================================================
// 7. Zero-Allocation Reflected ECS Registry Bridge (Reflect<T> + ecs::Registry)
// ============================================================================

class ReflectedEcsBridge {
public:
	struct EventRecord {
		std::string_view eventName{};
		int64_t entityId = 0;
		double payload = 0.0;
	};

private:
	struct FieldBinding {
		std::string componentName{};
		std::string fieldName{};
		bool ( *hasComp )( const engine::ecs::Registry&, engine::ecs::Entity ) noexcept = nullptr;
		bool ( *getter )( const engine::ecs::Registry&, engine::ecs::Entity, double& ) noexcept = nullptr;
		bool ( *setter )( engine::ecs::Registry&, engine::ecs::Entity, double ) noexcept = nullptr;
	};

	engine::ecs::Registry* world_ = nullptr;
	std::vector<FieldBinding> bindings_{};
	std::vector<EventRecord> emittedEvents_{};
	uint64_t totalEventsEmitted_ = 0ull;

	static engine::core::extensibility::EcsAccessStatus
	onEcsGetChecked( void* ud, int64_t entityId, std::string_view component, std::string_view field,
					 double& outVal ) noexcept {
		using engine::core::extensibility::EcsAccessStatus;
		auto* self = static_cast<ReflectedEcsBridge*>( ud );
		if ( !self || !self->world_ ) {
			return EcsAccessStatus::HostUnavailable;
		}
		if ( entityId < 0 ||
			 static_cast<uint64_t>( entityId ) > static_cast<uint64_t>( std::numeric_limits<uint32_t>::max() ) ) {
			return EcsAccessStatus::InvalidEntityId;
		}
		if ( entityId == 0 ) {
			return EcsAccessStatus::MissingEntity;
		}
		const engine::ecs::Entity e = self->world_->resolve( static_cast<uint32_t>( entityId ) );
		if ( !self->world_->alive( e ) ) {
			return EcsAccessStatus::MissingEntity;
		}
		bool sawComponentOnEntity = false;
		for ( const auto& b : self->bindings_ ) {
			if ( b.componentName != component ) {
				continue;
			}
			const bool hasIt = b.hasComp ? b.hasComp( *self->world_, e ) : false;
			if ( hasIt ) {
				sawComponentOnEntity = true;
			}
			if ( field.empty() || b.fieldName == field ) {
				if ( !hasIt ) {
					return EcsAccessStatus::MissingComponent;
				}
				return b.getter( *self->world_, e, outVal ) ? EcsAccessStatus::Ok : EcsAccessStatus::MissingComponent;
			}
		}
		return sawComponentOnEntity ? EcsAccessStatus::MissingField : EcsAccessStatus::MissingComponent;
	}

	static engine::core::extensibility::EcsAccessStatus
	onEcsSetChecked( void* ud, int64_t entityId, std::string_view component, std::string_view field,
					 double val ) noexcept {
		using engine::core::extensibility::EcsAccessStatus;
		auto* self = static_cast<ReflectedEcsBridge*>( ud );
		if ( !self || !self->world_ ) {
			return EcsAccessStatus::HostUnavailable;
		}
		if ( entityId < 0 ||
			 static_cast<uint64_t>( entityId ) > static_cast<uint64_t>( std::numeric_limits<uint32_t>::max() ) ) {
			return EcsAccessStatus::InvalidEntityId;
		}
		if ( entityId == 0 ) {
			return EcsAccessStatus::MissingEntity;
		}
		const engine::ecs::Entity e = self->world_->resolve( static_cast<uint32_t>( entityId ) );
		if ( !self->world_->alive( e ) ) {
			return EcsAccessStatus::MissingEntity;
		}
		bool sawComponentOnEntity = false;
		for ( const auto& b : self->bindings_ ) {
			if ( b.componentName != component ) {
				continue;
			}
			const bool hasIt = b.hasComp ? b.hasComp( *self->world_, e ) : false;
			if ( hasIt ) {
				sawComponentOnEntity = true;
			}
			if ( field.empty() || b.fieldName == field ) {
				if ( !hasIt ) {
					return EcsAccessStatus::MissingComponent;
				}
				return b.setter( *self->world_, e, val ) ? EcsAccessStatus::Ok : EcsAccessStatus::MissingComponent;
			}
		}
		return sawComponentOnEntity ? EcsAccessStatus::MissingField : EcsAccessStatus::MissingComponent;
	}

	static bool onEcsHasComponent( void* ud, int64_t entityId, std::string_view component,
								   std::string_view field ) noexcept {
		auto* self = static_cast<ReflectedEcsBridge*>( ud );
		if ( !self || !self->world_ || entityId <= 0 ||
			 static_cast<uint64_t>( entityId ) > static_cast<uint64_t>( std::numeric_limits<uint32_t>::max() ) ) {
			return false;
		}
		const engine::ecs::Entity e = self->world_->resolve( static_cast<uint32_t>( entityId ) );
		if ( !self->world_->alive( e ) ) {
			return false;
		}
		for ( const auto& b : self->bindings_ ) {
			if ( b.componentName == component && ( field.empty() || b.fieldName == field ) ) {
				return b.hasComp ? b.hasComp( *self->world_, e ) : false;
			}
		}
		return false;
	}

	static bool onEcsGet( void* ud, int64_t entityId, std::string_view component, std::string_view field,
						  double& outVal ) noexcept {
		return onEcsGetChecked( ud, entityId, component, field, outVal ) ==
			   engine::core::extensibility::EcsAccessStatus::Ok;
	}

	static bool onEcsSet( void* ud, int64_t entityId, std::string_view component, std::string_view field,
						  double val ) noexcept {
		return onEcsSetChecked( ud, entityId, component, field, val ) ==
			   engine::core::extensibility::EcsAccessStatus::Ok;
	}

	static bool onEmitEvent( void* ud, std::string_view eventName, int64_t entityId, double payload ) noexcept {
		auto* self = static_cast<ReflectedEcsBridge*>( ud );
		if ( !self ) {
			return false;
		}
		++self->totalEventsEmitted_;
		if ( self->emittedEvents_.size() < self->emittedEvents_.capacity() ) {
			self->emittedEvents_.push_back( EventRecord{ eventName, entityId, payload } );
		}
		return true;
	}

public:
	explicit ReflectedEcsBridge( engine::ecs::Registry& world, size_t eventLogCapacity = 256u ) : world_( &world ) {
		emittedEvents_.reserve( eventLogCapacity );
	}

	template <engine::core::extensibility::ReflectableStruct ComponentT> void bindReflectedComponent() {
		const std::string compName( engine::core::extensibility::Reflect<ComponentT>::typeName );
		std::apply(
			[&]( const auto&... desc ) {
				auto regOne = [&]( const auto& d ) {
					using DescT = std::remove_cvref_t<decltype( d )>;
					using FieldT = typename DescT::ValueType;
					if constexpr ( std::same_as<FieldT, bool> || std::integral<FieldT> ||
								   std::floating_point<FieldT> ) {
						FieldBinding fb{};
						fb.componentName = compName;
						fb.fieldName = std::string( d.name );
						fb.hasComp = []( const engine::ecs::Registry& w, engine::ecs::Entity e ) noexcept -> bool {
							return w.has<ComponentT>( e );
						};
						fb.getter = []( const engine::ecs::Registry& w, engine::ecs::Entity e,
										double& out ) noexcept -> bool {
							const ComponentT* c = w.get<ComponentT>( e );
							if ( !c ) {
								return false;
							}
							const FieldT& fv = DescT{}.get( *c );
							out = static_cast<double>( fv );
							return true;
						};
						fb.setter = []( engine::ecs::Registry& w, engine::ecs::Entity e, double v ) noexcept -> bool {
							return w.edit<ComponentT>( e, [v]( ComponentT& c ) noexcept {
								FieldT& fv = DescT{}.get( c );
								if constexpr ( std::same_as<FieldT, bool> ) {
									fv = ( v != 0.0 );
								} else {
									fv = static_cast<FieldT>( v );
								}
							} );
						};
						bindings_.push_back( std::move( fb ) );
					}
				};
				( regOne( desc ), ... );
			},
			engine::core::extensibility::Reflect<ComponentT>::fields() );
	}

	[[nodiscard]] ScriptHostBridge asHostBridge( const engine::events::EventRuntime* eventRt = nullptr ) noexcept {
		return ScriptHostBridge{ this,		&onEcsGet,		  &onEcsSet,		 &onEmitEvent,
								 &onEcsGetChecked, &onEcsSetChecked, &onEcsHasComponent, eventRt };
	}

	[[nodiscard]] std::span<const EventRecord> events() const noexcept { return emittedEvents_; }
	[[nodiscard]] uint64_t totalEventsEmitted() const noexcept { return totalEventsEmitted_; }
	void clearEvents() noexcept {
		emittedEvents_.clear();
		totalEventsEmitted_ = 0ull;
	}
};

// ============================================================================
// 8. Unified Lockless, Zero-Steady-State-Allocation Runtime (SandboxedScriptVm)
// ============================================================================

enum class RuntimeStatus : uint8_t {
	Ok = 0u,
	SuspendedYield,
	SuspendedWait,
	NoModuleLoaded,
	FunctionNotFound,
	WrongArgumentCount,
	InstructionBudgetExceeded,
	CallDepthExceeded,
	StackOverflow,
	StackUnderflow,
	DivisionByZero,
	NonFiniteFloat,
	IndexOutOfBounds,
	InvalidCoroutine,
	HostCallFailed,
	InvalidBytecode,
	Disabled,
	MissingEntity,
	MissingComponent,
	InvalidEntityId,
};

[[nodiscard]] constexpr std::string_view runtimeStatusName( RuntimeStatus st ) noexcept {
	switch ( st ) {
		case RuntimeStatus::Ok:
			return "Ok";
		case RuntimeStatus::SuspendedYield:
			return "SuspendedYield";
		case RuntimeStatus::SuspendedWait:
			return "SuspendedWait";
		case RuntimeStatus::NoModuleLoaded:
			return "NoModuleLoaded";
		case RuntimeStatus::FunctionNotFound:
			return "FunctionNotFound";
		case RuntimeStatus::WrongArgumentCount:
			return "WrongArgumentCount";
		case RuntimeStatus::InstructionBudgetExceeded:
			return "InstructionBudgetExceeded";
		case RuntimeStatus::CallDepthExceeded:
			return "CallDepthExceeded";
		case RuntimeStatus::StackOverflow:
			return "StackOverflow";
		case RuntimeStatus::StackUnderflow:
			return "StackUnderflow";
		case RuntimeStatus::DivisionByZero:
			return "DivisionByZero";
		case RuntimeStatus::NonFiniteFloat:
			return "NonFiniteFloat";
		case RuntimeStatus::IndexOutOfBounds:
			return "IndexOutOfBounds";
		case RuntimeStatus::InvalidCoroutine:
			return "InvalidCoroutine";
		case RuntimeStatus::HostCallFailed:
			return "HostCallFailed";
		case RuntimeStatus::InvalidBytecode:
			return "InvalidBytecode";
		case RuntimeStatus::Disabled:
			return "Disabled";
		case RuntimeStatus::MissingEntity:
			return "MissingEntity";
		case RuntimeStatus::MissingComponent:
			return "MissingComponent";
		case RuntimeStatus::InvalidEntityId:
			return "InvalidEntityId";
	}
	return "Unknown";
}

struct ScriptExecResult {
	RuntimeStatus status = RuntimeStatus::Ok;
	uint32_t coroutineId = kInvalidCoroutineId;
	uint32_t faultPc = 0u;
	uint32_t faultLine = 0u;
	uint32_t faultCol = 0u;
	uint64_t instructionsExecuted = 0ull;
	ScriptValue returnValue{};
};
static_assert( std::is_trivially_copyable_v<ScriptExecResult> );

struct ScriptRuntimeError {
	RuntimeStatus status = RuntimeStatus::Ok;
	std::string file{};
	uint32_t line = 0u;
	uint32_t col = 0u;
	uint32_t pc = 0u;
	std::string message{};

	[[nodiscard]] std::string format() const {
		return file + ":" + std::to_string( line ) + ":" + std::to_string( col ) + ": runtime error [" +
			   std::string( runtimeStatusName( status ) ) + "]: " + message;
	}
};

struct HotReloadSummary {
	bool ok = false;
	bool rolledBack = false;
	uint32_t preservedGlobals = 0u;
	uint32_t addedGlobals = 0u;
	uint32_t droppedGlobals = 0u;
	uint32_t typeChangedGlobals = 0u;
	RuntimeStatus failureStatus = RuntimeStatus::Ok;
	ScriptRuntimeError runtimeError{};
	std::vector<CompileDiagnostic> compileDiagnostics{};
};

struct HotReloadError {
	bool rolledBack = false;
	RuntimeStatus status = RuntimeStatus::Ok;
	ScriptRuntimeError runtimeError{};
	std::vector<CompileDiagnostic> compileDiagnostics{};
};

class OrraScriptRuntime {
	struct SyscallDispatchState {
		const ScriptHostBridge* host = nullptr;
		const std::vector<CustomHostFunctionDecl>* customHosts = nullptr;
		const CompiledScriptModule* mod = nullptr;
	};

	struct CoroSlot {
		engine::core::extensibility::VmContext vmCtx{};
		uint32_t fnIndex = 0u;
		uint64_t lastUpdateNs = 0ull;
		bool hasLastUpdateNs = false;
	};

	OrraScriptCompilerConfig cfg_{};
	CompiledScriptModule mod_{};
	bool hasModule_ = false;
	std::vector<CustomHostFunctionDecl> customHosts_{};

	engine::core::extensibility::SandboxedScriptVm vm_{};
	engine::core::extensibility::VmContext mainCtx_{};
	std::vector<CoroSlot> coroutines_{};
	SyscallDispatchState dispatchState_{};
	ScriptRuntimeError lastError_{};

	static constexpr int64_t kSubTicksPerNs = 9;
	static constexpr int64_t kSubTicksPerSec = 9'000'000'000LL; // lcm(1e9, 30, 60, 90, 120, 144, 240, 360)

	[[nodiscard]] static int64_t secondsToSubTicks( double sec ) noexcept {
		if ( !std::isfinite( sec ) || sec <= 0.0 ) {
			return 0;
		}
		const double scaled = sec * static_cast<double>( kSubTicksPerSec );
		if ( scaled >= static_cast<double>( std::numeric_limits<int64_t>::max() / 2 ) ) {
			return std::numeric_limits<int64_t>::max() / 2;
		}
		return static_cast<int64_t>( std::llround( scaled ) );
	}

	[[nodiscard]] static uint64_t subTicksToCeilNs( int64_t subTicks ) noexcept {
		if ( subTicks <= 0 ) {
			return 0ull;
		}
		return static_cast<uint64_t>( ( subTicks + ( kSubTicksPerNs - 1 ) ) / kSubTicksPerNs );
	}

	[[nodiscard]] static RuntimeStatus mapVmStatus( engine::core::extensibility::VmStatus vs ) noexcept {
		using engine::core::extensibility::VmStatus;
		switch ( vs ) {
			case VmStatus::Ready:
			case VmStatus::Halted:
				return RuntimeStatus::Ok;
			case VmStatus::SuspendedYield:
				return RuntimeStatus::SuspendedYield;
			case VmStatus::SuspendedWait:
				return RuntimeStatus::SuspendedWait;
			case VmStatus::OutOfGas:
				return RuntimeStatus::InstructionBudgetExceeded;
			case VmStatus::OutOfBounds:
				return RuntimeStatus::IndexOutOfBounds;
			case VmStatus::StackOverflow:
				return RuntimeStatus::StackOverflow;
			case VmStatus::StackUnderflow:
				return RuntimeStatus::StackUnderflow;
			case VmStatus::CallDepthExceeded:
				return RuntimeStatus::CallDepthExceeded;
			case VmStatus::DivisionByZero:
				return RuntimeStatus::DivisionByZero;
			case VmStatus::NonFiniteFloat:
				return RuntimeStatus::NonFiniteFloat;
			case VmStatus::MissingEntity:
				return RuntimeStatus::MissingEntity;
			case VmStatus::MissingComponent:
				return RuntimeStatus::MissingComponent;
			case VmStatus::InvalidEntityId:
				return RuntimeStatus::InvalidEntityId;
			case VmStatus::HostFault:
			case VmStatus::CapabilityDenied:
				return RuntimeStatus::HostCallFailed;
			case VmStatus::Disabled:
				return RuntimeStatus::Disabled;
			case VmStatus::InvalidOpcode:
			case VmStatus::InvalidRegister:
			case VmStatus::InvalidJumpTarget:
			case VmStatus::InvalidModule:
				return RuntimeStatus::InvalidBytecode;
		}
		return RuntimeStatus::InvalidBytecode;
	}

	[[nodiscard]] static std::string_view readStringSlice( std::span<const uint8_t> mem, uint64_t packed ) noexcept {
		const uint32_t off = static_cast<uint32_t>( packed >> 32u );
		const uint32_t len = static_cast<uint32_t>( packed & 0xFFFFFFFFull );
		if ( len == 0u || static_cast<size_t>( off ) + static_cast<size_t>( len ) > mem.size() ) {
			return {};
		}
		return std::string_view( reinterpret_cast<const char*>( mem.data() + off ), len );
	}

	[[nodiscard]] static bool readWord( const std::vector<uint8_t>& mem, size_t byteOff, uint64_t& out ) noexcept {
		if ( byteOff + 8u > mem.size() ) {
			return false;
		}
		std::memcpy( &out, mem.data() + byteOff, 8u );
		return true;
	}

	[[nodiscard]] static bool writeWord( std::vector<uint8_t>& mem, size_t byteOff, uint64_t val ) noexcept {
		if ( byteOff + 8u > mem.size() ) {
			return false;
		}
		std::memcpy( mem.data() + byteOff, &val, 8u );
		return true;
	}

	[[nodiscard]] static uint64_t encodeArgValue( const CompiledScriptModule& mod, const ScriptValue& v ) noexcept {
		switch ( v.kind ) {
			case ValueKind::Void:
				return 0ull;
			case ValueKind::Int:
			case ValueKind::Float:
				return v.bits;
			case ValueKind::Bool:
				return v.asBool() ? 1ull : 0ull;
			case ValueKind::String: {
				const uint32_t sid = v.asStringId();
				return ( sid < mod.vmStringSlices.size() ) ? mod.vmStringSlices[sid] : 0ull;
			}
			case ValueKind::Struct:
			case ValueKind::Array:
				return static_cast<uint64_t>( v.asArenaOffset() );
		}
		return 0ull;
	}

	[[nodiscard]] static ScriptValue decodeTypedValue( const CompiledScriptModule& mod,
													   const std::vector<uint8_t>& mem,
													   const ScriptType& t,
													   uint64_t raw ) noexcept {
		switch ( t.kind ) {
			case ValueKind::Void:
				return ScriptValue::makeVoid();
			case ValueKind::Int:
				return ScriptValue::makeInt( static_cast<int64_t>( raw ) );
			case ValueKind::Float:
				return ScriptValue::makeFloat( std::bit_cast<double>( raw ) );
			case ValueKind::Bool:
				return ScriptValue::makeBool( raw != 0ull );
			case ValueKind::String: {
				const uint32_t len = static_cast<uint32_t>( raw & 0xFFFFFFFFull );
				for ( uint32_t i = 0u; i < static_cast<uint32_t>( mod.vmStringSlices.size() ); ++i ) {
					if ( mod.vmStringSlices[i] == raw ) {
						return ScriptValue::makeString( i, len );
					}
				}
				return ScriptValue::makeString( 0u, len );
			}
			case ValueKind::Struct:
				return ScriptValue::makeStruct( t.structTypeId, static_cast<uint32_t>( raw ) );
			case ValueKind::Array: {
				uint64_t arrLen = 0ull;
				(void)readWord( mem, static_cast<size_t>( raw ), arrLen );
				return ScriptValue::makeArray( static_cast<uint32_t>( arrLen ), static_cast<uint32_t>( raw ),
											   t.elemKind, static_cast<uint16_t>( t.elemStructTypeId ) );
			}
		}
		return ScriptValue::makeVoid();
	}

	static engine::core::extensibility::VmStatus
	onSyscallEcsHasComponent( engine::core::extensibility::VmSyscallContext& ctx, void* ud ) noexcept {
		using namespace engine::core::extensibility;
		auto* st = static_cast<SyscallDispatchState*>( ud );
		if ( !st || !st->host ) {
			ctx.setI64( 0u, 0 );
			return VmStatus::Ready;
		}
		const int64_t entityId = ctx.getI64( 0u );
		if ( entityId <= 0 ||
			 static_cast<uint64_t>( entityId ) > static_cast<uint64_t>( std::numeric_limits<uint32_t>::max() ) ) {
			ctx.setI64( 0u, 0 );
			return VmStatus::Ready;
		}
		const std::string_view comp = readStringSlice( ctx.linearMemory, ctx.regs[1] );
		const std::string_view fld = readStringSlice( ctx.linearMemory, ctx.regs[2] );
		bool hasIt = false;
		if ( st->host->ecsHasComponent ) {
			hasIt = st->host->ecsHasComponent( st->host->userData, entityId, comp, fld );
		} else if ( st->host->ecsGetChecked ) {
			double tmp = 0.0;
			hasIt = ( st->host->ecsGetChecked( st->host->userData, entityId, comp, fld, tmp ) == EcsAccessStatus::Ok );
		} else if ( st->host->ecsGet ) {
			double tmp = 0.0;
			hasIt = st->host->ecsGet( st->host->userData, entityId, comp, fld, tmp );
		}
		ctx.setI64( 0u, hasIt ? 1 : 0 );
		return VmStatus::Ready;
	}

	static engine::core::extensibility::VmStatus
	onSyscallEcsGet( engine::core::extensibility::VmSyscallContext& ctx, void* ud ) noexcept {
		using namespace engine::core::extensibility;
		auto* st = static_cast<SyscallDispatchState*>( ud );
		if ( !st || !st->host ) {
			return VmStatus::HostFault;
		}
		const int64_t entityId = ctx.getI64( 0u );
		if ( entityId < 0 ||
			 static_cast<uint64_t>( entityId ) > static_cast<uint64_t>( std::numeric_limits<uint32_t>::max() ) ) {
			return VmStatus::InvalidEntityId;
		}
		const std::string_view comp = readStringSlice( ctx.linearMemory, ctx.regs[1] );
		const std::string_view fld = readStringSlice( ctx.linearMemory, ctx.regs[2] );
		double val = 0.0;
		if ( st->host->ecsGetChecked ) {
			const EcsAccessStatus es = st->host->ecsGetChecked( st->host->userData, entityId, comp, fld, val );
			if ( es == EcsAccessStatus::Ok ) {
				ctx.setF64( 0u, val );
				return VmStatus::Ready;
			}
			if ( es == EcsAccessStatus::InvalidEntityId ) {
				return VmStatus::InvalidEntityId;
			}
			if ( es == EcsAccessStatus::MissingEntity ) {
				return VmStatus::MissingEntity;
			}
			if ( es == EcsAccessStatus::MissingComponent || es == EcsAccessStatus::MissingField ) {
				return VmStatus::MissingComponent;
			}
			return VmStatus::HostFault;
		}
		if ( st->host->ecsGet ) {
			if ( st->host->ecsGet( st->host->userData, entityId, comp, fld, val ) ) {
				ctx.setF64( 0u, val );
				return VmStatus::Ready;
			}
			return VmStatus::MissingComponent;
		}
		return VmStatus::HostFault;
	}

	static engine::core::extensibility::VmStatus
	onSyscallEcsSet( engine::core::extensibility::VmSyscallContext& ctx, void* ud ) noexcept {
		using namespace engine::core::extensibility;
		auto* st = static_cast<SyscallDispatchState*>( ud );
		if ( !st || !st->host ) {
			return VmStatus::HostFault;
		}
		const int64_t entityId = ctx.getI64( 0u );
		if ( entityId < 0 ||
			 static_cast<uint64_t>( entityId ) > static_cast<uint64_t>( std::numeric_limits<uint32_t>::max() ) ) {
			return VmStatus::InvalidEntityId;
		}
		const std::string_view comp = readStringSlice( ctx.linearMemory, ctx.regs[1] );
		const std::string_view fld = readStringSlice( ctx.linearMemory, ctx.regs[2] );
		const double val = ctx.getF64( 3u );
		if ( st->host->ecsSetChecked ) {
			const EcsAccessStatus es = st->host->ecsSetChecked( st->host->userData, entityId, comp, fld, val );
			if ( es == EcsAccessStatus::Ok ) {
				ctx.setI64( 0u, 1 );
				return VmStatus::Ready;
			}
			if ( es == EcsAccessStatus::InvalidEntityId ) {
				return VmStatus::InvalidEntityId;
			}
			if ( es == EcsAccessStatus::MissingEntity ) {
				return VmStatus::MissingEntity;
			}
			if ( es == EcsAccessStatus::MissingComponent || es == EcsAccessStatus::MissingField ) {
				return VmStatus::MissingComponent;
			}
			return VmStatus::HostFault;
		}
		if ( st->host->ecsSet ) {
			if ( st->host->ecsSet( st->host->userData, entityId, comp, fld, val ) ) {
				ctx.setI64( 0u, 1 );
				return VmStatus::Ready;
			}
			return VmStatus::MissingComponent;
		}
		return VmStatus::HostFault;
	}

	static engine::core::extensibility::VmStatus
	onSyscallEventEmit( engine::core::extensibility::VmSyscallContext& ctx, void* ud ) noexcept {
		using namespace engine::core::extensibility;
		auto* st = static_cast<SyscallDispatchState*>( ud );
		if ( !st || !st->host ) {
			ctx.setI64( 0u, 0 );
			return VmStatus::Ready;
		}
		const std::string_view evName = readStringSlice( ctx.linearMemory, ctx.regs[0] );
		const int64_t entityId = ctx.getI64( 1u );
		const double payload = ctx.getF64( 2u );
		bool ok = false;
		if ( st->host->eventRuntime && st->host->eventRuntime->bus ) {
			const auto& rt = *st->host->eventRuntime;
			const ScriptSignalEvent sig = ScriptSignalEvent::make( evName, entityId, payload );
			auto pub = rt.bus->template tryPublish<ScriptSignalEvent>( rt.simTimeNs, rt.sourceDomain, sig,
																	   engine::ecs::Entity{}, rt.nextOrder(), 0u );
			ok = bool( pub );
		}
		if ( st->host->emitEvent ) {
			ok = st->host->emitEvent( st->host->userData, evName, entityId, payload ) || ok;
		}
		ctx.setI64( 0u, ok ? 1 : 0 );
		return VmStatus::Ready;
	}

	static engine::core::extensibility::VmStatus
	onSyscallCustomHost( engine::core::extensibility::VmSyscallContext& ctx, void* ud ) noexcept {
		using namespace engine::core::extensibility;
		auto* st = static_cast<SyscallDispatchState*>( ud );
		if ( !st || !st->customHosts || !st->mod ) {
			return VmStatus::HostFault;
		}
		const uint32_t hostIdx = static_cast<uint32_t>( ctx.regs[0] );
		const uint32_t argc = static_cast<uint32_t>( ctx.regs[1] );
		const uint32_t argBase = static_cast<uint32_t>( ctx.regs[2] );
		if ( hostIdx >= st->customHosts->size() || argc > 32u ) {
			return VmStatus::HostFault;
		}
		const CustomHostFunctionDecl& decl = ( *st->customHosts )[hostIdx];
		if ( !decl.callback || argc != decl.paramTypes.size() ) {
			return VmStatus::HostFault;
		}
		std::array<ScriptValue, 32u> args{};
		for ( uint32_t i = 0u; i < argc; ++i ) {
			const size_t off = static_cast<size_t>( argBase ) + static_cast<size_t>( i ) * 8u;
			if ( off + 8u > ctx.linearMemory.size() ) {
				return VmStatus::OutOfBounds;
			}
			uint64_t raw = 0ull;
			std::memcpy( &raw, ctx.linearMemory.data() + off, 8u );
			// Zero-alloc direct type wrap (no vector copy)
			const ScriptType& pt = decl.paramTypes[i];
			switch ( pt.kind ) {
				case ValueKind::Int:
					args[i] = ScriptValue::makeInt( static_cast<int64_t>( raw ) );
					break;
				case ValueKind::Float:
					args[i] = ScriptValue::makeFloat( std::bit_cast<double>( raw ) );
					break;
				case ValueKind::Bool:
					args[i] = ScriptValue::makeBool( raw != 0ull );
					break;
				case ValueKind::String: {
					const uint32_t len = static_cast<uint32_t>( raw & 0xFFFFFFFFull );
					uint32_t sid = 0u;
					for ( uint32_t si = 0u; si < static_cast<uint32_t>( st->mod->vmStringSlices.size() ); ++si ) {
						if ( st->mod->vmStringSlices[si] == raw ) {
							sid = si;
							break;
						}
					}
					args[i] = ScriptValue::makeString( sid, len );
					break;
				}
				case ValueKind::Struct:
					args[i] = ScriptValue::makeStruct( pt.structTypeId, static_cast<uint32_t>( raw ) );
					break;
				case ValueKind::Array: {
					uint64_t arrLen = 0ull;
					if ( static_cast<size_t>( raw ) + 8u <= ctx.linearMemory.size() ) {
						std::memcpy( &arrLen, ctx.linearMemory.data() + static_cast<size_t>( raw ), 8u );
					}
					args[i] = ScriptValue::makeArray( static_cast<uint32_t>( arrLen ), static_cast<uint32_t>( raw ),
													  pt.elemKind, static_cast<uint16_t>( pt.elemStructTypeId ) );
					break;
				}
				default:
					args[i] = ScriptValue::makeVoid();
					break;
			}
		}
		ScriptValue outVal = ScriptValue::makeVoid();
		if ( !decl.callback( decl.userData, args.data(), argc, outVal ) ) {
			return VmStatus::HostFault;
		}
		ctx.regs[0] = encodeArgValue( *st->mod, outVal );
		return VmStatus::Ready;
	}

	static engine::core::extensibility::ScriptingVmConfig
	buildVmConfig( const OrraScriptCompilerConfig& cfg, uint32_t requiredMemBytes ) noexcept {
		engine::core::extensibility::ScriptingVmConfig vcfg{};
		vcfg.enabled = cfg.enabled;
		vcfg.defaultGasLimit = cfg.maxInstructionsPerCall;
		vcfg.instructionGasCost = 1u;
		vcfg.memoryOpGasCost = 1u;
		vcfg.syscallGasCost = 1u;
		vcfg.linearMemoryBytes = std::max<uint32_t>( 65536u, requiredMemBytes );
		vcfg.maxStackDepth = std::max<uint32_t>( 256u, cfg.initialStackCapacity );
		vcfg.maxCallDepth = std::max<uint32_t>( 16u, cfg.maxCallDepth + 4u );
		vcfg.trapOnNonFiniteFloat = cfg.trapOnNonFiniteFloat;
		return vcfg;
	}

	static void bindSyscalls( engine::core::extensibility::SandboxedScriptVm& vm,
							  SyscallDispatchState* state ) {
		using namespace engine::core::extensibility;
		vm.setGrantedCapabilities( vmCapBits( VmCapability::AllGameplay ) );
		vm.registerSyscall( VmSyscallBinding{ gameplaySyscallId( GameplaySyscallId::EcsHasComponent ),
											  vmCapBits( VmCapability::ReadWorldQuery ), &onSyscallEcsHasComponent,
											  state } );
		vm.registerSyscall( VmSyscallBinding{ gameplaySyscallId( GameplaySyscallId::EcsGet ),
											  vmCapBits( VmCapability::ReadWorldQuery ), &onSyscallEcsGet, state } );
		vm.registerSyscall( VmSyscallBinding{ gameplaySyscallId( GameplaySyscallId::EcsSet ),
											  vmCapBits( VmCapability::WriteWorldState ), &onSyscallEcsSet, state } );
		vm.registerSyscall( VmSyscallBinding{ gameplaySyscallId( GameplaySyscallId::EventEmit ),
											  vmCapBits( VmCapability::EmitGameplayEvent ), &onSyscallEventEmit,
											  state } );
		vm.registerSyscall( VmSyscallBinding{ gameplaySyscallId( GameplaySyscallId::CustomHost ),
											  vmCapBits( VmCapability::InvokeScriptHost ), &onSyscallCustomHost,
											  state } );
	}

	[[nodiscard]] static SourceSpan lookupSpan( const CompiledScriptModule& mod, uint32_t pc ) noexcept {
		if ( pc < mod.vmPcToSpan.size() ) {
			return mod.vmPcToSpan[pc];
		}
		return SourceSpan{ 1u, 1u, 0u, 0u };
	}

	[[nodiscard]] static ScriptRuntimeError buildRuntimeError( const CompiledScriptModule& mod,
															   RuntimeStatus st,
															   uint32_t finalPc ) {
		const SourceSpan sp = lookupSpan( mod, finalPc );
		ScriptRuntimeError err{};
		err.status = st;
		err.file = mod.fileName;
		err.line = sp.line;
		err.col = sp.col;
		err.pc = finalPc;
		switch ( st ) {
			case RuntimeStatus::MissingEntity:
				err.message = "ECS access failed: target entity does not exist or is not alive";
				break;
			case RuntimeStatus::MissingComponent:
				err.message = "ECS access failed: entity is missing requested component or field";
				break;
			case RuntimeStatus::InvalidEntityId:
				err.message = "ECS access failed: entity ID is out of valid 32-bit range [0, UINT32_MAX]";
				break;
			case RuntimeStatus::InstructionBudgetExceeded:
				err.message = "script execution exceeded deterministic instruction/gas budget";
				break;
			case RuntimeStatus::DivisionByZero:
				err.message = "division or modulo by zero";
				break;
			case RuntimeStatus::IndexOutOfBounds:
				err.message = "array index or linear memory address out of bounds";
				break;
			case RuntimeStatus::NonFiniteFloat:
				err.message = "non-finite floating-point result trapped";
				break;
			default:
				err.message = std::string( runtimeStatusName( st ) );
				break;
		}
		return err;
	}

	[[nodiscard]] static ScriptType lookupYieldType( const CompiledScriptModule& mod, uint32_t resumePc ) noexcept {
		for ( const auto& ym : mod.vmYieldMetas ) {
			if ( ym.resumePc == resumePc ) {
				return ym.type;
			}
		}
		return ScriptType::makeVoid();
	}

	void syncGlobalsToCoro( CoroSlot& slot ) noexcept {
		uint64_t gTop = mod_.vmGlobalHeapBase;
		(void)readWord( mainCtx_.linearMemory, mod_.vmMetaBase, gTop );
		const size_t minMem = std::min( mainCtx_.linearMemory.size(), slot.vmCtx.linearMemory.size() );
		const size_t metaEnd = std::min<size_t>( mod_.vmArgPassBase, minMem );
		if ( metaEnd > mod_.vmMetaBase ) {
			std::memcpy( slot.vmCtx.linearMemory.data() + mod_.vmMetaBase,
						 mainCtx_.linearMemory.data() + mod_.vmMetaBase, metaEnd - mod_.vmMetaBase );
		}
		const size_t clampedTop =
			std::min<size_t>( static_cast<size_t>( gTop ), std::min<size_t>( mod_.vmFrameStackBase, minMem ) );
		if ( clampedTop > mod_.vmGlobalsBase ) {
			std::memcpy( slot.vmCtx.linearMemory.data() + mod_.vmGlobalsBase,
						 mainCtx_.linearMemory.data() + mod_.vmGlobalsBase, clampedTop - mod_.vmGlobalsBase );
		}
	}

	void syncGlobalsFromCoro( const CoroSlot& slot ) noexcept {
		uint64_t gTop = mod_.vmGlobalHeapBase;
		(void)readWord( slot.vmCtx.linearMemory, mod_.vmMetaBase, gTop );
		const size_t minMem = std::min( mainCtx_.linearMemory.size(), slot.vmCtx.linearMemory.size() );
		const size_t metaEnd = std::min<size_t>( mod_.vmArgPassBase, minMem );
		if ( metaEnd > mod_.vmMetaBase ) {
			std::memcpy( mainCtx_.linearMemory.data() + mod_.vmMetaBase,
						 slot.vmCtx.linearMemory.data() + mod_.vmMetaBase, metaEnd - mod_.vmMetaBase );
		}
		const size_t clampedTop =
			std::min<size_t>( static_cast<size_t>( gTop ), std::min<size_t>( mod_.vmFrameStackBase, minMem ) );
		if ( clampedTop > mod_.vmGlobalsBase ) {
			std::memcpy( mainCtx_.linearMemory.data() + mod_.vmGlobalsBase,
						 slot.vmCtx.linearMemory.data() + mod_.vmGlobalsBase, clampedTop - mod_.vmGlobalsBase );
		}
	}

	[[nodiscard]] static bool typesCompatibleForReload( const CompiledScriptModule& oldMod, const ScriptType& oldT,
														const CompiledScriptModule& newMod,
														const ScriptType& newT ) noexcept {
		if ( oldT.kind != newT.kind ) {
			return false;
		}
		if ( oldT.kind == ValueKind::Struct ) {
			if ( oldT.structTypeId >= oldMod.structs.size() || newT.structTypeId >= newMod.structs.size() ) {
				return false;
			}
			const auto& os = oldMod.structs[oldT.structTypeId];
			const auto& ns = newMod.structs[newT.structTypeId];
			if ( os.name != ns.name || os.fields.size() != ns.fields.size() ) {
				return false;
			}
			for ( size_t i = 0u; i < os.fields.size(); ++i ) {
				if ( os.fields[i].name != ns.fields[i].name || os.fields[i].type.kind != ns.fields[i].type.kind ) {
					return false;
				}
			}
			return true;
		}
		if ( oldT.kind == ValueKind::Array ) {
			return oldT.elemKind == newT.elemKind;
		}
		return true;
	}

	[[nodiscard]] static uint64_t remapStringForStaged( const std::vector<uint8_t>& oldMem, uint64_t oldPacked,
														const CompiledScriptModule& nextMod,
														std::vector<uint8_t>& stagedMem ) noexcept {
		const std::string_view sv = readStringSlice( oldMem, oldPacked );
		if ( sv.empty() ) {
			return 0ull;
		}
		for ( size_t i = 0u; i < nextMod.stringPool.size(); ++i ) {
			if ( nextMod.stringPool[i] == sv && i < nextMod.vmStringSlices.size() ) {
				return nextMod.vmStringSlices[i];
			}
		}
		uint64_t heapPtr = nextMod.vmGlobalHeapBase;
		if ( !readWord( stagedMem, nextMod.vmMetaBase, heapPtr ) ) {
			return 0ull;
		}
		const size_t alignedLen = ( sv.size() + 7u ) & ~size_t( 7u );
		if ( heapPtr + alignedLen > nextMod.vmFrameStackBase || heapPtr + alignedLen > stagedMem.size() ) {
			return 0ull;
		}
		std::memcpy( stagedMem.data() + static_cast<size_t>( heapPtr ), sv.data(), sv.size() );
		(void)writeWord( stagedMem, nextMod.vmMetaBase, heapPtr + alignedLen );
		return ( heapPtr << 32u ) | static_cast<uint64_t>( sv.size() );
	}

	[[nodiscard]] ScriptExecResult runCoroLoop( uint32_t coroId, bool isStart, uint64_t simTimeNs,
												const ScriptHostBridge* host, uint64_t budget ) {
		using engine::core::extensibility::VmExecutionResult;
		using engine::core::extensibility::VmStatus;

		ScriptExecResult res{};
		res.coroutineId = coroId;
		CoroSlot& slot = coroutines_[coroId];

		dispatchState_.host = host;
		dispatchState_.customHosts = &customHosts_;
		dispatchState_.mod = &mod_;
		syncGlobalsToCoro( slot );

		uint64_t gasLeft = budget;
		uint64_t totalIns = 0ull;
		VmExecutionResult vmRes{};
		bool firstStep = true;

		for ( ;; ) {
			if ( firstStep && isStart ) {
				vmRes = vm_.executeInContext( mod_.vmProgram, slot.vmCtx, false, gasLeft,
											  mod_.vmFuncCallEntryPcs[slot.fnIndex], {}, true );
			} else {
				vmRes = vm_.resumeContext( mod_.vmProgram, slot.vmCtx, gasLeft, true );
			}
			firstStep = false;
			totalIns += vmRes.instructionsExecuted;
			gasLeft = ( vmRes.gasUsed >= gasLeft ) ? 0ull : ( gasLeft - vmRes.gasUsed );

			if ( vmRes.status == VmStatus::SuspendedWait ) {
				const int64_t waitSub = secondsToSubTicks( vmRes.waitSeconds );
				const int64_t effectiveWaitSub = waitSub - slot.vmCtx.residualCarryNs;
				if ( effectiveWaitSub <= 0 ) {
					slot.vmCtx.residualCarryNs = -effectiveWaitSub;
					slot.vmCtx.waitRemainingNs = 0;
					slot.vmCtx.wakeDeadlineNs = simTimeNs;
					if ( gasLeft == 0ull ) {
						vmRes.status = VmStatus::OutOfGas;
						slot.vmCtx.active = false;
						break;
					}
					continue;
				}
				slot.vmCtx.residualCarryNs = 0;
				slot.vmCtx.waitRemainingNs = effectiveWaitSub;
				slot.vmCtx.wakeDeadlineNs = simTimeNs + subTicksToCeilNs( effectiveWaitSub );
				slot.lastUpdateNs = simTimeNs;
				slot.hasLastUpdateNs = true;
				break;
			}
			if ( vmRes.status == VmStatus::SuspendedYield ) {
				slot.vmCtx.residualCarryNs = 0;
				slot.vmCtx.waitRemainingNs = 0;
				slot.vmCtx.wakeDeadlineNs = 0ull;
				break;
			}
			slot.vmCtx.residualCarryNs = 0;
			slot.vmCtx.waitRemainingNs = 0;
			slot.vmCtx.wakeDeadlineNs = 0ull;
			slot.vmCtx.active = false;
			break;
		}

		syncGlobalsFromCoro( slot );
		dispatchState_.host = nullptr;

		res.instructionsExecuted = totalIns;
		res.status = mapVmStatus( vmRes.status );
		if ( vmRes.status == VmStatus::Halted ) {
			res.returnValue = decodeTypedValue( mod_, slot.vmCtx.linearMemory,
												mod_.functions[slot.fnIndex].returnType, vmRes.registers[0] );
		} else if ( vmRes.status == VmStatus::SuspendedYield ) {
			const ScriptType yt = lookupYieldType( mod_, vmRes.finalPc );
			res.returnValue = decodeTypedValue( mod_, slot.vmCtx.linearMemory, yt, vmRes.registers[0] );
		} else if ( vmRes.status != VmStatus::SuspendedWait ) {
			const SourceSpan sp = lookupSpan( mod_, vmRes.finalPc );
			res.faultPc = vmRes.finalPc;
			res.faultLine = sp.line;
			res.faultCol = sp.col;
		}
		return res;
	}

public:
	explicit OrraScriptRuntime( OrraScriptCompilerConfig cfg = {} )
		: cfg_( cfg ), vm_( buildVmConfig( cfg, 65536u ), engine::core::extensibility::vmCapBits(
															  engine::core::extensibility::VmCapability::AllGameplay ) ) {
		mainCtx_.initCapacity( vm_.config() );
		bindSyscalls( vm_, &dispatchState_ );
	}

	OrraScriptRuntime( const OrraScriptRuntime& ) = delete;
	OrraScriptRuntime& operator=( const OrraScriptRuntime& ) = delete;

	void reserveCoroutines( size_t count ) {
		const size_t prev = coroutines_.size();
		if ( count > prev ) {
			coroutines_.resize( count );
			for ( size_t i = prev; i < count; ++i ) {
				coroutines_[i].vmCtx.initCapacity( vm_.config() );
				if ( hasModule_ ) {
					coroutines_[i].vmCtx.loadInitialData( mod_.vmProgram );
				}
			}
		}
	}

	void registerHostFunctions( const std::vector<CustomHostFunctionDecl>& hosts ) { customHosts_ = hosts; }

	[[nodiscard]] const OrraScriptCompilerConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const CompiledScriptModule& module() const noexcept { return mod_; }
	[[nodiscard]] bool hasModule() const noexcept { return hasModule_; }
	[[nodiscard]] const ScriptRuntimeError& lastRuntimeError() const noexcept { return lastError_; }
	[[nodiscard]] const engine::core::extensibility::SandboxedScriptVm& sandboxVm() const noexcept { return vm_; }

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, ScriptRuntimeError>
	loadModuleChecked( CompiledScriptModule mod, const ScriptHostBridge* host = nullptr ) {
		using namespace engine::core::extensibility;
		if ( !cfg_.enabled ) {
			lastError_ = ScriptRuntimeError{ RuntimeStatus::Disabled, mod.fileName, 1u, 1u, 0u,
											 "OrraScriptRuntime is disabled" };
			return engine::fx::Result<engine::fx::Unit, ScriptRuntimeError>::failure( lastError_ );
		}
		const ScriptingVmConfig vcfg = buildVmConfig( cfg_, mod.vmRequiredMemoryBytes );
		SandboxedScriptVm stagedVm( vcfg, vmCapBits( VmCapability::AllGameplay ) );
		if ( stagedVm.validateProgram( mod.vmProgram ) != VmStatus::Ready ) {
			lastError_ = ScriptRuntimeError{ RuntimeStatus::InvalidBytecode, mod.fileName, 1u, 1u, 0u,
											 "compiled VmProgram failed SandboxedScriptVm validation" };
			return engine::fx::Result<engine::fx::Unit, ScriptRuntimeError>::failure( lastError_ );
		}
		VmContext stagedCtx{};
		stagedCtx.initCapacity( vcfg );
		stagedCtx.loadInitialData( mod.vmProgram );

		SyscallDispatchState stagedState{ host, &customHosts_, &mod };
		bindSyscalls( stagedVm, &stagedState );

		if ( mod.hasInitCode ) {
			const VmExecutionResult initRes =
				stagedVm.executeInContext( mod.vmProgram, stagedCtx, false, cfg_.maxInstructionsPerCall,
										   mod.vmInitPc, {}, true );
			bindSyscalls( stagedVm, nullptr );
			if ( initRes.status != VmStatus::Halted ) {
				lastError_ = buildRuntimeError( mod, mapVmStatus( initRes.status ), initRes.finalPc );
				return engine::fx::Result<engine::fx::Unit, ScriptRuntimeError>::failure( lastError_ );
			}
		} else {
			bindSyscalls( stagedVm, nullptr );
		}

		mod_ = std::move( mod );
		vm_ = std::move( stagedVm );
		bindSyscalls( vm_, &dispatchState_ );
		mainCtx_ = std::move( stagedCtx );
		hasModule_ = true;
		for ( auto& c : coroutines_ ) {
			c.vmCtx.initCapacity( vm_.config() );
			c.vmCtx.loadInitialData( mod_.vmProgram );
			c.fnIndex = 0u;
			c.lastUpdateNs = 0ull;
			c.hasLastUpdateNs = false;
		}
		return engine::fx::Result<engine::fx::Unit, ScriptRuntimeError>::success( engine::fx::Unit{} );
	}

	void loadModule( CompiledScriptModule mod, const ScriptHostBridge* host = nullptr ) {
		(void)loadModuleChecked( std::move( mod ), host );
	}

	// Atomic hot-reload: validates bytecode & executes new module's initializer in an isolated
	// staged VmContext BEFORE touching the active module. On ANY failure, rolls back cleanly
	// preserving the active module, live globals, and active coroutines 100% intact.
	[[nodiscard]] HotReloadSummary hotReloadModule( CompiledScriptModule nextMod,
													const ScriptHostBridge* host = nullptr ) {
		using namespace engine::core::extensibility;
		HotReloadSummary sum{};
		if ( !cfg_.enabled ) {
			sum.ok = false;
			sum.rolledBack = hasModule_;
			sum.failureStatus = RuntimeStatus::Disabled;
			return sum;
		}
		const ScriptingVmConfig vcfg = buildVmConfig( cfg_, nextMod.vmRequiredMemoryBytes );
		SandboxedScriptVm stagedVm( vcfg, vmCapBits( VmCapability::AllGameplay ) );
		if ( stagedVm.validateProgram( nextMod.vmProgram ) != VmStatus::Ready ) {
			sum.ok = false;
			sum.rolledBack = hasModule_;
			sum.failureStatus = RuntimeStatus::InvalidBytecode;
			sum.runtimeError = ScriptRuntimeError{ RuntimeStatus::InvalidBytecode, nextMod.fileName, 1u, 1u, 0u,
												   "hot-reload rejected: invalid VmProgram bytecode" };
			lastError_ = sum.runtimeError;
			return sum;
		}

		VmContext stagedCtx{};
		stagedCtx.initCapacity( vcfg );
		stagedCtx.loadInitialData( nextMod.vmProgram );

		SyscallDispatchState stagedState{ host, &customHosts_, &nextMod };
		bindSyscalls( stagedVm, &stagedState );

		if ( nextMod.hasInitCode ) {
			const VmExecutionResult initRes =
				stagedVm.executeInContext( nextMod.vmProgram, stagedCtx, false, cfg_.maxInstructionsPerCall,
										   nextMod.vmInitPc, {}, true );
			bindSyscalls( stagedVm, nullptr );
			if ( initRes.status != VmStatus::Halted ) {
				sum.ok = false;
				sum.rolledBack = hasModule_;
				sum.failureStatus = mapVmStatus( initRes.status );
				sum.runtimeError = buildRuntimeError( nextMod, sum.failureStatus, initRes.finalPc );
				lastError_ = sum.runtimeError;
				return sum; // Atomic rollback: active mod_, vm_, mainCtx_, coroutines_ untouched!
			}
		} else {
			bindSyscalls( stagedVm, nullptr );
		}

		// Preserve compatible mutable/exported live globals from active mainCtx_ into stagedCtx
		if ( hasModule_ && cfg_.preserveLiveStateOnHotReload ) {
			std::vector<uint8_t> matchedOld( mod_.globals.size(), 0u );
			for ( size_t ni = 0u; ni < nextMod.globals.size(); ++ni ) {
				const auto& ng = nextMod.globals[ni];
				bool found = false;
				for ( size_t oi = 0u; oi < mod_.globals.size(); ++oi ) {
					const auto& og = mod_.globals[oi];
					if ( og.isConst || ( !og.isMutable && !og.isExported ) ) {
						continue;
					}
					if ( og.name != ng.name ) {
						continue;
					}
					found = true;
					matchedOld[oi] = 1u;
					if ( ng.isConst ) {
						break;
					}
					if ( !typesCompatibleForReload( mod_, og.type, nextMod, ng.type ) ) {
						++sum.typeChangedGlobals;
						break;
					}
					const size_t oldAddr = static_cast<size_t>( mod_.vmGlobalsBase ) + oi * 8u;
					const size_t newAddr = static_cast<size_t>( nextMod.vmGlobalsBase ) + ni * 8u;
					uint64_t oldWord = 0ull;
					if ( !readWord( mainCtx_.linearMemory, oldAddr, oldWord ) ) {
						break;
					}
					if ( ng.type.kind == ValueKind::Struct && ng.type.structTypeId < nextMod.structs.size() ) {
						const auto& stLayout = nextMod.structs[ng.type.structTypeId];
						const uint32_t fc = static_cast<uint32_t>( stLayout.fields.size() );
						uint64_t newPtr = 0ull;
						(void)readWord( stagedCtx.linearMemory, newAddr, newPtr );
						if ( newPtr == 0ull && fc > 0u ) {
							(void)readWord( stagedCtx.linearMemory, nextMod.vmMetaBase, newPtr );
							(void)writeWord( stagedCtx.linearMemory, nextMod.vmMetaBase,
											 newPtr + static_cast<uint64_t>( fc ) * 8ull );
							(void)writeWord( stagedCtx.linearMemory, newAddr, newPtr );
						}
						for ( uint32_t f = 0u; f < fc; ++f ) {
							uint64_t fv = 0ull;
							if ( readWord( mainCtx_.linearMemory, static_cast<size_t>( oldWord ) + f * 8u, fv ) ) {
								if ( stLayout.fields[f].type.kind == ValueKind::String ) {
									fv = remapStringForStaged( mainCtx_.linearMemory, fv, nextMod,
															   stagedCtx.linearMemory );
								}
								(void)writeWord( stagedCtx.linearMemory, static_cast<size_t>( newPtr ) + f * 8u, fv );
							}
						}
					} else if ( ng.type.kind == ValueKind::Array ) {
						uint64_t oldLen = 0ull;
						if ( readWord( mainCtx_.linearMemory, static_cast<size_t>( oldWord ), oldLen ) ) {
							uint64_t newPtr = 0ull;
							uint64_t newLen = 0ull;
							(void)readWord( stagedCtx.linearMemory, newAddr, newPtr );
							if ( newPtr != 0ull ) {
								(void)readWord( stagedCtx.linearMemory, static_cast<size_t>( newPtr ), newLen );
							}
							if ( newPtr == 0ull || newLen != oldLen ) {
								(void)readWord( stagedCtx.linearMemory, nextMod.vmMetaBase, newPtr );
								(void)writeWord( stagedCtx.linearMemory, nextMod.vmMetaBase,
												 newPtr + ( oldLen + 1ull ) * 8ull );
								(void)writeWord( stagedCtx.linearMemory, newAddr, newPtr );
								(void)writeWord( stagedCtx.linearMemory, static_cast<size_t>( newPtr ), oldLen );
							}
							for ( uint64_t k = 0ull; k < oldLen; ++k ) {
								uint64_t ev = 0ull;
								if ( readWord( mainCtx_.linearMemory,
											   static_cast<size_t>( oldWord + ( k + 1ull ) * 8ull ), ev ) ) {
									if ( ng.type.elemKind == ValueKind::String ) {
										ev = remapStringForStaged( mainCtx_.linearMemory, ev, nextMod,
																   stagedCtx.linearMemory );
									}
									(void)writeWord( stagedCtx.linearMemory,
													 static_cast<size_t>( newPtr + ( k + 1ull ) * 8ull ), ev );
								}
							}
						}
					} else if ( ng.type.kind == ValueKind::String ) {
						const uint64_t remapped =
							remapStringForStaged( mainCtx_.linearMemory, oldWord, nextMod, stagedCtx.linearMemory );
						(void)writeWord( stagedCtx.linearMemory, newAddr, remapped );
					} else {
						(void)writeWord( stagedCtx.linearMemory, newAddr, oldWord );
					}
					++sum.preservedGlobals;
					break;
				}
				if ( !found && !ng.isConst ) {
					++sum.addedGlobals;
				}
			}
			for ( size_t oi = 0u; oi < mod_.globals.size(); ++oi ) {
				const auto& og = mod_.globals[oi];
				if ( !og.isConst && ( og.isMutable || og.isExported ) && matchedOld[oi] == 0u ) {
					++sum.droppedGlobals;
				}
			}
		} else {
			sum.addedGlobals = static_cast<uint32_t>( nextMod.globals.size() );
		}

		// Atomic commit
		mod_ = std::move( nextMod );
		vm_ = std::move( stagedVm );
		bindSyscalls( vm_, &dispatchState_ );
		mainCtx_ = std::move( stagedCtx );
		hasModule_ = true;
		for ( auto& c : coroutines_ ) {
			c.vmCtx.initCapacity( vm_.config() );
			c.vmCtx.loadInitialData( mod_.vmProgram );
			c.fnIndex = 0u;
			c.lastUpdateNs = 0ull;
			c.hasLastUpdateNs = false;
		}
		sum.ok = true;
		sum.rolledBack = false;
		return sum;
	}

	// Atomic hot-reload directly from source: rolls back cleanly on BOTH compile errors AND init faults.
	[[nodiscard]] HotReloadSummary hotReloadFromSource( const OrraScriptCompiler& compiler,
														std::string_view source,
														std::string_view fileName = "<script>",
														const ScriptHostBridge* host = nullptr ) {
		ScriptCompileResult compiled = compiler.compile( source, fileName );
		if ( !compiled.ok ) {
			HotReloadSummary sum{};
			sum.ok = false;
			sum.rolledBack = hasModule_;
			sum.failureStatus = RuntimeStatus::InvalidBytecode;
			sum.compileDiagnostics = std::move( compiled.diagnostics );
			return sum;
		}
		return hotReloadModule( std::move( compiled.module ), host );
	}

	// Composable typed Effect for atomic hot-reload from source (captures compiler & host by value for safe deferred execution).
	[[nodiscard]] auto hotReloadEffect( const OrraScriptCompiler& compiler,
										std::string source,
										std::string fileName = "<script>",
										const ScriptHostBridge* host = nullptr ) {
		std::optional<ScriptHostBridge> hostCopy = host ? std::optional<ScriptHostBridge>( *host ) : std::nullopt;
		return engine::fx::defer<HotReloadSummary, HotReloadError, engine::fx::Unit>(
			[this, compilerCopy = compiler, src = std::move( source ), file = std::move( fileName ),
			 hostCopy = std::move( hostCopy )](
				const engine::fx::Unit& ) -> engine::fx::Result<HotReloadSummary, HotReloadError> {
				const ScriptHostBridge* hostPtr = hostCopy ? &( *hostCopy ) : nullptr;
				HotReloadSummary sum = this->hotReloadFromSource( compilerCopy, src, file, hostPtr );
				if ( !sum.ok ) {
					return engine::fx::Result<HotReloadSummary, HotReloadError>::failure( HotReloadError{
						sum.rolledBack,
						sum.failureStatus,
						std::move( sum.runtimeError ),
						std::move( sum.compileDiagnostics ),
					} );
				}
				return engine::fx::Result<HotReloadSummary, HotReloadError>::success( std::move( sum ) );
			} );
	}

	[[nodiscard]] std::optional<uint32_t> findFunction( std::string_view name ) const noexcept {
		return hasModule_ ? mod_.findFunction( name ) : std::nullopt;
	}

	// Zero-steady-state-allocation invocation on SandboxedScriptVm by function index.
	[[nodiscard]] ScriptExecResult callByIndex( uint32_t fnIdx, std::span<const ScriptValue> args = {},
												const ScriptHostBridge* host = nullptr,
												std::optional<uint64_t> budgetOverride = std::nullopt ) {
		using engine::core::extensibility::VmExecutionResult;
		using engine::core::extensibility::VmStatus;

		ScriptExecResult res{};
		if ( !cfg_.enabled ) {
			res.status = RuntimeStatus::Disabled;
			return res;
		}
		if ( !hasModule_ ) {
			res.status = RuntimeStatus::NoModuleLoaded;
			return res;
		}
		if ( fnIdx >= mod_.functions.size() || fnIdx >= mod_.vmFuncCallEntryPcs.size() ) {
			res.status = RuntimeStatus::FunctionNotFound;
			return res;
		}
		const CompiledFunctionInfo& fn = mod_.functions[fnIdx];
		if ( args.size() != fn.paramCount ) {
			res.status = RuntimeStatus::WrongArgumentCount;
			return res;
		}

		for ( uint32_t p = 0u; p < fn.paramCount; ++p ) {
			const uint64_t raw = encodeArgValue( mod_, args[p] );
			(void)writeWord( mainCtx_.linearMemory, static_cast<size_t>( mod_.vmArgPassBase ) + p * 8u, raw );
		}

		dispatchState_.host = host;
		dispatchState_.customHosts = &customHosts_;
		dispatchState_.mod = &mod_;

		uint64_t gasLeft = budgetOverride.value_or( cfg_.maxInstructionsPerCall );
		uint64_t totalIns = 0ull;
		VmExecutionResult vmRes =
			vm_.executeInContext( mod_.vmProgram, mainCtx_, false, gasLeft, mod_.vmFuncCallEntryPcs[fnIdx], {}, true );
		totalIns += vmRes.instructionsExecuted;
		gasLeft = ( vmRes.gasUsed >= gasLeft ) ? 0ull : ( gasLeft - vmRes.gasUsed );

		// Non-coroutine direct call runs through any yield/wait_sec synchronously within gas budget
		while ( vmRes.status == VmStatus::SuspendedYield || vmRes.status == VmStatus::SuspendedWait ) {
			if ( gasLeft == 0ull ) {
				vmRes.status = VmStatus::OutOfGas;
				break;
			}
			vmRes = vm_.resumeContext( mod_.vmProgram, mainCtx_, gasLeft, true );
			totalIns += vmRes.instructionsExecuted;
			gasLeft = ( vmRes.gasUsed >= gasLeft ) ? 0ull : ( gasLeft - vmRes.gasUsed );
		}
		dispatchState_.host = nullptr;

		res.instructionsExecuted = totalIns;
		res.status = mapVmStatus( vmRes.status );
		if ( vmRes.status == VmStatus::Halted ) {
			res.returnValue = decodeTypedValue( mod_, mainCtx_.linearMemory, fn.returnType, vmRes.registers[0] );
		} else {
			const SourceSpan sp = lookupSpan( mod_, vmRes.finalPc );
			res.faultPc = vmRes.finalPc;
			res.faultLine = sp.line;
			res.faultCol = sp.col;
		}
		return res;
	}

	// Zero-steady-state-allocation invocation on SandboxedScriptVm by function name.
	[[nodiscard]] ScriptExecResult call( std::string_view fnName, std::span<const ScriptValue> args = {},
										 const ScriptHostBridge* host = nullptr,
										 std::optional<uint64_t> budgetOverride = std::nullopt ) {
		if ( !cfg_.enabled ) {
			ScriptExecResult res{};
			res.status = RuntimeStatus::Disabled;
			return res;
		}
		const auto fnOpt = findFunction( fnName );
		if ( !fnOpt.has_value() ) {
			ScriptExecResult res{};
			res.status = hasModule_ ? RuntimeStatus::FunctionNotFound : RuntimeStatus::NoModuleLoaded;
			return res;
		}
		return callByIndex( *fnOpt, args, host, budgetOverride );
	}

	// Composable typed Effect wrapper for fallible script execution with structured file:line:col errors
	// (captures host bridge by value for safe deferred execution).
	[[nodiscard]] auto callEffect( std::string fnName,
								   std::vector<ScriptValue> args = {},
								   const ScriptHostBridge* host = nullptr,
								   std::optional<uint64_t> budgetOverride = std::nullopt ) {
		std::optional<ScriptHostBridge> hostCopy = host ? std::optional<ScriptHostBridge>( *host ) : std::nullopt;
		return engine::fx::defer<ScriptValue, ScriptRuntimeError, engine::fx::Unit>(
			[this, name = std::move( fnName ), argVec = std::move( args ), hostCopy = std::move( hostCopy ),
			 budgetOverride]( const engine::fx::Unit& ) -> engine::fx::Result<ScriptValue, ScriptRuntimeError> {
				const ScriptHostBridge* hostPtr = hostCopy ? &( *hostCopy ) : nullptr;
				const ScriptExecResult r = this->call( name, argVec, hostPtr, budgetOverride );
				if ( r.status != RuntimeStatus::Ok ) {
					lastError_ = buildRuntimeError( mod_, r.status, r.faultPc );
					return engine::fx::Result<ScriptValue, ScriptRuntimeError>::failure( lastError_ );
				}
				return engine::fx::Result<ScriptValue, ScriptRuntimeError>::success( r.returnValue );
			} );
	}

	[[nodiscard]] ScriptRuntimeError makeRuntimeError( const ScriptExecResult& r ) const {
		return buildRuntimeError( mod_, r.status, r.faultPc );
	}

	// Cooperative coroutine spawn at exact simulation timestamp simTimeNs (zero alloc once slots reserved).
	[[nodiscard]] ScriptExecResult startCoroutineAt( std::string_view fnName, uint64_t simTimeNs,
													 std::span<const ScriptValue> args = {},
													 const ScriptHostBridge* host = nullptr,
													 std::optional<uint64_t> budgetOverride = std::nullopt ) {
		ScriptExecResult res{};
		if ( !cfg_.enabled ) {
			res.status = RuntimeStatus::Disabled;
			return res;
		}
		if ( !hasModule_ ) {
			res.status = RuntimeStatus::NoModuleLoaded;
			return res;
		}
		const auto fnOpt = mod_.findFunction( fnName );
		if ( !fnOpt.has_value() ) {
			res.status = RuntimeStatus::FunctionNotFound;
			return res;
		}
		const CompiledFunctionInfo& fn = mod_.functions[*fnOpt];
		if ( args.size() != fn.paramCount ) {
			res.status = RuntimeStatus::WrongArgumentCount;
			return res;
		}

		uint32_t slotId = kInvalidCoroutineId;
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( coroutines_.size() ); ++i ) {
			if ( !coroutines_[i].vmCtx.active ) {
				slotId = i;
				break;
			}
		}
		if ( slotId == kInvalidCoroutineId ) {
			slotId = static_cast<uint32_t>( coroutines_.size() );
			coroutines_.emplace_back();
			coroutines_.back().vmCtx.initCapacity( vm_.config() );
			coroutines_.back().vmCtx.loadInitialData( mod_.vmProgram );
		}

		CoroSlot& slot = coroutines_[slotId];
		slot.fnIndex = *fnOpt;
		slot.vmCtx.residualCarryNs = 0;
		slot.vmCtx.waitRemainingNs = 0;
		slot.vmCtx.wakeDeadlineNs = 0ull;
		slot.lastUpdateNs = simTimeNs;
		slot.hasLastUpdateNs = true;

		for ( uint32_t p = 0u; p < fn.paramCount; ++p ) {
			const uint64_t raw = encodeArgValue( mod_, args[p] );
			(void)writeWord( slot.vmCtx.linearMemory, static_cast<size_t>( mod_.vmArgPassBase ) + p * 8u, raw );
		}

		return runCoroLoop( slotId, true, simTimeNs, host, budgetOverride.value_or( cfg_.maxInstructionsPerCall ) );
	}

	[[nodiscard]] ScriptExecResult startCoroutine( std::string_view fnName, std::span<const ScriptValue> args = {},
												   const ScriptHostBridge* host = nullptr,
												   std::optional<uint64_t> budgetOverride = std::nullopt ) {
		return startCoroutineAt( fnName, 0ull, args, host, budgetOverride );
	}

	// Exact nanosecond coroutine resume preserving residual elapsed time (elapsed - deadline) across ticks.
	[[nodiscard]] ScriptExecResult resumeCoroutineSubTicks( uint32_t coroId, int64_t dtSub, uint64_t currentSimTimeNs,
															const ScriptHostBridge* host = nullptr,
															std::optional<uint64_t> budgetOverride = std::nullopt ) {
		using engine::core::extensibility::VmStatus;
		ScriptExecResult res{};
		res.coroutineId = coroId;
		if ( !hasModule_ ) {
			res.status = RuntimeStatus::NoModuleLoaded;
			return res;
		}
		if ( coroId >= coroutines_.size() || !coroutines_[coroId].vmCtx.active ) {
			res.status = RuntimeStatus::InvalidCoroutine;
			return res;
		}
		CoroSlot& slot = coroutines_[coroId];
		if ( slot.vmCtx.status == VmStatus::SuspendedWait ) {
			if ( dtSub > 0 ) {
				slot.vmCtx.waitRemainingNs -= dtSub;
			}
			if ( slot.vmCtx.waitRemainingNs > 0 ) {
				slot.lastUpdateNs = currentSimTimeNs;
				slot.hasLastUpdateNs = true;
				res.status = RuntimeStatus::SuspendedWait;
				return res;
			}
			// Carry exact overshoot (residual dt) forward into the next wait_sec!
			slot.vmCtx.residualCarryNs += -slot.vmCtx.waitRemainingNs;
			slot.vmCtx.waitRemainingNs = 0;
		} else if ( slot.vmCtx.status != VmStatus::SuspendedYield ) {
			res.status = RuntimeStatus::InvalidCoroutine;
			return res;
		}

		return runCoroLoop( coroId, false, currentSimTimeNs, host,
							budgetOverride.value_or( cfg_.maxInstructionsPerCall ) );
	}

	[[nodiscard]] ScriptExecResult resumeCoroutineNs( uint32_t coroId, int64_t dtNs, uint64_t currentSimTimeNs,
													  const ScriptHostBridge* host = nullptr,
													  std::optional<uint64_t> budgetOverride = std::nullopt ) {
		const int64_t dtSub = ( dtNs > 0 ) ? ( dtNs * kSubTicksPerNs ) : 0;
		return resumeCoroutineSubTicks( coroId, dtSub, currentSimTimeNs, host, budgetOverride );
	}

	// Floating-point dtSec convenience overload (exact residual preservation across 30/60/120/144/240 Hz).
	[[nodiscard]] ScriptExecResult resumeCoroutine( uint32_t coroId, double dtSec = 0.0,
													const ScriptHostBridge* host = nullptr,
													std::optional<uint64_t> budgetOverride = std::nullopt ) {
		const int64_t dtSub = secondsToSubTicks( dtSec );
		const uint64_t nextSimNs = ( coroId < coroutines_.size() )
									   ? ( coroutines_[coroId].lastUpdateNs + subTicksToCeilNs( dtSub ) )
									   : subTicksToCeilNs( dtSub );
		return resumeCoroutineSubTicks( coroId, dtSub, nextSimNs, host, budgetOverride );
	}

	// Advances all timed coroutines whose nanosecond deadline <= currentSimTimeNs.
	// Returns the first faulting ScriptExecResult if any coroutine faults; otherwise Ok.
	[[nodiscard]] ScriptExecResult resumeDueCoroutines( uint64_t currentSimTimeNs,
														const ScriptHostBridge* host = nullptr,
														std::optional<uint64_t> budgetPerCoro = std::nullopt ) {
		using engine::core::extensibility::VmStatus;
		ScriptExecResult summary{};
		summary.status = RuntimeStatus::Ok;
		const uint64_t budget = budgetPerCoro.value_or( cfg_.maxInstructionsPerCall );
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( coroutines_.size() ); ++i ) {
			CoroSlot& slot = coroutines_[i];
			if ( !slot.vmCtx.active || slot.vmCtx.status != VmStatus::SuspendedWait ) {
				continue;
			}
			if ( currentSimTimeNs < slot.vmCtx.wakeDeadlineNs ) {
				slot.vmCtx.waitRemainingNs =
					static_cast<int64_t>( slot.vmCtx.wakeDeadlineNs - currentSimTimeNs ) * kSubTicksPerNs;
				slot.lastUpdateNs = currentSimTimeNs;
				slot.hasLastUpdateNs = true;
				continue;
			}
			const int64_t residualSub =
				static_cast<int64_t>( currentSimTimeNs - slot.vmCtx.wakeDeadlineNs ) * kSubTicksPerNs;
			slot.vmCtx.residualCarryNs += residualSub;
			slot.vmCtx.waitRemainingNs = 0;
			const ScriptExecResult r = runCoroLoop( i, false, currentSimTimeNs, host, budget );
			summary.instructionsExecuted += r.instructionsExecuted;
			if ( r.status != RuntimeStatus::Ok && r.status != RuntimeStatus::SuspendedWait &&
				 r.status != RuntimeStatus::SuspendedYield ) {
				return r;
			}
		}
		return summary;
	}

	// Earliest pending coroutine nanosecond deadline across all waiting coroutines (kNeverNs if idle).
	[[nodiscard]] engine::events::SimTimeNs earliestCoroutineDeadlineNs() const noexcept {
		using engine::core::extensibility::VmStatus;
		engine::events::SimTimeNs earliest = engine::tick::kNeverNs;
		for ( const auto& slot : coroutines_ ) {
			if ( slot.vmCtx.active && slot.vmCtx.status == VmStatus::SuspendedWait ) {
				if ( slot.vmCtx.wakeDeadlineNs < earliest ) {
					earliest = slot.vmCtx.wakeDeadlineNs;
				}
			}
		}
		return earliest;
	}

	[[nodiscard]] uint32_t activeCoroutineCount() const noexcept {
		uint32_t count = 0u;
		for ( const auto& slot : coroutines_ ) {
			if ( slot.vmCtx.active ) {
				++count;
			}
		}
		return count;
	}

	[[nodiscard]] bool isCoroutineActive( uint32_t coroId ) const noexcept {
		return coroId < coroutines_.size() && coroutines_[coroId].vmCtx.active;
	}

	[[nodiscard]] int64_t coroutineResidualCarryNs( uint32_t coroId ) const noexcept {
		return ( coroId < coroutines_.size() ) ? ( coroutines_[coroId].vmCtx.residualCarryNs / kSubTicksPerNs ) : 0;
	}

	[[nodiscard]] std::optional<ScriptValue> getGlobal( std::string_view name ) const noexcept {
		if ( !hasModule_ ) {
			return std::nullopt;
		}
		const auto slot = mod_.findGlobal( name );
		if ( !slot.has_value() || *slot >= mod_.globals.size() ) {
			return std::nullopt;
		}
		uint64_t raw = 0ull;
		if ( !readWord( mainCtx_.linearMemory, static_cast<size_t>( mod_.vmGlobalsBase ) + ( *slot ) * 8u, raw ) ) {
			return std::nullopt;
		}
		return decodeTypedValue( mod_, mainCtx_.linearMemory, mod_.globals[*slot].type, raw );
	}

	bool setGlobal( std::string_view name, ScriptValue v ) noexcept {
		if ( !hasModule_ ) {
			return false;
		}
		const auto slot = mod_.findGlobal( name );
		if ( !slot.has_value() || *slot >= mod_.globals.size() ) {
			return false;
		}
		const uint64_t raw = encodeArgValue( mod_, v );
		return writeWord( mainCtx_.linearMemory, static_cast<size_t>( mod_.vmGlobalsBase ) + ( *slot ) * 8u, raw );
	}

	[[nodiscard]] std::optional<ScriptValue> readStructField( ScriptValue sv, uint32_t fieldIdx ) const noexcept {
		if ( !hasModule_ || sv.kind != ValueKind::Struct || sv.structTypeId() >= mod_.structs.size() ) {
			return std::nullopt;
		}
		const auto& st = mod_.structs[sv.structTypeId()];
		if ( fieldIdx >= st.fields.size() ) {
			return std::nullopt;
		}
		uint64_t raw = 0ull;
		if ( !readWord( mainCtx_.linearMemory, static_cast<size_t>( sv.asArenaOffset() ) + fieldIdx * 8u, raw ) ) {
			return std::nullopt;
		}
		return decodeTypedValue( mod_, mainCtx_.linearMemory, st.fields[fieldIdx].type, raw );
	}

	[[nodiscard]] std::optional<ScriptValue> readArrayElement( ScriptValue av, uint32_t elemIdx ) const noexcept {
		if ( !hasModule_ || av.kind != ValueKind::Array || elemIdx >= av.arrayLength() ) {
			return std::nullopt;
		}
		uint64_t raw = 0ull;
		if ( !readWord( mainCtx_.linearMemory,
						static_cast<size_t>( av.asArenaOffset() ) + static_cast<size_t>( elemIdx + 1u ) * 8u, raw ) ) {
			return std::nullopt;
		}
		ScriptType et{};
		et.kind = av.arrayElemKind();
		et.structTypeId = av.arrayElemStructId();
		if ( et.kind == ValueKind::Void ) {
			et.kind = ValueKind::Int;
		}
		return decodeTypedValue( mod_, mainCtx_.linearMemory, et, raw );
	}

	[[nodiscard]] std::string_view getString( uint32_t stringId ) const noexcept {
		if ( stringId < mod_.stringPool.size() ) {
			return mod_.stringPool[stringId];
		}
		return {};
	}
};

// ============================================================================
// 9. Event- & Effect-Driven Script System on engine::tick::SystemScheduler
// ============================================================================

enum class EventFaultPolicy : uint8_t {
	QuarantineAndYield = 0u, // Acknowledge faulting envelope once into quarantine telemetry, preserve unprocessed suffix
	HaltAtFault = 1u,        // Keep cursor on faulting envelope so caller can repair state/hot-reload and retry
};

struct FaultedSignalRecord {
	uint64_t sequence = 0ull;
	uint64_t eventHash = 0ull;
	int64_t entityId = 0;
	uint32_t statusCode = 0u;
	bool valid = false;
};

class OrraScriptSystem {
public:
	struct EventHandlerBinding {
		uint64_t eventHash = 0ull;
		std::string eventName{};
		std::string fnName{};
		uint32_t fnIndex = 0u;
		uint32_t paramCount = 0u;
		std::vector<ScriptType> paramTypes{};
		bool spawnAsCoroutine = false;
	};

private:
	OrraScriptRuntime* runtime_ = nullptr;
	ScriptHostBridge host_{};
	std::vector<EventHandlerBinding> bindings_{};
	bool bindingsValid_ = true;
	engine::events::EventCursor<ScriptSignalEvent> signalCursor_{};
	EventFaultPolicy faultPolicy_ = EventFaultPolicy::QuarantineAndYield;
	bool ignoreSelfDomainEvents_ = true;
	uint64_t ticksExecuted_ = 0ull;
	uint64_t eventsHandled_ = 0ull;
	uint64_t quarantinedEvents_ = 0ull;
	FaultedSignalRecord lastFaultedSignal_{};
	ScriptRuntimeError lastError_{};

	[[nodiscard]] static bool isSupportedEventSignature( const CompiledFunctionInfo& fn ) noexcept {
		if ( fn.paramCount == 0u ) {
			return true;
		}
		if ( fn.paramCount == 1u ) {
			return fn.paramTypes.size() == 1u && fn.paramTypes[0].kind == ValueKind::Float;
		}
		if ( fn.paramCount == 2u ) {
			return fn.paramTypes.size() == 2u && fn.paramTypes[0].kind == ValueKind::Int &&
				   fn.paramTypes[1].kind == ValueKind::Float;
		}
		return false;
	}

	[[nodiscard]] static bool paramTypesMatch( const std::vector<ScriptType>& a,
											   const std::vector<ScriptType>& b ) noexcept {
		if ( a.size() != b.size() ) {
			return false;
		}
		for ( size_t i = 0u; i < a.size(); ++i ) {
			if ( a[i].kind != b[i].kind || a[i].structTypeId != b[i].structTypeId ||
				 a[i].elemKind != b[i].elemKind || a[i].elemStructTypeId != b[i].elemStructTypeId ) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] engine::fx::Result<std::vector<uint32_t>, ScriptRuntimeError>
	validateBindingsAgainst( const CompiledScriptModule& candidate ) const {
		std::vector<uint32_t> resolved;
		resolved.reserve( bindings_.size() );
		for ( const auto& b : bindings_ ) {
			const auto fnOpt = candidate.findFunction( b.fnName );
			if ( !fnOpt.has_value() || *fnOpt >= candidate.functions.size() ) {
				return engine::fx::Result<std::vector<uint32_t>, ScriptRuntimeError>::failure( ScriptRuntimeError{
					RuntimeStatus::FunctionNotFound,
					candidate.fileName,
					1u,
					1u,
					0u,
					"hot-reload rejected: bound event handler '" + b.fnName + "' for event '" + b.eventName +
						"' is missing in candidate module",
				} );
			}
			const CompiledFunctionInfo& fn = candidate.functions[*fnOpt];
			if ( fn.paramCount != b.paramCount || !isSupportedEventSignature( fn ) ||
				 !paramTypesMatch( fn.paramTypes, b.paramTypes ) ) {
				return engine::fx::Result<std::vector<uint32_t>, ScriptRuntimeError>::failure( ScriptRuntimeError{
					RuntimeStatus::WrongArgumentCount,
					candidate.fileName,
					1u,
					1u,
					0u,
					"hot-reload rejected: bound event handler '" + b.fnName + "' for event '" + b.eventName +
						"' changed parameter count or signature",
				} );
			}
			resolved.push_back( *fnOpt );
		}
		return engine::fx::Result<std::vector<uint32_t>, ScriptRuntimeError>::success( std::move( resolved ) );
	}

	[[nodiscard]] engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>
	stepTick( const engine::tick::TickEnv& env ) noexcept {
		using namespace engine::tick;
		const auto& clock = env.template get<TickClockView>();
		const auto& evRt = env.template get<engine::events::EventRuntime>();
		++ticksExecuted_;

		if ( !runtime_ || !runtime_->hasModule() ) {
			return engine::fx::Result<TickOutcome, TickError>::success( TickOutcome::sleepUntilEvent() );
		}
		if ( !bindingsValid_ ) {
			return engine::fx::Result<TickOutcome, TickError>::failure(
				TickError{ TickErrorKind::DomainFault, engine::events::EventError::HandlerFault, clock.domain,
						   static_cast<uint32_t>( RuntimeStatus::FunctionNotFound ) } );
		}

		ScriptHostBridge activeHost = host_;
		activeHost.eventRuntime = &evRt;

		// 1. Peek subscribed EventBus signals and advance cursor ONE envelope at a time so any
		//    middle-event failure preserves the entire unprocessed suffix without dropping events.
		if ( evRt.bus != nullptr ) {
			auto peeked = evRt.bus->template tryPeek<ScriptSignalEvent>( signalCursor_ );
			if ( !peeked ) {
				return engine::fx::Result<TickOutcome, TickError>::failure(
					TickError::fromEvent( peeked.error(), clock.domain ) );
			}
			const auto& slice = peeked.value();
			for ( size_t i = 0u; i < slice.size(); ++i ) {
				const auto& envelope = slice[i];
				if ( ignoreSelfDomainEvents_ && envelope.sourceDomain == clock.domain ) {
					++signalCursor_.seen;
					continue;
				}
				const ScriptSignalEvent& sig = envelope.payload;
				bool faulted = false;
				RuntimeStatus faultStatus = RuntimeStatus::Ok;
				for ( const auto& b : bindings_ ) {
					if ( b.eventHash != sig.nameHash ) {
						continue;
					}
					std::array<ScriptValue, 2u> argBuf{};
					uint32_t argc = 0u;
					if ( b.paramCount == 1u ) {
						argBuf[0] = ScriptValue::makeFloat( sig.payload );
						argc = 1u;
					} else if ( b.paramCount == 2u ) {
						argBuf[0] = ScriptValue::makeInt( sig.entityId );
						argBuf[1] = ScriptValue::makeFloat( sig.payload );
						argc = 2u;
					}
					const std::span<const ScriptValue> argSpan( argBuf.data(), argc );
					const ScriptExecResult r =
						b.spawnAsCoroutine
							? runtime_->startCoroutineAt( b.fnName, clock.simTimeNs, argSpan, &activeHost )
							: runtime_->callByIndex( b.fnIndex, argSpan, &activeHost );
					++eventsHandled_;
					if ( r.status != RuntimeStatus::Ok && r.status != RuntimeStatus::SuspendedWait &&
						 r.status != RuntimeStatus::SuspendedYield ) {
						faulted = true;
						faultStatus = r.status;
						break;
					}
				}
				if ( faulted ) {
					lastFaultedSignal_ = FaultedSignalRecord{
						envelope.sequence, sig.nameHash, sig.entityId, static_cast<uint32_t>( faultStatus ), true };
					if ( faultPolicy_ == EventFaultPolicy::QuarantineAndYield ) {
						++signalCursor_.seen;
						++quarantinedEvents_;
					}
					const TickErrorKind errKind = ( faultStatus == RuntimeStatus::InstructionBudgetExceeded )
													  ? TickErrorKind::BudgetExceeded
													  : TickErrorKind::DomainFault;
					return engine::fx::Result<TickOutcome, TickError>::failure(
						TickError{ errKind, engine::events::EventError::HandlerFault, clock.domain,
								   static_cast<uint32_t>( faultStatus ) } );
				}
				++signalCursor_.seen;
			}
		}

		// 2. Resume any timed coroutines whose exact nanosecond deadline has been reached
		const ScriptExecResult coroRes = runtime_->resumeDueCoroutines( clock.simTimeNs, &activeHost );
		if ( coroRes.status != RuntimeStatus::Ok && coroRes.status != RuntimeStatus::SuspendedWait &&
			 coroRes.status != RuntimeStatus::SuspendedYield ) {
			const TickErrorKind errKind = ( coroRes.status == RuntimeStatus::InstructionBudgetExceeded )
											  ? TickErrorKind::BudgetExceeded
											  : TickErrorKind::DomainFault;
			return engine::fx::Result<TickOutcome, TickError>::failure(
				TickError{ errKind, engine::events::EventError::HandlerFault, clock.domain,
						   static_cast<uint32_t>( coroRes.status ) } );
		}

		// 3. Sleep completely when idle; otherwise wake at exact earliest coroutine deadline!
		const engine::events::SimTimeNs nextDeadline = runtime_->earliestCoroutineDeadlineNs();
		if ( nextDeadline != kNeverNs ) {
			return engine::fx::Result<TickOutcome, TickError>::success( TickOutcome::wakeAt( nextDeadline ) );
		}
		return engine::fx::Result<TickOutcome, TickError>::success( TickOutcome::sleepUntilEvent() );
	}

public:
	explicit OrraScriptSystem( OrraScriptRuntime& runtime, ScriptHostBridge host = {} ) noexcept
		: runtime_( &runtime ), host_( host ) {}

	void setHostBridge( ScriptHostBridge host ) noexcept { host_ = host; }
	void setIgnoreSelfDomainEvents( bool ignore ) noexcept { ignoreSelfDomainEvents_ = ignore; }
	void setEventFaultPolicy( EventFaultPolicy policy ) noexcept { faultPolicy_ = policy; }
	[[nodiscard]] EventFaultPolicy eventFaultPolicy() const noexcept { return faultPolicy_; }

	bool bindEventHandler( std::string_view eventName, std::string_view fnName, bool spawnAsCoroutine = false ) {
		if ( !runtime_ || !runtime_->hasModule() ) {
			return false;
		}
		const auto fnOpt = runtime_->findFunction( fnName );
		if ( !fnOpt.has_value() ) {
			return false;
		}
		const CompiledFunctionInfo& fn = runtime_->module().functions[*fnOpt];
		if ( !isSupportedEventSignature( fn ) ) {
			return false;
		}
		EventHandlerBinding b{};
		b.eventHash = ScriptSignalEvent::hashName( eventName );
		b.eventName = std::string( eventName );
		b.fnName = std::string( fnName );
		b.fnIndex = *fnOpt;
		b.paramCount = fn.paramCount;
		b.paramTypes = fn.paramTypes;
		b.spawnAsCoroutine = spawnAsCoroutine;
		bindings_.push_back( std::move( b ) );
		return true;
	}

	// Atomic hot-reload: validates ALL bound event handler names & parameter signatures against
	// the candidate module BEFORE touching runtime_. If ANY binding is missing or incompatible,
	// rejects atomically leaving the prior active module, live globals, coroutines, and handler
	// bindings 100% untouched.
	[[nodiscard]] HotReloadSummary hotReloadModule( CompiledScriptModule nextMod,
													const ScriptHostBridge* host = nullptr ) {
		HotReloadSummary sum{};
		if ( !runtime_ ) {
			sum.ok = false;
			sum.rolledBack = false;
			sum.failureStatus = RuntimeStatus::NoModuleLoaded;
			return sum;
		}
		auto validBindings = validateBindingsAgainst( nextMod );
		if ( !validBindings ) {
			sum.ok = false;
			sum.rolledBack = runtime_->hasModule();
			sum.failureStatus = validBindings.error().status;
			sum.runtimeError = validBindings.error();
			lastError_ = sum.runtimeError;
			return sum;
		}
		const ScriptHostBridge* effectiveHost = ( host != nullptr ) ? host : &host_;
		sum = runtime_->hotReloadModule( std::move( nextMod ), effectiveHost );
		if ( !sum.ok ) {
			lastError_ = sum.runtimeError;
			return sum;
		}
		const std::vector<uint32_t>& resolved = validBindings.value();
		for ( size_t i = 0u; i < bindings_.size() && i < resolved.size(); ++i ) {
			bindings_[i].fnIndex = resolved[i];
		}
		bindingsValid_ = true;
		return sum;
	}

	[[nodiscard]] HotReloadSummary hotReloadFromSource( const OrraScriptCompiler& compiler,
														std::string_view source,
														std::string_view fileName = "<script>",
														const ScriptHostBridge* host = nullptr ) {
		ScriptCompileResult compiled = compiler.compile( source, fileName );
		if ( !compiled.ok ) {
			HotReloadSummary sum{};
			sum.ok = false;
			sum.rolledBack = runtime_ && runtime_->hasModule();
			sum.failureStatus = RuntimeStatus::InvalidBytecode;
			sum.compileDiagnostics = std::move( compiled.diagnostics );
			return sum;
		}
		return hotReloadModule( std::move( compiled.module ), host );
	}

	// Deferred typed Effect for atomic system hot-reload (captures compiler & host by value).
	[[nodiscard]] auto hotReloadEffect( const OrraScriptCompiler& compiler,
										std::string source,
										std::string fileName = "<script>",
										const ScriptHostBridge* host = nullptr ) {
		std::optional<ScriptHostBridge> hostCopy = host ? std::optional<ScriptHostBridge>( *host ) : std::nullopt;
		return engine::fx::defer<HotReloadSummary, HotReloadError, engine::fx::Unit>(
			[this, compilerCopy = compiler, src = std::move( source ), file = std::move( fileName ),
			 hostCopy = std::move( hostCopy )](
				const engine::fx::Unit& ) -> engine::fx::Result<HotReloadSummary, HotReloadError> {
				const ScriptHostBridge* hostPtr = hostCopy ? &( *hostCopy ) : nullptr;
				HotReloadSummary sum = this->hotReloadFromSource( compilerCopy, src, file, hostPtr );
				if ( !sum.ok ) {
					return engine::fx::Result<HotReloadSummary, HotReloadError>::failure( HotReloadError{
						sum.rolledBack,
						sum.failureStatus,
						std::move( sum.runtimeError ),
						std::move( sum.compileDiagnostics ),
					} );
				}
				return engine::fx::Result<HotReloadSummary, HotReloadError>::success( std::move( sum ) );
			} );
	}

	// Atomically validates and refreshes cached function indices against runtime_'s loaded module.
	// Returns false (without partially corrupting bindings_ and blocking stale dispatch) if ANY
	// bound handler disappeared or changed parameter signature.
	[[nodiscard]] bool rebindAfterHotReload() {
		if ( !runtime_ || !runtime_->hasModule() ) {
			bindingsValid_ = bindings_.empty();
			return bindingsValid_;
		}
		auto validBindings = validateBindingsAgainst( runtime_->module() );
		if ( !validBindings ) {
			lastError_ = validBindings.error();
			bindingsValid_ = false;
			return false;
		}
		const std::vector<uint32_t>& resolved = validBindings.value();
		for ( size_t i = 0u; i < bindings_.size() && i < resolved.size(); ++i ) {
			bindings_[i].fnIndex = resolved[i];
		}
		bindingsValid_ = true;
		return true;
	}

	void registerOn( engine::tick::SystemScheduler& scheduler, engine::events::EventBus& bus,
					 engine::tick::DomainConfig cfg ) {
		const std::string_view resolvedName = cfg.name.empty() ? std::string_view( "OrraScript" ) : cfg.name;
		cfg.id = scheduler.resolveApplicationDomain( resolvedName, cfg.id );
		cfg.name = resolvedName;
		cfg.mode = engine::tick::TickMode::EventDriven;
		cfg.rate = engine::tick::TickRate::eventDriven();
		cfg.startAsleep = true;
		bus.registerEvent<ScriptSignalEvent>();
		signalCursor_ = bus.subscribe<ScriptSignalEvent>();
		scheduler.registerEffectDomain(
			cfg, engine::fx::defer<engine::tick::TickOutcome, engine::tick::TickError, engine::tick::TickEnv>(
					 [this]( const engine::tick::TickEnv& env ) noexcept { return this->stepTick( env ); } ) );
		scheduler.wakeOnEvent<ScriptSignalEvent>( cfg.id );
	}

	[[nodiscard]] const engine::events::EventCursor<ScriptSignalEvent>& signalCursor() const noexcept {
		return signalCursor_;
	}
	[[nodiscard]] size_t pendingEventCount( const engine::events::EventBus& bus ) const noexcept {
		auto peeked = bus.tryPeek<ScriptSignalEvent>( signalCursor_ );
		return peeked ? peeked.value().size() : 0u;
	}
	[[nodiscard]] uint64_t ticksExecuted() const noexcept { return ticksExecuted_; }
	[[nodiscard]] uint64_t eventsHandled() const noexcept { return eventsHandled_; }
	[[nodiscard]] uint64_t quarantinedEventCount() const noexcept { return quarantinedEvents_; }
	[[nodiscard]] const FaultedSignalRecord& lastFaultedSignal() const noexcept { return lastFaultedSignal_; }
	[[nodiscard]] bool bindingsValid() const noexcept { return bindingsValid_; }
	[[nodiscard]] const ScriptRuntimeError& lastError() const noexcept { return lastError_; }
};

} // namespace engine::scripting

#endif // ORRA_ENGINE_SCRIPTING_ORRA_SCRIPT_COMPILER_HPP_INCLUDED
