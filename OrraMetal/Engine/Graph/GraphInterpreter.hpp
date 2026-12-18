#pragma once

#include "Engine/Graph/GraphCompiler.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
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
	// Single-Sample Convenience Evaluation
	// ========================================================================

	[[nodiscard]] GraphResult<SingleEvalResult>
	evaluateSingle( const CompiledGraph& compiled,
					const std::unordered_map<std::string, LiteralValue>& portValues ) const {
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

} // namespace engine::graph
