#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <queue>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine::graph::frontier {

// ============================================================================
// OrraMetal Frontier Language-Agnostic NodeGraph IR, Dual Native Backends
// (C++20 & Metal 3.1 MSL), Zero-Overhead Live Debugger & Semantic IR Diff
//
// Strictly opt-in, zero VM overhead, zero arbitrary hard caps:
//   1. Typed GraphIr (Float, Float2, Float3, Float4, Int, Bool) + Nested
//      Subgraphs + Mandatory Recursive OSL ShaderNodeScript Rejection
//   2. Compiler Pipeline: Subgraph Flattening, Kahn Topological Sort & Cycle
//      Detection, Iterative Constant Folding, and Dead-Code Elimination (DCE)
//   3. Dual Native Backends:
//        - emitNativeCpp(): clean branch-minimal native C++20 functions
//        - emitNativeMetal(): native Metal 3.1 surface helper + [[kernel]]
//          compute shader ready for live MTLDevice newLibraryWithSource:
//   4. GraphDebugSession: 0 B / 0 ns when detached; conditional node/wire
//      breakpoints, single-step execution, and lock-free SPSC ring-buffered
//      wire-value snapshots when attached
//   5. Semantic IR Graph Diff & Migration: layout-independent structural diff
//      (ignoring X/Y canvas positions) + studio binding migration
// ============================================================================

inline constexpr uint32_t kInvalidIrId = std::numeric_limits<uint32_t>::max();

enum class GraphError : uint8_t {
	None = 0,
	ForbiddenOslScriptNode = 1,
	CycleDetected = 2,
	SubgraphDepthExceeded = 3,
	InvalidNodeId = 4,
	InvalidSubgraphRef = 5,
	DuplicateNodeId = 6,
	TypeMismatch = 7,
	MissingInputPort = 8,
	InvalidPortIndex = 9,
	EmptyGraph = 10,
	BudgetExceeded = 11,
	CodegenLimitExceeded = 12,
	DebuggerNotAttached = 13,
	InvalidSlotIndex = 14,
};

[[nodiscard]] constexpr std::string_view graphErrorName( GraphError e ) noexcept {
	switch ( e ) {
		case GraphError::None:
			return "None";
		case GraphError::ForbiddenOslScriptNode:
			return "ForbiddenOslScriptNode";
		case GraphError::CycleDetected:
			return "CycleDetected";
		case GraphError::SubgraphDepthExceeded:
			return "SubgraphDepthExceeded";
		case GraphError::InvalidNodeId:
			return "InvalidNodeId";
		case GraphError::InvalidSubgraphRef:
			return "InvalidSubgraphRef";
		case GraphError::DuplicateNodeId:
			return "DuplicateNodeId";
		case GraphError::TypeMismatch:
			return "TypeMismatch";
		case GraphError::MissingInputPort:
			return "MissingInputPort";
		case GraphError::InvalidPortIndex:
			return "InvalidPortIndex";
		case GraphError::EmptyGraph:
			return "EmptyGraph";
		case GraphError::BudgetExceeded:
			return "BudgetExceeded";
		case GraphError::CodegenLimitExceeded:
			return "CodegenLimitExceeded";
		case GraphError::DebuggerNotAttached:
			return "DebuggerNotAttached";
		case GraphError::InvalidSlotIndex:
			return "InvalidSlotIndex";
	}
	return "Unknown";
}

struct GraphDiagnostic {
	GraphError code = GraphError::None;
	uint32_t nodeId = kInvalidIrId;
	std::string detail{};
};

template <class T> using GraphResult = engine::fx::Result<T, GraphDiagnostic>;

template <class T> [[nodiscard]] inline GraphResult<T> graphOk( T value ) {
	return GraphResult<T>::success( std::move( value ) );
}

template <class T>
[[nodiscard]] inline GraphResult<T> graphErr( GraphError code, std::string detail,
											  uint32_t nodeId = kInvalidIrId ) {
	return GraphResult<T>::failure( GraphDiagnostic{ code, nodeId, std::move( detail ) } );
}

// ============================================================================
// Strict Mirrored Config Schema (Zero Arbitrary Hard Caps)
// ============================================================================

struct NodeGraphDebuggerAndGpuBackendConfig {
	struct IrConfig {
		uint32_t maxNodes = 2048u;
		uint32_t maxEdges = 4096u;
		uint32_t maxInputs = 64u;
		uint32_t maxOutputs = 64u;
		uint32_t maxSubgraphDepth = 16u;
		uint32_t maxOptimizationPasses = 8u;
		bool enableDce = true;
		bool enableConstantFolding = true;
		bool rejectOslScriptNodes = true;
	} ir{};

	struct CodegenConfig {
		uint32_t metalLanguageVersionMajor = 3u;
		uint32_t metalLanguageVersionMinor = 1u;
		bool emitDebugComments = false;
		uint32_t threadgroupWidth = 64u;
		size_t maxEmittedSourceBytes = 262144u;
	} codegen{};

	struct DebuggerConfig {
		uint32_t traceRingCapacity = 1024u;
		uint32_t maxBreakpoints = 64u;
		uint32_t maxStepBudget = 4096u;
	} debugger{};

	struct DiffConfig {
		bool ignoreVisualLayout = true;
		uint32_t maxDiffEntries = 4096u;
	} diff{};

	[[nodiscard]] static engine::core::ConfigResult<NodeGraphDebuggerAndGpuBackendConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		NodeGraphDebuggerAndGpuBackendConfig c{};

		r.requireObject( "ir", [&]( engine::core::ConfigReader& ir ) {
			c.ir.maxNodes = ir.requireUintAtLeast( "max_nodes", 1u );
			c.ir.maxEdges = ir.requireUintAtLeast( "max_edges", 1u );
			c.ir.maxInputs = ir.requireUintAtLeast( "max_inputs", 1u );
			c.ir.maxOutputs = ir.requireUintAtLeast( "max_outputs", 1u );
			c.ir.maxSubgraphDepth = ir.requireUintAtLeast( "max_subgraph_depth", 1u );
			c.ir.maxOptimizationPasses = ir.requireUintAtLeast( "max_optimization_passes", 1u );
			c.ir.enableDce = ir.requireBool( "enable_dce" );
			c.ir.enableConstantFolding = ir.requireBool( "enable_constant_folding" );
			c.ir.rejectOslScriptNodes = ir.requireBool( "reject_osl_script_nodes" );
			if ( ir.ok() && !c.ir.rejectOslScriptNodes ) {
				ir.fail( engine::core::ConfigErrorCode::RangeViolation, "reject_osl_script_nodes",
						 "strict OSL ShaderNodeScript rejection is mandatory for native Metal pipelines" );
			}
		} );

		r.requireObject( "codegen", [&]( engine::core::ConfigReader& cg ) {
			c.codegen.metalLanguageVersionMajor = cg.requireUint( "metal_language_version_major", 3u, 4u );
			c.codegen.metalLanguageVersionMinor = cg.requireUint( "metal_language_version_minor", 0u, 9u );
			c.codegen.emitDebugComments = cg.requireBool( "emit_debug_comments" );
			c.codegen.threadgroupWidth = cg.requireUintAtLeast( "threadgroup_width", 1u );
			c.codegen.maxEmittedSourceBytes = cg.requireSizeAtLeast( "max_emitted_source_bytes", 1024u );
		} );

		r.requireObject( "debugger", [&]( engine::core::ConfigReader& dbg ) {
			c.debugger.traceRingCapacity = dbg.requirePowerOfTwoUint( "trace_ring_capacity", 2u );
			c.debugger.maxBreakpoints = dbg.requireUintAtLeast( "max_breakpoints", 1u );
			c.debugger.maxStepBudget = dbg.requireUintAtLeast( "max_step_budget", 1u );
		} );

		r.requireObject( "diff", [&]( engine::core::ConfigReader& df ) {
			c.diff.ignoreVisualLayout = df.requireBool( "ignore_visual_layout" );
			c.diff.maxDiffEntries = df.requireUintAtLeast( "max_diff_entries", 1u );
		} );

		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<NodeGraphDebuggerAndGpuBackendConfig>( std::move( st ).error() );
		return engine::core::configOk<NodeGraphDebuggerAndGpuBackendConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const NodeGraphDebuggerAndGpuBackendConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<NodeGraphDebuggerAndGpuBackendConfig>(
			"Graph/Frontier/NodeGraphDebuggerAndGpuBackend" );
	}
};

// ============================================================================
// 1. Unified Language-Agnostic GraphIr (Typed Ports, Values, Nodes, Subgraphs)
// ============================================================================

enum class PortType : uint8_t {
	Float = 0,
	Float2 = 1,
	Float3 = 2,
	Float4 = 3,
	Int = 4,
	Bool = 5,
};

[[nodiscard]] constexpr bool isFloatPortType( PortType t ) noexcept {
	return t == PortType::Float || t == PortType::Float2 || t == PortType::Float3 || t == PortType::Float4;
}

[[nodiscard]] constexpr uint32_t portComponentCount( PortType t ) noexcept {
	switch ( t ) {
		case PortType::Float:
			return 1u;
		case PortType::Float2:
			return 2u;
		case PortType::Float3:
			return 3u;
		case PortType::Float4:
			return 4u;
		case PortType::Int:
			return 1u;
		case PortType::Bool:
			return 1u;
	}
	return 1u;
}

// Exact Metal 3.1 buffer ABI size & alignment for host<->GPU struct packing.
[[nodiscard]] constexpr size_t metalPortAlign( PortType t ) noexcept {
	switch ( t ) {
		case PortType::Float:
		case PortType::Int:
		case PortType::Bool:
			return 4u;
		case PortType::Float2:
			return 8u;
		case PortType::Float3:
		case PortType::Float4:
			return 16u;
	}
	return 4u;
}

[[nodiscard]] constexpr size_t metalPortSize( PortType t ) noexcept {
	switch ( t ) {
		case PortType::Float:
		case PortType::Int:
		case PortType::Bool:
			return 4u;
		case PortType::Float2:
			return 8u;
		case PortType::Float3:
		case PortType::Float4:
			return 16u;
	}
	return 4u;
}

struct IrValue {
	PortType type = PortType::Float;
	uint8_t pad[3]{ 0u, 0u, 0u };
	float f[4]{ 0.0f, 0.0f, 0.0f, 0.0f };
	int32_t i = 0;
	uint32_t b = 0u; // 0 = false, 1 = true (trivially copyable POD)

	[[nodiscard]] static constexpr IrValue makeFloat( float x ) noexcept {
		return IrValue{ PortType::Float, {}, { x, 0.0f, 0.0f, 0.0f }, 0, 0u };
	}
	[[nodiscard]] static constexpr IrValue makeFloat2( float x, float y ) noexcept {
		return IrValue{ PortType::Float2, {}, { x, y, 0.0f, 0.0f }, 0, 0u };
	}
	[[nodiscard]] static constexpr IrValue makeFloat3( float x, float y, float z ) noexcept {
		return IrValue{ PortType::Float3, {}, { x, y, z, 0.0f }, 0, 0u };
	}
	[[nodiscard]] static constexpr IrValue makeFloat4( float x, float y, float z, float w ) noexcept {
		return IrValue{ PortType::Float4, {}, { x, y, z, w }, 0, 0u };
	}
	[[nodiscard]] static constexpr IrValue makeInt( int32_t v ) noexcept {
		return IrValue{ PortType::Int, {}, { 0.0f, 0.0f, 0.0f, 0.0f }, v, 0u };
	}
	[[nodiscard]] static constexpr IrValue makeBool( bool v ) noexcept {
		return IrValue{ PortType::Bool, {}, { 0.0f, 0.0f, 0.0f, 0.0f }, 0, v ? 1u : 0u };
	}

	[[nodiscard]] bool bitExactEquals( const IrValue& rhs ) const noexcept {
		if ( type != rhs.type )
			return false;
		if ( type == PortType::Int )
			return i == rhs.i;
		if ( type == PortType::Bool )
			return ( b != 0u ) == ( rhs.b != 0u );
		const uint32_t n = portComponentCount( type );
		for ( uint32_t k = 0u; k < n; ++k ) {
			uint32_t aBits = 0u, bBits = 0u;
			std::memcpy( &aBits, &f[k], 4u );
			std::memcpy( &bBits, &rhs.f[k], 4u );
			if ( aBits != bBits )
				return false;
		}
		return true;
	}

	[[nodiscard]] float scalarForBreakpoint() const noexcept {
		if ( type == PortType::Int )
			return float( i );
		if ( type == PortType::Bool )
			return b != 0u ? 1.0f : 0.0f;
		return f[0];
	}
};
static_assert( sizeof( IrValue ) == 28u );
static_assert( std::is_trivially_copyable_v<IrValue> );

enum class IrOp : uint8_t {
	Input = 0,
	Output = 1,
	Constant = 2,
	Add = 3,
	Sub = 4,
	Mul = 5,
	Div = 6,
	Fma = 7, // a * b + c
	Neg = 8,
	Abs = 9,
	Min = 10,
	Max = 11,
	Clamp = 12, // clamp(x, lo, hi)
	Lerp = 13,	// mix(a, b, t) via fma(t, b - a, a)
	Saturate = 14,
	SmoothStep = 15, // smoothstep(edge0, edge1, x)
	Sqrt = 16,
	Sin = 17,
	Cos = 18,
	Pow = 19,
	Exp = 20,
	Log = 21,
	Floor = 22,
	Fract = 23,
	Dot = 24,
	Cross = 25,
	Length = 26,
	Normalize = 27,
	Reflect = 28,
	MakeFloat2 = 29,
	MakeFloat3 = 30,
	MakeFloat4 = 31,
	SwizzleX = 32,
	SwizzleY = 33,
	SwizzleZ = 34,
	SwizzleW = 35,
	Less = 36,
	LessEq = 37,
	Greater = 38,
	GreaterEq = 39,
	Equal = 40,
	And = 41,
	Or = 42,
	Not = 43,
	Select = 44, // cond ? trueVal : falseVal
	SubgraphCall = 45,
	ShaderNodeScript = 46, // STRICTLY FORBIDDEN at any nesting depth (OSL/script rejection)
};

[[nodiscard]] constexpr uint32_t expectedInputArity( IrOp op ) noexcept {
	switch ( op ) {
		case IrOp::Input:
		case IrOp::Constant:
		case IrOp::ShaderNodeScript:
		case IrOp::SubgraphCall:
			return 0u; // SubgraphCall arity determined by target subgraph inputs
		case IrOp::Output:
		case IrOp::Neg:
		case IrOp::Abs:
		case IrOp::Saturate:
		case IrOp::Sqrt:
		case IrOp::Sin:
		case IrOp::Cos:
		case IrOp::Exp:
		case IrOp::Log:
		case IrOp::Floor:
		case IrOp::Fract:
		case IrOp::Length:
		case IrOp::Normalize:
		case IrOp::SwizzleX:
		case IrOp::SwizzleY:
		case IrOp::SwizzleZ:
		case IrOp::SwizzleW:
		case IrOp::Not:
			return 1u;
		case IrOp::Add:
		case IrOp::Sub:
		case IrOp::Mul:
		case IrOp::Div:
		case IrOp::Min:
		case IrOp::Max:
		case IrOp::Pow:
		case IrOp::Dot:
		case IrOp::Cross:
		case IrOp::Reflect:
		case IrOp::MakeFloat2:
		case IrOp::Less:
		case IrOp::LessEq:
		case IrOp::Greater:
		case IrOp::GreaterEq:
		case IrOp::Equal:
		case IrOp::And:
		case IrOp::Or:
			return 2u;
		case IrOp::Fma:
		case IrOp::Clamp:
		case IrOp::Lerp:
		case IrOp::SmoothStep:
		case IrOp::MakeFloat3:
		case IrOp::Select:
			return 3u;
		case IrOp::MakeFloat4:
			return 4u;
	}
	return 0u;
}

struct IrNode {
	uint32_t id = 0u;
	IrOp op = IrOp::Constant;
	PortType outType = PortType::Float;
	uint16_t slotIndex = 0u; // For Input/Output nodes
	uint32_t subgraphIndex = kInvalidIrId;
	IrValue constValue{};

	// Optional DCC / Blender class tag (used to catch imported "ShaderNodeScript" / OSL nodes).
	std::string nodeTypeTag{};
	std::string label{};

	// Purely visual studio layout metadata — ignored by semantic diff and native codegen.
	float canvasX = 0.0f;
	float canvasY = 0.0f;
	uint32_t visualGroupId = 0u;
};

struct IrEdge {
	uint32_t srcNodeId = 0u;
	uint16_t srcPort = 0u;
	uint32_t dstNodeId = 0u;
	uint16_t dstPort = 0u;
};

struct GraphIr {
	std::string name = "graph";
	std::vector<IrNode> nodes{};
	std::vector<IrEdge> edges{};
	std::vector<GraphIr> subgraphs{};

	uint32_t addNode( IrNode node ) {
		const uint32_t id = node.id;
		nodes.push_back( std::move( node ) );
		return id;
	}

	uint32_t addInput( uint32_t id, uint16_t slot, PortType type, std::string label = {}, float x = 0.0f,
					   float y = 0.0f ) {
		IrNode n{};
		n.id = id;
		n.op = IrOp::Input;
		n.outType = type;
		n.slotIndex = slot;
		n.label = std::move( label );
		n.canvasX = x;
		n.canvasY = y;
		return addNode( std::move( n ) );
	}

	uint32_t addOutput( uint32_t id, uint16_t slot, PortType type, std::string label = {}, float x = 0.0f,
						float y = 0.0f ) {
		IrNode n{};
		n.id = id;
		n.op = IrOp::Output;
		n.outType = type;
		n.slotIndex = slot;
		n.label = std::move( label );
		n.canvasX = x;
		n.canvasY = y;
		return addNode( std::move( n ) );
	}

	uint32_t addConstant( uint32_t id, IrValue value, std::string label = {}, float x = 0.0f, float y = 0.0f ) {
		IrNode n{};
		n.id = id;
		n.op = IrOp::Constant;
		n.outType = value.type;
		n.constValue = value;
		n.label = std::move( label );
		n.canvasX = x;
		n.canvasY = y;
		return addNode( std::move( n ) );
	}

	uint32_t addOp( uint32_t id, IrOp op, PortType outType, std::string label = {}, float x = 0.0f,
					float y = 0.0f ) {
		IrNode n{};
		n.id = id;
		n.op = op;
		n.outType = outType;
		n.label = std::move( label );
		n.canvasX = x;
		n.canvasY = y;
		return addNode( std::move( n ) );
	}

	uint32_t addSubgraph( GraphIr sub ) {
		const uint32_t idx = uint32_t( subgraphs.size() );
		subgraphs.push_back( std::move( sub ) );
		return idx;
	}

	uint32_t addSubgraphCall( uint32_t id, uint32_t subIdx, PortType outType, std::string label = {},
							  float x = 0.0f, float y = 0.0f ) {
		IrNode n{};
		n.id = id;
		n.op = IrOp::SubgraphCall;
		n.outType = outType;
		n.subgraphIndex = subIdx;
		n.label = std::move( label );
		n.canvasX = x;
		n.canvasY = y;
		return addNode( std::move( n ) );
	}

	void connect( uint32_t srcNodeId, uint32_t dstNodeId, uint16_t dstPort, uint16_t srcPort = 0u ) {
		edges.push_back( IrEdge{ srcNodeId, srcPort, dstNodeId, dstPort } );
	}

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		size_t bytes = sizeof( *this ) + name.capacity() + nodes.capacity() * sizeof( IrNode ) +
					   edges.capacity() * sizeof( IrEdge ) + subgraphs.capacity() * sizeof( GraphIr );
		for ( const IrNode& n : nodes )
			bytes += n.nodeTypeTag.capacity() + n.label.capacity();
		for ( const GraphIr& s : subgraphs )
			bytes += s.memoryFootprintBytes();
		return bytes;
	}
};

// ============================================================================
// 2. Live Visual Debugger (0 B / 0 ns Detached, Lock-Free SPSC Ring Attached)
// ============================================================================

enum class BreakpointCondition : uint8_t {
	Always = 0,
	Greater = 1,
	Less = 2,
	Equal = 3,
	NotEqual = 4,
	NaNOrInf = 5,
};

struct GraphBreakpoint {
	uint32_t id = 0u;
	uint32_t targetNodeId = kInvalidIrId;
	uint32_t targetSrcNodeId = kInvalidIrId; // Optional wire-specific breakpoint (src -> dst:port)
	uint16_t targetDstPort = 0u;
	bool isWireBreakpoint = false;
	BreakpointCondition condition = BreakpointCondition::Always;
	float threshold = 0.0f;
	bool enabled = true;
};

struct WireSnapshot {
	uint64_t evalSequence = 0u;
	uint32_t nodeId = 0u;
	uint32_t stepIndex = 0u;
	uint32_t triggeredBreakpointId = kInvalidIrId;
	IrValue value{};
	bool hitBreakpoint = false;
};
static_assert( std::is_trivially_copyable_v<WireSnapshot> );

class GraphDebugSession {
	NodeGraphDebuggerAndGpuBackendConfig::DebuggerConfig cfg_{};
	bool attached_ = false;
	uint32_t nextBreakpointId_ = 1u;
	uint64_t evalSeq_ = 0u;

	std::vector<GraphBreakpoint> breakpoints_{};
	std::vector<WireSnapshot> traceRing_{};
	uint64_t ringMask_ = 0u;
	alignas( 64 ) std::atomic<uint64_t> writeHead_{ 0u };
	alignas( 64 ) std::atomic<uint64_t> readTail_{ 0u };
	std::atomic<uint64_t> droppedSnapshots_{ 0u };

public:
	GraphDebugSession() noexcept = default;

	// Detached by default: 0 bytes heap allocated!
	[[nodiscard]] bool isAttached() const noexcept { return attached_; }

	bool attach( const NodeGraphDebuggerAndGpuBackendConfig::DebuggerConfig& cfg ) {
		detach();
		const uint32_t cap = cfg.traceRingCapacity;
		if ( cap < 2u || ( cap & ( cap - 1u ) ) != 0u )
			return false;
		cfg_ = cfg;
		traceRing_.assign( cap, WireSnapshot{} );
		ringMask_ = uint64_t( cap ) - 1ull;
		breakpoints_.clear();
		breakpoints_.reserve( cfg.maxBreakpoints );
		writeHead_.store( 0u, std::memory_order_relaxed );
		readTail_.store( 0u, std::memory_order_relaxed );
		droppedSnapshots_.store( 0u, std::memory_order_relaxed );
		evalSeq_ = 0u;
		attached_ = true;
		return true;
	}

	void detach() noexcept {
		attached_ = false;
		std::vector<GraphBreakpoint>().swap( breakpoints_ );
		std::vector<WireSnapshot>().swap( traceRing_ );
		ringMask_ = 0u;
		writeHead_.store( 0u, std::memory_order_relaxed );
		readTail_.store( 0u, std::memory_order_relaxed );
		droppedSnapshots_.store( 0u, std::memory_order_relaxed );
	}

	[[nodiscard]] GraphResult<uint32_t>
	addNodeBreakpoint( uint32_t nodeId, BreakpointCondition cond = BreakpointCondition::Always,
					   float threshold = 0.0f ) {
		if ( !attached_ )
			return graphErr<uint32_t>( GraphError::DebuggerNotAttached, "debugger session is detached" );
		if ( breakpoints_.size() >= cfg_.maxBreakpoints )
			return graphErr<uint32_t>( GraphError::BudgetExceeded, "max_breakpoints reached" );
		const uint32_t id = nextBreakpointId_++;
		breakpoints_.push_back( GraphBreakpoint{ id, nodeId, kInvalidIrId, 0u, false, cond, threshold, true } );
		return graphOk<uint32_t>( id );
	}

	[[nodiscard]] GraphResult<uint32_t>
	addWireBreakpoint( uint32_t srcNodeId, uint32_t dstNodeId, uint16_t dstPort,
					   BreakpointCondition cond = BreakpointCondition::Always, float threshold = 0.0f ) {
		if ( !attached_ )
			return graphErr<uint32_t>( GraphError::DebuggerNotAttached, "debugger session is detached" );
		if ( breakpoints_.size() >= cfg_.maxBreakpoints )
			return graphErr<uint32_t>( GraphError::BudgetExceeded, "max_breakpoints reached" );
		const uint32_t id = nextBreakpointId_++;
		breakpoints_.push_back(
			GraphBreakpoint{ id, dstNodeId, srcNodeId, dstPort, true, cond, threshold, true } );
		return graphOk<uint32_t>( id );
	}

	void clearBreakpoints() noexcept { breakpoints_.clear(); }

	[[nodiscard]] static bool testCondition( BreakpointCondition cond, const IrValue& val,
											 float threshold ) noexcept {
		const float s = val.scalarForBreakpoint();
		switch ( cond ) {
			case BreakpointCondition::Always:
				return true;
			case BreakpointCondition::Greater:
				return s > threshold;
			case BreakpointCondition::Less:
				return s < threshold;
			case BreakpointCondition::Equal:
				return std::fabs( s - threshold ) <= 1e-6f;
			case BreakpointCondition::NotEqual:
				return std::fabs( s - threshold ) > 1e-6f;
			case BreakpointCondition::NaNOrInf: {
				if ( isFloatPortType( val.type ) ) {
					const uint32_t n = portComponentCount( val.type );
					for ( uint32_t k = 0u; k < n; ++k ) {
						if ( !std::isfinite( val.f[k] ) )
							return true;
					}
				}
				return false;
			}
		}
		return false;
	}

	[[nodiscard]] uint32_t checkNodeBreakpoints( uint32_t nodeId, const IrValue& val ) const noexcept {
		if ( !attached_ )
			return kInvalidIrId;
		for ( const GraphBreakpoint& bp : breakpoints_ ) {
			if ( !bp.enabled || bp.isWireBreakpoint || bp.targetNodeId != nodeId )
				continue;
			if ( testCondition( bp.condition, val, bp.threshold ) )
				return bp.id;
		}
		return kInvalidIrId;
	}

	[[nodiscard]] uint32_t checkWireBreakpoints( uint32_t srcNodeId, uint32_t dstNodeId, uint16_t dstPort,
												 const IrValue& val ) const noexcept {
		if ( !attached_ )
			return kInvalidIrId;
		for ( const GraphBreakpoint& bp : breakpoints_ ) {
			if ( !bp.enabled || !bp.isWireBreakpoint )
				continue;
			if ( bp.targetSrcNodeId == srcNodeId && bp.targetNodeId == dstNodeId &&
				 bp.targetDstPort == dstPort && testCondition( bp.condition, val, bp.threshold ) ) {
				return bp.id;
			}
		}
		return kInvalidIrId;
	}

	uint64_t nextEvalSequence() noexcept { return ++evalSeq_; }

	// Lock-free SPSC ring push (0 heap allocs).
	void pushSnapshot( const WireSnapshot& snap ) noexcept {
		if ( !attached_ || traceRing_.empty() )
			return;
		const uint64_t w = writeHead_.load( std::memory_order_relaxed );
		const uint64_t r = readTail_.load( std::memory_order_acquire );
		if ( ( w - r ) >= traceRing_.size() ) {
			droppedSnapshots_.fetch_add( 1u, std::memory_order_relaxed );
			return;
		}
		traceRing_[w & ringMask_] = snap;
		writeHead_.store( w + 1u, std::memory_order_release );
	}

	// Lock-free SPSC ring pop for UI / live inspector thread.
	[[nodiscard]] bool tryPopSnapshot( WireSnapshot& out ) noexcept {
		if ( !attached_ || traceRing_.empty() )
			return false;
		const uint64_t r = readTail_.load( std::memory_order_relaxed );
		const uint64_t w = writeHead_.load( std::memory_order_acquire );
		if ( r == w )
			return false;
		out = traceRing_[r & ringMask_];
		readTail_.store( r + 1u, std::memory_order_release );
		return true;
	}

	[[nodiscard]] uint64_t pendingSnapshots() const noexcept {
		if ( !attached_ )
			return 0u;
		return writeHead_.load( std::memory_order_acquire ) - readTail_.load( std::memory_order_acquire );
	}

	[[nodiscard]] uint64_t droppedSnapshots() const noexcept {
		return droppedSnapshots_.load( std::memory_order_relaxed );
	}

	[[nodiscard]] uint32_t maxStepBudget() const noexcept { return cfg_.maxStepBudget; }

	// Exact heap bytes owned (STRICTLY 0 when detached!).
	[[nodiscard]] size_t allocatedBytes() const noexcept {
		return breakpoints_.capacity() * sizeof( GraphBreakpoint ) +
			   traceRing_.capacity() * sizeof( WireSnapshot );
	}
};

// ============================================================================
// 3. Exact IEEE-754 Evaluation Helper (Shared by Constant Folder & CPU Eval)
// ============================================================================

namespace detail {

[[nodiscard]] inline bool isForbiddenOslTag( std::string_view tag ) noexcept {
	if ( tag.empty() )
		return false;
	std::string lower;
	lower.reserve( tag.size() );
	for ( char ch : tag )
		lower.push_back( static_cast<char>( std::tolower( static_cast<unsigned char>( ch ) ) ) );
	return lower.find( "shadernodescript" ) != std::string::npos || lower == "osl" ||
		   lower.find( "osl_script" ) != std::string::npos || lower.find( "oslscript" ) != std::string::npos;
}

[[nodiscard]] inline std::string formatExactFloat( float v ) {
	if ( !std::isfinite( v ) )
		return "0.0f";
	char buf[48];
	std::snprintf( buf, sizeof( buf ), "%.9g", double( v ) );
	std::string s( buf );
	if ( s.find( '.' ) == std::string::npos && s.find( 'e' ) == std::string::npos &&
		 s.find( 'E' ) == std::string::npos ) {
		s += ".0";
	}
	s += 'f';
	return s;
}

[[nodiscard]] inline IrValue evalIrOp( IrOp op, PortType outType, const IrValue* args,
									   uint32_t argCount ) noexcept {
	auto compCount = portComponentCount( outType );
	IrValue r{};
	r.type = outType;

	auto getFloat = []( const IrValue& v, uint32_t k ) noexcept -> float {
		return ( v.type == PortType::Float ) ? v.f[0] : v.f[k];
	};

	switch ( op ) {
		case IrOp::Add:
			if ( outType == PortType::Int ) {
				r.i = args[0].i + args[1].i;
			} else {
				for ( uint32_t k = 0u; k < compCount; ++k )
					r.f[k] = getFloat( args[0], k ) + getFloat( args[1], k );
			}
			return r;
		case IrOp::Sub:
			if ( outType == PortType::Int ) {
				r.i = args[0].i - args[1].i;
			} else {
				for ( uint32_t k = 0u; k < compCount; ++k )
					r.f[k] = getFloat( args[0], k ) - getFloat( args[1], k );
			}
			return r;
		case IrOp::Mul:
			if ( outType == PortType::Int ) {
				r.i = args[0].i * args[1].i;
			} else {
				for ( uint32_t k = 0u; k < compCount; ++k )
					r.f[k] = getFloat( args[0], k ) * getFloat( args[1], k );
			}
			return r;
		case IrOp::Div:
			if ( outType == PortType::Int ) {
				r.i = ( args[1].i != 0 ) ? ( args[0].i / args[1].i ) : 0;
			} else {
				for ( uint32_t k = 0u; k < compCount; ++k )
					r.f[k] = getFloat( args[0], k ) / getFloat( args[1], k );
			}
			return r;
		case IrOp::Fma:
			for ( uint32_t k = 0u; k < compCount; ++k )
				r.f[k] = std::fmaf( getFloat( args[0], k ), getFloat( args[1], k ), getFloat( args[2], k ) );
			return r;
		case IrOp::Neg:
			if ( outType == PortType::Int )
				r.i = -args[0].i;
			else {
				for ( uint32_t k = 0u; k < compCount; ++k )
					r.f[k] = -args[0].f[k];
			}
			return r;
		case IrOp::Abs:
			if ( outType == PortType::Int )
				r.i = args[0].i < 0 ? -args[0].i : args[0].i;
			else {
				for ( uint32_t k = 0u; k < compCount; ++k )
					r.f[k] = std::fabs( args[0].f[k] );
			}
			return r;
		case IrOp::Min:
			if ( outType == PortType::Int )
				r.i = std::min( args[0].i, args[1].i );
			else {
				for ( uint32_t k = 0u; k < compCount; ++k )
					r.f[k] = std::fmin( getFloat( args[0], k ), getFloat( args[1], k ) );
			}
			return r;
		case IrOp::Max:
			if ( outType == PortType::Int )
				r.i = std::max( args[0].i, args[1].i );
			else {
				for ( uint32_t k = 0u; k < compCount; ++k )
					r.f[k] = std::fmax( getFloat( args[0], k ), getFloat( args[1], k ) );
			}
			return r;
		case IrOp::Clamp:
			if ( outType == PortType::Int )
				r.i = std::clamp( args[0].i, args[1].i, args[2].i );
			else {
				for ( uint32_t k = 0u; k < compCount; ++k )
					r.f[k] = std::fmin( std::fmax( getFloat( args[0], k ), getFloat( args[1], k ) ),
										getFloat( args[2], k ) );
			}
			return r;
		case IrOp::Lerp:
			for ( uint32_t k = 0u; k < compCount; ++k ) {
				const float a = getFloat( args[0], k );
				const float b = getFloat( args[1], k );
				const float t = getFloat( args[2], k );
				r.f[k] = std::fmaf( t, b - a, a );
			}
			return r;
		case IrOp::Saturate:
			for ( uint32_t k = 0u; k < compCount; ++k )
				r.f[k] = std::fmin( std::fmax( args[0].f[k], 0.0f ), 1.0f );
			return r;
		case IrOp::SmoothStep:
			for ( uint32_t k = 0u; k < compCount; ++k ) {
				const float e0 = getFloat( args[0], k );
				const float e1 = getFloat( args[1], k );
				const float x = getFloat( args[2], k );
				const float t = std::fmin( std::fmax( ( x - e0 ) / ( e1 - e0 ), 0.0f ), 1.0f );
				r.f[k] = t * t * ( 3.0f - 2.0f * t );
			}
			return r;
		case IrOp::Sqrt:
			for ( uint32_t k = 0u; k < compCount; ++k )
				r.f[k] = std::sqrt( args[0].f[k] );
			return r;
		case IrOp::Sin:
			for ( uint32_t k = 0u; k < compCount; ++k )
				r.f[k] = std::sin( args[0].f[k] );
			return r;
		case IrOp::Cos:
			for ( uint32_t k = 0u; k < compCount; ++k )
				r.f[k] = std::cos( args[0].f[k] );
			return r;
		case IrOp::Pow:
			for ( uint32_t k = 0u; k < compCount; ++k )
				r.f[k] = std::pow( getFloat( args[0], k ), getFloat( args[1], k ) );
			return r;
		case IrOp::Exp:
			for ( uint32_t k = 0u; k < compCount; ++k )
				r.f[k] = std::exp( args[0].f[k] );
			return r;
		case IrOp::Log:
			for ( uint32_t k = 0u; k < compCount; ++k )
				r.f[k] = std::log( args[0].f[k] );
			return r;
		case IrOp::Floor:
			for ( uint32_t k = 0u; k < compCount; ++k )
				r.f[k] = std::floor( args[0].f[k] );
			return r;
		case IrOp::Fract:
			for ( uint32_t k = 0u; k < compCount; ++k )
				r.f[k] = args[0].f[k] - std::floor( args[0].f[k] );
			return r;
		case IrOp::Dot: {
			const uint32_t n = portComponentCount( args[0].type );
			float acc = 0.0f;
			if ( n == 1u )
				acc = args[0].f[0] * args[1].f[0];
			else if ( n == 2u )
				acc = std::fmaf( args[0].f[0], args[1].f[0], args[0].f[1] * args[1].f[1] );
			else if ( n == 3u )
				acc = std::fmaf( args[0].f[0], args[1].f[0],
								 std::fmaf( args[0].f[1], args[1].f[1], args[0].f[2] * args[1].f[2] ) );
			else
				acc = std::fmaf(
					args[0].f[0], args[1].f[0],
					std::fmaf( args[0].f[1], args[1].f[1],
							   std::fmaf( args[0].f[2], args[1].f[2], args[0].f[3] * args[1].f[3] ) ) );
			return IrValue::makeFloat( acc );
		}
		case IrOp::Cross: {
			const auto& a = args[0].f;
			const auto& b = args[1].f;
			return IrValue::makeFloat3( std::fmaf( a[1], b[2], -( a[2] * b[1] ) ),
										std::fmaf( a[2], b[0], -( a[0] * b[2] ) ),
										std::fmaf( a[0], b[1], -( a[1] * b[0] ) ) );
		}
		case IrOp::Length: {
			const uint32_t n = portComponentCount( args[0].type );
			float sumSq = 0.0f;
			if ( n == 2u )
				sumSq = std::fmaf( args[0].f[0], args[0].f[0], args[0].f[1] * args[0].f[1] );
			else if ( n == 3u )
				sumSq = std::fmaf( args[0].f[0], args[0].f[0],
								   std::fmaf( args[0].f[1], args[0].f[1], args[0].f[2] * args[0].f[2] ) );
			else if ( n == 4u )
				sumSq = std::fmaf(
					args[0].f[0], args[0].f[0],
					std::fmaf( args[0].f[1], args[0].f[1],
							   std::fmaf( args[0].f[2], args[0].f[2], args[0].f[3] * args[0].f[3] ) ) );
			else
				sumSq = args[0].f[0] * args[0].f[0];
			return IrValue::makeFloat( std::sqrt( sumSq ) );
		}
		case IrOp::Normalize: {
			const uint32_t n = portComponentCount( args[0].type );
			float sumSq = 0.0f;
			for ( uint32_t k = 0u; k < n; ++k )
				sumSq += args[0].f[k] * args[0].f[k];
			const float inv = ( sumSq > 0.0f ) ? ( 1.0f / std::sqrt( sumSq ) ) : 0.0f;
			for ( uint32_t k = 0u; k < n; ++k )
				r.f[k] = args[0].f[k] * inv;
			return r;
		}
		case IrOp::Reflect: {
			const uint32_t n = portComponentCount( args[0].type );
			float d = 0.0f;
			for ( uint32_t k = 0u; k < n; ++k )
				d += args[0].f[k] * args[1].f[k];
			for ( uint32_t k = 0u; k < n; ++k )
				r.f[k] = args[0].f[k] - 2.0f * d * args[1].f[k];
			return r;
		}
		case IrOp::MakeFloat2:
			return IrValue::makeFloat2( args[0].f[0], args[1].f[0] );
		case IrOp::MakeFloat3:
			return IrValue::makeFloat3( args[0].f[0], args[1].f[0], args[2].f[0] );
		case IrOp::MakeFloat4:
			return IrValue::makeFloat4( args[0].f[0], args[1].f[0], args[2].f[0], args[3].f[0] );
		case IrOp::SwizzleX:
			return IrValue::makeFloat( args[0].f[0] );
		case IrOp::SwizzleY:
			return IrValue::makeFloat( args[0].f[1] );
		case IrOp::SwizzleZ:
			return IrValue::makeFloat( args[0].f[2] );
		case IrOp::SwizzleW:
			return IrValue::makeFloat( args[0].f[3] );
		case IrOp::Less:
			return IrValue::makeBool( args[0].type == PortType::Int ? ( args[0].i < args[1].i )
																	: ( args[0].f[0] < args[1].f[0] ) );
		case IrOp::LessEq:
			return IrValue::makeBool( args[0].type == PortType::Int ? ( args[0].i <= args[1].i )
																	: ( args[0].f[0] <= args[1].f[0] ) );
		case IrOp::Greater:
			return IrValue::makeBool( args[0].type == PortType::Int ? ( args[0].i > args[1].i )
																	: ( args[0].f[0] > args[1].f[0] ) );
		case IrOp::GreaterEq:
			return IrValue::makeBool( args[0].type == PortType::Int ? ( args[0].i >= args[1].i )
																	: ( args[0].f[0] >= args[1].f[0] ) );
		case IrOp::Equal:
			if ( args[0].type == PortType::Int )
				return IrValue::makeBool( args[0].i == args[1].i );
			if ( args[0].type == PortType::Bool )
				return IrValue::makeBool( ( args[0].b != 0u ) == ( args[1].b != 0u ) );
			return IrValue::makeBool( args[0].f[0] == args[1].f[0] );
		case IrOp::And:
			return IrValue::makeBool( ( args[0].b != 0u ) && ( args[1].b != 0u ) );
		case IrOp::Or:
			return IrValue::makeBool( ( args[0].b != 0u ) || ( args[1].b != 0u ) );
		case IrOp::Not:
			return IrValue::makeBool( args[0].b == 0u );
		case IrOp::Select:
			return ( args[0].b != 0u ) ? args[1] : args[2];
		case IrOp::Output:
			return argCount > 0u ? args[0] : r;
		case IrOp::Input:
		case IrOp::Constant:
		case IrOp::SubgraphCall:
		case IrOp::ShaderNodeScript:
			return r;
	}
	return r;
}

} // namespace detail

// ============================================================================
// 4. Compiled Graph IR, Optimizer (Folding + DCE), Native C++20 & Metal 3.1
// ============================================================================

struct OptimizationStats {
	uint32_t originalNodeCount = 0u;
	uint32_t originalEdgeCount = 0u;
	uint32_t optimizedNodeCount = 0u;
	uint32_t optimizedEdgeCount = 0u;
	uint32_t foldedNodeCount = 0u;
	uint32_t deadNodesEliminated = 0u;
	uint32_t subgraphsFlattened = 0u;
	uint32_t passesExecuted = 0u;
};

struct CompiledNode {
	uint32_t originalNodeId = 0u;
	IrOp op = IrOp::Constant;
	PortType outType = PortType::Float;
	uint16_t slotIndex = 0u;
	uint8_t argCount = 0u;
	uint32_t argIndices[4]{ kInvalidIrId, kInvalidIrId, kInvalidIrId, kInvalidIrId };
	IrValue constValue{};
};
static_assert( std::is_trivially_copyable_v<CompiledNode> );

struct PortSlotLayout {
	uint16_t slotIndex = 0u;
	PortType type = PortType::Float;
	uint32_t byteOffset = 0u;
};

struct CompiledGraphIr {
	std::string name{};
	std::vector<CompiledNode> nodes{}; // Topologically sorted!
	std::vector<PortSlotLayout> inputLayout{};
	std::vector<PortSlotLayout> outputLayout{};
	size_t inputStructStrideBytes = 0u;
	size_t outputStructStrideBytes = 0u;
	OptimizationStats stats{};

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( *this ) + name.capacity() + nodes.capacity() * sizeof( CompiledNode ) +
			   inputLayout.capacity() * sizeof( PortSlotLayout ) +
			   outputLayout.capacity() * sizeof( PortSlotLayout );
	}

	// Zero-overhead fast CPU evaluation (0 debug branches, 0 heap allocs when scratch provided).
	void evaluateCpuWithScratch( std::span<const IrValue> inputs, std::span<IrValue> outputs,
								 std::span<IrValue> valueScratch,
								 GraphDebugSession* debug = nullptr ) const noexcept {
		const size_t n = nodes.size();
		if ( valueScratch.size() < n )
			return;

		if ( debug == nullptr || !debug->isAttached() ) [[likely]] {
			for ( size_t idx = 0u; idx < n; ++idx ) {
				const CompiledNode& cn = nodes[idx];
				if ( cn.op == IrOp::Constant ) {
					valueScratch[idx] = cn.constValue;
				} else if ( cn.op == IrOp::Input ) {
					valueScratch[idx] = ( cn.slotIndex < inputs.size() ) ? inputs[cn.slotIndex] : IrValue{};
				} else if ( cn.op == IrOp::Output ) {
					const IrValue v = valueScratch[cn.argIndices[0]];
					valueScratch[idx] = v;
					if ( cn.slotIndex < outputs.size() )
						outputs[cn.slotIndex] = v;
				} else {
					IrValue args[4];
					for ( uint8_t a = 0u; a < cn.argCount; ++a )
						args[a] = valueScratch[cn.argIndices[a]];
					valueScratch[idx] = detail::evalIrOp( cn.op, cn.outType, args, cn.argCount );
				}
			}
			return;
		}

		// Attached live debugger path: trace snapshots & evaluate node/wire breakpoints.
		const uint64_t seq = debug->nextEvalSequence();
		for ( size_t idx = 0u; idx < n; ++idx ) {
			const CompiledNode& cn = nodes[idx];
			uint32_t bpHit = kInvalidIrId;

			if ( cn.op == IrOp::Constant ) {
				valueScratch[idx] = cn.constValue;
			} else if ( cn.op == IrOp::Input ) {
				valueScratch[idx] = ( cn.slotIndex < inputs.size() ) ? inputs[cn.slotIndex] : IrValue{};
			} else if ( cn.op == IrOp::Output ) {
				const IrValue v = valueScratch[cn.argIndices[0]];
				bpHit = debug->checkWireBreakpoints( nodes[cn.argIndices[0]].originalNodeId, cn.originalNodeId,
													 0u, v );
				valueScratch[idx] = v;
				if ( cn.slotIndex < outputs.size() )
					outputs[cn.slotIndex] = v;
			} else {
				IrValue args[4];
				for ( uint8_t a = 0u; a < cn.argCount; ++a ) {
					args[a] = valueScratch[cn.argIndices[a]];
					if ( bpHit == kInvalidIrId ) {
						bpHit = debug->checkWireBreakpoints( nodes[cn.argIndices[a]].originalNodeId,
															 cn.originalNodeId, uint16_t( a ), args[a] );
					}
				}
				valueScratch[idx] = detail::evalIrOp( cn.op, cn.outType, args, cn.argCount );
			}

			if ( bpHit == kInvalidIrId )
				bpHit = debug->checkNodeBreakpoints( cn.originalNodeId, valueScratch[idx] );

			debug->pushSnapshot( WireSnapshot{ seq, cn.originalNodeId, uint32_t( idx ), bpHit,
											   valueScratch[idx], bpHit != kInvalidIrId } );
		}
	}

	// Packs IrValue inputs into an ABI-exact Metal 3.1 GPU input struct buffer.
	void packGpuInput( std::span<const IrValue> inputs, uint8_t* dstStructBytes ) const noexcept {
		std::memset( dstStructBytes, 0, inputStructStrideBytes );
		for ( const PortSlotLayout& slot : inputLayout ) {
			if ( slot.slotIndex >= inputs.size() )
				continue;
			const IrValue& v = inputs[slot.slotIndex];
			uint8_t* dst = dstStructBytes + slot.byteOffset;
			switch ( slot.type ) {
				case PortType::Float:
					std::memcpy( dst, &v.f[0], 4u );
					break;
				case PortType::Float2:
					std::memcpy( dst, &v.f[0], 8u );
					break;
				case PortType::Float3:
					std::memcpy( dst, &v.f[0], 12u );
					break;
				case PortType::Float4:
					std::memcpy( dst, &v.f[0], 16u );
					break;
				case PortType::Int:
					std::memcpy( dst, &v.i, 4u );
					break;
				case PortType::Bool: {
					const uint32_t bval = v.b != 0u ? 1u : 0u;
					std::memcpy( dst, &bval, 4u );
					break;
				}
			}
		}
	}

	// Unpacks an ABI-exact Metal 3.1 GPU output struct into IrValue outputs.
	void unpackGpuOutput( const uint8_t* srcStructBytes, std::span<IrValue> outputs ) const noexcept {
		for ( const PortSlotLayout& slot : outputLayout ) {
			if ( slot.slotIndex >= outputs.size() )
				continue;
			IrValue v{};
			v.type = slot.type;
			const uint8_t* src = srcStructBytes + slot.byteOffset;
			switch ( slot.type ) {
				case PortType::Float:
					std::memcpy( &v.f[0], src, 4u );
					break;
				case PortType::Float2:
					std::memcpy( &v.f[0], src, 8u );
					break;
				case PortType::Float3:
					std::memcpy( &v.f[0], src, 12u );
					break;
				case PortType::Float4:
					std::memcpy( &v.f[0], src, 16u );
					break;
				case PortType::Int:
					std::memcpy( &v.i, src, 4u );
					break;
				case PortType::Bool: {
					uint32_t bval = 0u;
					std::memcpy( &bval, src, 4u );
					v.b = bval != 0u ? 1u : 0u;
					break;
				}
			}
			outputs[slot.slotIndex] = v;
		}
	}
};

// Interactive node-by-node debugger stepper with breakpoint pause & inspection.
enum class DebugStepState : uint8_t {
	Idle = 0,
	PausedStep = 1,
	PausedAtBreakpoint = 2,
	Completed = 3,
};

class GraphDebugStepper {
	const CompiledGraphIr* graph_ = nullptr;
	std::vector<IrValue> values_{};
	std::vector<IrValue> inputs_{};
	std::vector<IrValue> outputs_{};
	uint32_t cursor_ = 0u;
	uint64_t evalSeq_ = 0u;
	uint32_t lastPausedNodeId_ = kInvalidIrId;
	uint32_t lastBreakpointId_ = kInvalidIrId;
	DebugStepState state_ = DebugStepState::Idle;

public:
	void begin( const CompiledGraphIr& graph, std::span<const IrValue> inputs, size_t outputCount,
				GraphDebugSession& session ) {
		graph_ = &graph;
		values_.assign( graph.nodes.size(), IrValue{} );
		inputs_.assign( inputs.begin(), inputs.end() );
		outputs_.assign( outputCount, IrValue{} );
		cursor_ = 0u;
		evalSeq_ = session.nextEvalSequence();
		lastPausedNodeId_ = kInvalidIrId;
		lastBreakpointId_ = kInvalidIrId;
		state_ = graph.nodes.empty() ? DebugStepState::Completed : DebugStepState::PausedStep;
	}

	[[nodiscard]] DebugStepState stepOne( GraphDebugSession& session ) noexcept {
		if ( !graph_ || !session.isAttached() || cursor_ >= graph_->nodes.size() ) {
			state_ = DebugStepState::Completed;
			return state_;
		}
		const uint32_t idx = cursor_++;
		const CompiledNode& cn = graph_->nodes[idx];
		uint32_t bpHit = kInvalidIrId;

		if ( cn.op == IrOp::Constant ) {
			values_[idx] = cn.constValue;
		} else if ( cn.op == IrOp::Input ) {
			values_[idx] = ( cn.slotIndex < inputs_.size() ) ? inputs_[cn.slotIndex] : IrValue{};
		} else if ( cn.op == IrOp::Output ) {
			const IrValue v = values_[cn.argIndices[0]];
			bpHit = session.checkWireBreakpoints( graph_->nodes[cn.argIndices[0]].originalNodeId,
												  cn.originalNodeId, 0u, v );
			values_[idx] = v;
			if ( cn.slotIndex < outputs_.size() )
				outputs_[cn.slotIndex] = v;
		} else {
			IrValue args[4];
			for ( uint8_t a = 0u; a < cn.argCount; ++a ) {
				args[a] = values_[cn.argIndices[a]];
				if ( bpHit == kInvalidIrId ) {
					bpHit = session.checkWireBreakpoints( graph_->nodes[cn.argIndices[a]].originalNodeId,
														  cn.originalNodeId, uint16_t( a ), args[a] );
				}
			}
			values_[idx] = detail::evalIrOp( cn.op, cn.outType, args, cn.argCount );
		}

		if ( bpHit == kInvalidIrId )
			bpHit = session.checkNodeBreakpoints( cn.originalNodeId, values_[idx] );

		session.pushSnapshot(
			WireSnapshot{ evalSeq_, cn.originalNodeId, idx, bpHit, values_[idx], bpHit != kInvalidIrId } );

		lastPausedNodeId_ = cn.originalNodeId;
		lastBreakpointId_ = bpHit;
		if ( bpHit != kInvalidIrId ) {
			state_ = DebugStepState::PausedAtBreakpoint;
		} else if ( cursor_ >= graph_->nodes.size() ) {
			state_ = DebugStepState::Completed;
		} else {
			state_ = DebugStepState::PausedStep;
		}
		return state_;
	}

	[[nodiscard]] DebugStepState continueUntilPause( GraphDebugSession& session ) noexcept {
		uint32_t steps = 0u;
		const uint32_t limit = session.maxStepBudget();
		while ( cursor_ < ( graph_ ? graph_->nodes.size() : 0u ) && steps < limit ) {
			++steps;
			const DebugStepState st = stepOne( session );
			if ( st == DebugStepState::PausedAtBreakpoint || st == DebugStepState::Completed )
				return st;
		}
		return state_;
	}

	[[nodiscard]] DebugStepState state() const noexcept { return state_; }
	[[nodiscard]] uint32_t cursor() const noexcept { return cursor_; }
	[[nodiscard]] uint32_t lastPausedNodeId() const noexcept { return lastPausedNodeId_; }
	[[nodiscard]] uint32_t lastBreakpointId() const noexcept { return lastBreakpointId_; }
	[[nodiscard]] std::span<const IrValue> outputs() const noexcept { return outputs_; }
	[[nodiscard]] IrValue currentNodeValue() const noexcept {
		return ( cursor_ > 0u && cursor_ <= values_.size() ) ? values_[cursor_ - 1u] : IrValue{};
	}
};

// ============================================================================
// Compiler Implementation: Recursive OSL Guard, Flattening, TopoSort, Opts
// ============================================================================

namespace detail {

[[nodiscard]] inline GraphResult<uint32_t>
validateNoOslRecursive( const GraphIr& g, uint32_t depth, uint32_t maxDepth, const std::string& path,
						std::unordered_map<const GraphIr*, uint32_t>& memoMaxHeight ) {
	if ( depth > maxDepth ) {
		return graphErr<uint32_t>( GraphError::SubgraphDepthExceeded, "subgraph nesting depth exceeded limit " +
																		  std::to_string( maxDepth ) + " at " +
																		  path );
	}
	if ( const auto it = memoMaxHeight.find( &g ); it != memoMaxHeight.end() ) {
		if ( depth + it->second > maxDepth ) {
			return graphErr<uint32_t>( GraphError::SubgraphDepthExceeded,
									   "subgraph nesting depth exceeded limit " + std::to_string( maxDepth ) +
										   " at " + path );
		}
		return graphOk<uint32_t>( it->second );
	}

	uint32_t maxSubHeight = 0u;
	for ( const IrNode& n : g.nodes ) {
		if ( n.op == IrOp::ShaderNodeScript || isForbiddenOslTag( n.nodeTypeTag ) ) {
			return graphErr<uint32_t>( GraphError::ForbiddenOslScriptNode,
									   "forbidden OSL ShaderNodeScript detected at " + path + " -> node " +
										   std::to_string( n.id ) +
										   ( n.label.empty() ? "" : ( " ('" + n.label + "')" ) ),
									   n.id );
		}
		if ( n.op == IrOp::SubgraphCall ) {
			if ( n.subgraphIndex >= g.subgraphs.size() ) {
				return graphErr<uint32_t>(
					GraphError::InvalidSubgraphRef,
					"invalid subgraph index " + std::to_string( n.subgraphIndex ) + " at " + path, n.id );
			}
			const GraphIr& sub = g.subgraphs[n.subgraphIndex];
			auto subRes = validateNoOslRecursive( sub, depth + 1u, maxDepth,
												  path + " -> Subgraph[" + sub.name + "]", memoMaxHeight );
			if ( !subRes )
				return subRes;
			maxSubHeight = std::max( maxSubHeight, 1u + subRes.value() );
		}
	}
	// Also scan unreferenced subgraphs so hidden OSL nodes cannot survive anywhere in the IR asset.
	for ( size_t i = 0u; i < g.subgraphs.size(); ++i ) {
		const GraphIr& sub = g.subgraphs[i];
		auto subRes = validateNoOslRecursive( sub, depth + 1u, maxDepth,
											  path + " -> DeclaredSubgraph[" + sub.name + "]", memoMaxHeight );
		if ( !subRes )
			return subRes;
		maxSubHeight = std::max( maxSubHeight, 1u + subRes.value() );
	}
	memoMaxHeight[&g] = maxSubHeight;
	return graphOk<uint32_t>( maxSubHeight );
}

[[nodiscard]] inline GraphResult<std::vector<uint32_t>> topoSortIndices( const GraphIr& g );

[[nodiscard]] inline GraphResult<engine::fx::Unit>
flattenGraphRecursive( const GraphIr& src, uint32_t depth, uint32_t maxDepth, uint32_t& nextFreshId,
					   GraphIr& outFlat, uint32_t& outSubgraphsFlattened,
					   std::vector<std::pair<uint32_t, uint32_t>>* outIdMap = nullptr ) {
	if ( depth > maxDepth ) {
		return graphErr<engine::fx::Unit>( GraphError::SubgraphDepthExceeded,
										   "subgraph nesting depth exceeded during flattening" );
	}

	// Build local node-ID -> index lookup and check duplicates.
	std::vector<std::pair<uint32_t, uint32_t>> localToFlat;
	localToFlat.reserve( src.nodes.size() );
	auto findMapped = [&]( uint32_t localId ) -> uint32_t {
		for ( const auto& kv : localToFlat ) {
			if ( kv.first == localId )
				return kv.second;
		}
		return kInvalidIrId;
	};

	for ( const IrNode& n : src.nodes ) {
		if ( findMapped( n.id ) != kInvalidIrId ) {
			return graphErr<engine::fx::Unit>( GraphError::DuplicateNodeId,
											   "duplicate node id " + std::to_string( n.id ), n.id );
		}
		if ( n.op != IrOp::SubgraphCall ) {
			const uint32_t mappedId = ( depth == 0u ) ? n.id : nextFreshId++;
			localToFlat.emplace_back( n.id, mappedId );
			IrNode copy = n;
			copy.id = mappedId;
			outFlat.nodes.push_back( std::move( copy ) );
		}
	}

	// Expand SubgraphCall nodes in deterministic topological order so chained subgraph calls resolve cleanly.
	auto srcTopo = topoSortIndices( src );
	if ( !srcTopo )
		return GraphResult<engine::fx::Unit>::failure( std::move( srcTopo ).error() );

	std::vector<std::pair<uint32_t, uint32_t>> callOutputSource;
	for ( const uint32_t nodeIdx : srcTopo.value() ) {
		const IrNode& callNode = src.nodes[nodeIdx];
		if ( callNode.op != IrOp::SubgraphCall )
			continue;
		if ( callNode.subgraphIndex >= src.subgraphs.size() ) {
			return graphErr<engine::fx::Unit>( GraphError::InvalidSubgraphRef, "invalid subgraph index",
											   callNode.id );
		}
		++outSubgraphsFlattened;
		GraphIr subFlat;
		subFlat.name = src.subgraphs[callNode.subgraphIndex].name;
		auto subRes = flattenGraphRecursive( src.subgraphs[callNode.subgraphIndex], depth + 1u, maxDepth,
											 nextFreshId, subFlat, outSubgraphsFlattened );
		if ( !subRes )
			return subRes;

		// Identify subgraph Input nodes (by slot) and Output node (slot 0).
		std::vector<std::pair<uint16_t, uint32_t>> subInputs;
		uint32_t subOutputNodeId = kInvalidIrId;
		for ( const IrNode& sn : subFlat.nodes ) {
			if ( sn.op == IrOp::Input )
				subInputs.emplace_back( sn.slotIndex, sn.id );
			else if ( sn.op == IrOp::Output && sn.slotIndex == 0u )
				subOutputNodeId = sn.id;
		}
		if ( subOutputNodeId == kInvalidIrId ) {
			return graphErr<engine::fx::Unit>( GraphError::EmptyGraph, "subgraph missing Output(slot 0)",
											   callNode.id );
		}

		// Find which subgraph node drives subOutputNodeId.
		uint32_t subOutputDriver = kInvalidIrId;
		for ( const IrEdge& se : subFlat.edges ) {
			if ( se.dstNodeId == subOutputNodeId && se.dstPort == 0u ) {
				subOutputDriver = se.srcNodeId;
				break;
			}
		}
		if ( subOutputDriver == kInvalidIrId ) {
			return graphErr<engine::fx::Unit>( GraphError::MissingInputPort,
											   "subgraph Output(slot 0) is unconnected", callNode.id );
		}

		// Collect incoming parent edges driving this callNode (by dstPort).
		auto parentSourceForSlot = [&]( uint16_t slot ) -> uint32_t {
			for ( const IrEdge& pe : src.edges ) {
				if ( pe.dstNodeId == callNode.id && pe.dstPort == slot ) {
					const uint32_t mapped = findMapped( pe.srcNodeId );
					if ( mapped != kInvalidIrId )
						return mapped;
					for ( const auto& co : callOutputSource ) {
						if ( co.first == pe.srcNodeId )
							return co.second;
					}
				}
			}
			return kInvalidIrId;
		};

		// Map subgraph Input node ID -> parent flat source node ID.
		auto resolveSubSource = [&]( uint32_t subNodeId ) -> uint32_t {
			for ( const auto& si : subInputs ) {
				if ( si.second == subNodeId )
					return parentSourceForSlot( si.first );
			}
			return subNodeId;
		};

		// Copy non-I/O subgraph nodes into outFlat.
		for ( IrNode& sn : subFlat.nodes ) {
			if ( sn.op == IrOp::Input || sn.op == IrOp::Output )
				continue;
			outFlat.nodes.push_back( std::move( sn ) );
		}

		// Copy non-Output subgraph edges with Input nodes rewritten to parent drivers.
		for ( const IrEdge& se : subFlat.edges ) {
			if ( se.dstNodeId == subOutputNodeId )
				continue;
			const uint32_t newSrc = resolveSubSource( se.srcNodeId );
			if ( newSrc == kInvalidIrId ) {
				return graphErr<engine::fx::Unit>( GraphError::MissingInputPort,
												   "unconnected subgraph call input port", callNode.id );
			}
			outFlat.edges.push_back( IrEdge{ newSrc, se.srcPort, se.dstNodeId, se.dstPort } );
		}

		const uint32_t resolvedDriver = resolveSubSource( subOutputDriver );
		if ( resolvedDriver == kInvalidIrId ) {
			return graphErr<engine::fx::Unit>( GraphError::MissingInputPort,
											   "unconnected passthrough subgraph input", callNode.id );
		}
		callOutputSource.emplace_back( callNode.id, resolvedDriver );
	}

	// Copy non-call edges of `src`, rewriting any srcNodeId that was a SubgraphCall.
	for ( const IrEdge& e : src.edges ) {
		// Skip edges targeting a SubgraphCall (already wired into flattened subgraph).
		bool dstIsCall = false;
		for ( const auto& co : callOutputSource ) {
			if ( co.first == e.dstNodeId ) {
				dstIsCall = true;
				break;
			}
		}
		if ( dstIsCall )
			continue;

		uint32_t flatSrc = findMapped( e.srcNodeId );
		if ( flatSrc == kInvalidIrId ) {
			for ( const auto& co : callOutputSource ) {
				if ( co.first == e.srcNodeId ) {
					flatSrc = co.second;
					break;
				}
			}
		}
		const uint32_t flatDst = findMapped( e.dstNodeId );
		if ( flatSrc == kInvalidIrId || flatDst == kInvalidIrId ) {
			return graphErr<engine::fx::Unit>( GraphError::InvalidNodeId,
											   "edge references non-existent node id" );
		}
		outFlat.edges.push_back( IrEdge{ flatSrc, e.srcPort, flatDst, e.dstPort } );
	}

	if ( outIdMap )
		*outIdMap = std::move( localToFlat );
	return graphOk<engine::fx::Unit>( engine::fx::Unit{} );
}

[[nodiscard]] inline bool checkOpTypesCompatible( IrOp op, PortType outType,
												  std::span<const PortType> inTypes ) noexcept {
	switch ( op ) {
		case IrOp::Input:
		case IrOp::Constant:
			return true;
		case IrOp::Output:
			return inTypes.size() == 1u && inTypes[0] == outType;
		case IrOp::Add:
		case IrOp::Sub:
		case IrOp::Mul:
		case IrOp::Div:
		case IrOp::Min:
		case IrOp::Max:
			if ( inTypes.size() != 2u )
				return false;
			if ( outType == PortType::Int )
				return inTypes[0] == PortType::Int && inTypes[1] == PortType::Int;
			if ( !isFloatPortType( outType ) )
				return false;
			return ( inTypes[0] == outType || inTypes[0] == PortType::Float ) &&
				   ( inTypes[1] == outType || inTypes[1] == PortType::Float );
		case IrOp::Fma:
		case IrOp::Lerp:
		case IrOp::SmoothStep:
			if ( inTypes.size() != 3u || !isFloatPortType( outType ) )
				return false;
			return ( inTypes[0] == outType || inTypes[0] == PortType::Float ) &&
				   ( inTypes[1] == outType || inTypes[1] == PortType::Float ) &&
				   ( inTypes[2] == outType || inTypes[2] == PortType::Float );
		case IrOp::Clamp:
			if ( inTypes.size() != 3u )
				return false;
			if ( outType == PortType::Int )
				return inTypes[0] == PortType::Int && inTypes[1] == PortType::Int &&
					   inTypes[2] == PortType::Int;
			return isFloatPortType( outType ) && ( inTypes[0] == outType || inTypes[0] == PortType::Float ) &&
				   ( inTypes[1] == outType || inTypes[1] == PortType::Float ) &&
				   ( inTypes[2] == outType || inTypes[2] == PortType::Float );
		case IrOp::Neg:
		case IrOp::Abs:
			return inTypes.size() == 1u && inTypes[0] == outType && outType != PortType::Bool;
		case IrOp::Saturate:
		case IrOp::Sqrt:
		case IrOp::Sin:
		case IrOp::Cos:
		case IrOp::Exp:
		case IrOp::Log:
		case IrOp::Floor:
		case IrOp::Fract:
		case IrOp::Normalize:
			return inTypes.size() == 1u && isFloatPortType( outType ) && inTypes[0] == outType;
		case IrOp::Pow:
			return inTypes.size() == 2u && isFloatPortType( outType ) && inTypes[0] == outType &&
				   ( inTypes[1] == outType || inTypes[1] == PortType::Float );
		case IrOp::Dot:
			return inTypes.size() == 2u && outType == PortType::Float && isFloatPortType( inTypes[0] ) &&
				   inTypes[0] == inTypes[1];
		case IrOp::Cross:
			return inTypes.size() == 2u && outType == PortType::Float3 && inTypes[0] == PortType::Float3 &&
				   inTypes[1] == PortType::Float3;
		case IrOp::Length:
			return inTypes.size() == 1u && outType == PortType::Float && isFloatPortType( inTypes[0] );
		case IrOp::Reflect:
			return inTypes.size() == 2u && isFloatPortType( outType ) && inTypes[0] == outType &&
				   inTypes[1] == outType;
		case IrOp::MakeFloat2:
			return inTypes.size() == 2u && outType == PortType::Float2 && inTypes[0] == PortType::Float &&
				   inTypes[1] == PortType::Float;
		case IrOp::MakeFloat3:
			return inTypes.size() == 3u && outType == PortType::Float3 && inTypes[0] == PortType::Float &&
				   inTypes[1] == PortType::Float && inTypes[2] == PortType::Float;
		case IrOp::MakeFloat4:
			return inTypes.size() == 4u && outType == PortType::Float4 && inTypes[0] == PortType::Float &&
				   inTypes[1] == PortType::Float && inTypes[2] == PortType::Float &&
				   inTypes[3] == PortType::Float;
		case IrOp::SwizzleX:
			return inTypes.size() == 1u && outType == PortType::Float && isFloatPortType( inTypes[0] );
		case IrOp::SwizzleY:
			return inTypes.size() == 1u && outType == PortType::Float && portComponentCount( inTypes[0] ) >= 2u;
		case IrOp::SwizzleZ:
			return inTypes.size() == 1u && outType == PortType::Float && portComponentCount( inTypes[0] ) >= 3u;
		case IrOp::SwizzleW:
			return inTypes.size() == 1u && outType == PortType::Float && portComponentCount( inTypes[0] ) >= 4u;
		case IrOp::Less:
		case IrOp::LessEq:
		case IrOp::Greater:
		case IrOp::GreaterEq:
			return inTypes.size() == 2u && outType == PortType::Bool && inTypes[0] == inTypes[1] &&
				   ( inTypes[0] == PortType::Float || inTypes[0] == PortType::Int );
		case IrOp::Equal:
			return inTypes.size() == 2u && outType == PortType::Bool && inTypes[0] == inTypes[1] &&
				   ( inTypes[0] == PortType::Float || inTypes[0] == PortType::Int ||
					 inTypes[0] == PortType::Bool );
		case IrOp::And:
		case IrOp::Or:
			return inTypes.size() == 2u && outType == PortType::Bool && inTypes[0] == PortType::Bool &&
				   inTypes[1] == PortType::Bool;
		case IrOp::Not:
			return inTypes.size() == 1u && outType == PortType::Bool && inTypes[0] == PortType::Bool;
		case IrOp::Select:
			return inTypes.size() == 3u && inTypes[0] == PortType::Bool && inTypes[1] == outType &&
				   inTypes[2] == outType;
		case IrOp::SubgraphCall:
		case IrOp::ShaderNodeScript:
			return false;
	}
	return false;
}

[[nodiscard]] inline GraphResult<std::vector<uint32_t>> topoSortIndices( const GraphIr& g ) {
	const size_t n = g.nodes.size();
	std::vector<uint32_t> inDeg( n, 0u );
	std::vector<std::vector<uint32_t>> adj( n );

	auto findIdx = [&]( uint32_t nodeId ) -> uint32_t {
		for ( size_t i = 0u; i < n; ++i ) {
			if ( g.nodes[i].id == nodeId )
				return uint32_t( i );
		}
		return kInvalidIrId;
	};

	for ( const IrEdge& e : g.edges ) {
		const uint32_t u = findIdx( e.srcNodeId );
		const uint32_t v = findIdx( e.dstNodeId );
		if ( u == kInvalidIrId || v == kInvalidIrId )
			return graphErr<std::vector<uint32_t>>( GraphError::InvalidNodeId, "edge node id not found" );
		adj[u].push_back( v );
		++inDeg[v];
	}

	// Deterministic min-ID priority queue for reproducible native codegen.
	auto cmp = [&]( uint32_t a, uint32_t b ) { return g.nodes[a].id > g.nodes[b].id; };
	std::priority_queue<uint32_t, std::vector<uint32_t>, decltype( cmp )> ready( cmp );
	for ( uint32_t i = 0u; i < n; ++i ) {
		if ( inDeg[i] == 0u )
			ready.push( i );
	}

	std::vector<uint32_t> order;
	order.reserve( n );
	while ( !ready.empty() ) {
		const uint32_t u = ready.top();
		ready.pop();
		order.push_back( u );
		for ( const uint32_t v : adj[u] ) {
			if ( --inDeg[v] == 0u )
				ready.push( v );
		}
	}

	if ( order.size() != n ) {
		return graphErr<std::vector<uint32_t>>( GraphError::CycleDetected,
												"cycle detected in GraphIr topology" );
	}
	return graphOk<std::vector<uint32_t>>( std::move( order ) );
}

} // namespace detail

// Compiles, validates (recursive OSL rejection + cycle check + type check), optimizes
// (constant folding + DCE), and outputs a flat topologically sorted CompiledGraphIr.
[[nodiscard]] inline GraphResult<CompiledGraphIr>
compileGraphIr( const GraphIr& source, const NodeGraphDebuggerAndGpuBackendConfig& cfg ) {
	if ( source.nodes.empty() )
		return graphErr<CompiledGraphIr>( GraphError::EmptyGraph, "cannot compile empty GraphIr" );

	// 1. Mandatory recursive OSL ShaderNodeScript check at ANY nesting depth (memoized O(V + E))!
	std::unordered_map<const GraphIr*, uint32_t> oslMemo;
	if ( auto oslRes =
			 detail::validateNoOslRecursive( source, 0u, cfg.ir.maxSubgraphDepth, source.name, oslMemo );
		 !oslRes ) {
		return GraphResult<CompiledGraphIr>::failure( std::move( oslRes ).error() );
	}

	// 2. Flatten nested subgraphs.
	uint32_t maxRootId = 0u;
	for ( const IrNode& n : source.nodes )
		maxRootId = std::max( maxRootId, n.id );
	uint32_t nextFreshId = maxRootId + 1u;

	GraphIr flat{};
	flat.name = source.name;
	uint32_t subgraphsFlattened = 0u;
	if ( auto flatRes = detail::flattenGraphRecursive( source, 0u, cfg.ir.maxSubgraphDepth, nextFreshId, flat,
													   subgraphsFlattened );
		 !flatRes ) {
		return GraphResult<CompiledGraphIr>::failure( std::move( flatRes ).error() );
	}

	if ( flat.nodes.size() > cfg.ir.maxNodes ) {
		return graphErr<CompiledGraphIr>( GraphError::BudgetExceeded,
										  "flattened node count exceeds ir.max_nodes" );
	}
	if ( flat.edges.size() > cfg.ir.maxEdges ) {
		return graphErr<CompiledGraphIr>( GraphError::BudgetExceeded,
										  "flattened edge count exceeds ir.max_edges" );
	}

	OptimizationStats stats{};
	stats.originalNodeCount = uint32_t( flat.nodes.size() );
	stats.originalEdgeCount = uint32_t( flat.edges.size() );
	stats.subgraphsFlattened = subgraphsFlattened;

	// 3. Initial topological sort + cycle detection + port type & arity validation.
	auto initOrder = detail::topoSortIndices( flat );
	if ( !initOrder )
		return GraphResult<CompiledGraphIr>::failure( std::move( initOrder ).error() );

	auto findNodeIdx = []( const GraphIr& g, uint32_t id ) -> uint32_t {
		for ( size_t i = 0u; i < g.nodes.size(); ++i ) {
			if ( g.nodes[i].id == id )
				return uint32_t( i );
		}
		return kInvalidIrId;
	};

	uint32_t outputCount = 0u;
	std::unordered_map<uint16_t, PortType> seenInputSlotTypes;
	std::unordered_map<uint16_t, PortType> seenOutputSlotTypes;
	for ( const IrNode& n : flat.nodes ) {
		if ( n.op == IrOp::Input ) {
			if ( n.slotIndex >= cfg.ir.maxInputs ) {
				return graphErr<CompiledGraphIr>( GraphError::InvalidSlotIndex,
												  "input slot exceeds ir.max_inputs", n.id );
			}
			auto [it, inserted] = seenInputSlotTypes.emplace( n.slotIndex, n.outType );
			if ( !inserted && it->second != n.outType ) {
				return graphErr<CompiledGraphIr>(
					GraphError::TypeMismatch,
					"conflicting PortType on duplicate input slot " + std::to_string( n.slotIndex ), n.id );
			}
		}
		if ( n.op == IrOp::Output ) {
			++outputCount;
			if ( n.slotIndex >= cfg.ir.maxOutputs ) {
				return graphErr<CompiledGraphIr>( GraphError::InvalidSlotIndex,
												  "output slot exceeds ir.max_outputs", n.id );
			}
			auto [it, inserted] = seenOutputSlotTypes.emplace( n.slotIndex, n.outType );
			if ( !inserted && it->second != n.outType ) {
				return graphErr<CompiledGraphIr>(
					GraphError::TypeMismatch,
					"conflicting PortType on duplicate output slot " + std::to_string( n.slotIndex ), n.id );
			}
		}

		const uint32_t arity = expectedInputArity( n.op );
		std::array<uint32_t, 4> srcIdx{ kInvalidIrId, kInvalidIrId, kInvalidIrId, kInvalidIrId };
		std::array<PortType, 4> inTypes{};
		for ( const IrEdge& e : flat.edges ) {
			if ( e.dstNodeId != n.id )
				continue;
			if ( e.dstPort >= arity ) {
				return graphErr<CompiledGraphIr>( GraphError::InvalidPortIndex,
												  "edge targets out-of-range dstPort", n.id );
			}
			const uint32_t sIdx = findNodeIdx( flat, e.srcNodeId );
			if ( sIdx == kInvalidIrId )
				return graphErr<CompiledGraphIr>( GraphError::InvalidNodeId, "missing edge srcNodeId", n.id );
			srcIdx[e.dstPort] = sIdx;
			inTypes[e.dstPort] = flat.nodes[sIdx].outType;
		}
		for ( uint32_t p = 0u; p < arity; ++p ) {
			if ( srcIdx[p] == kInvalidIrId ) {
				return graphErr<CompiledGraphIr>( GraphError::MissingInputPort,
												  "missing incoming edge on port " + std::to_string( p ),
												  n.id );
			}
		}
		if ( !detail::checkOpTypesCompatible( n.op, n.outType,
											  std::span<const PortType>( inTypes.data(), arity ) ) ) {
			return graphErr<CompiledGraphIr>(
				GraphError::TypeMismatch, "incompatible port types for node " + std::to_string( n.id ), n.id );
		}
	}
	if ( outputCount == 0u )
		return graphErr<CompiledGraphIr>( GraphError::EmptyGraph, "GraphIr has no Output nodes" );

	// 4. Iterative Optimization Passes: Constant Folding + Dead-Code Elimination.
	for ( uint32_t pass = 0u; pass < cfg.ir.maxOptimizationPasses; ++pass ) {
		bool changed = false;
		++stats.passesExecuted;

		if ( cfg.ir.enableConstantFolding ) {
			auto topoRes = detail::topoSortIndices( flat );
			if ( !topoRes )
				return GraphResult<CompiledGraphIr>::failure( std::move( topoRes ).error() );

			std::vector<uint32_t> foldedSelectIds;
			for ( const uint32_t idx : topoRes.value() ) {
				IrNode& n = flat.nodes[idx];
				if ( n.op == IrOp::Input || n.op == IrOp::Output || n.op == IrOp::Constant )
					continue;
				const uint32_t arity = expectedInputArity( n.op );
				std::array<uint32_t, 4> argIdx{ kInvalidIrId, kInvalidIrId, kInvalidIrId, kInvalidIrId };
				bool allConst = ( arity > 0u );
				for ( const IrEdge& e : flat.edges ) {
					if ( e.dstNodeId == n.id && e.dstPort < arity )
						argIdx[e.dstPort] = findNodeIdx( flat, e.srcNodeId );
				}
				IrValue argVals[4];
				for ( uint32_t p = 0u; p < arity; ++p ) {
					if ( argIdx[p] == kInvalidIrId || flat.nodes[argIdx[p]].op != IrOp::Constant ) {
						allConst = false;
						break;
					}
					argVals[p] = flat.nodes[argIdx[p]].constValue;
				}
				if ( allConst ) {
					n.constValue = detail::evalIrOp( n.op, n.outType, argVals, arity );
					n.op = IrOp::Constant;
					std::erase_if( flat.edges, [&]( const IrEdge& e ) { return e.dstNodeId == n.id; } );
					++stats.foldedNodeCount;
					changed = true;
				} else if ( n.op == IrOp::Select && argIdx[0] != kInvalidIrId &&
							flat.nodes[argIdx[0]].op == IrOp::Constant ) {
					// Fold Select with constant condition directly to selected branch and erase the
					// orphaned Select node immediately so kInvalidIrId args never survive with enableDce=false!
					const uint32_t chosenIdx =
						( flat.nodes[argIdx[0]].constValue.b != 0u ) ? argIdx[1] : argIdx[2];
					if ( chosenIdx != kInvalidIrId ) {
						const uint32_t chosenId = flat.nodes[chosenIdx].id;
						for ( IrEdge& e : flat.edges ) {
							if ( e.srcNodeId == n.id )
								e.srcNodeId = chosenId;
						}
						std::erase_if( flat.edges, [&]( const IrEdge& e ) { return e.dstNodeId == n.id; } );
						foldedSelectIds.push_back( n.id );
						++stats.foldedNodeCount;
						changed = true;
					}
				}
			}
			if ( !foldedSelectIds.empty() ) {
				std::erase_if( flat.nodes, [&]( const IrNode& node ) {
					return std::find( foldedSelectIds.begin(), foldedSelectIds.end(), node.id ) !=
						   foldedSelectIds.end();
				} );
			}
		}

		if ( cfg.ir.enableDce ) {
			const size_t nCount = flat.nodes.size();
			std::vector<uint8_t> live( nCount, 0u );
			std::vector<uint32_t> stack;
			for ( size_t i = 0u; i < nCount; ++i ) {
				if ( flat.nodes[i].op == IrOp::Output ) {
					live[i] = 1u;
					stack.push_back( uint32_t( i ) );
				}
			}
			while ( !stack.empty() ) {
				const uint32_t cur = stack.back();
				stack.pop_back();
				const uint32_t curId = flat.nodes[cur].id;
				for ( const IrEdge& e : flat.edges ) {
					if ( e.dstNodeId == curId ) {
						const uint32_t src = findNodeIdx( flat, e.srcNodeId );
						if ( src != kInvalidIrId && live[src] == 0u ) {
							live[src] = 1u;
							stack.push_back( src );
						}
					}
				}
			}
			uint32_t removedThisPass = 0u;
			std::vector<IrNode> keptNodes;
			keptNodes.reserve( nCount );
			for ( size_t i = 0u; i < nCount; ++i ) {
				if ( live[i] != 0u )
					keptNodes.push_back( std::move( flat.nodes[i] ) );
				else
					++removedThisPass;
			}
			if ( removedThisPass > 0u ) {
				flat.nodes = std::move( keptNodes );
				std::erase_if( flat.edges, [&]( const IrEdge& e ) {
					return findNodeIdx( flat, e.srcNodeId ) == kInvalidIrId ||
						   findNodeIdx( flat, e.dstNodeId ) == kInvalidIrId;
				} );
				stats.deadNodesEliminated += removedThisPass;
				changed = true;
			}
		}

		if ( !changed )
			break;
	}

	// 5. Final topological ordering and compact CompiledGraphIr lowering.
	auto finalOrderRes = detail::topoSortIndices( flat );
	if ( !finalOrderRes )
		return GraphResult<CompiledGraphIr>::failure( std::move( finalOrderRes ).error() );
	const auto& order = finalOrderRes.value();

	CompiledGraphIr out{};
	out.name = flat.name;
	out.nodes.resize( order.size() );
	std::vector<uint32_t> flatIdxToTopoPos( flat.nodes.size(), kInvalidIrId );
	for ( size_t pos = 0u; pos < order.size(); ++pos )
		flatIdxToTopoPos[order[pos]] = uint32_t( pos );

	// Collect all original Input/Output slots from source root graph (keep ABI stable even if an input was
	// DCE'd!).
	std::vector<std::pair<uint16_t, PortType>> inSlots;
	std::vector<std::pair<uint16_t, PortType>> outSlots;
	for ( const IrNode& n : source.nodes ) {
		if ( n.op == IrOp::Input )
			inSlots.emplace_back( n.slotIndex, n.outType );
		else if ( n.op == IrOp::Output )
			outSlots.emplace_back( n.slotIndex, n.outType );
	}
	auto buildStructLayout = []( std::vector<std::pair<uint16_t, PortType>>& slots,
								 std::vector<PortSlotLayout>& outLayout, size_t& outStride ) {
		std::sort( slots.begin(), slots.end(),
				   []( const auto& a, const auto& b ) { return a.first < b.first; } );
		slots.erase( std::unique( slots.begin(), slots.end(),
								  []( const auto& a, const auto& b ) { return a.first == b.first; } ),
					 slots.end() );
		size_t off = 0u;
		size_t maxAlign = 4u;
		outLayout.clear();
		for ( const auto& [slotIdx, type] : slots ) {
			const size_t al = metalPortAlign( type );
			const size_t sz = metalPortSize( type );
			maxAlign = std::max( maxAlign, al );
			off = ( off + al - 1u ) & ~( al - 1u );
			outLayout.push_back( PortSlotLayout{ slotIdx, type, uint32_t( off ) } );
			off += sz;
		}
		if ( off == 0u )
			off = 4u;
		outStride = ( off + maxAlign - 1u ) & ~( maxAlign - 1u );
	};
	buildStructLayout( inSlots, out.inputLayout, out.inputStructStrideBytes );
	buildStructLayout( outSlots, out.outputLayout, out.outputStructStrideBytes );

	for ( size_t pos = 0u; pos < order.size(); ++pos ) {
		const IrNode& n = flat.nodes[order[pos]];
		CompiledNode cn{};
		cn.originalNodeId = n.id;
		cn.op = n.op;
		cn.outType = n.outType;
		cn.slotIndex = n.slotIndex;
		cn.argCount = uint8_t( expectedInputArity( n.op ) );
		cn.constValue = n.constValue;

		for ( const IrEdge& e : flat.edges ) {
			if ( e.dstNodeId == n.id && e.dstPort < cn.argCount ) {
				const uint32_t sFlat = findNodeIdx( flat, e.srcNodeId );
				cn.argIndices[e.dstPort] = flatIdxToTopoPos[sFlat];
			}
		}
		out.nodes[pos] = cn;
	}

	stats.optimizedNodeCount = uint32_t( flat.nodes.size() );
	stats.optimizedEdgeCount = uint32_t( flat.edges.size() );
	out.stats = stats;
	return graphOk<CompiledGraphIr>( std::move( out ) );
}

// ============================================================================
// 5. Dual Native Backends: C++20 Codegen & Metal 3.1 MSL Codegen
// ============================================================================

namespace detail {

[[nodiscard]] inline std::string sanitizeIdent( std::string_view raw ) {
	std::string out;
	out.reserve( raw.size() + 4u );
	if ( raw.empty() || std::isdigit( static_cast<unsigned char>( raw[0] ) ) )
		out.push_back( '_' );
	for ( char ch : raw ) {
		const unsigned char uch = static_cast<unsigned char>( ch );
		out.push_back( ( std::isalnum( uch ) || ch == '_' ) ? ch : '_' );
	}
	return out;
}

[[nodiscard]] inline std::string cppTypeName( PortType t ) {
	switch ( t ) {
		case PortType::Float:
			return "float";
		case PortType::Float2:
			return "Vec2";
		case PortType::Float3:
			return "Vec3";
		case PortType::Float4:
			return "Vec4";
		case PortType::Int:
			return "int32_t";
		case PortType::Bool:
			return "bool";
	}
	return "float";
}

[[nodiscard]] inline std::string mslTypeName( PortType t, bool forStructField ) {
	switch ( t ) {
		case PortType::Float:
			return "float";
		case PortType::Float2:
			return "float2";
		case PortType::Float3:
			return "float3";
		case PortType::Float4:
			return "float4";
		case PortType::Int:
			return "int";
		case PortType::Bool:
			return forStructField ? "uint" : "bool";
	}
	return "float";
}

[[nodiscard]] inline std::string formatMslConst( const IrValue& v ) {
	switch ( v.type ) {
		case PortType::Float:
			return formatExactFloat( v.f[0] );
		case PortType::Float2:
			return "float2(" + formatExactFloat( v.f[0] ) + ", " + formatExactFloat( v.f[1] ) + ")";
		case PortType::Float3:
			return "float3(" + formatExactFloat( v.f[0] ) + ", " + formatExactFloat( v.f[1] ) + ", " +
				   formatExactFloat( v.f[2] ) + ")";
		case PortType::Float4:
			return "float4(" + formatExactFloat( v.f[0] ) + ", " + formatExactFloat( v.f[1] ) + ", " +
				   formatExactFloat( v.f[2] ) + ", " + formatExactFloat( v.f[3] ) + ")";
		case PortType::Int:
			return std::to_string( v.i );
		case PortType::Bool:
			return v.b != 0u ? "true" : "false";
	}
	return "0.0f";
}

[[nodiscard]] inline std::string formatCppConst( const IrValue& v ) {
	switch ( v.type ) {
		case PortType::Float:
			return formatExactFloat( v.f[0] );
		case PortType::Float2:
			return "Vec2{" + formatExactFloat( v.f[0] ) + ", " + formatExactFloat( v.f[1] ) + "}";
		case PortType::Float3:
			return "Vec3{" + formatExactFloat( v.f[0] ) + ", " + formatExactFloat( v.f[1] ) + ", " +
				   formatExactFloat( v.f[2] ) + "}";
		case PortType::Float4:
			return "Vec4{" + formatExactFloat( v.f[0] ) + ", " + formatExactFloat( v.f[1] ) + ", " +
				   formatExactFloat( v.f[2] ) + ", " + formatExactFloat( v.f[3] ) + "}";
		case PortType::Int:
			return std::to_string( v.i );
		case PortType::Bool:
			return v.b != 0u ? "true" : "false";
	}
	return "0.0f";
}

[[nodiscard]] inline std::string cppPromotedArg( const CompiledGraphIr& g, uint32_t argIdx,
												 PortType targetType ) {
	const std::string var = "v" + std::to_string( argIdx );
	const PortType srcType = g.nodes[argIdx].outType;
	if ( srcType == targetType || !isFloatPortType( targetType ) || srcType != PortType::Float )
		return var;
	if ( targetType == PortType::Float2 )
		return "Vec2{" + var + ", " + var + "}";
	if ( targetType == PortType::Float3 )
		return "Vec3{" + var + ", " + var + ", " + var + "}";
	if ( targetType == PortType::Float4 )
		return "Vec4{" + var + ", " + var + ", " + var + ", " + var + "}";
	return var;
}

[[nodiscard]] inline std::string mslPromotedArg( const CompiledGraphIr& g, uint32_t argIdx,
												 PortType targetType ) {
	const std::string var = "v" + std::to_string( argIdx );
	const PortType srcType = g.nodes[argIdx].outType;
	if ( srcType == targetType || !isFloatPortType( targetType ) || srcType != PortType::Float )
		return var;
	return mslTypeName( targetType, false ) + "(" + var + ")";
}

} // namespace detail

// Emits clean, branch-minimal native C++20 source with zero VM overhead.
[[nodiscard]] inline GraphResult<std::string>
emitNativeCpp( const CompiledGraphIr& compiled,
			   const NodeGraphDebuggerAndGpuBackendConfig::CodegenConfig& cgCfg ) {
	const std::string fn = detail::sanitizeIdent( compiled.name );
	std::ostringstream oss;
	oss << "// Generated by OrraMetal Frontier NodeGraph Native C++20 Backend\n";
	oss << "#pragma once\n#include <algorithm>\n#include <cmath>\n#include <cstdint>\n\n";
	oss << "namespace generated_" << fn << " {\n";
	oss << "struct Vec2 { float x, y; };\n";
	oss << "struct Vec3 { float x, y, z; };\n";
	oss << "struct Vec4 { float x, y, z, w; };\n";
	oss << "inline Vec2 operator+(Vec2 a, Vec2 b) noexcept { return {a.x+b.x, a.y+b.y}; }\n";
	oss << "inline Vec2 operator-(Vec2 a, Vec2 b) noexcept { return {a.x-b.x, a.y-b.y}; }\n";
	oss << "inline Vec2 operator-(Vec2 a) noexcept { return {-a.x, -a.y}; }\n";
	oss << "inline Vec2 operator*(Vec2 a, Vec2 b) noexcept { return {a.x*b.x, a.y*b.y}; }\n";
	oss << "inline Vec2 operator*(Vec2 a, float s) noexcept { return {a.x*s, a.y*s}; }\n";
	oss << "inline Vec2 operator/(Vec2 a, Vec2 b) noexcept { return {a.x/b.x, a.y/b.y}; }\n";
	oss << "inline Vec3 operator+(Vec3 a, Vec3 b) noexcept { return {a.x+b.x, a.y+b.y, a.z+b.z}; }\n";
	oss << "inline Vec3 operator-(Vec3 a, Vec3 b) noexcept { return {a.x-b.x, a.y-b.y, a.z-b.z}; }\n";
	oss << "inline Vec3 operator-(Vec3 a) noexcept { return {-a.x, -a.y, -a.z}; }\n";
	oss << "inline Vec3 operator*(Vec3 a, Vec3 b) noexcept { return {a.x*b.x, a.y*b.y, a.z*b.z}; }\n";
	oss << "inline Vec3 operator*(Vec3 a, float s) noexcept { return {a.x*s, a.y*s, a.z*s}; }\n";
	oss << "inline Vec3 operator/(Vec3 a, Vec3 b) noexcept { return {a.x/b.x, a.y/b.y, a.z/b.z}; }\n";
	oss << "inline Vec4 operator+(Vec4 a, Vec4 b) noexcept { return {a.x+b.x, a.y+b.y, a.z+b.z, a.w+b.w}; }\n";
	oss << "inline Vec4 operator-(Vec4 a, Vec4 b) noexcept { return {a.x-b.x, a.y-b.y, a.z-b.z, a.w-b.w}; }\n";
	oss << "inline Vec4 operator-(Vec4 a) noexcept { return {-a.x, -a.y, -a.z, -a.w}; }\n";
	oss << "inline Vec4 operator*(Vec4 a, Vec4 b) noexcept { return {a.x*b.x, a.y*b.y, a.z*b.z, a.w*b.w}; }\n";
	oss << "inline Vec4 operator*(Vec4 a, float s) noexcept { return {a.x*s, a.y*s, a.z*s, a.w*s}; }\n";
	oss << "inline Vec4 operator/(Vec4 a, Vec4 b) noexcept { return {a.x/b.x, a.y/b.y, a.z/b.z, a.w/b.w}; }\n";
	oss << "inline float dot1(float a, float b) noexcept { return a * b; }\n";
	oss << "inline float dot2(Vec2 a, Vec2 b) noexcept { return std::fmaf(a.x, b.x, a.y*b.y); }\n";
	oss << "inline float dot3(Vec3 a, Vec3 b) noexcept { return std::fmaf(a.x, b.x, std::fmaf(a.y, b.y, "
		   "a.z*b.z)); }\n";
	oss << "inline float dot4(Vec4 a, Vec4 b) noexcept { return std::fmaf(a.x, b.x, std::fmaf(a.y, b.y, "
		   "std::fmaf(a.z, b.z, a.w*b.w))); }\n";
	oss << "inline float dotV(float a, float b) noexcept { return dot1(a, b); }\n";
	oss << "inline float dotV(Vec2 a, Vec2 b) noexcept { return dot2(a, b); }\n";
	oss << "inline float dotV(Vec3 a, Vec3 b) noexcept { return dot3(a, b); }\n";
	oss << "inline float dotV(Vec4 a, Vec4 b) noexcept { return dot4(a, b); }\n";
	oss << "inline float lenV(float a) noexcept { return std::fabs(a); }\n";
	oss << "inline float lenV(Vec2 a) noexcept { return std::sqrt(dot2(a, a)); }\n";
	oss << "inline float lenV(Vec3 a) noexcept { return std::sqrt(dot3(a, a)); }\n";
	oss << "inline float lenV(Vec4 a) noexcept { return std::sqrt(dot4(a, a)); }\n";
	oss << "inline float normalizeV(float a) noexcept { return a > 0.0f ? 1.0f : (a < 0.0f ? -1.0f : 0.0f); "
		   "}\n";
	oss << "inline Vec2 normalizeV(Vec2 a) noexcept { const float l = lenV(a); return l > 0.0f ? a * (1.0f / "
		   "l) : Vec2{0.0f, 0.0f}; }\n";
	oss << "inline Vec3 normalizeV(Vec3 a) noexcept { const float l = lenV(a); return l > 0.0f ? a * (1.0f / "
		   "l) : Vec3{0.0f, 0.0f, 0.0f}; }\n";
	oss << "inline Vec4 normalizeV(Vec4 a) noexcept { const float l = lenV(a); return l > 0.0f ? a * (1.0f / "
		   "l) : Vec4{0.0f, 0.0f, 0.0f, 0.0f}; }\n";
	oss << "inline float reflectV(float i, float n) noexcept { return i - (n * (2.0f * dot1(i, n))); }\n";
	oss << "inline Vec2 reflectV(Vec2 i, Vec2 n) noexcept { return i - (n * (2.0f * dot2(i, n))); }\n";
	oss << "inline Vec3 reflectV(Vec3 i, Vec3 n) noexcept { return i - (n * (2.0f * dot3(i, n))); }\n";
	oss << "inline Vec4 reflectV(Vec4 i, Vec4 n) noexcept { return i - (n * (2.0f * dot4(i, n))); }\n";
	oss << "inline Vec2 fmaV(Vec2 a, Vec2 b, Vec2 c) noexcept { return {std::fmaf(a.x,b.x,c.x), "
		   "std::fmaf(a.y,b.y,c.y)}; }\n";
	oss << "inline Vec3 fmaV(Vec3 a, Vec3 b, Vec3 c) noexcept { return {std::fmaf(a.x,b.x,c.x), "
		   "std::fmaf(a.y,b.y,c.y), std::fmaf(a.z,b.z,c.z)}; }\n";
	oss << "inline Vec4 fmaV(Vec4 a, Vec4 b, Vec4 c) noexcept { return {std::fmaf(a.x,b.x,c.x), "
		   "std::fmaf(a.y,b.y,c.y), std::fmaf(a.z,b.z,c.z), std::fmaf(a.w,b.w,c.w)}; }\n";
	oss << "inline float fmaV(float a, float b, float c) noexcept { return std::fmaf(a, b, c); }\n";
	oss << "inline int32_t absV(int32_t x) noexcept { return x < 0 ? -x : x; }\n";
	oss << "inline float absV(float x) noexcept { return std::fabs(x); }\n";
	oss << "inline Vec2 absV(Vec2 x) noexcept { return {std::fabs(x.x), std::fabs(x.y)}; }\n";
	oss << "inline Vec3 absV(Vec3 x) noexcept { return {std::fabs(x.x), std::fabs(x.y), std::fabs(x.z)}; }\n";
	oss << "inline Vec4 absV(Vec4 x) noexcept { return {std::fabs(x.x), std::fabs(x.y), std::fabs(x.z), "
		   "std::fabs(x.w)}; }\n";
	oss << "inline int32_t minV(int32_t a, int32_t b) noexcept { return a < b ? a : b; }\n";
	oss << "inline float minV(float a, float b) noexcept { return std::fmin(a, b); }\n";
	oss << "inline Vec2 minV(Vec2 a, Vec2 b) noexcept { return {std::fmin(a.x,b.x), std::fmin(a.y,b.y)}; }\n";
	oss << "inline Vec3 minV(Vec3 a, Vec3 b) noexcept { return {std::fmin(a.x,b.x), std::fmin(a.y,b.y), "
		   "std::fmin(a.z,b.z)}; }\n";
	oss << "inline Vec4 minV(Vec4 a, Vec4 b) noexcept { return {std::fmin(a.x,b.x), std::fmin(a.y,b.y), "
		   "std::fmin(a.z,b.z), std::fmin(a.w,b.w)}; }\n";
	oss << "inline int32_t maxV(int32_t a, int32_t b) noexcept { return a > b ? a : b; }\n";
	oss << "inline float maxV(float a, float b) noexcept { return std::fmax(a, b); }\n";
	oss << "inline Vec2 maxV(Vec2 a, Vec2 b) noexcept { return {std::fmax(a.x,b.x), std::fmax(a.y,b.y)}; }\n";
	oss << "inline Vec3 maxV(Vec3 a, Vec3 b) noexcept { return {std::fmax(a.x,b.x), std::fmax(a.y,b.y), "
		   "std::fmax(a.z,b.z)}; }\n";
	oss << "inline Vec4 maxV(Vec4 a, Vec4 b) noexcept { return {std::fmax(a.x,b.x), std::fmax(a.y,b.y), "
		   "std::fmax(a.z,b.z), std::fmax(a.w,b.w)}; }\n";
	oss << "inline float sat1(float x) noexcept { return std::fmin(std::fmax(x, 0.0f), 1.0f); }\n";
	oss << "inline Vec2 sat1(Vec2 x) noexcept { return {sat1(x.x), sat1(x.y)}; }\n";
	oss << "inline Vec3 sat1(Vec3 x) noexcept { return {sat1(x.x), sat1(x.y), sat1(x.z)}; }\n";
	oss << "inline Vec4 sat1(Vec4 x) noexcept { return {sat1(x.x), sat1(x.y), sat1(x.z), sat1(x.w)}; }\n";
	oss << "inline int32_t clamp1(int32_t x, int32_t lo, int32_t hi) noexcept { return minV(maxV(x, lo), hi); "
		   "}\n";
	oss << "inline float clamp1(float x, float lo, float hi) noexcept { return std::fmin(std::fmax(x, lo), "
		   "hi); }\n";
	oss << "inline Vec2 clamp1(Vec2 x, Vec2 lo, Vec2 hi) noexcept { return {clamp1(x.x,lo.x,hi.x), "
		   "clamp1(x.y,lo.y,hi.y)}; }\n";
	oss << "inline Vec3 clamp1(Vec3 x, Vec3 lo, Vec3 hi) noexcept { return {clamp1(x.x,lo.x,hi.x), "
		   "clamp1(x.y,lo.y,hi.y), clamp1(x.z,lo.z,hi.z)}; }\n";
	oss << "inline Vec4 clamp1(Vec4 x, Vec4 lo, Vec4 hi) noexcept { return {clamp1(x.x,lo.x,hi.x), "
		   "clamp1(x.y,lo.y,hi.y), clamp1(x.z,lo.z,hi.z), clamp1(x.w,lo.w,hi.w)}; }\n";
	oss << "inline float lerp1(float a, float b, float t) noexcept { return std::fmaf(t, b - a, a); }\n";
	oss << "inline Vec2 lerp1(Vec2 a, Vec2 b, Vec2 t) noexcept { return {lerp1(a.x,b.x,t.x), "
		   "lerp1(a.y,b.y,t.y)}; }\n";
	oss << "inline Vec3 lerp1(Vec3 a, Vec3 b, Vec3 t) noexcept { return {lerp1(a.x,b.x,t.x), "
		   "lerp1(a.y,b.y,t.y), lerp1(a.z,b.z,t.z)}; }\n";
	oss << "inline Vec4 lerp1(Vec4 a, Vec4 b, Vec4 t) noexcept { return {lerp1(a.x,b.x,t.x), "
		   "lerp1(a.y,b.y,t.y), lerp1(a.z,b.z,t.z), lerp1(a.w,b.w,t.w)}; }\n";
	oss << "inline float smooth1(float e0, float e1, float x) noexcept { const float t = sat1((x-e0)/(e1-e0)); "
		   "return t*t*(3.0f - 2.0f*t); }\n";
	oss << "inline Vec2 smooth1(Vec2 e0, Vec2 e1, Vec2 x) noexcept { return {smooth1(e0.x,e1.x,x.x), "
		   "smooth1(e0.y,e1.y,x.y)}; }\n";
	oss << "inline Vec3 smooth1(Vec3 e0, Vec3 e1, Vec3 x) noexcept { return {smooth1(e0.x,e1.x,x.x), "
		   "smooth1(e0.y,e1.y,x.y), smooth1(e0.z,e1.z,x.z)}; }\n";
	oss << "inline Vec4 smooth1(Vec4 e0, Vec4 e1, Vec4 x) noexcept { return {smooth1(e0.x,e1.x,x.x), "
		   "smooth1(e0.y,e1.y,x.y), smooth1(e0.z,e1.z,x.z), smooth1(e0.w,e1.w,x.w)}; }\n";
	oss << "inline float sqrtV(float x) noexcept { return std::sqrt(x); }\n";
	oss << "inline Vec2 sqrtV(Vec2 x) noexcept { return {std::sqrt(x.x), std::sqrt(x.y)}; }\n";
	oss << "inline Vec3 sqrtV(Vec3 x) noexcept { return {std::sqrt(x.x), std::sqrt(x.y), std::sqrt(x.z)}; }\n";
	oss << "inline Vec4 sqrtV(Vec4 x) noexcept { return {std::sqrt(x.x), std::sqrt(x.y), std::sqrt(x.z), "
		   "std::sqrt(x.w)}; }\n";
	oss << "inline float sinV(float x) noexcept { return std::sin(x); }\n";
	oss << "inline Vec2 sinV(Vec2 x) noexcept { return {std::sin(x.x), std::sin(x.y)}; }\n";
	oss << "inline Vec3 sinV(Vec3 x) noexcept { return {std::sin(x.x), std::sin(x.y), std::sin(x.z)}; }\n";
	oss << "inline Vec4 sinV(Vec4 x) noexcept { return {std::sin(x.x), std::sin(x.y), std::sin(x.z), "
		   "std::sin(x.w)}; }\n";
	oss << "inline float cosV(float x) noexcept { return std::cos(x); }\n";
	oss << "inline Vec2 cosV(Vec2 x) noexcept { return {std::cos(x.x), std::cos(x.y)}; }\n";
	oss << "inline Vec3 cosV(Vec3 x) noexcept { return {std::cos(x.x), std::cos(x.y), std::cos(x.z)}; }\n";
	oss << "inline Vec4 cosV(Vec4 x) noexcept { return {std::cos(x.x), std::cos(x.y), std::cos(x.z), "
		   "std::cos(x.w)}; }\n";
	oss << "inline float powV(float x, float y) noexcept { return std::pow(x, y); }\n";
	oss << "inline Vec2 powV(Vec2 x, Vec2 y) noexcept { return {std::pow(x.x, y.x), std::pow(x.y, y.y)}; }\n";
	oss << "inline Vec3 powV(Vec3 x, Vec3 y) noexcept { return {std::pow(x.x, y.x), std::pow(x.y, y.y), "
		   "std::pow(x.z, y.z)}; }\n";
	oss << "inline Vec4 powV(Vec4 x, Vec4 y) noexcept { return {std::pow(x.x, y.x), std::pow(x.y, y.y), "
		   "std::pow(x.z, y.z), std::pow(x.w, y.w)}; }\n";
	oss << "inline float expV(float x) noexcept { return std::exp(x); }\n";
	oss << "inline Vec2 expV(Vec2 x) noexcept { return {std::exp(x.x), std::exp(x.y)}; }\n";
	oss << "inline Vec3 expV(Vec3 x) noexcept { return {std::exp(x.x), std::exp(x.y), std::exp(x.z)}; }\n";
	oss << "inline Vec4 expV(Vec4 x) noexcept { return {std::exp(x.x), std::exp(x.y), std::exp(x.z), "
		   "std::exp(x.w)}; }\n";
	oss << "inline float logV(float x) noexcept { return std::log(x); }\n";
	oss << "inline Vec2 logV(Vec2 x) noexcept { return {std::log(x.x), std::log(x.y)}; }\n";
	oss << "inline Vec3 logV(Vec3 x) noexcept { return {std::log(x.x), std::log(x.y), std::log(x.z)}; }\n";
	oss << "inline Vec4 logV(Vec4 x) noexcept { return {std::log(x.x), std::log(x.y), std::log(x.z), "
		   "std::log(x.w)}; }\n";
	oss << "inline float floorV(float x) noexcept { return std::floor(x); }\n";
	oss << "inline Vec2 floorV(Vec2 x) noexcept { return {std::floor(x.x), std::floor(x.y)}; }\n";
	oss << "inline Vec3 floorV(Vec3 x) noexcept { return {std::floor(x.x), std::floor(x.y), std::floor(x.z)}; "
		   "}\n";
	oss << "inline Vec4 floorV(Vec4 x) noexcept { return {std::floor(x.x), std::floor(x.y), std::floor(x.z), "
		   "std::floor(x.w)}; }\n";
	oss << "inline float fractV(float x) noexcept { return x - std::floor(x); }\n";
	oss << "inline Vec2 fractV(Vec2 x) noexcept { return x - floorV(x); }\n";
	oss << "inline Vec3 fractV(Vec3 x) noexcept { return x - floorV(x); }\n";
	oss << "inline Vec4 fractV(Vec4 x) noexcept { return x - floorV(x); }\n\n";

	oss << "struct " << fn << "Inputs {\n";
	if ( compiled.inputLayout.empty() )
		oss << "\tuint32_t _dummy = 0u;\n";
	for ( const PortSlotLayout& s : compiled.inputLayout )
		oss << "\t" << detail::cppTypeName( s.type ) << " in_" << s.slotIndex << "{};\n";
	oss << "};\n\n";

	oss << "struct " << fn << "Outputs {\n";
	for ( const PortSlotLayout& s : compiled.outputLayout )
		oss << "\t" << detail::cppTypeName( s.type ) << " out_" << s.slotIndex << "{};\n";
	oss << "};\n\n";

	oss << "inline void eval_" << fn << "(const " << fn << "Inputs& in, " << fn << "Outputs& out) noexcept {\n";
	if ( compiled.inputLayout.empty() )
		oss << "\t(void)in;\n";
	std::vector<uint32_t> useCounts( compiled.nodes.size(), 0u );
	for ( const CompiledNode& cn : compiled.nodes ) {
		for ( uint8_t k = 0u; k < cn.argCount; ++k ) {
			if ( cn.argIndices[k] < useCounts.size() )
				++useCounts[cn.argIndices[k]];
		}
	}

	for ( size_t i = 0u; i < compiled.nodes.size(); ++i ) {
		const CompiledNode& cn = compiled.nodes[i];
		const std::string v = "v" + std::to_string( i );
		const std::string ty = detail::cppTypeName( cn.outType );
		auto a = [&]( uint32_t k ) { return "v" + std::to_string( cn.argIndices[k] ); };
		auto ap = [&]( uint32_t k ) {
			return detail::cppPromotedArg( compiled, cn.argIndices[k], cn.outType );
		};

		if ( cgCfg.emitDebugComments )
			oss << "\t// node " << cn.originalNodeId << "\n";

		switch ( cn.op ) {
			case IrOp::Constant:
				oss << "\tconst " << ty << " " << v << " = " << detail::formatCppConst( cn.constValue )
					<< ";\n";
				break;
			case IrOp::Input:
				oss << "\tconst " << ty << " " << v << " = in.in_" << cn.slotIndex << ";\n";
				break;
			case IrOp::Output:
				oss << "\tout.out_" << cn.slotIndex << " = " << a( 0u ) << ";\n";
				break;
			case IrOp::Add:
				oss << "\tconst " << ty << " " << v << " = " << ap( 0u ) << " + " << ap( 1u ) << ";\n";
				break;
			case IrOp::Sub:
				oss << "\tconst " << ty << " " << v << " = " << ap( 0u ) << " - " << ap( 1u ) << ";\n";
				break;
			case IrOp::Mul:
				oss << "\tconst " << ty << " " << v << " = " << ap( 0u ) << " * " << ap( 1u ) << ";\n";
				break;
			case IrOp::Div:
				oss << "\tconst " << ty << " " << v << " = " << ap( 0u ) << " / " << ap( 1u ) << ";\n";
				break;
			case IrOp::Fma:
				oss << "\tconst " << ty << " " << v << " = fmaV(" << ap( 0u ) << ", " << ap( 1u ) << ", "
					<< ap( 2u ) << ");\n";
				break;
			case IrOp::Neg:
				oss << "\tconst " << ty << " " << v << " = -" << a( 0u ) << ";\n";
				break;
			case IrOp::Abs:
				oss << "\tconst " << ty << " " << v << " = absV(" << a( 0u ) << ");\n";
				break;
			case IrOp::Min:
				oss << "\tconst " << ty << " " << v << " = minV(" << ap( 0u ) << ", " << ap( 1u ) << ");\n";
				break;
			case IrOp::Max:
				oss << "\tconst " << ty << " " << v << " = maxV(" << ap( 0u ) << ", " << ap( 1u ) << ");\n";
				break;
			case IrOp::Clamp:
				oss << "\tconst " << ty << " " << v << " = clamp1(" << ap( 0u ) << ", " << ap( 1u ) << ", "
					<< ap( 2u ) << ");\n";
				break;
			case IrOp::Lerp:
				oss << "\tconst " << ty << " " << v << " = lerp1(" << ap( 0u ) << ", " << ap( 1u ) << ", "
					<< ap( 2u ) << ");\n";
				break;
			case IrOp::Saturate:
				oss << "\tconst " << ty << " " << v << " = sat1(" << a( 0u ) << ");\n";
				break;
			case IrOp::SmoothStep:
				oss << "\tconst " << ty << " " << v << " = smooth1(" << ap( 0u ) << ", " << ap( 1u ) << ", "
					<< ap( 2u ) << ");\n";
				break;
			case IrOp::Sqrt:
				oss << "\tconst " << ty << " " << v << " = sqrtV(" << a( 0u ) << ");\n";
				break;
			case IrOp::Sin:
				oss << "\tconst " << ty << " " << v << " = sinV(" << a( 0u ) << ");\n";
				break;
			case IrOp::Cos:
				oss << "\tconst " << ty << " " << v << " = cosV(" << a( 0u ) << ");\n";
				break;
			case IrOp::Pow:
				oss << "\tconst " << ty << " " << v << " = powV(" << ap( 0u ) << ", " << ap( 1u ) << ");\n";
				break;
			case IrOp::Exp:
				oss << "\tconst " << ty << " " << v << " = expV(" << a( 0u ) << ");\n";
				break;
			case IrOp::Log:
				oss << "\tconst " << ty << " " << v << " = logV(" << a( 0u ) << ");\n";
				break;
			case IrOp::Floor:
				oss << "\tconst " << ty << " " << v << " = floorV(" << a( 0u ) << ");\n";
				break;
			case IrOp::Fract:
				oss << "\tconst " << ty << " " << v << " = fractV(" << a( 0u ) << ");\n";
				break;
			case IrOp::Dot:
				oss << "\tconst float " << v << " = dotV(" << a( 0u ) << ", " << a( 1u ) << ");\n";
				break;
			case IrOp::Cross:
				oss << "\tconst Vec3 " << v << " = {std::fmaf(" << a( 0u ) << ".y, " << a( 1u ) << ".z, -("
					<< a( 0u ) << ".z * " << a( 1u ) << ".y)), std::fmaf(" << a( 0u ) << ".z, " << a( 1u )
					<< ".x, -(" << a( 0u ) << ".x * " << a( 1u ) << ".z)), std::fmaf(" << a( 0u ) << ".x, "
					<< a( 1u ) << ".y, -(" << a( 0u ) << ".y * " << a( 1u ) << ".x))};\n";
				break;
			case IrOp::Length:
				oss << "\tconst float " << v << " = lenV(" << a( 0u ) << ");\n";
				break;
			case IrOp::Normalize:
				oss << "\tconst " << ty << " " << v << " = normalizeV(" << a( 0u ) << ");\n";
				break;
			case IrOp::Reflect:
				oss << "\tconst " << ty << " " << v << " = reflectV(" << a( 0u ) << ", " << a( 1u ) << ");\n";
				break;
			case IrOp::MakeFloat2:
				oss << "\tconst Vec2 " << v << " = {" << a( 0u ) << ", " << a( 1u ) << "};\n";
				break;
			case IrOp::MakeFloat3:
				oss << "\tconst Vec3 " << v << " = {" << a( 0u ) << ", " << a( 1u ) << ", " << a( 2u )
					<< "};\n";
				break;
			case IrOp::MakeFloat4:
				oss << "\tconst Vec4 " << v << " = {" << a( 0u ) << ", " << a( 1u ) << ", " << a( 2u ) << ", "
					<< a( 3u ) << "};\n";
				break;
			case IrOp::SwizzleX: {
				const PortType srcType = compiled.nodes[cn.argIndices[0]].outType;
				oss << "\tconst float " << v << " = " << a( 0u ) << ( srcType == PortType::Float ? "" : ".x" )
					<< ";\n";
				break;
			}
			case IrOp::SwizzleY:
				oss << "\tconst float " << v << " = " << a( 0u ) << ".y;\n";
				break;
			case IrOp::SwizzleZ:
				oss << "\tconst float " << v << " = " << a( 0u ) << ".z;\n";
				break;
			case IrOp::SwizzleW:
				oss << "\tconst float " << v << " = " << a( 0u ) << ".w;\n";
				break;
			case IrOp::Less:
				oss << "\tconst bool " << v << " = (" << a( 0u ) << " < " << a( 1u ) << ");\n";
				break;
			case IrOp::LessEq:
				oss << "\tconst bool " << v << " = (" << a( 0u ) << " <= " << a( 1u ) << ");\n";
				break;
			case IrOp::Greater:
				oss << "\tconst bool " << v << " = (" << a( 0u ) << " > " << a( 1u ) << ");\n";
				break;
			case IrOp::GreaterEq:
				oss << "\tconst bool " << v << " = (" << a( 0u ) << " >= " << a( 1u ) << ");\n";
				break;
			case IrOp::Equal:
				oss << "\tconst bool " << v << " = (" << a( 0u ) << " == " << a( 1u ) << ");\n";
				break;
			case IrOp::And:
				oss << "\tconst bool " << v << " = (" << a( 0u ) << " && " << a( 1u ) << ");\n";
				break;
			case IrOp::Or:
				oss << "\tconst bool " << v << " = (" << a( 0u ) << " || " << a( 1u ) << ");\n";
				break;
			case IrOp::Not:
				oss << "\tconst bool " << v << " = (!" << a( 0u ) << ");\n";
				break;
			case IrOp::Select:
				oss << "\tconst " << ty << " " << v << " = " << a( 0u ) << " ? " << a( 1u ) << " : " << a( 2u )
					<< ";\n";
				break;
			case IrOp::SubgraphCall:
			case IrOp::ShaderNodeScript:
				return graphErr<std::string>( GraphError::ForbiddenOslScriptNode,
											  "invalid unflattened or forbidden node in C++ backend" );
		}
		if ( cn.op != IrOp::Output && useCounts[i] == 0u )
			oss << "\t(void)" << v << ";\n";
	}

	oss << "}\n} // namespace generated_" << fn << "\n";
	std::string src = oss.str();
	if ( src.size() > cgCfg.maxEmittedSourceBytes ) {
		return graphErr<std::string>( GraphError::CodegenLimitExceeded,
									  "emitted C++ source exceeds max_emitted_source_bytes" );
	}
	return graphOk<std::string>( std::move( src ) );
}

// Emits native Metal 3.1 inline surface helper + [[kernel]] compute shader
// ready for live MTLDevice newLibraryWithSource: compilation under -Werror.
[[nodiscard]] inline GraphResult<std::string>
emitNativeMetal( const CompiledGraphIr& compiled,
				 const NodeGraphDebuggerAndGpuBackendConfig::CodegenConfig& cgCfg ) {
	const std::string fn = detail::sanitizeIdent( compiled.name );
	std::ostringstream oss;
	oss << "// Generated by OrraMetal Frontier NodeGraph Native Metal " << cgCfg.metalLanguageVersionMajor
		<< "." << cgCfg.metalLanguageVersionMinor << " Backend\n";
	oss << "#include <metal_stdlib>\nusing namespace metal;\n\n";

	oss << "struct " << fn << "Input {\n";
	if ( compiled.inputLayout.empty() )
		oss << "\tuint _dummy;\n";
	for ( const PortSlotLayout& s : compiled.inputLayout )
		oss << "\t" << detail::mslTypeName( s.type, true ) << " in_" << s.slotIndex << ";\n";
	oss << "};\n\n";

	oss << "struct " << fn << "Output {\n";
	for ( const PortSlotLayout& s : compiled.outputLayout )
		oss << "\t" << detail::mslTypeName( s.type, true ) << " out_" << s.slotIndex << ";\n";
	oss << "};\n\n";

	// Shared surface/compute inline evaluation function (composable inside surface/fragment shaders).
	oss << "inline " << fn << "Output " << fn << "_eval(const " << fn << "Input in) {\n";
	oss << "\t" << fn << "Output out = {};\n";
	if ( compiled.inputLayout.empty() )
		oss << "\t(void)in;\n";
	std::vector<uint32_t> mslUseCounts( compiled.nodes.size(), 0u );
	for ( const CompiledNode& cn : compiled.nodes ) {
		for ( uint8_t k = 0u; k < cn.argCount; ++k ) {
			if ( cn.argIndices[k] < mslUseCounts.size() )
				++mslUseCounts[cn.argIndices[k]];
		}
	}

	for ( size_t i = 0u; i < compiled.nodes.size(); ++i ) {
		const CompiledNode& cn = compiled.nodes[i];
		const std::string v = "v" + std::to_string( i );
		const std::string ty = detail::mslTypeName( cn.outType, false );
		auto a = [&]( uint32_t k ) { return "v" + std::to_string( cn.argIndices[k] ); };
		auto ap = [&]( uint32_t k ) {
			return detail::mslPromotedArg( compiled, cn.argIndices[k], cn.outType );
		};

		if ( cgCfg.emitDebugComments )
			oss << "\t// node " << cn.originalNodeId << "\n";

		switch ( cn.op ) {
			case IrOp::Constant:
				oss << "\tconst " << ty << " " << v << " = " << detail::formatMslConst( cn.constValue )
					<< ";\n";
				break;
			case IrOp::Input:
				if ( cn.outType == PortType::Bool )
					oss << "\tconst bool " << v << " = (in.in_" << cn.slotIndex << " != 0u);\n";
				else
					oss << "\tconst " << ty << " " << v << " = in.in_" << cn.slotIndex << ";\n";
				break;
			case IrOp::Output:
				if ( cn.outType == PortType::Bool )
					oss << "\tout.out_" << cn.slotIndex << " = " << a( 0u ) << " ? 1u : 0u;\n";
				else
					oss << "\tout.out_" << cn.slotIndex << " = " << a( 0u ) << ";\n";
				break;
			case IrOp::Add:
				oss << "\tconst " << ty << " " << v << " = (" << ap( 0u ) << " + " << ap( 1u ) << ");\n";
				break;
			case IrOp::Sub:
				oss << "\tconst " << ty << " " << v << " = (" << ap( 0u ) << " - " << ap( 1u ) << ");\n";
				break;
			case IrOp::Mul:
				oss << "\tconst " << ty << " " << v << " = (" << ap( 0u ) << " * " << ap( 1u ) << ");\n";
				break;
			case IrOp::Div:
				oss << "\tconst " << ty << " " << v << " = (" << ap( 0u ) << " / " << ap( 1u ) << ");\n";
				break;
			case IrOp::Fma:
				oss << "\tconst " << ty << " " << v << " = fma(" << ap( 0u ) << ", " << ap( 1u ) << ", "
					<< ap( 2u ) << ");\n";
				break;
			case IrOp::Neg:
				oss << "\tconst " << ty << " " << v << " = (-" << a( 0u ) << ");\n";
				break;
			case IrOp::Abs:
				oss << "\tconst " << ty << " " << v << " = abs(" << a( 0u ) << ");\n";
				break;
			case IrOp::Min:
				oss << "\tconst " << ty << " " << v << " = min(" << ap( 0u ) << ", " << ap( 1u ) << ");\n";
				break;
			case IrOp::Max:
				oss << "\tconst " << ty << " " << v << " = max(" << ap( 0u ) << ", " << ap( 1u ) << ");\n";
				break;
			case IrOp::Clamp:
				oss << "\tconst " << ty << " " << v << " = min(max(" << ap( 0u ) << ", " << ap( 1u ) << "), "
					<< ap( 2u ) << ");\n";
				break;
			case IrOp::Lerp:
				oss << "\tconst " << ty << " " << v << " = fma(" << ap( 2u ) << ", (" << ap( 1u ) << " - "
					<< ap( 0u ) << "), " << ap( 0u ) << ");\n";
				break;
			case IrOp::Saturate:
				oss << "\tconst " << ty << " " << v << " = saturate(" << a( 0u ) << ");\n";
				break;
			case IrOp::SmoothStep:
				oss << "\tconst " << ty << " " << v << " = smoothstep(" << ap( 0u ) << ", " << ap( 1u ) << ", "
					<< ap( 2u ) << ");\n";
				break;
			case IrOp::Sqrt:
				oss << "\tconst " << ty << " " << v << " = sqrt(" << a( 0u ) << ");\n";
				break;
			case IrOp::Sin:
				oss << "\tconst " << ty << " " << v << " = sin(" << a( 0u ) << ");\n";
				break;
			case IrOp::Cos:
				oss << "\tconst " << ty << " " << v << " = cos(" << a( 0u ) << ");\n";
				break;
			case IrOp::Pow:
				oss << "\tconst " << ty << " " << v << " = pow(" << ap( 0u ) << ", " << ap( 1u ) << ");\n";
				break;
			case IrOp::Exp:
				oss << "\tconst " << ty << " " << v << " = exp(" << a( 0u ) << ");\n";
				break;
			case IrOp::Log:
				oss << "\tconst " << ty << " " << v << " = log(" << a( 0u ) << ");\n";
				break;
			case IrOp::Floor:
				oss << "\tconst " << ty << " " << v << " = floor(" << a( 0u ) << ");\n";
				break;
			case IrOp::Fract:
				oss << "\tconst " << ty << " " << v << " = (" << a( 0u ) << " - floor(" << a( 0u ) << "));\n";
				break;
			case IrOp::Dot: {
				const PortType at = compiled.nodes[cn.argIndices[0]].outType;
				const std::string p0 = a( 0u );
				const std::string p1 = a( 1u );
				if ( at == PortType::Float )
					oss << "\tconst float " << v << " = (" << p0 << " * " << p1 << ");\n";
				else if ( at == PortType::Float2 )
					oss << "\tconst float " << v << " = fma(" << p0 << ".x, " << p1 << ".x, " << p0 << ".y * "
						<< p1 << ".y);\n";
				else if ( at == PortType::Float3 )
					oss << "\tconst float " << v << " = fma(" << p0 << ".x, " << p1 << ".x, fma(" << p0
						<< ".y, " << p1 << ".y, " << p0 << ".z * " << p1 << ".z));\n";
				else
					oss << "\tconst float " << v << " = fma(" << p0 << ".x, " << p1 << ".x, fma(" << p0
						<< ".y, " << p1 << ".y, fma(" << p0 << ".z, " << p1 << ".z, " << p0 << ".w * " << p1
						<< ".w)));\n";
				break;
			}
			case IrOp::Cross:
				oss << "\tconst float3 " << v << " = float3(fma(" << a( 0u ) << ".y, " << a( 1u ) << ".z, -("
					<< a( 0u ) << ".z * " << a( 1u ) << ".y)), fma(" << a( 0u ) << ".z, " << a( 1u ) << ".x, -("
					<< a( 0u ) << ".x * " << a( 1u ) << ".z)), fma(" << a( 0u ) << ".x, " << a( 1u ) << ".y, -("
					<< a( 0u ) << ".y * " << a( 1u ) << ".x)));\n";
				break;
			case IrOp::Length: {
				const PortType at = compiled.nodes[cn.argIndices[0]].outType;
				const std::string p0 = a( 0u );
				if ( at == PortType::Float2 )
					oss << "\tconst float " << v << " = sqrt(fma(" << p0 << ".x, " << p0 << ".x, " << p0
						<< ".y * " << p0 << ".y));\n";
				else if ( at == PortType::Float3 )
					oss << "\tconst float " << v << " = sqrt(fma(" << p0 << ".x, " << p0 << ".x, fma(" << p0
						<< ".y, " << p0 << ".y, " << p0 << ".z * " << p0 << ".z)));\n";
				else if ( at == PortType::Float4 )
					oss << "\tconst float " << v << " = sqrt(fma(" << p0 << ".x, " << p0 << ".x, fma(" << p0
						<< ".y, " << p0 << ".y, fma(" << p0 << ".z, " << p0 << ".z, " << p0 << ".w * " << p0
						<< ".w))));\n";
				else
					oss << "\tconst float " << v << " = abs(" << p0 << ");\n";
				break;
			}
			case IrOp::Normalize:
				if ( cn.outType == PortType::Float )
					oss << "\tconst float " << v << " = (" << a( 0u ) << " > 0.0f ? 1.0f : (" << a( 0u )
						<< " < 0.0f ? -1.0f : 0.0f));\n";
				else
					oss << "\tconst " << ty << " " << v << " = normalize(" << a( 0u ) << ");\n";
				break;
			case IrOp::Reflect:
				if ( cn.outType == PortType::Float )
					oss << "\tconst float " << v << " = (" << a( 0u ) << " - (" << a( 1u ) << " * (2.0f * ("
						<< a( 0u ) << " * " << a( 1u ) << "))));\n";
				else
					oss << "\tconst " << ty << " " << v << " = reflect(" << a( 0u ) << ", " << a( 1u )
						<< ");\n";
				break;
			case IrOp::MakeFloat2:
				oss << "\tconst float2 " << v << " = float2(" << a( 0u ) << ", " << a( 1u ) << ");\n";
				break;
			case IrOp::MakeFloat3:
				oss << "\tconst float3 " << v << " = float3(" << a( 0u ) << ", " << a( 1u ) << ", " << a( 2u )
					<< ");\n";
				break;
			case IrOp::MakeFloat4:
				oss << "\tconst float4 " << v << " = float4(" << a( 0u ) << ", " << a( 1u ) << ", " << a( 2u )
					<< ", " << a( 3u ) << ");\n";
				break;
			case IrOp::SwizzleX: {
				const PortType srcType = compiled.nodes[cn.argIndices[0]].outType;
				oss << "\tconst float " << v << " = " << a( 0u ) << ( srcType == PortType::Float ? "" : ".x" )
					<< ";\n";
				break;
			}
			case IrOp::SwizzleY:
				oss << "\tconst float " << v << " = " << a( 0u ) << ".y;\n";
				break;
			case IrOp::SwizzleZ:
				oss << "\tconst float " << v << " = " << a( 0u ) << ".z;\n";
				break;
			case IrOp::SwizzleW:
				oss << "\tconst float " << v << " = " << a( 0u ) << ".w;\n";
				break;
			case IrOp::Less:
				oss << "\tconst bool " << v << " = (" << a( 0u ) << " < " << a( 1u ) << ");\n";
				break;
			case IrOp::LessEq:
				oss << "\tconst bool " << v << " = (" << a( 0u ) << " <= " << a( 1u ) << ");\n";
				break;
			case IrOp::Greater:
				oss << "\tconst bool " << v << " = (" << a( 0u ) << " > " << a( 1u ) << ");\n";
				break;
			case IrOp::GreaterEq:
				oss << "\tconst bool " << v << " = (" << a( 0u ) << " >= " << a( 1u ) << ");\n";
				break;
			case IrOp::Equal:
				oss << "\tconst bool " << v << " = (" << a( 0u ) << " == " << a( 1u ) << ");\n";
				break;
			case IrOp::And:
				oss << "\tconst bool " << v << " = (" << a( 0u ) << " && " << a( 1u ) << ");\n";
				break;
			case IrOp::Or:
				oss << "\tconst bool " << v << " = (" << a( 0u ) << " || " << a( 1u ) << ");\n";
				break;
			case IrOp::Not:
				oss << "\tconst bool " << v << " = (!" << a( 0u ) << ");\n";
				break;
			case IrOp::Select:
				oss << "\tconst " << ty << " " << v << " = (" << a( 0u ) << " ? " << a( 1u ) << " : " << a( 2u )
					<< ");\n";
				break;
			case IrOp::SubgraphCall:
			case IrOp::ShaderNodeScript:
				return graphErr<std::string>( GraphError::ForbiddenOslScriptNode,
											  "invalid unflattened or forbidden node in Metal backend" );
		}
		if ( cn.op != IrOp::Output && mslUseCounts[i] == 0u )
			oss << "\t(void)" << v << ";\n";
	}

	oss << "\treturn out;\n}\n\n";

	// Native Metal 3.1 compute kernel entry point.
	oss << "kernel void " << fn << "_kernel(\n";
	oss << "\tdevice const " << fn << "Input* inputs [[buffer(0)]],\n";
	oss << "\tdevice " << fn << "Output* outputs [[buffer(1)]],\n";
	oss << "\tconstant uint& count [[buffer(2)]],\n";
	oss << "\tuint gid [[thread_position_in_grid]]) {\n";
	oss << "\tif (gid >= count) { return; }\n";
	oss << "\toutputs[gid] = " << fn << "_eval(inputs[gid]);\n";
	oss << "}\n";

	std::string src = oss.str();
	if ( src.size() > cgCfg.maxEmittedSourceBytes ) {
		return graphErr<std::string>( GraphError::CodegenLimitExceeded,
									  "emitted Metal source exceeds max_emitted_source_bytes" );
	}
	return graphOk<std::string>( std::move( src ) );
}

// ============================================================================
// 6. Semantic IR Graph Diff & Studio Binding Migration (Layout-Independent)
// ============================================================================

enum class GraphDiffKind : uint8_t {
	NodeAdded = 0,
	NodeRemoved = 1,
	NodeOpChanged = 2,
	NodeTypeChanged = 3,
	NodeConstantChanged = 4,
	NodeSlotChanged = 5,
	NodeSubgraphChanged = 6,
	EdgeAdded = 7,
	EdgeRemoved = 8,
	EdgeRewired = 9,
	VisualLayoutMoved = 10, // Only emitted if diff.ignore_visual_layout == false
};

struct GraphDiffEntry {
	GraphDiffKind kind = GraphDiffKind::NodeAdded;
	uint32_t nodeId = kInvalidIrId;
	uint32_t oldSrcNodeId = kInvalidIrId;
	uint32_t newSrcNodeId = kInvalidIrId;
	uint16_t dstPort = 0u;
	std::string description{};
};

struct GraphDiffReport {
	std::vector<GraphDiffEntry> entries{};
	uint32_t ignoredVisualChanges = 0u;

	[[nodiscard]] bool isSemanticallyIdentical() const noexcept { return entries.empty(); }
};

namespace detail {

[[nodiscard]] inline GraphResult<engine::fx::Unit>
diffGraphIrInto( const GraphIr& before, const GraphIr& after,
				 const NodeGraphDebuggerAndGpuBackendConfig::DiffConfig& cfg, const std::string& scopePrefix,
				 GraphDiffReport& rep ) {
	auto pushEntry = [&]( GraphDiffEntry e ) -> bool {
		if ( rep.entries.size() >= cfg.maxDiffEntries )
			return false;
		if ( !scopePrefix.empty() )
			e.description = scopePrefix + e.description;
		rep.entries.push_back( std::move( e ) );
		return true;
	};

	auto findNode = []( const GraphIr& g, uint32_t id ) -> const IrNode* {
		for ( const IrNode& n : g.nodes ) {
			if ( n.id == id )
				return &n;
		}
		return nullptr;
	};

	// Deterministic node ID ordering.
	std::vector<uint32_t> allNodeIds;
	allNodeIds.reserve( before.nodes.size() + after.nodes.size() );
	for ( const IrNode& n : before.nodes )
		allNodeIds.push_back( n.id );
	for ( const IrNode& n : after.nodes )
		allNodeIds.push_back( n.id );
	std::sort( allNodeIds.begin(), allNodeIds.end() );
	allNodeIds.erase( std::unique( allNodeIds.begin(), allNodeIds.end() ), allNodeIds.end() );

	for ( const uint32_t id : allNodeIds ) {
		const IrNode* bn = findNode( before, id );
		const IrNode* an = findNode( after, id );
		if ( bn == nullptr && an != nullptr ) {
			if ( !pushEntry( GraphDiffEntry{ GraphDiffKind::NodeAdded, id, kInvalidIrId, kInvalidIrId, 0u,
											 "added node " + std::to_string( id ) } ) ) {
				return graphErr<engine::fx::Unit>( GraphError::BudgetExceeded, "max_diff_entries exceeded" );
			}
			continue;
		}
		if ( bn != nullptr && an == nullptr ) {
			if ( !pushEntry( GraphDiffEntry{ GraphDiffKind::NodeRemoved, id, kInvalidIrId, kInvalidIrId, 0u,
											 "removed node " + std::to_string( id ) } ) ) {
				return graphErr<engine::fx::Unit>( GraphError::BudgetExceeded, "max_diff_entries exceeded" );
			}
			continue;
		}

		// Compare semantic node properties (explicitly independent of canvasX / canvasY).
		if ( bn->op != an->op ) {
			if ( !pushEntry( GraphDiffEntry{ GraphDiffKind::NodeOpChanged, id, kInvalidIrId, kInvalidIrId, 0u,
											 "node op changed" } ) ) {
				return graphErr<engine::fx::Unit>( GraphError::BudgetExceeded, "max_diff_entries exceeded" );
			}
		}
		if ( bn->outType != an->outType ) {
			if ( !pushEntry( GraphDiffEntry{ GraphDiffKind::NodeTypeChanged, id, kInvalidIrId, kInvalidIrId, 0u,
											 "node output type changed" } ) ) {
				return graphErr<engine::fx::Unit>( GraphError::BudgetExceeded, "max_diff_entries exceeded" );
			}
		}
		if ( ( bn->op == IrOp::Constant && an->op == IrOp::Constant ) &&
			 !bn->constValue.bitExactEquals( an->constValue ) ) {
			if ( !pushEntry( GraphDiffEntry{ GraphDiffKind::NodeConstantChanged, id, kInvalidIrId, kInvalidIrId,
											 0u, "constant value changed" } ) ) {
				return graphErr<engine::fx::Unit>( GraphError::BudgetExceeded, "max_diff_entries exceeded" );
			}
		}
		if ( ( bn->op == IrOp::Input || bn->op == IrOp::Output ) && bn->slotIndex != an->slotIndex ) {
			if ( !pushEntry( GraphDiffEntry{ GraphDiffKind::NodeSlotChanged, id, kInvalidIrId, kInvalidIrId,
											 an->slotIndex, "I/O slot index changed" } ) ) {
				return graphErr<engine::fx::Unit>( GraphError::BudgetExceeded, "max_diff_entries exceeded" );
			}
		}
		if ( bn->op == IrOp::SubgraphCall && bn->subgraphIndex != an->subgraphIndex ) {
			if ( !pushEntry( GraphDiffEntry{ GraphDiffKind::NodeSubgraphChanged, id, kInvalidIrId, kInvalidIrId,
											 0u, "subgraph reference changed" } ) ) {
				return graphErr<engine::fx::Unit>( GraphError::BudgetExceeded, "max_diff_entries exceeded" );
			}
		}
		if ( bn->canvasX != an->canvasX || bn->canvasY != an->canvasY ||
			 bn->visualGroupId != an->visualGroupId ) {
			if ( cfg.ignoreVisualLayout ) {
				++rep.ignoredVisualChanges;
			} else if ( !pushEntry( GraphDiffEntry{ GraphDiffKind::VisualLayoutMoved, id, kInvalidIrId,
													kInvalidIrId, 0u, "visual canvas position changed" } ) ) {
				return graphErr<engine::fx::Unit>( GraphError::BudgetExceeded, "max_diff_entries exceeded" );
			}
		}
	}

	// Compare edges grouped by destination (dstNodeId, dstPort) so rewiring is cleanly detected!
	struct DstKey {
		uint32_t dstNodeId = 0u;
		uint16_t dstPort = 0u;
		bool operator<( const DstKey& o ) const noexcept {
			return dstNodeId != o.dstNodeId ? ( dstNodeId < o.dstNodeId ) : ( dstPort < o.dstPort );
		}
		bool operator==( const DstKey& o ) const noexcept = default;
	};

	std::vector<DstKey> allDstKeys;
	allDstKeys.reserve( before.edges.size() + after.edges.size() );
	for ( const IrEdge& e : before.edges )
		allDstKeys.push_back( DstKey{ e.dstNodeId, e.dstPort } );
	for ( const IrEdge& e : after.edges )
		allDstKeys.push_back( DstKey{ e.dstNodeId, e.dstPort } );
	std::sort( allDstKeys.begin(), allDstKeys.end() );
	allDstKeys.erase( std::unique( allDstKeys.begin(), allDstKeys.end() ), allDstKeys.end() );

	auto findEdgeByDst = []( const GraphIr& g, DstKey k ) -> const IrEdge* {
		for ( const IrEdge& e : g.edges ) {
			if ( e.dstNodeId == k.dstNodeId && e.dstPort == k.dstPort )
				return &e;
		}
		return nullptr;
	};

	for ( const DstKey& k : allDstKeys ) {
		const IrEdge* be = findEdgeByDst( before, k );
		const IrEdge* ae = findEdgeByDst( after, k );
		if ( be == nullptr && ae != nullptr ) {
			if ( !pushEntry( GraphDiffEntry{ GraphDiffKind::EdgeAdded, k.dstNodeId, kInvalidIrId, ae->srcNodeId,
											 k.dstPort, "port edge added" } ) ) {
				return graphErr<engine::fx::Unit>( GraphError::BudgetExceeded, "max_diff_entries exceeded" );
			}
		} else if ( be != nullptr && ae == nullptr ) {
			if ( !pushEntry( GraphDiffEntry{ GraphDiffKind::EdgeRemoved, k.dstNodeId, be->srcNodeId,
											 kInvalidIrId, k.dstPort, "port edge removed" } ) ) {
				return graphErr<engine::fx::Unit>( GraphError::BudgetExceeded, "max_diff_entries exceeded" );
			}
		} else if ( be != nullptr && ae != nullptr &&
					( be->srcNodeId != ae->srcNodeId || be->srcPort != ae->srcPort ) ) {
			if ( !pushEntry( GraphDiffEntry{ GraphDiffKind::EdgeRewired, k.dstNodeId, be->srcNodeId,
											 ae->srcNodeId, k.dstPort, "port edge rewired" } ) ) {
				return graphErr<engine::fx::Unit>( GraphError::BudgetExceeded, "max_diff_entries exceeded" );
			}
		}
	}

	// Recursively compare embedded subgraphs so nested constant/topology edits are never missed!
	const size_t maxSub = std::max( before.subgraphs.size(), after.subgraphs.size() );
	for ( size_t si = 0u; si < maxSub; ++si ) {
		if ( si >= before.subgraphs.size() ) {
			if ( !pushEntry( GraphDiffEntry{ GraphDiffKind::NodeSubgraphChanged, uint32_t( si ), kInvalidIrId,
											 kInvalidIrId, 0u,
											 "added subgraph[" + std::to_string( si ) + "]" } ) ) {
				return graphErr<engine::fx::Unit>( GraphError::BudgetExceeded, "max_diff_entries exceeded" );
			}
		} else if ( si >= after.subgraphs.size() ) {
			if ( !pushEntry( GraphDiffEntry{ GraphDiffKind::NodeSubgraphChanged, uint32_t( si ), kInvalidIrId,
											 kInvalidIrId, 0u,
											 "removed subgraph[" + std::to_string( si ) + "]" } ) ) {
				return graphErr<engine::fx::Unit>( GraphError::BudgetExceeded, "max_diff_entries exceeded" );
			}
		} else {
			auto subRes = diffGraphIrInto( before.subgraphs[si], after.subgraphs[si], cfg,
										   scopePrefix + "subgraph[" + std::to_string( si ) + "]: ", rep );
			if ( !subRes )
				return subRes;
		}
	}

	return graphOk<engine::fx::Unit>( engine::fx::Unit{} );
}

} // namespace detail

[[nodiscard]] inline GraphResult<GraphDiffReport>
diffGraphIr( const GraphIr& before, const GraphIr& after,
			 const NodeGraphDebuggerAndGpuBackendConfig::DiffConfig& cfg ) {
	GraphDiffReport rep{};
	if ( auto res = detail::diffGraphIrInto( before, after, cfg, "", rep ); !res )
		return GraphResult<GraphDiffReport>::failure( std::move( res ).error() );
	return graphOk<GraphDiffReport>( std::move( rep ) );
}

// Studio migration helper: migrates persistent debugger breakpoints / parameter overrides across graph
// versions.
struct GraphNodeBinding {
	uint32_t nodeId = 0u;
	PortType expectedType = PortType::Float;
	std::string bindingTag{};
};

struct GraphMigrationReport {
	std::vector<GraphNodeBinding> preserved{};
	std::vector<GraphNodeBinding> droppedRemoved{};
	std::vector<GraphNodeBinding> needsRebindTypeChanged{};
};

[[nodiscard]] inline GraphMigrationReport migrateGraphBindings( const GraphIr& after,
																std::span<const GraphNodeBinding> bindings ) {
	GraphMigrationReport report{};
	for ( const GraphNodeBinding& b : bindings ) {
		const IrNode* found = nullptr;
		for ( const IrNode& n : after.nodes ) {
			if ( n.id == b.nodeId ) {
				found = &n;
				break;
			}
		}
		if ( found == nullptr )
			report.droppedRemoved.push_back( b );
		else if ( found->outType != b.expectedType )
			report.needsRebindTypeChanged.push_back( b );
		else
			report.preserved.push_back( b );
	}
	return report;
}

} // namespace engine::graph::frontier
