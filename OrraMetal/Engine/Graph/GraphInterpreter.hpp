#pragma once

#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Graph/GraphCompiler.hpp"
#include "Engine/Scripting/OrraScriptCompiler.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <optional>
#include <simd/simd.h>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace engine::graph {

// ============================================================================
// Bit-Exact IEEE-754 FP32 Columnar SSA Interpreter & Reverse-Mode AD Evaluator
//
// Replaces Engine/Graph/interpret.py and preview.py's sample/column runtime.
//   - Follows the optimized SSA IR (matching compiled C++ rounding points).
//   - Single-rounding std::fmaf / simd::fma parity across fma/fms/fnma/mix/curve.
//   - Resting-state Blend & SpringBank matrix-exponential pre-pass.
//   - Full per-wire ir_origin trace mapping (zero lost wires after CSE/fold/DCE).
//   - Exact single-pass reverse-mode AD (VJP) over the compiled SSA graph.
// ============================================================================

struct ColumnValue {
	ValueType type = ValueType::Float;
	std::vector<float> f32{};
	std::array<std::vector<float>, 3> f32x3{};
	std::vector<uint32_t> u32{};
	std::vector<uint8_t> b{};

	[[nodiscard]] size_t sampleCount() const noexcept {
		switch ( type ) {
			case ValueType::Float:
				return f32.size();
			case ValueType::Float3:
				return f32x3[0].size();
			case ValueType::Uint:
				return u32.size();
			case ValueType::Bool:
				return b.size();
		}
		return 0u;
	}

	[[nodiscard]] static ColumnValue splatConst( const LiteralValue& lv, size_t n ) {
		ColumnValue col{};
		col.type = lv.type;
		switch ( lv.type ) {
			case ValueType::Float:
				col.f32.assign( n, lv.f32 );
				break;
			case ValueType::Float3:
				col.f32x3[0].assign( n, lv.f32x3[0] );
				col.f32x3[1].assign( n, lv.f32x3[1] );
				col.f32x3[2].assign( n, lv.f32x3[2] );
				break;
			case ValueType::Uint:
				col.u32.assign( n, lv.u32 );
				break;
			case ValueType::Bool:
				col.b.assign( n, lv.b ? 1u : 0u );
				break;
		}
		return col;
	}
};

struct PreviewKeyEvent {
	uint32_t frame = 0u;
	std::string port{};
	LiteralValue value{};
};

struct TraceRequest {
	std::unordered_map<std::string, LiteralValue> initialValues{};
	std::vector<PreviewKeyEvent> keys{};
	uint32_t sampleCount = 0u; // 0 -> use config.previewSampleCount
	uint32_t sampleHz = 0u;    // 0 -> use config.previewSampleHz
	uint32_t substeps = 0u;    // 0 -> use config.stateSubstepsPerSample
};

struct TraceResult {
	std::string name{};
	std::string uuid{};
	std::string digest{};
	uint32_t hz = 60u;
	uint32_t sampleCount = 121u;
	uint32_t ulpTolerance = 2u;
	bool cached = false;
	bool interpreted = true;
	std::vector<std::string> order{};
	std::vector<std::string> columnOrder{};
	std::unordered_map<std::string, ValueType> types{};
	std::unordered_map<std::string, ColumnValue> columns{};
};

struct SingleEvalResult {
	std::unordered_map<std::string, LiteralValue> outputs{};
	std::unordered_map<std::string, LiteralValue> wireTrace{};
};

struct ReverseAdResult {
	std::unordered_map<std::string, LiteralValue> primalOutputs{};
	std::unordered_map<std::string, LiteralValue> inputGrads{};
};

// ============================================================================
// Unified Zero-Allocation SandboxedScriptVm Gameplay Graph Runtime Instance
// ============================================================================

struct GameplayRuntimeInstance {
	std::string graphName{};
	engine::core::extensibility::VmProgram vmProgram{};
	GameplayVmLayout vmLayout{};
	engine::core::extensibility::SandboxedScriptVm vm{};
	engine::core::extensibility::VmContext vmCtx{};
	std::unique_ptr<const GameplayHostBridge*> activeHostSlot{};

	std::vector<GameplayNodeState> nodeStates{};
	std::vector<GameplayNodeState> initialNodeStates{};
	std::vector<LiteralValue> outputs{};
	std::vector<std::string> inputNames{};
	std::vector<ValueType> inputTypes{};
	std::vector<std::string> outputNames{};
	std::vector<std::string> stateNodeNames{};
	std::vector<uint32_t> stateNodeIndices{};
	std::vector<std::string> blendSpringNames{};

	engine::core::extensibility::VmStatus lastVmStatus = engine::core::extensibility::VmStatus::Ready;
	uint32_t lastFaultPc = 0u;
	uint64_t lastInstructionsExecuted = 0ull;

	[[nodiscard]] size_t inputCount() const noexcept { return inputNames.size(); }
	[[nodiscard]] size_t outputCount() const noexcept { return outputNames.size(); }
	[[nodiscard]] size_t nodeStateCount() const noexcept { return nodeStates.size(); }

	[[nodiscard]] std::optional<uint32_t> findInputIndex( std::string_view name ) const noexcept {
		for ( size_t i = 0u; i < inputNames.size(); ++i ) {
			if ( inputNames[i] == name )
				return static_cast<uint32_t>( i );
		}
		return std::nullopt;
	}

	[[nodiscard]] std::optional<uint32_t> findOutputIndex( std::string_view name ) const noexcept {
		for ( size_t i = 0u; i < outputNames.size(); ++i ) {
			if ( outputNames[i] == name )
				return static_cast<uint32_t>( i );
		}
		return std::nullopt;
	}

	[[nodiscard]] std::optional<uint32_t> findNodeStateIndex( std::string_view nodeName ) const noexcept {
		for ( size_t i = 0u; i < stateNodeNames.size(); ++i ) {
			if ( stateNodeNames[i] == nodeName )
				return stateNodeIndices[i];
		}
		return std::nullopt;
	}

	void writeSlotToMemory( uint32_t byteOffset, const LiteralValue& value ) noexcept {
		auto& mem = vmCtx.linearMemory;
		if ( value.type == ValueType::Float3 ) {
			if ( static_cast<size_t>( byteOffset ) + 24u > mem.size() )
				return;
			const double v[3] = { static_cast<double>( value.f32x3[0] ), static_cast<double>( value.f32x3[1] ),
								  static_cast<double>( value.f32x3[2] ) };
			std::memcpy( mem.data() + byteOffset, v, 24u );
		} else if ( value.type == ValueType::Float ) {
			if ( static_cast<size_t>( byteOffset ) + 8u > mem.size() )
				return;
			const double d = static_cast<double>( value.f32 );
			std::memcpy( mem.data() + byteOffset, &d, 8u );
		} else if ( value.type == ValueType::Uint ) {
			if ( static_cast<size_t>( byteOffset ) + 8u > mem.size() )
				return;
			const uint64_t u = static_cast<uint64_t>( value.u32 );
			std::memcpy( mem.data() + byteOffset, &u, 8u );
		} else {
			if ( static_cast<size_t>( byteOffset ) + 8u > mem.size() )
				return;
			const uint64_t b = value.b ? 1ull : 0ull;
			std::memcpy( mem.data() + byteOffset, &b, 8u );
		}
	}

	[[nodiscard]] LiteralValue readSlotFromMemory( uint32_t byteOffset, ValueType type ) const noexcept {
		const auto& mem = vmCtx.linearMemory;
		if ( type == ValueType::Float3 ) {
			if ( static_cast<size_t>( byteOffset ) + 24u > mem.size() )
				return LiteralValue::makeFloat3( 0.0f, 0.0f, 0.0f );
			double v[3] = { 0.0, 0.0, 0.0 };
			std::memcpy( v, mem.data() + byteOffset, 24u );
			return LiteralValue::makeFloat3( static_cast<float>( v[0] ), static_cast<float>( v[1] ),
											 static_cast<float>( v[2] ) );
		}
		if ( type == ValueType::Float ) {
			if ( static_cast<size_t>( byteOffset ) + 8u > mem.size() )
				return LiteralValue::makeFloat( 0.0f );
			double d = 0.0;
			std::memcpy( &d, mem.data() + byteOffset, 8u );
			return LiteralValue::makeFloat( static_cast<float>( d ) );
		}
		if ( type == ValueType::Uint ) {
			if ( static_cast<size_t>( byteOffset ) + 8u > mem.size() )
				return LiteralValue::makeUint( 0u );
			uint64_t u = 0ull;
			std::memcpy( &u, mem.data() + byteOffset, 8u );
			return LiteralValue::makeUint( static_cast<uint32_t>( u ) );
		}
		if ( static_cast<size_t>( byteOffset ) + 8u > mem.size() )
			return LiteralValue::makeBool( false );
		uint64_t b = 0ull;
		std::memcpy( &b, mem.data() + byteOffset, 8u );
		return LiteralValue::makeBool( b != 0ull );
	}

	bool setInput( uint32_t index, const LiteralValue& value ) noexcept {
		if ( index >= inputTypes.size() || index >= vmLayout.inputs.size() || value.type != inputTypes[index] )
			return false;
		writeSlotToMemory( vmLayout.inputs[index].byteOffset, value );
		return true;
	}

	// Exact double-precision float input setter (preserves sub-microsecond dt for Delay nodes).
	bool setInputF64( uint32_t index, double value ) noexcept {
		if ( index >= inputTypes.size() || index >= vmLayout.inputs.size() || inputTypes[index] != ValueType::Float )
			return false;
		const uint32_t off = vmLayout.inputs[index].byteOffset;
		if ( static_cast<size_t>( off ) + 8u > vmCtx.linearMemory.size() )
			return false;
		std::memcpy( vmCtx.linearMemory.data() + off, &value, 8u );
		return true;
	}

	[[nodiscard]] const LiteralValue& output( uint32_t index ) const noexcept { return outputs[index]; }

	[[nodiscard]] const GameplayNodeState& nodeState( uint32_t stateIndex ) const noexcept {
		return nodeStates[stateIndex];
	}

	[[nodiscard]] GameplayNodeState& mutableNodeState( uint32_t stateIndex ) noexcept {
		return nodeStates[stateIndex];
	}

	void resetState() noexcept {
		for ( size_t i = 0u; i < nodeStates.size() && i < initialNodeStates.size(); ++i )
			nodeStates[i] = initialNodeStates[i];
		if ( !nodeStates.empty() &&
			 static_cast<size_t>( vmLayout.statesBase ) + nodeStates.size() * sizeof( GameplayNodeState ) <=
				 vmCtx.linearMemory.size() ) {
			std::memcpy( vmCtx.linearMemory.data() + vmLayout.statesBase, nodeStates.data(),
						 nodeStates.size() * sizeof( GameplayNodeState ) );
		}
	}

	[[nodiscard]] std::optional<double> earliestDelayRemainingSec() const noexcept {
		bool found = false;
		double earliest = std::numeric_limits<double>::infinity();
		for ( size_t i = 0u; i < vmLayout.stateNodeOps.size() && i < vmLayout.stateNodeIndices.size(); ++i ) {
			if ( vmLayout.stateNodeOps[i] != NodeOp::Delay )
				continue;
			const uint32_t sIdx = vmLayout.stateNodeIndices[i];
			if ( sIdx >= nodeStates.size() || !nodeStates[sIdx].delayActive )
				continue;
			const double rem = std::max( 0.0, nodeStates[sIdx].delayTargetSec - nodeStates[sIdx].delayElapsedSec );
			if ( rem < earliest ) {
				earliest = rem;
				found = true;
			}
		}
		return found ? std::optional<double>( earliest ) : std::nullopt;
	}

	[[nodiscard]] std::string faultNodeName( uint32_t pc ) const {
		if ( pc < vmLayout.vmPcToNodeId.size() ) {
			const uint32_t nid = vmLayout.vmPcToNodeId[pc];
			if ( nid < vmLayout.nodeNamesById.size() ) {
				return vmLayout.nodeNamesById[nid];
			}
		}
		return "<graph>";
	}
};

// Exact IEEE-754 binary32 ULP distance (treats -0.0f == +0.0f; NaN returns UINT32_MAX).
[[nodiscard]] inline uint32_t ulpDistanceF32( float a, float b ) noexcept {
	if ( std::isnan( a ) || std::isnan( b ) )
		return std::numeric_limits<uint32_t>::max();
	if ( a == b )
		return 0u;
	auto toOrdered = []( float v ) noexcept -> uint32_t {
		uint32_t bits = 0u;
		std::memcpy( &bits, &v, sizeof( bits ) );
		return ( bits & 0x80000000u ) ? ( ~bits ) : ( bits | 0x80000000u );
	};
	const uint32_t oa = toOrdered( a );
	const uint32_t ob = toOrdered( b );
	return ( oa >= ob ) ? ( oa - ob ) : ( ob - oa );
}

class GraphInterpreter {
	GraphCompilerConfig cfg_{};

	[[nodiscard]] static float scalarCurveF32( float t ) noexcept {
		t = std::fminf( 1.0f, std::fmaxf( 0.0f, t ) );
		return ( t * t ) * std::fmaf( -2.0f, t, 3.0f );
	}

	[[nodiscard]] static simd_float3 vec3CurveF32( simd_float3 t ) noexcept {
		t = simd_clamp( t, simd_float3{ 0.0f, 0.0f, 0.0f }, simd_float3{ 1.0f, 1.0f, 1.0f } );
		return t * t * simd::fma( simd_float3{ -2.0f, -2.0f, -2.0f }, t, simd_float3{ 3.0f, 3.0f, 3.0f } );
	}

	[[nodiscard]] static std::vector<float> runBlendColumn( const StateDecl& st, const std::vector<float>& wanted,
															uint32_t substeps, float dt ) {
		const size_t n = wanted.size();
		std::vector<float> out( n, 0.0f );
		Blend<1> blend( std::array<Blend<1>::Timing, 1>{ { { st.enterSec, st.exitSec, st.initial } } } );

		for ( size_t sample = 0u; sample < n; ++sample ) {
			if ( sample > 0u && blend.moving() ) {
				for ( uint32_t step = 0u; step < substeps; ++step ) {
					if ( !blend.moving() )
						break;
					(void)blend.advance( dt );
				}
			}
			(void)blend.set( 0u, wanted[sample] );
			out[sample] = blend.weight<0>();
		}
		return out;
	}

	[[nodiscard]] static std::vector<float> runSpringColumn( const SpringDecl& sp, const std::vector<float>& wanted,
															 uint32_t substeps, float dt, float settleEps ) {
		const size_t n = wanted.size();
		std::vector<float> out( n, 0.0f );
		Spring<float> spring( sp.omega, sp.zeta, sp.initial );
		bool moving = false;

		for ( size_t sample = 0u; sample < n; ++sample ) {
			if ( sample > 0u && moving ) {
				for ( uint32_t step = 0u; step < substeps; ++step ) {
					if ( !moving )
						break;
					(void)spring.advance( dt );
					if ( sp.zeta > 0.0f && spring.settled( settleEps, settleEps ) ) {
						spring.snap( spring.goal() );
						moving = false;
					}
				}
			}
			const float goal = wanted[sample];
			if ( goal != spring.goal() || !spring.settled( settleEps, settleEps ) ) {
				spring.setTarget( goal );
				if ( spring.settled( settleEps, settleEps ) ) {
					spring.snap( goal );
					moving = false;
				} else {
					moving = true;
				}
			}
			out[sample] = spring.value();
		}
		return out;
	}

	[[nodiscard]] static ColumnValue evalNodeColumn( const IrNode& node, const std::vector<const ColumnValue*>& args,
													 size_t n ) {
		ColumnValue out{};
		out.type = node.type;

		if ( node.type == ValueType::Bool ) {
			out.b.resize( n, 0u );
			switch ( node.op ) {
				case NodeOp::Not:
					for ( size_t i = 0u; i < n; ++i )
						out.b[i] = args[0]->b[i] ? 0u : 1u;
					return out;
				case NodeOp::And:
					for ( size_t i = 0u; i < n; ++i )
						out.b[i] = ( args[0]->b[i] && args[1]->b[i] ) ? 1u : 0u;
					return out;
				case NodeOp::Or:
					for ( size_t i = 0u; i < n; ++i )
						out.b[i] = ( args[0]->b[i] || args[1]->b[i] ) ? 1u : 0u;
					return out;
				case NodeOp::Select:
					for ( size_t i = 0u; i < n; ++i )
						out.b[i] = args[0]->b[i] ? args[1]->b[i] : args[2]->b[i];
					return out;
				case NodeOp::Lt:
				case NodeOp::Le:
				case NodeOp::Gt:
				case NodeOp::Ge:
				case NodeOp::Eq:
				case NodeOp::Ne: {
					auto runCmp = [&]( auto lhs, auto rhs ) noexcept -> uint8_t {
						switch ( node.op ) {
							case NodeOp::Lt:
								return lhs < rhs ? 1u : 0u;
							case NodeOp::Le:
								return lhs <= rhs ? 1u : 0u;
							case NodeOp::Gt:
								return lhs > rhs ? 1u : 0u;
							case NodeOp::Ge:
								return lhs >= rhs ? 1u : 0u;
							case NodeOp::Eq:
								return lhs == rhs ? 1u : 0u;
							case NodeOp::Ne:
								return lhs != rhs ? 1u : 0u;
							default:
								return 0u;
						}
					};
					if ( args[0]->type == ValueType::Float ) {
						for ( size_t i = 0u; i < n; ++i )
							out.b[i] = runCmp( args[0]->f32[i], args[1]->f32[i] );
					} else if ( args[0]->type == ValueType::Uint ) {
						for ( size_t i = 0u; i < n; ++i )
							out.b[i] = runCmp( args[0]->u32[i], args[1]->u32[i] );
					} else {
						for ( size_t i = 0u; i < n; ++i )
							out.b[i] = runCmp( args[0]->b[i], args[1]->b[i] );
					}
					return out;
				}
				default:
					return out;
			}
		}

		if ( node.type == ValueType::Uint ) {
			out.u32.resize( n, 0u );
			switch ( node.op ) {
				case NodeOp::Add:
					for ( size_t i = 0u; i < n; ++i )
						out.u32[i] = args[0]->u32[i] + args[1]->u32[i];
					return out;
				case NodeOp::Sub:
					for ( size_t i = 0u; i < n; ++i )
						out.u32[i] = args[0]->u32[i] - args[1]->u32[i];
					return out;
				case NodeOp::Mul:
					for ( size_t i = 0u; i < n; ++i )
						out.u32[i] = args[0]->u32[i] * args[1]->u32[i];
					return out;
				case NodeOp::Min:
					for ( size_t i = 0u; i < n; ++i )
						out.u32[i] = std::min( args[0]->u32[i], args[1]->u32[i] );
					return out;
				case NodeOp::Max:
					for ( size_t i = 0u; i < n; ++i )
						out.u32[i] = std::max( args[0]->u32[i], args[1]->u32[i] );
					return out;
				case NodeOp::Clamp:
					for ( size_t i = 0u; i < n; ++i )
						out.u32[i] = std::min( std::max( args[0]->u32[i], args[1]->u32[i] ), args[2]->u32[i] );
					return out;
				case NodeOp::Select:
					for ( size_t i = 0u; i < n; ++i )
						out.u32[i] = args[0]->b[i] ? args[1]->u32[i] : args[2]->u32[i];
					return out;
				default:
					return out;
			}
		}

		if ( node.type == ValueType::Float ) {
			out.f32.resize( n, 0.0f );
			if ( node.op == NodeOp::X ) {
				out.f32 = args[0]->f32x3[0];
				return out;
			}
			if ( node.op == NodeOp::Y ) {
				out.f32 = args[0]->f32x3[1];
				return out;
			}
			if ( node.op == NodeOp::Z ) {
				out.f32 = args[0]->f32x3[2];
				return out;
			}
			if ( node.op == NodeOp::Dot ) {
				for ( size_t i = 0u; i < n; ++i ) {
					const simd_float3 a{ args[0]->f32x3[0][i], args[0]->f32x3[1][i], args[0]->f32x3[2][i] };
					const simd_float3 b{ args[1]->f32x3[0][i], args[1]->f32x3[1][i], args[1]->f32x3[2][i] };
					out.f32[i] = simd_dot( a, b );
				}
				return out;
			}
			if ( node.op == NodeOp::Select ) {
				for ( size_t i = 0u; i < n; ++i )
					out.f32[i] = args[0]->b[i] ? args[1]->f32[i] : args[2]->f32[i];
				return out;
			}
			for ( size_t i = 0u; i < n; ++i ) {
				const float a0 = args[0]->f32[i];
				const float a1 = ( args.size() > 1u ) ? args[1]->f32[i] : 0.0f;
				const float a2 = ( args.size() > 2u ) ? args[2]->f32[i] : 0.0f;
				float r = 0.0f;
				switch ( node.op ) {
					case NodeOp::Add:
						r = a0 + a1;
						break;
					case NodeOp::Sub:
						r = a0 - a1;
						break;
					case NodeOp::Mul:
						r = a0 * a1;
						break;
					case NodeOp::Div:
						r = a0 / a1;
						break;
					case NodeOp::Neg:
						r = -a0;
						break;
					case NodeOp::Abs:
						r = std::fabs( a0 );
						break;
					case NodeOp::Min:
						r = std::fminf( a0, a1 );
						break;
					case NodeOp::Max:
						r = std::fmaxf( a0, a1 );
						break;
					case NodeOp::Clamp:
						r = std::fminf( std::fmaxf( a0, a1 ), a2 );
						break;
					case NodeOp::Sat:
						r = std::fminf( std::fmaxf( a0, 0.0f ), 1.0f );
						break;
					case NodeOp::Mix:
						r = std::fmaf( a1 - a0, a2, a0 );
						break;
					case NodeOp::MixConst:
						r = std::fmaf( a1, a2, a0 );
						break;
					case NodeOp::Fma:
						r = std::fmaf( a0, a1, a2 );
						break;
					case NodeOp::Fms:
						r = std::fmaf( a0, a1, -a2 );
						break;
					case NodeOp::Fnma:
						r = std::fmaf( -a0, a1, a2 );
						break;
					case NodeOp::Smoothstep:
						r = scalarCurveF32( ( a2 - a0 ) / ( a1 - a0 ) );
						break;
					case NodeOp::SmoothstepConst:
						r = scalarCurveF32( ( a2 - a0 ) * a1 );
						break;
					case NodeOp::Sqrt:
						r = std::sqrtf( a0 );
						break;
					case NodeOp::Exp:
						r = std::expf( a0 );
						break;
					case NodeOp::Log:
						r = std::logf( a0 );
						break;
					case NodeOp::Sin:
						r = std::sinf( a0 );
						break;
					case NodeOp::Cos:
						r = std::cosf( a0 );
						break;
					case NodeOp::Floor:
						r = std::floorf( a0 );
						break;
					case NodeOp::Ceil:
						r = std::ceilf( a0 );
						break;
					case NodeOp::Round:
						r = std::roundf( a0 );
						break;
					case NodeOp::Pow:
						r = std::powf( a0, a1 );
						break;
					default:
						break;
				}
				out.f32[i] = r;
			}
			return out;
		}

		// ValueType::Float3
		out.f32x3[0].resize( n, 0.0f );
		out.f32x3[1].resize( n, 0.0f );
		out.f32x3[2].resize( n, 0.0f );

		if ( node.op == NodeOp::Vec3 ) {
			out.f32x3[0] = args[0]->f32;
			out.f32x3[1] = args[1]->f32;
			out.f32x3[2] = args[2]->f32;
			return out;
		}
		if ( node.op == NodeOp::Select ) {
			for ( size_t i = 0u; i < n; ++i ) {
				const auto* src = args[0]->b[i] ? args[1] : args[2];
				out.f32x3[0][i] = src->f32x3[0][i];
				out.f32x3[1][i] = src->f32x3[1][i];
				out.f32x3[2][i] = src->f32x3[2][i];
			}
			return out;
		}

		auto loadV3 = []( const ColumnValue* c, size_t i ) noexcept -> simd_float3 {
			if ( c->type == ValueType::Float3 )
				return simd_float3{ c->f32x3[0][i], c->f32x3[1][i], c->f32x3[2][i] };
			const float s = c->f32[i];
			return simd_float3{ s, s, s };
		};

		for ( size_t i = 0u; i < n; ++i ) {
			const simd_float3 a0 = loadV3( args[0], i );
			const simd_float3 a1 = ( args.size() > 1u ) ? loadV3( args[1], i ) : simd_float3{ 0.0f, 0.0f, 0.0f };
			const simd_float3 a2 = ( args.size() > 2u ) ? loadV3( args[2], i ) : simd_float3{ 0.0f, 0.0f, 0.0f };
			simd_float3 r{ 0.0f, 0.0f, 0.0f };
			switch ( node.op ) {
				case NodeOp::Add:
					r = a0 + a1;
					break;
				case NodeOp::Sub:
					r = a0 - a1;
					break;
				case NodeOp::Mul:
					r = a0 * a1;
					break;
				case NodeOp::Div:
					r = a0 / a1;
					break;
				case NodeOp::Neg:
					r = -a0;
					break;
				case NodeOp::Abs:
					r = simd_abs( a0 );
					break;
				case NodeOp::Min:
					r = simd_min( a0, a1 );
					break;
				case NodeOp::Max:
					r = simd_max( a0, a1 );
					break;
				case NodeOp::Clamp:
					r = simd_clamp( a0, a1, a2 );
					break;
				case NodeOp::Sat:
					r = simd_clamp( a0, simd_float3{ 0.0f, 0.0f, 0.0f }, simd_float3{ 1.0f, 1.0f, 1.0f } );
					break;
				case NodeOp::Mix:
					r = simd_mix( a0, a1, a2 );
					break;
				case NodeOp::MixConst:
					r = simd::fma( a1, a2, a0 );
					break;
				case NodeOp::Fma:
					r = simd::fma( a0, a1, a2 );
					break;
				case NodeOp::Fms:
					r = simd::fma( a0, a1, -a2 );
					break;
				case NodeOp::Fnma:
					r = simd::fma( -a0, a1, a2 );
					break;
				case NodeOp::Smoothstep:
					r = vec3CurveF32( ( a2 - a0 ) / ( a1 - a0 ) );
					break;
				case NodeOp::SmoothstepConst:
					r = vec3CurveF32( ( a2 - a0 ) * a1 );
					break;
				case NodeOp::Sqrt:
					r = simd::sqrt( a0 );
					break;
				case NodeOp::Exp:
					r = simd::exp( a0 );
					break;
				case NodeOp::Log:
					r = simd::log( a0 );
					break;
				case NodeOp::Sin:
					r = simd::sin( a0 );
					break;
				case NodeOp::Cos:
					r = simd::cos( a0 );
					break;
				case NodeOp::Floor:
					r = simd::floor( a0 );
					break;
				case NodeOp::Ceil:
					r = simd::ceil( a0 );
					break;
				case NodeOp::Round:
					r = simd::round( a0 );
					break;
				case NodeOp::Pow:
					r = simd::pow( a0, a1 );
					break;
				default:
					break;
			}
			out.f32x3[0][i] = r.x;
			out.f32x3[1][i] = r.y;
			out.f32x3[2][i] = r.z;
		}
		return out;
	}

	[[nodiscard]] static GraphResult<engine::fx::Unit>
	validatePortLiteral( std::string_view portName, ValueType expectedType, const LiteralValue& lv,
						 bool isStateWeight ) {
		if ( lv.type != expectedType ) {
			return graphErr<engine::fx::Unit>( CompileError::make(
				CompileErrorCode::TypeMismatch,
				"preview port '" + std::string( portName ) + "' needs " + std::string( valueTypeName( expectedType ) ) +
					", got " + std::string( valueTypeName( lv.type ) ),
				std::string( portName ) ) );
		}
		if ( expectedType == ValueType::Float ) {
			if ( !std::isfinite( lv.f32 ) ) {
				return graphErr<engine::fx::Unit>( CompileError::make(
					CompileErrorCode::NonFiniteValue,
					"preview port '" + std::string( portName ) + "' value is non-finite",
					std::string( portName ) ) );
			}
			if ( isStateWeight && ( lv.f32 < 0.0f || lv.f32 > 1.0f ) ) {
				return graphErr<engine::fx::Unit>( CompileError::make(
					CompileErrorCode::InvalidRange,
					std::string( portName ) + " weight must be between zero and one",
					std::string( portName ) ) );
			}
		} else if ( expectedType == ValueType::Float3 ) {
			if ( !std::isfinite( lv.f32x3[0] ) || !std::isfinite( lv.f32x3[1] ) || !std::isfinite( lv.f32x3[2] ) ) {
				return graphErr<engine::fx::Unit>( CompileError::make(
					CompileErrorCode::NonFiniteValue,
					"preview port '" + std::string( portName ) + "' float3 value is non-finite",
					std::string( portName ) ) );
			}
		}
		return graphOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

public:
	explicit GraphInterpreter( GraphCompilerConfig cfg = {} ) : cfg_( std::move( cfg ) ) {}

	void configure( GraphCompilerConfig cfg ) { cfg_ = std::move( cfg ); }
	[[nodiscard]] const GraphCompilerConfig& config() const noexcept { return cfg_; }

	// ========================================================================
	// Full Multi-Sample Columnar Trace (Inputs + States + Springs + ir_origin)
	// ========================================================================

	[[nodiscard]] GraphResult<TraceResult> trace( const CompiledGraph& compiled, const TraceRequest& req = {} ) const {
		const GraphAst& ast = compiled.ast;
		const SsaProgram& ssa = compiled.ssa;
		const uint32_t sampleCount = ( req.sampleCount > 0u ) ? req.sampleCount : cfg_.previewSampleCount;
		const uint32_t sampleHz = ( req.sampleHz > 0u ) ? req.sampleHz : cfg_.previewSampleHz;
		const uint32_t substeps = ( req.substeps > 0u ) ? req.substeps : cfg_.stateSubstepsPerSample;

		if ( req.keys.size() > cfg_.maxPreviewKeys ) {
			return graphErr<TraceResult>( CompileError::make(
				CompileErrorCode::LimitExceeded, "preview key count exceeds max_preview_keys" ) );
		}

		// Build port type table and declared resting defaults
		std::unordered_map<std::string, ValueType> portTypes;
		std::unordered_map<std::string, LiteralValue> current;
		std::unordered_set<std::string> stateSet;
		for ( const auto& [k, t] : ast.inputs ) {
			portTypes.emplace( k, t );
			if ( t == ValueType::Float )
				current.emplace( k, LiteralValue::makeFloat( 0.0f ) );
			else if ( t == ValueType::Float3 )
				current.emplace( k, LiteralValue::makeFloat3( 0.0f, 0.0f, 0.0f ) );
			else if ( t == ValueType::Uint )
				current.emplace( k, LiteralValue::makeUint( 0u ) );
			else
				current.emplace( k, LiteralValue::makeBool( false ) );
		}
		for ( const auto& st : ast.states ) {
			portTypes.emplace( st.id, ValueType::Float );
			current.emplace( st.id, LiteralValue::makeFloat( st.initial ? 1.0f : 0.0f ) );
			stateSet.insert( st.id );
		}
		for ( const auto& sp : ast.springs ) {
			portTypes.emplace( sp.id, ValueType::Float );
			current.emplace( sp.id, LiteralValue::makeFloat( sp.initial ) );
		}

		// Validate initial overrides
		for ( const auto& [port, lv] : req.initialValues ) {
			const auto it = portTypes.find( port );
			if ( it == portTypes.end() ) {
				return graphErr<TraceResult>( CompileError::make(
					CompileErrorCode::SchemaError, "unknown preview input '" + port + "'", port ) );
			}
			if ( auto ok = validatePortLiteral( port, it->second, lv, stateSet.contains( port ) ); !ok )
				return graphErr<TraceResult>( std::move( ok ).error() );
			current[port] = lv;
		}

		// Index and validate keyframe events
		std::unordered_map<uint32_t, std::unordered_map<std::string, LiteralValue>> changes;
		for ( const auto& ke : req.keys ) {
			if ( ke.frame >= sampleCount ) {
				return graphErr<TraceResult>( CompileError::make(
					CompileErrorCode::InvalidRange,
					"preview key frame " + std::to_string( ke.frame ) + " out of range" ) );
			}
			const auto it = portTypes.find( ke.port );
			if ( it == portTypes.end() ) {
				return graphErr<TraceResult>( CompileError::make(
					CompileErrorCode::SchemaError, "invalid preview key port '" + ke.port + "'", ke.port ) );
			}
			if ( auto ok = validatePortLiteral( ke.port, it->second, ke.value, stateSet.contains( ke.port ) ); !ok )
				return graphErr<TraceResult>( std::move( ok ).error() );
			auto& frameEvents = changes[ke.frame];
			if ( !frameEvents.emplace( ke.port, ke.value ).second ) {
				return graphErr<TraceResult>( CompileError::make(
					CompileErrorCode::DuplicatePort,
					"ambiguous input '" + ke.port + "' at frame " + std::to_string( ke.frame ),
					ke.port ) );
			}
		}

		// Sample raw columns over [0, sampleCount)
		std::unordered_map<std::string, ColumnValue> held;
		for ( const auto& [k, t] : ast.inputs ) {
			ColumnValue c{};
			c.type = t;
			if ( t == ValueType::Float )
				c.f32.resize( sampleCount );
			else if ( t == ValueType::Float3 ) {
				c.f32x3[0].resize( sampleCount );
				c.f32x3[1].resize( sampleCount );
				c.f32x3[2].resize( sampleCount );
			} else if ( t == ValueType::Uint )
				c.u32.resize( sampleCount );
			else
				c.b.resize( sampleCount );
			held.emplace( k, std::move( c ) );
		}
		std::unordered_map<std::string, std::vector<float>> wantedStates;
		for ( const auto& st : ast.states )
			wantedStates.emplace( st.id, std::vector<float>( sampleCount, 0.0f ) );
		std::unordered_map<std::string, std::vector<float>> wantedSprings;
		for ( const auto& sp : ast.springs )
			wantedSprings.emplace( sp.id, std::vector<float>( sampleCount, 0.0f ) );

		for ( uint32_t frame = 0u; frame < sampleCount; ++frame ) {
			if ( const auto chIt = changes.find( frame ); chIt != changes.end() ) {
				for ( const auto& [port, lv] : chIt->second )
					current[port] = lv;
			}
			for ( const auto& [k, t] : ast.inputs ) {
				const LiteralValue& lv = current.at( k );
				ColumnValue& col = held.at( k );
				if ( t == ValueType::Float )
					col.f32[frame] = lv.f32;
				else if ( t == ValueType::Float3 ) {
					col.f32x3[0][frame] = lv.f32x3[0];
					col.f32x3[1][frame] = lv.f32x3[1];
					col.f32x3[2][frame] = lv.f32x3[2];
				} else if ( t == ValueType::Uint )
					col.u32[frame] = lv.u32;
				else
					col.b[frame] = lv.b ? 1u : 0u;
			}
			for ( const auto& st : ast.states )
				wantedStates.at( st.id )[frame] = current.at( st.id ).f32;
			for ( const auto& sp : ast.springs )
				wantedSprings.at( sp.id )[frame] = current.at( sp.id ).f32;
		}

		// Resting-state Blend & SpringBank pre-pass
		const float dt = 1.0f / static_cast<float>( substeps * sampleHz );
		for ( const auto& st : ast.states ) {
			ColumnValue c{};
			c.type = ValueType::Float;
			c.f32 = runBlendColumn( st, wantedStates.at( st.id ), substeps, dt );
			held.emplace( st.id, std::move( c ) );
		}
		for ( const auto& sp : ast.springs ) {
			ColumnValue c{};
			c.type = ValueType::Float;
			c.f32 = runSpringColumn( sp, wantedSprings.at( sp.id ), substeps, dt, cfg_.springSettleEps );
			held.emplace( sp.id, std::move( c ) );
		}

		// Evaluate optimized SSA IR columns (evalOrder + traceOnlyOrder)
		std::unordered_map<uint32_t, ColumnValue> worked;
		worked.reserve( ssa.evalOrder.size() + ssa.traceOnlyOrder.size() );

		auto resolveArgColumn = [&]( const IrVal& v, std::vector<ColumnValue>& localScratch ) -> const ColumnValue* {
			if ( v.kind == IrValKind::Const ) {
				localScratch.push_back( ColumnValue::splatConst( v.constVal, sampleCount ) );
				return &localScratch.back();
			}
			if ( v.kind == IrValKind::Port )
				return &held.at( v.portName );
			return &worked.at( v.irId );
		};

		auto evalOrderList = [&]( const std::vector<uint32_t>& ids ) {
			for ( const uint32_t nid : ids ) {
				const IrNode& node = ssa.nodes[nid];
				std::vector<ColumnValue> scratch;
				scratch.reserve( node.args.size() );
				std::vector<const ColumnValue*> argPtrs;
				argPtrs.reserve( node.args.size() );
				for ( const auto& a : node.args )
					argPtrs.push_back( resolveArgColumn( a, scratch ) );
				worked.emplace( nid, evalNodeColumn( node, argPtrs, sampleCount ) );
			}
		};

		evalOrderList( ssa.evalOrder );
		evalOrderList( ssa.traceOnlyOrder );

		auto materializeIrVal = [&]( const IrVal& v ) -> ColumnValue {
			if ( v.kind == IrValKind::Const )
				return ColumnValue::splatConst( v.constVal, sampleCount );
			if ( v.kind == IrValKind::Port )
				return held.at( v.portName );
			return worked.at( v.irId );
		};

		// Recover every original drawn wire via ir_origin + every @output
		for ( const auto& [wireName, wireVal] : ssa.origin.wireOrder )
			held[wireName] = materializeIrVal( wireVal );
		for ( const auto& [outName, outVal] : ssa.outputs )
			held["@" + outName] = materializeIrVal( outVal );

		// Build canonical column ordering matching preview.py::columns(g)
		TraceResult res{};
		res.name = ast.name;
		res.uuid = ast.uuidString;
		res.digest = ast.contentDigestSha256;
		res.hz = sampleHz;
		res.sampleCount = sampleCount;
		res.ulpTolerance = cfg_.interpreterUlpTolerance;
		res.cached = false;
		res.interpreted = true;
		res.order = ast.topologicalOrder;
		res.types = ast.allPortTypes;

		for ( const auto& [k, _] : ast.inputs )
			res.columnOrder.push_back( k );
		for ( const auto& st : ast.states )
			res.columnOrder.push_back( st.id );
		for ( const auto& sp : ast.springs )
			res.columnOrder.push_back( sp.id );
		for ( const auto& k : ast.topologicalOrder )
			res.columnOrder.push_back( k );
		for ( const auto& [ok, ot] : ast.outputTypes ) {
			res.columnOrder.push_back( "@" + ok );
			res.types.emplace( "@" + ok, ot );
		}

		// Verify finiteness of every float lane across every wire and frame
		for ( uint32_t frame = 0u; frame < sampleCount; ++frame ) {
			for ( const auto& colName : res.columnOrder ) {
				const ColumnValue& col = held.at( colName );
				if ( col.type == ValueType::Float ) {
					if ( !std::isfinite( col.f32[frame] ) ) {
						return graphErr<TraceResult>( CompileError::make(
							CompileErrorCode::NonFiniteValue,
							colName + " is not finite at frame " + std::to_string( frame ),
							colName ) );
					}
				} else if ( col.type == ValueType::Float3 ) {
					if ( !std::isfinite( col.f32x3[0][frame] ) || !std::isfinite( col.f32x3[1][frame] ) ||
						 !std::isfinite( col.f32x3[2][frame] ) ) {
						return graphErr<TraceResult>( CompileError::make(
							CompileErrorCode::NonFiniteValue,
							colName + " is not finite at frame " + std::to_string( frame ),
							colName ) );
					}
				}
			}
		}

		for ( const auto& colName : res.columnOrder )
			res.columns.emplace( colName, std::move( held.at( colName ) ) );

		return graphOk<TraceResult>( std::move( res ) );
	}

	// ========================================================================
	// Zero-Allocation Gameplay Graph Runtime (Prepare & Lockless Step)
	// ========================================================================

	[[nodiscard]] static LiteralValue defaultLiteralFor( ValueType t ) noexcept {
		switch ( t ) {
			case ValueType::Float:
				return LiteralValue::makeFloat( 0.0f );
			case ValueType::Float3:
				return LiteralValue::makeFloat3( 0.0f, 0.0f, 0.0f );
			case ValueType::Uint:
				return LiteralValue::makeUint( 0u );
			case ValueType::Bool:
				return LiteralValue::makeBool( false );
		}
		return LiteralValue::makeFloat( 0.0f );
	}

	// ========================================================================
	// Unified SandboxedScriptVm Syscall Handlers & Gameplay Graph Runtime
	// ========================================================================

	[[nodiscard]] static std::string_view readVmStringSlice( std::span<const uint8_t> mem, uint64_t packed ) noexcept {
		const uint32_t off = static_cast<uint32_t>( packed >> 32u );
		const uint32_t len = static_cast<uint32_t>( packed & 0xFFFFFFFFull );
		if ( len == 0u || static_cast<size_t>( off ) + static_cast<size_t>( len ) > mem.size() )
			return {};
		return std::string_view( reinterpret_cast<const char*>( mem.data() + off ), len );
	}

	static engine::core::extensibility::VmStatus
	onVmEcsHasComponent( engine::core::extensibility::VmSyscallContext& ctx, void* ud ) noexcept {
		using namespace engine::core::extensibility;
		const GameplayHostBridge* host = ud ? *static_cast<const GameplayHostBridge**>( ud ) : nullptr;
		if ( !host ) {
			ctx.setI64( 0u, 0 );
			return VmStatus::Ready;
		}
		if ( ctx.regs[0] > static_cast<uint64_t>( std::numeric_limits<uint32_t>::max() ) ) {
			ctx.setI64( 0u, 0 );
			return VmStatus::Ready;
		}
		const uint32_t entId = static_cast<uint32_t>( ctx.regs[0] );
		const std::string_view comp = readVmStringSlice( ctx.linearMemory, ctx.regs[1] );
		const std::string_view fld = readVmStringSlice( ctx.linearMemory, ctx.regs[2] );
		bool hasIt = false;
		if ( host->hasComponent ) {
			hasIt = host->hasComponent( host->userData, entId, comp, fld );
		} else if ( host->getComponentChecked ) {
			float tmp = 0.0f;
			hasIt = ( host->getComponentChecked( host->userData, entId, comp, fld, tmp ) == EcsAccessStatus::Ok );
		} else if ( host->getComponent ) {
			float tmp = 0.0f;
			hasIt = host->getComponent( host->userData, entId, comp, fld, tmp );
		}
		ctx.setI64( 0u, hasIt ? 1 : 0 );
		return VmStatus::Ready;
	}

	static engine::core::extensibility::VmStatus
	onVmEcsGet( engine::core::extensibility::VmSyscallContext& ctx, void* ud ) noexcept {
		using namespace engine::core::extensibility;
		const GameplayHostBridge* host = ud ? *static_cast<const GameplayHostBridge**>( ud ) : nullptr;
		if ( !host )
			return VmStatus::HostFault;
		if ( ctx.regs[0] > static_cast<uint64_t>( std::numeric_limits<uint32_t>::max() ) )
			return VmStatus::InvalidEntityId;
		const uint32_t entId = static_cast<uint32_t>( ctx.regs[0] );
		const std::string_view comp = readVmStringSlice( ctx.linearMemory, ctx.regs[1] );
		const std::string_view fld = readVmStringSlice( ctx.linearMemory, ctx.regs[2] );
		float val = 0.0f;
		if ( host->getComponentChecked ) {
			const EcsAccessStatus st = host->getComponentChecked( host->userData, entId, comp, fld, val );
			if ( st == EcsAccessStatus::Ok ) {
				ctx.setF64( 0u, static_cast<double>( val ) );
				return VmStatus::Ready;
			}
			if ( st == EcsAccessStatus::InvalidEntityId )
				return VmStatus::InvalidEntityId;
			if ( st == EcsAccessStatus::MissingEntity )
				return VmStatus::MissingEntity;
			if ( st == EcsAccessStatus::MissingComponent || st == EcsAccessStatus::MissingField )
				return VmStatus::MissingComponent;
			return VmStatus::HostFault;
		}
		if ( host->getComponent ) {
			if ( host->getComponent( host->userData, entId, comp, fld, val ) ) {
				ctx.setF64( 0u, static_cast<double>( val ) );
				return VmStatus::Ready;
			}
			return VmStatus::MissingComponent;
		}
		return VmStatus::HostFault;
	}

	static engine::core::extensibility::VmStatus
	onVmEcsSet( engine::core::extensibility::VmSyscallContext& ctx, void* ud ) noexcept {
		using namespace engine::core::extensibility;
		const GameplayHostBridge* host = ud ? *static_cast<const GameplayHostBridge**>( ud ) : nullptr;
		if ( !host )
			return VmStatus::HostFault;
		if ( ctx.regs[0] > static_cast<uint64_t>( std::numeric_limits<uint32_t>::max() ) )
			return VmStatus::InvalidEntityId;
		const uint32_t entId = static_cast<uint32_t>( ctx.regs[0] );
		const std::string_view comp = readVmStringSlice( ctx.linearMemory, ctx.regs[1] );
		const std::string_view fld = readVmStringSlice( ctx.linearMemory, ctx.regs[2] );
		const float val = static_cast<float>( ctx.getF64( 3u ) );
		if ( host->setComponentChecked ) {
			const EcsAccessStatus st = host->setComponentChecked( host->userData, entId, comp, fld, val );
			if ( st == EcsAccessStatus::Ok ) {
				ctx.setI64( 0u, 1 );
				return VmStatus::Ready;
			}
			if ( st == EcsAccessStatus::InvalidEntityId )
				return VmStatus::InvalidEntityId;
			if ( st == EcsAccessStatus::MissingEntity )
				return VmStatus::MissingEntity;
			if ( st == EcsAccessStatus::MissingComponent || st == EcsAccessStatus::MissingField )
				return VmStatus::MissingComponent;
			return VmStatus::HostFault;
		}
		if ( host->setComponent ) {
			if ( host->setComponent( host->userData, entId, comp, fld, val ) ) {
				ctx.setI64( 0u, 1 );
				return VmStatus::Ready;
			}
			return VmStatus::MissingComponent;
		}
		return VmStatus::HostFault;
	}

	static engine::core::extensibility::VmStatus
	onVmEventEmit( engine::core::extensibility::VmSyscallContext& ctx, void* ud ) noexcept {
		using namespace engine::core::extensibility;
		const GameplayHostBridge* host = ud ? *static_cast<const GameplayHostBridge**>( ud ) : nullptr;
		if ( !host ) {
			ctx.setI64( 0u, 0 );
			return VmStatus::Ready;
		}
		if ( ctx.regs[1] > static_cast<uint64_t>( std::numeric_limits<uint32_t>::max() ) )
			return VmStatus::InvalidEntityId;
		const std::string_view evName = readVmStringSlice( ctx.linearMemory, ctx.regs[0] );
		const uint32_t entId = static_cast<uint32_t>( ctx.regs[1] );
		const double payload = ctx.getF64( 2u );
		bool ok = false;
		if ( host->eventRuntime && host->eventRuntime->bus ) {
			const auto& rt = *host->eventRuntime;
			const engine::scripting::ScriptSignalEvent sig =
				engine::scripting::ScriptSignalEvent::make( evName, static_cast<int64_t>( entId ), payload );
			auto pub = rt.bus->template tryPublish<engine::scripting::ScriptSignalEvent>(
				rt.simTimeNs, rt.sourceDomain, sig, engine::ecs::Entity{}, rt.nextOrder(), 0u );
			ok = bool( pub );
		}
		if ( host->emitEvent ) {
			ok = host->emitEvent( host->userData, evName, entId, static_cast<float>( payload ) ) || ok;
		}
		ctx.setI64( 0u, ok ? 1 : 0 );
		return VmStatus::Ready;
	}

	static engine::core::extensibility::VmStatus
	onVmApplyImpulse( engine::core::extensibility::VmSyscallContext& ctx, void* ud ) noexcept {
		using namespace engine::core::extensibility;
		const GameplayHostBridge* host = ud ? *static_cast<const GameplayHostBridge**>( ud ) : nullptr;
		if ( !host || !host->applyImpulse ) {
			ctx.setI64( 0u, 0 );
			return VmStatus::Ready;
		}
		if ( ctx.regs[0] > static_cast<uint64_t>( std::numeric_limits<uint32_t>::max() ) )
			return VmStatus::InvalidEntityId;
		const uint32_t entId = static_cast<uint32_t>( ctx.regs[0] );
		const bool ok = host->applyImpulse( host->userData, entId, static_cast<float>( ctx.getF64( 1u ) ),
											static_cast<float>( ctx.getF64( 2u ) ),
											static_cast<float>( ctx.getF64( 3u ) ) );
		ctx.setI64( 0u, ok ? 1 : 0 );
		return VmStatus::Ready;
	}

	static engine::core::extensibility::VmStatus
	onVmRaycastQuery( engine::core::extensibility::VmSyscallContext& ctx, void* ud ) noexcept {
		using namespace engine::core::extensibility;
		const GameplayHostBridge* host = ud ? *static_cast<const GameplayHostBridge**>( ud ) : nullptr;
		const float maxD = static_cast<float>( ctx.getF64( 6u ) );
		float hitD = maxD;
		uint32_t hitE = 0u;
		bool hit = false;
		if ( host && host->raycastQuery ) {
			hit = host->raycastQuery( host->userData, static_cast<float>( ctx.getF64( 0u ) ),
									  static_cast<float>( ctx.getF64( 1u ) ), static_cast<float>( ctx.getF64( 2u ) ),
									  static_cast<float>( ctx.getF64( 3u ) ), static_cast<float>( ctx.getF64( 4u ) ),
									  static_cast<float>( ctx.getF64( 5u ) ), maxD, hitD, hitE );
		}
		ctx.setI64( 0u, hit ? 1 : 0 );
		ctx.setF64( 1u, static_cast<double>( hit ? hitD : maxD ) );
		ctx.setI64( 2u, static_cast<int64_t>( hit ? hitE : 0u ) );
		return VmStatus::Ready;
	}

	static engine::core::extensibility::VmStatus
	onVmPlayAnimTrigger( engine::core::extensibility::VmSyscallContext& ctx, void* ud ) noexcept {
		using namespace engine::core::extensibility;
		const GameplayHostBridge* host = ud ? *static_cast<const GameplayHostBridge**>( ud ) : nullptr;
		if ( !host || !host->playAnimTrigger ) {
			ctx.setI64( 0u, 0 );
			return VmStatus::Ready;
		}
		if ( ctx.regs[0] > static_cast<uint64_t>( std::numeric_limits<uint32_t>::max() ) )
			return VmStatus::InvalidEntityId;
		const uint32_t entId = static_cast<uint32_t>( ctx.regs[0] );
		const std::string_view trig = readVmStringSlice( ctx.linearMemory, ctx.regs[1] );
		const float blend = static_cast<float>( ctx.getF64( 2u ) );
		const bool ok = host->playAnimTrigger( host->userData, entId, trig, blend );
		ctx.setI64( 0u, ok ? 1 : 0 );
		return VmStatus::Ready;
	}

	static engine::core::extensibility::VmStatus
	onVmCallScript( engine::core::extensibility::VmSyscallContext& ctx, void* ud ) noexcept {
		using namespace engine::core::extensibility;
		const GameplayHostBridge* host = ud ? *static_cast<const GameplayHostBridge**>( ud ) : nullptr;
		const double fallback = ctx.getF64( 3u );
		if ( !host || !host->callScript ) {
			ctx.setF64( 0u, fallback );
			return VmStatus::Ready;
		}
		const std::string_view fnName = readVmStringSlice( ctx.linearMemory, ctx.regs[0] );
		const uint32_t nArgs = static_cast<uint32_t>( ctx.regs[1] );
		const uint32_t argOff = static_cast<uint32_t>( ctx.regs[2] );
		std::array<float, 16u> fArgs{};
		const uint32_t clampedArgs = std::min<uint32_t>( nArgs, 16u );
		for ( uint32_t i = 0u; i < clampedArgs; ++i ) {
			const size_t off = static_cast<size_t>( argOff ) + static_cast<size_t>( i ) * 8u;
			if ( off + 8u > ctx.linearMemory.size() )
				return VmStatus::OutOfBounds;
			double d = 0.0;
			std::memcpy( &d, ctx.linearMemory.data() + off, 8u );
			fArgs[i] = static_cast<float>( d );
		}
		float outRes = static_cast<float>( fallback );
		if ( host->callScript( host->userData, fnName, clampedArgs > 0u ? fArgs.data() : nullptr, clampedArgs,
							   outRes ) ) {
			ctx.setF64( 0u, static_cast<double>( outRes ) );
		} else {
			ctx.setF64( 0u, fallback );
		}
		return VmStatus::Ready;
	}

	[[nodiscard]] GraphResult<GameplayRuntimeInstance>
	prepareGameplayRuntime( const CompiledGraph& compiled ) const {
		using namespace engine::core::extensibility;
		const GraphAst& ast = compiled.ast;
		const SsaProgram& ssa = compiled.ssa;

		GameplayRuntimeInstance inst{};
		inst.graphName = ast.name;
		if ( compiled.gameplayVmLayout.valid && !compiled.gameplayVmProgram.code.empty() ) {
			inst.vmProgram = compiled.gameplayVmProgram;
			inst.vmLayout = compiled.gameplayVmLayout;
		} else {
			inst.vmProgram = GraphCompiler::emitGameplayVmProgram( ast, ssa, inst.vmLayout );
		}
		if ( !inst.vmLayout.valid || inst.vmProgram.code.empty() ) {
			return graphErr<GameplayRuntimeInstance>(
				CompileError::make( CompileErrorCode::SchemaError, "failed to lower gameplay graph to VmProgram" ) );
		}

		ScriptingVmConfig vcfg{};
		vcfg.enabled = true;
		vcfg.defaultGasLimit = 1000000ull;
		vcfg.instructionGasCost = 1u;
		vcfg.memoryOpGasCost = 1u;
		vcfg.syscallGasCost = 1u;
		vcfg.linearMemoryBytes = inst.vmLayout.requiredMemoryBytes;
		vcfg.maxStackDepth = 1024u;
		vcfg.maxCallDepth = 64u;
		vcfg.trapOnNonFiniteFloat = true;

		inst.vm = SandboxedScriptVm( vcfg, vmCapBits( VmCapability::AllGameplay ) );
		if ( inst.vm.validateProgram( inst.vmProgram ) != VmStatus::Ready ) {
			return graphErr<GameplayRuntimeInstance>( CompileError::make(
				CompileErrorCode::SchemaError, "gameplay VmProgram failed SandboxedScriptVm validation" ) );
		}
		inst.activeHostSlot = std::make_unique<const GameplayHostBridge*>( nullptr );
		void* slotPtr = inst.activeHostSlot.get();
		inst.vm.registerSyscall( VmSyscallBinding{ gameplaySyscallId( GameplaySyscallId::EcsHasComponent ),
												   vmCapBits( VmCapability::ReadWorldQuery ), &onVmEcsHasComponent,
												   slotPtr } );
		inst.vm.registerSyscall( VmSyscallBinding{ gameplaySyscallId( GameplaySyscallId::EcsGet ),
												   vmCapBits( VmCapability::ReadWorldQuery ), &onVmEcsGet, slotPtr } );
		inst.vm.registerSyscall( VmSyscallBinding{ gameplaySyscallId( GameplaySyscallId::EcsSet ),
												   vmCapBits( VmCapability::WriteWorldState ), &onVmEcsSet, slotPtr } );
		inst.vm.registerSyscall( VmSyscallBinding{ gameplaySyscallId( GameplaySyscallId::EventEmit ),
												   vmCapBits( VmCapability::EmitGameplayEvent ), &onVmEventEmit,
												   slotPtr } );
		inst.vm.registerSyscall( VmSyscallBinding{ gameplaySyscallId( GameplaySyscallId::ApplyImpulse ),
												   vmCapBits( VmCapability::WriteEntityImpulse ), &onVmApplyImpulse,
												   slotPtr } );
		inst.vm.registerSyscall( VmSyscallBinding{ gameplaySyscallId( GameplaySyscallId::RaycastQuery ),
												   vmCapBits( VmCapability::ReadWorldQuery ), &onVmRaycastQuery,
												   slotPtr } );
		inst.vm.registerSyscall( VmSyscallBinding{ gameplaySyscallId( GameplaySyscallId::PlayAnimTrigger ),
												   vmCapBits( VmCapability::WriteWorldState ), &onVmPlayAnimTrigger,
												   slotPtr } );
		inst.vm.registerSyscall( VmSyscallBinding{ gameplaySyscallId( GameplaySyscallId::CallScript ),
												   vmCapBits( VmCapability::InvokeScriptHost ), &onVmCallScript,
												   slotPtr } );

		inst.vmCtx.initCapacity( vcfg );
		inst.vmCtx.loadInitialData( inst.vmProgram );

		inst.inputNames.reserve( ast.inputs.size() );
		inst.inputTypes.reserve( ast.inputs.size() );
		for ( size_t i = 0u; i < ast.inputs.size(); ++i ) {
			inst.inputNames.push_back( ast.inputs[i].first );
			inst.inputTypes.push_back( ast.inputs[i].second );
			inst.writeSlotToMemory( inst.vmLayout.inputs[i].byteOffset, defaultLiteralFor( ast.inputs[i].second ) );
		}

		size_t bsIdx = 0u;
		for ( const auto& st : ast.states ) {
			inst.blendSpringNames.push_back( st.id );
			inst.writeSlotToMemory( inst.vmLayout.blendSprings[bsIdx++].byteOffset,
									LiteralValue::makeFloat( st.initial ? 1.0f : 0.0f ) );
		}
		for ( const auto& sp : ast.springs ) {
			inst.blendSpringNames.push_back( sp.id );
			inst.writeSlotToMemory( inst.vmLayout.blendSprings[bsIdx++].byteOffset,
									LiteralValue::makeFloat( sp.initial ) );
		}

		inst.initialNodeStates.assign( inst.vmLayout.stateCount, GameplayNodeState{} );
		inst.nodeStates.assign( inst.vmLayout.stateCount, GameplayNodeState{} );
		if ( inst.vmLayout.stateCount > 0u ) {
			const size_t stBytes = static_cast<size_t>( inst.vmLayout.stateCount ) * sizeof( GameplayNodeState );
			std::memcpy( inst.initialNodeStates.data(), inst.vmCtx.linearMemory.data() + inst.vmLayout.statesBase,
						 stBytes );
			std::memcpy( inst.nodeStates.data(), inst.initialNodeStates.data(), stBytes );
		}
		inst.stateNodeNames = inst.vmLayout.stateNodeNames;
		inst.stateNodeIndices = inst.vmLayout.stateNodeIndices;

		inst.outputNames.reserve( inst.vmLayout.outputs.size() );
		inst.outputs.reserve( inst.vmLayout.outputs.size() );
		for ( const auto& o : inst.vmLayout.outputs ) {
			inst.outputNames.push_back( o.name );
			inst.outputs.push_back( defaultLiteralFor( o.type ) );
		}

		return graphOk<GameplayRuntimeInstance>( std::move( inst ) );
	}

	// Executes the compiled Gameplay VmProgram directly on SandboxedScriptVm (0 steady-state heap allocs).
	static void stepGameplay( GameplayRuntimeInstance& inst, const GameplayHostBridge& host,
							  std::optional<uint64_t> gasLimitOverride = std::nullopt ) noexcept {
		using namespace engine::core::extensibility;
		if ( !inst.activeHostSlot )
			return;
		const size_t stateBytes = inst.nodeStates.size() * sizeof( GameplayNodeState );
		if ( stateBytes > 0u &&
			 static_cast<size_t>( inst.vmLayout.statesBase ) + stateBytes <= inst.vmCtx.linearMemory.size() ) {
			std::memcpy( inst.vmCtx.linearMemory.data() + inst.vmLayout.statesBase, inst.nodeStates.data(),
						 stateBytes );
		}

		*inst.activeHostSlot = &host;
		const VmExecutionResult vmRes =
			inst.vm.executeInContext( inst.vmProgram, inst.vmCtx, false, gasLimitOverride, 0u, {}, true );
		*inst.activeHostSlot = nullptr;

		inst.lastVmStatus = vmRes.status;
		inst.lastFaultPc = vmRes.finalPc;
		inst.lastInstructionsExecuted = vmRes.instructionsExecuted;

		if ( stateBytes > 0u &&
			 static_cast<size_t>( inst.vmLayout.statesBase ) + stateBytes <= inst.vmCtx.linearMemory.size() ) {
			std::memcpy( inst.nodeStates.data(), inst.vmCtx.linearMemory.data() + inst.vmLayout.statesBase,
						 stateBytes );
		}
		for ( size_t i = 0u; i < inst.vmLayout.outputs.size() && i < inst.outputs.size(); ++i ) {
			inst.outputs[i] = inst.readSlotFromMemory( inst.vmLayout.outputs[i].byteOffset, inst.vmLayout.outputs[i].type );
		}
	}

	// Checked execution returning structured GameplayRuntimeError on MissingEntity, MissingComponent, OutOfGas, etc.
	[[nodiscard]] static engine::fx::Result<engine::fx::Unit, GameplayRuntimeError>
	stepGameplayChecked( GameplayRuntimeInstance& inst, const GameplayHostBridge& host,
						 std::optional<uint64_t> gasLimitOverride = std::nullopt ) {
		using engine::core::extensibility::VmStatus;
		stepGameplay( inst, host, gasLimitOverride );
		if ( inst.lastVmStatus != VmStatus::Halted ) {
			GameplayRuntimeError err{};
			err.vmStatus = inst.lastVmStatus;
			err.graphName = inst.graphName;
			err.nodeName = inst.faultNodeName( inst.lastFaultPc );
			err.faultPc = inst.lastFaultPc;
			if ( inst.lastVmStatus == VmStatus::MissingEntity ) {
				err.detail = "ECS access failed: target entity does not exist or is not alive";
			} else if ( inst.lastVmStatus == VmStatus::MissingComponent ) {
				err.detail = "ECS access failed: target entity is missing requested component or field";
			} else if ( inst.lastVmStatus == VmStatus::InvalidEntityId ) {
				err.detail = "ECS access failed: entity ID is out of valid 32-bit range [0, UINT32_MAX]";
			} else if ( inst.lastVmStatus == VmStatus::OutOfGas ) {
				err.detail = "gameplay graph execution exceeded gas/instruction budget";
			} else {
				err.detail = "SandboxedScriptVm halted with status " +
							 std::to_string( static_cast<uint32_t>( inst.lastVmStatus ) );
			}
			return engine::fx::Result<engine::fx::Unit, GameplayRuntimeError>::failure( std::move( err ) );
		}
		return engine::fx::Result<engine::fx::Unit, GameplayRuntimeError>::success( engine::fx::Unit{} );
	}

	// Composable typed Effect wrapper for gameplay graph execution on SandboxedScriptVm.
	[[nodiscard]] static auto stepGameplayEffect( GameplayRuntimeInstance& inst, const GameplayHostBridge& host,
												  std::optional<uint64_t> gasLimitOverride = std::nullopt ) {
		return engine::fx::defer<engine::fx::Unit, GameplayRuntimeError, engine::fx::Unit>(
			[&inst, host, gasLimitOverride](
				const engine::fx::Unit& ) -> engine::fx::Result<engine::fx::Unit, GameplayRuntimeError> {
				return stepGameplayChecked( inst, host, gasLimitOverride );
			} );
	}

	// ========================================================================
	// Single-Sample Convenience Evaluation
	// ========================================================================

	[[nodiscard]] GraphResult<SingleEvalResult>
	evaluateSingle( const CompiledGraph& compiled,
					const std::unordered_map<std::string, LiteralValue>& portValues,
					const GameplayHostBridge* host = nullptr ) const {
		if ( compiled.ast.hasGameplayExecNodes ) {
			auto prep = prepareGameplayRuntime( compiled );
			if ( !prep )
				return graphErr<SingleEvalResult>( std::move( prep ).error() );
			GameplayRuntimeInstance inst = std::move( prep ).value();

			std::unordered_set<std::string> stateSet;
			for ( const auto& st : compiled.ast.states )
				stateSet.insert( st.id );

			for ( const auto& [port, lv] : portValues ) {
				if ( const auto idx = inst.findInputIndex( port ); idx.has_value() ) {
					if ( auto ok = validatePortLiteral( port, inst.inputTypes[*idx], lv, false ); !ok )
						return graphErr<SingleEvalResult>( std::move( ok ).error() );
					(void)inst.setInput( *idx, lv );
					continue;
				}
				bool foundState = false;
				for ( size_t si = 0u; si < inst.blendSpringNames.size(); ++si ) {
					if ( inst.blendSpringNames[si] == port ) {
						if ( auto ok = validatePortLiteral( port, ValueType::Float, lv, stateSet.contains( port ) );
							 !ok )
							return graphErr<SingleEvalResult>( std::move( ok ).error() );
						inst.writeSlotToMemory( inst.vmLayout.blendSprings[si].byteOffset, lv );
						foundState = true;
						break;
					}
				}
				if ( !foundState ) {
					return graphErr<SingleEvalResult>( CompileError::make(
						CompileErrorCode::SchemaError, "unknown preview input '" + port + "'", port ) );
				}
			}

			const GameplayHostBridge emptyHost{};
			stepGameplay( inst, host != nullptr ? *host : emptyHost );

			SingleEvalResult out{};
			for ( size_t i = 0u; i < inst.outputNames.size(); ++i )
				out.outputs.emplace( inst.outputNames[i], inst.outputs[i] );
			for ( const auto& w : inst.vmLayout.wires ) {
				out.wireTrace.emplace( w.name, inst.readSlotFromMemory( w.byteOffset, w.type ) );
			}
			for ( const auto& [wName, wVal] : compiled.ssa.origin.wireOrder ) {
				if ( wVal.kind == IrValKind::Const ) {
					out.wireTrace.emplace( wName, wVal.constVal );
				}
			}
			return graphOk<SingleEvalResult>( std::move( out ) );
		}

		TraceRequest req{};
		req.initialValues = portValues;
		req.sampleCount = 1u;
		req.sampleHz = cfg_.previewSampleHz;
		req.substeps = 1u;
		auto trRes = trace( compiled, req );
		if ( !trRes )
			return graphErr<SingleEvalResult>( std::move( trRes ).error() );

		const TraceResult& tr = trRes.value();
		auto extractAt0 = []( const ColumnValue& c ) -> LiteralValue {
			switch ( c.type ) {
				case ValueType::Float:
					return LiteralValue::makeFloat( c.f32[0] );
				case ValueType::Float3:
					return LiteralValue::makeFloat3( c.f32x3[0][0], c.f32x3[1][0], c.f32x3[2][0] );
				case ValueType::Uint:
					return LiteralValue::makeUint( c.u32[0] );
				case ValueType::Bool:
					return LiteralValue::makeBool( c.b[0] != 0u );
			}
			return LiteralValue::makeFloat( 0.0f );
		};

		SingleEvalResult out{};
		for ( const auto& [ok, _] : compiled.ast.outputTypes )
			out.outputs.emplace( ok, extractAt0( tr.columns.at( "@" + ok ) ) );
		for ( const auto& wireName : compiled.ast.topologicalOrder )
			out.wireTrace.emplace( wireName, extractAt0( tr.columns.at( wireName ) ) );
		return graphOk<SingleEvalResult>( std::move( out ) );
	}

	// ========================================================================
	// Runtime Reverse-Mode Automatic Differentiation (Single-Pass VJP Backprop)
	// ========================================================================

	[[nodiscard]] GraphResult<ReverseAdResult>
	evaluateReverseAd( const CompiledGraph& compiled,
					   const std::unordered_map<std::string, LiteralValue>& portValues,
					   const std::unordered_map<std::string, LiteralValue>& outputSeedGrads ) const {
		const GraphAst& ast = compiled.ast;
		const SsaProgram& ssa = compiled.ssa;

		// Build 1-sample port columns
		std::unordered_map<std::string, ColumnValue> held;
		for ( const auto& [k, t] : ast.inputs ) {
			LiteralValue lv{};
			if ( const auto it = portValues.find( k ); it != portValues.end() ) {
				if ( auto ok = validatePortLiteral( k, t, it->second, false ); !ok )
					return graphErr<ReverseAdResult>( std::move( ok ).error() );
				lv = it->second;
			} else if ( t == ValueType::Float )
				lv = LiteralValue::makeFloat( 0.0f );
			else if ( t == ValueType::Float3 )
				lv = LiteralValue::makeFloat3( 0.0f, 0.0f, 0.0f );
			else if ( t == ValueType::Uint )
				lv = LiteralValue::makeUint( 0u );
			else
				lv = LiteralValue::makeBool( false );
			held.emplace( k, ColumnValue::splatConst( lv, 1u ) );
		}
		for ( const auto& st : ast.states ) {
			float w = st.initial ? 1.0f : 0.0f;
			if ( const auto it = portValues.find( st.id ); it != portValues.end() )
				w = it->second.f32;
			held.emplace( st.id, ColumnValue::splatConst( LiteralValue::makeFloat( w ), 1u ) );
		}
		for ( const auto& sp : ast.springs ) {
			float v = sp.initial;
			if ( const auto it = portValues.find( sp.id ); it != portValues.end() )
				v = it->second.f32;
			held.emplace( sp.id, ColumnValue::splatConst( LiteralValue::makeFloat( v ), 1u ) );
		}

		// Forward primal sweep
		std::unordered_map<uint32_t, ColumnValue> worked;
		worked.reserve( ssa.evalOrder.size() );
		for ( const uint32_t nid : ssa.evalOrder ) {
			const IrNode& node = ssa.nodes[nid];
			std::vector<ColumnValue> scratch;
			scratch.reserve( node.args.size() );
			std::vector<const ColumnValue*> ptrs;
			ptrs.reserve( node.args.size() );
			for ( const auto& a : node.args ) {
				if ( a.kind == IrValKind::Const ) {
					scratch.push_back( ColumnValue::splatConst( a.constVal, 1u ) );
					ptrs.push_back( &scratch.back() );
				} else if ( a.kind == IrValKind::Port ) {
					ptrs.push_back( &held.at( a.portName ) );
				} else {
					ptrs.push_back( &worked.at( a.irId ) );
				}
			}
			worked.emplace( nid, evalNodeColumn( node, ptrs, 1u ) );
		}

		auto readScalar = [&]( const IrVal& v ) -> float {
			if ( v.kind == IrValKind::Const )
				return v.constVal.f32;
			if ( v.kind == IrValKind::Port )
				return held.at( v.portName ).f32[0];
			return worked.at( v.irId ).f32[0];
		};
		auto readVec3 = [&]( const IrVal& v ) -> simd_float3 {
			if ( v.type == ValueType::Float ) {
				const float s = readScalar( v );
				return simd_float3{ s, s, s };
			}
			if ( v.kind == IrValKind::Const )
				return simd_float3{ v.constVal.f32x3[0], v.constVal.f32x3[1], v.constVal.f32x3[2] };
			if ( v.kind == IrValKind::Port ) {
				const auto& c = held.at( v.portName );
				return simd_float3{ c.f32x3[0][0], c.f32x3[1][0], c.f32x3[2][0] };
			}
			const auto& c = worked.at( v.irId );
			return simd_float3{ c.f32x3[0][0], c.f32x3[1][0], c.f32x3[2][0] };
		};
		auto readBool = [&]( const IrVal& v ) -> bool {
			if ( v.kind == IrValKind::Const )
				return v.constVal.b;
			if ( v.kind == IrValKind::Port )
				return held.at( v.portName ).b[0] != 0u;
			return worked.at( v.irId ).b[0] != 0u;
		};
		auto readLiteral = [&]( const IrVal& v ) -> LiteralValue {
			if ( v.kind == IrValKind::Const )
				return v.constVal;
			const ColumnValue& c = ( v.kind == IrValKind::Port ) ? held.at( v.portName ) : worked.at( v.irId );
			switch ( c.type ) {
				case ValueType::Float:
					return LiteralValue::makeFloat( c.f32[0] );
				case ValueType::Float3:
					return LiteralValue::makeFloat3( c.f32x3[0][0], c.f32x3[1][0], c.f32x3[2][0] );
				case ValueType::Uint:
					return LiteralValue::makeUint( c.u32[0] );
				case ValueType::Bool:
					return LiteralValue::makeBool( c.b[0] != 0u );
			}
			return LiteralValue::makeFloat( 0.0f );
		};

		ReverseAdResult result{};
		for ( const auto& [ok, ov] : ssa.outputs )
			result.primalOutputs.emplace( ok, readLiteral( ov ) );
		for ( const auto& [k, t] : ast.inputs ) {
			if ( t == ValueType::Float )
				result.inputGrads.emplace( k, LiteralValue::makeFloat( 0.0f ) );
			else if ( t == ValueType::Float3 )
				result.inputGrads.emplace( k, LiteralValue::makeFloat3( 0.0f, 0.0f, 0.0f ) );
		}

		// Node adjoints (stored as simd_float3 for uniform handling; scalar uses .x)
		std::unordered_map<uint32_t, simd_float3> nodeAdj;
		nodeAdj.reserve( ssa.evalOrder.size() );
		for ( const uint32_t nid : ssa.evalOrder )
			nodeAdj.emplace( nid, simd_float3{ 0.0f, 0.0f, 0.0f } );

		auto accumScalar = [&]( const IrVal& target, float dg ) {
			if ( target.type != ValueType::Float )
				return;
			if ( target.kind == IrValKind::Ref )
				nodeAdj[target.irId].x += dg;
			else if ( target.kind == IrValKind::Port && target.portKind == IrPortKind::Input )
				result.inputGrads[target.portName].f32 += dg;
		};
		auto accumVec3 = [&]( const IrVal& target, simd_float3 dg ) {
			if ( target.type == ValueType::Float ) {
				accumScalar( target, dg.x + dg.y + dg.z );
				return;
			}
			if ( target.type != ValueType::Float3 )
				return;
			if ( target.kind == IrValKind::Ref ) {
				nodeAdj[target.irId] += dg;
			} else if ( target.kind == IrValKind::Port && target.portKind == IrPortKind::Input ) {
				auto& g = result.inputGrads[target.portName].f32x3;
				g[0] += dg.x;
				g[1] += dg.y;
				g[2] += dg.z;
			}
		};

		// Seed output adjoints
		for ( size_t i = 0u; i < ssa.outputs.size(); ++i ) {
			const auto& [ok, ov] = ssa.outputs[i];
			const ValueType ot = ast.outputTypes[i].second;
			const auto it = outputSeedGrads.find( ok );
			if ( it == outputSeedGrads.end() )
				continue;
			if ( ot == ValueType::Float && it->second.type == ValueType::Float )
				accumScalar( ov, it->second.f32 );
			else if ( ot == ValueType::Float3 && it->second.type == ValueType::Float3 )
				accumVec3( ov, simd_float3{ it->second.f32x3[0], it->second.f32x3[1], it->second.f32x3[2] } );
		}

		// Reverse sweep
		for ( auto it = ssa.evalOrder.rbegin(); it != ssa.evalOrder.rend(); ++it ) {
			const uint32_t nid = *it;
			const IrNode& node = ssa.nodes[nid];
			if ( node.type != ValueType::Float && node.type != ValueType::Float3 )
				continue;

			if ( node.type == ValueType::Float ) {
				const float g = nodeAdj.at( nid ).x;
				if ( g == 0.0f )
					continue;
				const float vn = worked.at( nid ).f32[0];
				switch ( node.op ) {
					case NodeOp::Add:
						accumScalar( node.args[0], g );
						accumScalar( node.args[1], g );
						break;
					case NodeOp::Sub:
						accumScalar( node.args[0], g );
						accumScalar( node.args[1], -g );
						break;
					case NodeOp::Mul:
						accumScalar( node.args[0], g * readScalar( node.args[1] ) );
						accumScalar( node.args[1], g * readScalar( node.args[0] ) );
						break;
					case NodeOp::Div: {
						const float b = readScalar( node.args[1] );
						accumScalar( node.args[0], g / b );
						accumScalar( node.args[1], -g * ( vn / b ) );
						break;
					}
					case NodeOp::Fma:
						accumScalar( node.args[0], g * readScalar( node.args[1] ) );
						accumScalar( node.args[1], g * readScalar( node.args[0] ) );
						accumScalar( node.args[2], g );
						break;
					case NodeOp::Fms:
						accumScalar( node.args[0], g * readScalar( node.args[1] ) );
						accumScalar( node.args[1], g * readScalar( node.args[0] ) );
						accumScalar( node.args[2], -g );
						break;
					case NodeOp::Fnma:
						accumScalar( node.args[0], -g * readScalar( node.args[1] ) );
						accumScalar( node.args[1], -g * readScalar( node.args[0] ) );
						accumScalar( node.args[2], g );
						break;
					case NodeOp::Neg:
						accumScalar( node.args[0], -g );
						break;
					case NodeOp::Abs: {
						const float a = readScalar( node.args[0] );
						accumScalar( node.args[0], a > 0.0f ? g : ( a < 0.0f ? -g : 0.0f ) );
						break;
					}
					case NodeOp::Sqrt:
						accumScalar( node.args[0], vn > 0.0f ? ( 0.5f * g / vn ) : 0.0f );
						break;
					case NodeOp::Exp:
						accumScalar( node.args[0], g * vn );
						break;
					case NodeOp::Log:
						accumScalar( node.args[0], g / readScalar( node.args[0] ) );
						break;
					case NodeOp::Sin:
						accumScalar( node.args[0], g * std::cosf( readScalar( node.args[0] ) ) );
						break;
					case NodeOp::Cos:
						accumScalar( node.args[0], -g * std::sinf( readScalar( node.args[0] ) ) );
						break;
					case NodeOp::Pow: {
						const float a = readScalar( node.args[0] );
						const float b = readScalar( node.args[1] );
						if ( b != 0.0f )
							accumScalar( node.args[0], g * b * std::powf( a, b - 1.0f ) );
						if ( a > 0.0f )
							accumScalar( node.args[1], g * vn * std::logf( a ) );
						break;
					}
					case NodeOp::Min: {
						const float a = readScalar( node.args[0] );
						const float b = readScalar( node.args[1] );
						if ( a <= b )
							accumScalar( node.args[0], g );
						else
							accumScalar( node.args[1], g );
						break;
					}
					case NodeOp::Max: {
						const float a = readScalar( node.args[0] );
						const float b = readScalar( node.args[1] );
						if ( a >= b )
							accumScalar( node.args[0], g );
						else
							accumScalar( node.args[1], g );
						break;
					}
					case NodeOp::Sat: {
						const float x = readScalar( node.args[0] );
						if ( x > 0.0f && x < 1.0f )
							accumScalar( node.args[0], g );
						break;
					}
					case NodeOp::Clamp: {
						const float x = readScalar( node.args[0] );
						const float lo = readScalar( node.args[1] );
						const float hi = readScalar( node.args[2] );
						const float m = ( x >= lo ) ? x : lo;
						if ( m <= hi ) {
							if ( x >= lo )
								accumScalar( node.args[0], g );
							else
								accumScalar( node.args[1], g );
						} else {
							accumScalar( node.args[2], g );
						}
						break;
					}
					case NodeOp::Mix: {
						const float a = readScalar( node.args[0] );
						const float b = readScalar( node.args[1] );
						const float t = readScalar( node.args[2] );
						accumScalar( node.args[0], g * ( 1.0f - t ) );
						accumScalar( node.args[1], g * t );
						accumScalar( node.args[2], g * ( b - a ) );
						break;
					}
					case NodeOp::MixConst: {
						const float delta = readScalar( node.args[1] );
						const float t = readScalar( node.args[2] );
						accumScalar( node.args[0], g );
						accumScalar( node.args[1], g * t );
						accumScalar( node.args[2], g * delta );
						break;
					}
					case NodeOp::Smoothstep: {
						const float lo = readScalar( node.args[0] );
						const float hi = readScalar( node.args[1] );
						const float x = readScalar( node.args[2] );
						const float inv = 1.0f / ( hi - lo );
						const float u = ( x - lo ) * inv;
						if ( u > 0.0f && u < 1.0f ) {
							const float du = g * 6.0f * u * ( 1.0f - u );
							accumScalar( node.args[2], du * inv );
							accumScalar( node.args[0], du * ( u - 1.0f ) * inv );
							accumScalar( node.args[1], -du * u * inv );
						}
						break;
					}
					case NodeOp::SmoothstepConst: {
						const float lo = readScalar( node.args[0] );
						const float inv = readScalar( node.args[1] );
						const float x = readScalar( node.args[2] );
						const float u = ( x - lo ) * inv;
						if ( u > 0.0f && u < 1.0f ) {
							const float du = g * 6.0f * u * ( 1.0f - u );
							accumScalar( node.args[2], du * inv );
						}
						break;
					}
					case NodeOp::Select:
						if ( readBool( node.args[0] ) )
							accumScalar( node.args[1], g );
						else
							accumScalar( node.args[2], g );
						break;
					case NodeOp::Dot:
						accumVec3( node.args[0], readVec3( node.args[1] ) * g );
						accumVec3( node.args[1], readVec3( node.args[0] ) * g );
						break;
					case NodeOp::X:
						accumVec3( node.args[0], simd_float3{ g, 0.0f, 0.0f } );
						break;
					case NodeOp::Y:
						accumVec3( node.args[0], simd_float3{ 0.0f, g, 0.0f } );
						break;
					case NodeOp::Z:
						accumVec3( node.args[0], simd_float3{ 0.0f, 0.0f, g } );
						break;
					default:
						break;
				}
			} else {
				const simd_float3 g = nodeAdj.at( nid );
				if ( g.x == 0.0f && g.y == 0.0f && g.z == 0.0f )
					continue;
				const auto& wc = worked.at( nid );
				const simd_float3 vn{ wc.f32x3[0][0], wc.f32x3[1][0], wc.f32x3[2][0] };
				switch ( node.op ) {
					case NodeOp::Add:
						accumVec3( node.args[0], g );
						accumVec3( node.args[1], g );
						break;
					case NodeOp::Sub:
						accumVec3( node.args[0], g );
						accumVec3( node.args[1], -g );
						break;
					case NodeOp::Mul:
						accumVec3( node.args[0], g * readVec3( node.args[1] ) );
						accumVec3( node.args[1], g * readVec3( node.args[0] ) );
						break;
					case NodeOp::Div: {
						const simd_float3 b = readVec3( node.args[1] );
						accumVec3( node.args[0], g / b );
						accumVec3( node.args[1], -g * ( vn / b ) );
						break;
					}
					case NodeOp::Fma:
						accumVec3( node.args[0], g * readVec3( node.args[1] ) );
						accumVec3( node.args[1], g * readVec3( node.args[0] ) );
						accumVec3( node.args[2], g );
						break;
					case NodeOp::Fms:
						accumVec3( node.args[0], g * readVec3( node.args[1] ) );
						accumVec3( node.args[1], g * readVec3( node.args[0] ) );
						accumVec3( node.args[2], -g );
						break;
					case NodeOp::Fnma:
						accumVec3( node.args[0], -g * readVec3( node.args[1] ) );
						accumVec3( node.args[1], -g * readVec3( node.args[0] ) );
						accumVec3( node.args[2], g );
						break;
					case NodeOp::Neg:
						accumVec3( node.args[0], -g );
						break;
					case NodeOp::Abs: {
						const simd_float3 a = readVec3( node.args[0] );
						accumVec3( node.args[0], simd_float3{
													 a.x > 0.0f ? g.x : ( a.x < 0.0f ? -g.x : 0.0f ),
													 a.y > 0.0f ? g.y : ( a.y < 0.0f ? -g.y : 0.0f ),
													 a.z > 0.0f ? g.z : ( a.z < 0.0f ? -g.z : 0.0f ),
												 } );
						break;
					}
					case NodeOp::Sqrt:
						accumVec3( node.args[0], simd_float3{
													 vn.x > 0.0f ? ( 0.5f * g.x / vn.x ) : 0.0f,
													 vn.y > 0.0f ? ( 0.5f * g.y / vn.y ) : 0.0f,
													 vn.z > 0.0f ? ( 0.5f * g.z / vn.z ) : 0.0f,
												 } );
						break;
					case NodeOp::Exp:
						accumVec3( node.args[0], g * vn );
						break;
					case NodeOp::Log:
						accumVec3( node.args[0], g / readVec3( node.args[0] ) );
						break;
					case NodeOp::Sin:
						accumVec3( node.args[0], g * simd::cos( readVec3( node.args[0] ) ) );
						break;
					case NodeOp::Cos:
						accumVec3( node.args[0], -g * simd::sin( readVec3( node.args[0] ) ) );
						break;
					case NodeOp::Pow: {
						const simd_float3 a = readVec3( node.args[0] );
						const simd_float3 b = readVec3( node.args[1] );
						accumVec3( node.args[0], simd_float3{
													 b.x != 0.0f ? ( g.x * b.x * std::powf( a.x, b.x - 1.0f ) ) : 0.0f,
													 b.y != 0.0f ? ( g.y * b.y * std::powf( a.y, b.y - 1.0f ) ) : 0.0f,
													 b.z != 0.0f ? ( g.z * b.z * std::powf( a.z, b.z - 1.0f ) ) : 0.0f,
												 } );
						accumVec3( node.args[1], simd_float3{
													 a.x > 0.0f ? ( g.x * vn.x * std::logf( a.x ) ) : 0.0f,
													 a.y > 0.0f ? ( g.y * vn.y * std::logf( a.y ) ) : 0.0f,
													 a.z > 0.0f ? ( g.z * vn.z * std::logf( a.z ) ) : 0.0f,
												 } );
						break;
					}
					case NodeOp::Min:
					case NodeOp::Max: {
						const simd_float3 a = readVec3( node.args[0] );
						const simd_float3 b = readVec3( node.args[1] );
						const bool isMin = ( node.op == NodeOp::Min );
						auto pick = [isMin]( float x, float y ) noexcept { return isMin ? ( x <= y ) : ( x >= y ); };
						accumVec3( node.args[0], simd_float3{ pick( a.x, b.x ) ? g.x : 0.0f,
															  pick( a.y, b.y ) ? g.y : 0.0f,
															  pick( a.z, b.z ) ? g.z : 0.0f } );
						accumVec3( node.args[1], simd_float3{ pick( a.x, b.x ) ? 0.0f : g.x,
															  pick( a.y, b.y ) ? 0.0f : g.y,
															  pick( a.z, b.z ) ? 0.0f : g.z } );
						break;
					}
					case NodeOp::Sat: {
						const simd_float3 x = readVec3( node.args[0] );
						accumVec3( node.args[0], simd_float3{ ( x.x > 0.0f && x.x < 1.0f ) ? g.x : 0.0f,
															  ( x.y > 0.0f && x.y < 1.0f ) ? g.y : 0.0f,
															  ( x.z > 0.0f && x.z < 1.0f ) ? g.z : 0.0f } );
						break;
					}
					case NodeOp::Clamp: {
						const simd_float3 x = readVec3( node.args[0] );
						const simd_float3 lo = readVec3( node.args[1] );
						const simd_float3 hi = readVec3( node.args[2] );
						simd_float3 dx{ 0.0f, 0.0f, 0.0f };
						simd_float3 dlo{ 0.0f, 0.0f, 0.0f };
						simd_float3 dhi{ 0.0f, 0.0f, 0.0f };
						for ( int c = 0; c < 3; ++c ) {
							const float m = ( x[c] >= lo[c] ) ? x[c] : lo[c];
							if ( m <= hi[c] ) {
								if ( x[c] >= lo[c] )
									dx[c] = g[c];
								else
									dlo[c] = g[c];
							} else {
								dhi[c] = g[c];
							}
						}
						accumVec3( node.args[0], dx );
						accumVec3( node.args[1], dlo );
						accumVec3( node.args[2], dhi );
						break;
					}
					case NodeOp::Mix: {
						const simd_float3 a = readVec3( node.args[0] );
						const simd_float3 b = readVec3( node.args[1] );
						const simd_float3 t = readVec3( node.args[2] );
						accumVec3( node.args[0], g * ( simd_float3{ 1.0f, 1.0f, 1.0f } - t ) );
						accumVec3( node.args[1], g * t );
						accumVec3( node.args[2], g * ( b - a ) );
						break;
					}
					case NodeOp::MixConst: {
						const simd_float3 delta = readVec3( node.args[1] );
						const simd_float3 t = readVec3( node.args[2] );
						accumVec3( node.args[0], g );
						accumVec3( node.args[1], g * t );
						accumVec3( node.args[2], g * delta );
						break;
					}
					case NodeOp::Smoothstep: {
						const simd_float3 lo = readVec3( node.args[0] );
						const simd_float3 hi = readVec3( node.args[1] );
						const simd_float3 x = readVec3( node.args[2] );
						const simd_float3 inv = simd_float3{ 1.0f, 1.0f, 1.0f } / ( hi - lo );
						const simd_float3 u = ( x - lo ) * inv;
						const simd_float3 du{
							( u.x > 0.0f && u.x < 1.0f ) ? ( g.x * 6.0f * u.x * ( 1.0f - u.x ) ) : 0.0f,
							( u.y > 0.0f && u.y < 1.0f ) ? ( g.y * 6.0f * u.y * ( 1.0f - u.y ) ) : 0.0f,
							( u.z > 0.0f && u.z < 1.0f ) ? ( g.z * 6.0f * u.z * ( 1.0f - u.z ) ) : 0.0f,
						};
						accumVec3( node.args[2], du * inv );
						accumVec3( node.args[0], du * ( u - simd_float3{ 1.0f, 1.0f, 1.0f } ) * inv );
						accumVec3( node.args[1], -du * u * inv );
						break;
					}
					case NodeOp::SmoothstepConst: {
						const simd_float3 lo = readVec3( node.args[0] );
						const simd_float3 inv = readVec3( node.args[1] );
						const simd_float3 x = readVec3( node.args[2] );
						const simd_float3 u = ( x - lo ) * inv;
						const simd_float3 du{
							( u.x > 0.0f && u.x < 1.0f ) ? ( g.x * 6.0f * u.x * ( 1.0f - u.x ) ) : 0.0f,
							( u.y > 0.0f && u.y < 1.0f ) ? ( g.y * 6.0f * u.y * ( 1.0f - u.y ) ) : 0.0f,
							( u.z > 0.0f && u.z < 1.0f ) ? ( g.z * 6.0f * u.z * ( 1.0f - u.z ) ) : 0.0f,
						};
						accumVec3( node.args[2], du * inv );
						break;
					}
					case NodeOp::Select:
						if ( readBool( node.args[0] ) )
							accumVec3( node.args[1], g );
						else
							accumVec3( node.args[2], g );
						break;
					case NodeOp::Vec3:
						accumScalar( node.args[0], g.x );
						accumScalar( node.args[1], g.y );
						accumScalar( node.args[2], g.z );
						break;
					default:
						break;
				}
			}
		}

		return graphOk<ReverseAdResult>( std::move( result ) );
	}

	// ========================================================================
	// Canonical Stdin Sample Formatter (Compatible with preview.py::samples)
	// ========================================================================

	[[nodiscard]] GraphResult<std::string> formatSamplesStdin( const CompiledGraph& compiled,
															   const TraceRequest& req = {} ) const {
		const GraphAst& ast = compiled.ast;
		const uint32_t sampleCount = ( req.sampleCount > 0u ) ? req.sampleCount : cfg_.previewSampleCount;
		if ( req.keys.size() > cfg_.maxPreviewKeys ) {
			return graphErr<std::string>( CompileError::make(
				CompileErrorCode::LimitExceeded, "preview key count exceeds max_preview_keys" ) );
		}

		std::unordered_map<std::string, ValueType> portTypes;
		std::unordered_map<std::string, LiteralValue> current;
		std::unordered_set<std::string> stateSet;
		for ( const auto& [k, t] : ast.inputs ) {
			portTypes.emplace( k, t );
			if ( t == ValueType::Float )
				current.emplace( k, LiteralValue::makeFloat( 0.0f ) );
			else if ( t == ValueType::Float3 )
				current.emplace( k, LiteralValue::makeFloat3( 0.0f, 0.0f, 0.0f ) );
			else if ( t == ValueType::Uint )
				current.emplace( k, LiteralValue::makeUint( 0u ) );
			else
				current.emplace( k, LiteralValue::makeBool( false ) );
		}
		for ( const auto& st : ast.states ) {
			portTypes.emplace( st.id, ValueType::Float );
			current.emplace( st.id, LiteralValue::makeFloat( st.initial ? 1.0f : 0.0f ) );
			stateSet.insert( st.id );
		}
		for ( const auto& sp : ast.springs ) {
			portTypes.emplace( sp.id, ValueType::Float );
			current.emplace( sp.id, LiteralValue::makeFloat( sp.initial ) );
		}
		for ( const auto& [port, lv] : req.initialValues ) {
			const auto it = portTypes.find( port );
			if ( it == portTypes.end() ) {
				return graphErr<std::string>(
					CompileError::make( CompileErrorCode::SchemaError, "unknown preview input '" + port + "'", port ) );
			}
			if ( auto ok = validatePortLiteral( port, it->second, lv, stateSet.contains( port ) ); !ok )
				return graphErr<std::string>( std::move( ok ).error() );
			current[port] = lv;
		}

		std::unordered_map<uint32_t, std::unordered_map<std::string, LiteralValue>> changes;
		for ( const auto& ke : req.keys ) {
			if ( ke.frame >= sampleCount ) {
				return graphErr<std::string>( CompileError::make(
					CompileErrorCode::InvalidRange, "preview key frame out of range" ) );
			}
			const auto it = portTypes.find( ke.port );
			if ( it == portTypes.end() ) {
				return graphErr<std::string>( CompileError::make(
					CompileErrorCode::SchemaError, "unknown preview key port '" + ke.port + "'", ke.port ) );
			}
			if ( auto ok = validatePortLiteral( ke.port, it->second, ke.value, stateSet.contains( ke.port ) ); !ok )
				return graphErr<std::string>( std::move( ok ).error() );
			if ( !changes[ke.frame].emplace( ke.port, ke.value ).second ) {
				return graphErr<std::string>( CompileError::make(
					CompileErrorCode::DuplicatePort, "ambiguous input at same frame", ke.port ) );
			}
		}

		std::ostringstream oss;
		oss.precision( 9 );
		for ( uint32_t frame = 0u; frame < sampleCount; ++frame ) {
			if ( const auto chIt = changes.find( frame ); chIt != changes.end() ) {
				for ( const auto& [port, lv] : chIt->second )
					current[port] = lv;
			}
			bool first = true;
			auto sep = [&]() {
				if ( !first )
					oss << ' ';
				first = false;
			};
			for ( const auto& [k, t] : ast.inputs ) {
				const LiteralValue& lv = current.at( k );
				if ( t == ValueType::Float ) {
					sep();
					oss << lv.f32;
				} else if ( t == ValueType::Float3 ) {
					sep();
					oss << lv.f32x3[0] << ' ' << lv.f32x3[1] << ' ' << lv.f32x3[2];
				} else if ( t == ValueType::Uint ) {
					sep();
					oss << lv.u32;
				} else {
					sep();
					oss << ( lv.b ? 1 : 0 );
				}
			}
			for ( const auto& st : ast.states ) {
				sep();
				oss << current.at( st.id ).f32;
			}
			for ( const auto& sp : ast.springs ) {
				sep();
				oss << current.at( sp.id ).f32;
			}
			oss << '\n';
		}
		return graphOk<std::string>( oss.str() );
	}
};

// ============================================================================
// Event- & Deadline-Driven Gameplay Graph System on SystemScheduler
// ============================================================================

class GameplayGraphSystem {
	GameplayRuntimeInstance* instance_ = nullptr;
	GameplayHostBridge host_{};
	engine::events::EventCursor<engine::scripting::ScriptSignalEvent> signalCursor_{};
	engine::scripting::EventFaultPolicy faultPolicy_ = engine::scripting::EventFaultPolicy::QuarantineAndYield;
	uint64_t triggerEventHash_ = 0ull;
	bool filterByEventName_ = false;
	bool ignoreSelfDomainEvents_ = true;
	std::optional<uint32_t> triggerInputIdx_{};
	std::optional<uint32_t> entityIdInputIdx_{};
	std::optional<uint32_t> payloadInputIdx_{};
	std::optional<uint32_t> dtInputIdx_{};
	std::optional<uint64_t> gasLimitOverride_{};
	engine::events::SimTimeNs lastStepNs_ = 0ull;
	bool hasLastStepNs_ = false;
	uint64_t ticksExecuted_ = 0ull;
	uint64_t eventsProcessed_ = 0ull;
	uint64_t quarantinedEvents_ = 0ull;
	engine::scripting::FaultedSignalRecord lastFaultedSignal_{};

	[[nodiscard]] static engine::events::SimTimeNs secondsToNs( double sec ) noexcept {
		if ( !std::isfinite( sec ) || sec <= 0.0 )
			return 0ull;
		const double scaled = sec * 1e9;
		return static_cast<engine::events::SimTimeNs>( std::llround( scaled ) );
	}

	[[nodiscard]] engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>
	stepTick( const engine::tick::TickEnv& env ) noexcept {
		using namespace engine::tick;
		using engine::core::extensibility::VmStatus;
		using engine::scripting::EventFaultPolicy;
		using engine::scripting::FaultedSignalRecord;
		using engine::scripting::ScriptSignalEvent;

		const auto& clock = env.template get<TickClockView>();
		const auto& evRt = env.template get<engine::events::EventRuntime>();
		++ticksExecuted_;

		if ( !instance_ ) {
			return engine::fx::Result<TickOutcome, TickError>::success( TickOutcome::sleepUntilEvent() );
		}

		GameplayHostBridge activeHost = host_;
		activeHost.eventRuntime = &evRt;

		const double elapsedSec = ( hasLastStepNs_ && clock.simTimeNs >= lastStepNs_ )
									  ? ( static_cast<double>( clock.simTimeNs - lastStepNs_ ) * 1e-9 )
									  : 0.0;
		bool ranForEvent = false;

		// Peek EventBus signals and advance cursor ONE envelope at a time so any middle-event
		// failure preserves the unprocessed suffix without dropping or double-processing events.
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
				if ( filterByEventName_ && envelope.payload.nameHash != triggerEventHash_ ) {
					++signalCursor_.seen;
					continue;
				}
				// Validate 64-bit entityId range BEFORE narrowing to uint32_t (never silently truncate!).
				if ( entityIdInputIdx_.has_value() ) {
					if ( envelope.payload.entityId < 0 ||
						 static_cast<uint64_t>( envelope.payload.entityId ) >
							 static_cast<uint64_t>( std::numeric_limits<uint32_t>::max() ) ) {
						if ( ranForEvent ) {
							lastStepNs_ = clock.simTimeNs;
							hasLastStepNs_ = true;
						}
						lastFaultedSignal_ = FaultedSignalRecord{
							envelope.sequence, envelope.payload.nameHash, envelope.payload.entityId,
							static_cast<uint32_t>( VmStatus::InvalidEntityId ), true };
						if ( faultPolicy_ == EventFaultPolicy::QuarantineAndYield ) {
							++signalCursor_.seen;
							++quarantinedEvents_;
						}
						return engine::fx::Result<TickOutcome, TickError>::failure(
							TickError{ TickErrorKind::DomainFault, engine::events::EventError::HandlerFault,
									   clock.domain, static_cast<uint32_t>( VmStatus::InvalidEntityId ) } );
					}
					(void)instance_->setInput( *entityIdInputIdx_,
											   LiteralValue::makeUint( static_cast<uint32_t>( envelope.payload.entityId ) ) );
				}
				if ( triggerInputIdx_.has_value() )
					(void)instance_->setInput( *triggerInputIdx_, LiteralValue::makeBool( true ) );
				if ( payloadInputIdx_.has_value() )
					(void)instance_->setInputF64( *payloadInputIdx_, envelope.payload.payload );
				if ( dtInputIdx_.has_value() ) {
					// First event carries elapsed time since last tick if a Delay was already active; 0.0 otherwise.
					const double evDt = ( !ranForEvent && instance_->earliestDelayRemainingSec().has_value() )
											? elapsedSec
											: 0.0;
					(void)instance_->setInputF64( *dtInputIdx_, evDt );
				}
				GraphInterpreter::stepGameplay( *instance_, activeHost, gasLimitOverride_ );
				++eventsProcessed_;
				ranForEvent = true;
				if ( instance_->lastVmStatus != VmStatus::Halted ) {
					lastStepNs_ = clock.simTimeNs;
					hasLastStepNs_ = true;
					lastFaultedSignal_ = FaultedSignalRecord{
						envelope.sequence, envelope.payload.nameHash, envelope.payload.entityId,
						static_cast<uint32_t>( instance_->lastVmStatus ), true };
					if ( faultPolicy_ == EventFaultPolicy::QuarantineAndYield ) {
						++signalCursor_.seen;
						++quarantinedEvents_;
					}
					const TickErrorKind kind = ( instance_->lastVmStatus == VmStatus::OutOfGas )
												   ? TickErrorKind::BudgetExceeded
												   : TickErrorKind::DomainFault;
					return engine::fx::Result<TickOutcome, TickError>::failure(
						TickError{ kind, engine::events::EventError::HandlerFault, clock.domain,
								   static_cast<uint32_t>( instance_->lastVmStatus ) } );
				}
				++signalCursor_.seen;
			}
		}

		if ( !ranForEvent && instance_->earliestDelayRemainingSec().has_value() ) {
			if ( triggerInputIdx_.has_value() )
				(void)instance_->setInput( *triggerInputIdx_, LiteralValue::makeBool( false ) );
			if ( dtInputIdx_.has_value() )
				(void)instance_->setInputF64( *dtInputIdx_, elapsedSec );
			GraphInterpreter::stepGameplay( *instance_, activeHost, gasLimitOverride_ );
			if ( instance_->lastVmStatus != VmStatus::Halted ) {
				lastStepNs_ = clock.simTimeNs;
				hasLastStepNs_ = true;
				const TickErrorKind kind = ( instance_->lastVmStatus == VmStatus::OutOfGas )
											   ? TickErrorKind::BudgetExceeded
											   : TickErrorKind::DomainFault;
				return engine::fx::Result<TickOutcome, TickError>::failure(
					TickError{ kind, engine::events::EventError::HandlerFault, clock.domain,
							   static_cast<uint32_t>( instance_->lastVmStatus ) } );
			}
		}

		lastStepNs_ = clock.simTimeNs;
		hasLastStepNs_ = true;

		if ( const auto remSec = instance_->earliestDelayRemainingSec(); remSec.has_value() ) {
			const engine::events::SimTimeNs wakeNs =
				clock.simTimeNs + std::max<engine::events::SimTimeNs>( 1ull, secondsToNs( *remSec ) );
			return engine::fx::Result<TickOutcome, TickError>::success( TickOutcome::wakeAt( wakeNs ) );
		}
		return engine::fx::Result<TickOutcome, TickError>::success( TickOutcome::sleepUntilEvent() );
	}

public:
	explicit GameplayGraphSystem( GameplayRuntimeInstance& instance, GameplayHostBridge host = {} ) noexcept
		: instance_( &instance ), host_( host ) {}

	void setHostBridge( GameplayHostBridge host ) noexcept { host_ = host; }
	void setGasLimit( std::optional<uint64_t> limit ) noexcept { gasLimitOverride_ = limit; }
	void setIgnoreSelfDomainEvents( bool ignore ) noexcept { ignoreSelfDomainEvents_ = ignore; }
	void setEventFaultPolicy( engine::scripting::EventFaultPolicy policy ) noexcept { faultPolicy_ = policy; }
	[[nodiscard]] engine::scripting::EventFaultPolicy eventFaultPolicy() const noexcept { return faultPolicy_; }

	void setTriggerEventFilter( std::string_view eventName ) noexcept {
		triggerEventHash_ = engine::scripting::ScriptSignalEvent::hashName( eventName );
		filterByEventName_ = true;
	}

	bool bindTriggerInput( std::string_view inputName ) noexcept {
		triggerInputIdx_ = instance_ ? instance_->findInputIndex( inputName ) : std::nullopt;
		return triggerInputIdx_.has_value();
	}

	bool bindEntityIdInput( std::string_view inputName ) noexcept {
		entityIdInputIdx_ = instance_ ? instance_->findInputIndex( inputName ) : std::nullopt;
		return entityIdInputIdx_.has_value();
	}

	bool bindPayloadInput( std::string_view inputName ) noexcept {
		payloadInputIdx_ = instance_ ? instance_->findInputIndex( inputName ) : std::nullopt;
		return payloadInputIdx_.has_value();
	}

	bool bindDtInput( std::string_view inputName ) noexcept {
		dtInputIdx_ = instance_ ? instance_->findInputIndex( inputName ) : std::nullopt;
		return dtInputIdx_.has_value();
	}

	void registerOn( engine::tick::SystemScheduler& scheduler, engine::events::EventBus& bus,
					 engine::tick::DomainConfig cfg ) {
		const std::string_view resolvedName = cfg.name.empty() ? std::string_view( "GameplayGraph" ) : cfg.name;
		cfg.id = scheduler.resolveApplicationDomain( resolvedName, cfg.id );
		cfg.name = resolvedName;
		cfg.mode = engine::tick::TickMode::EventDriven;
		cfg.rate = engine::tick::TickRate::eventDriven();
		cfg.startAsleep = true;
		bus.registerEvent<engine::scripting::ScriptSignalEvent>();
		signalCursor_ = bus.subscribe<engine::scripting::ScriptSignalEvent>();
		scheduler.registerEffectDomain(
			cfg, engine::fx::defer<engine::tick::TickOutcome, engine::tick::TickError, engine::tick::TickEnv>(
					 [this]( const engine::tick::TickEnv& env ) noexcept { return this->stepTick( env ); } ) );
		scheduler.wakeOnEvent<engine::scripting::ScriptSignalEvent>( cfg.id );
	}

	[[nodiscard]] const engine::events::EventCursor<engine::scripting::ScriptSignalEvent>&
	signalCursor() const noexcept {
		return signalCursor_;
	}
	[[nodiscard]] size_t pendingEventCount( const engine::events::EventBus& bus ) const noexcept {
		auto peeked = bus.tryPeek<engine::scripting::ScriptSignalEvent>( signalCursor_ );
		return peeked ? peeked.value().size() : 0u;
	}
	[[nodiscard]] uint64_t ticksExecuted() const noexcept { return ticksExecuted_; }
	[[nodiscard]] uint64_t eventsProcessed() const noexcept { return eventsProcessed_; }
	[[nodiscard]] uint64_t quarantinedEventCount() const noexcept { return quarantinedEvents_; }
	[[nodiscard]] const engine::scripting::FaultedSignalRecord& lastFaultedSignal() const noexcept {
		return lastFaultedSignal_;
	}
};

} // namespace engine::graph
