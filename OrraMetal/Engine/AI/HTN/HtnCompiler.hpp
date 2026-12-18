#pragma once
#ifndef ORRA_ENGINE_AI_HTN_HTN_COMPILER_HPP_INCLUDED
#define ORRA_ENGINE_AI_HTN_HTN_COMPILER_HPP_INCLUDED

// Pure C++20 Decima HGN/HTN AOT Compiler & In-Memory Dry-Run Evaluator.
//
// Features preserved at 100% parity with the declarative .htn.json v1 schema:
//   - Strict RFC 8259 JSON parsing via Engine/Core/Config.hpp (duplicate keys,
//     trailing commas, non-finite numbers, and unknown fields fail loudly).
//   - Full semantic validation: undefined relations/symbols/vars/tasks, arity
//     and expression type checks, duplicate name checks, parameter shadowing,
//     and 3-color DFS compound-task recursive cycle detection.
//   - Canonical sorted-key ASCII JSON serialization + FIPS 180-4 SHA-256
//     provenance digest via Engine/Persistence/Frontier/Sha256.hpp.
//   - Zero-heap AOT C++20 transpiler: structured Prolog-style QueryCursor +
//     retry_N/fail_method goto backtracking with dead-label elimination,
//     stateless future-state let/param passing, prefix keyed-dispatch bitmask
//     jump table (forEachKeyed2 + SkipFirstPrecond), utility-weighted dynamic
//     method ordering with hysteresis (branchless sorting networks for 2..4
//     methods & insertion sort for 5+), incremental subtree plan repair, and
//     zero-overhead NullTrace / ByrdTrace instrumentation.
//   - In-memory HtnDomainEvaluator for instant Studio/MCP dry-run, step-by-step
//     trace inspection, utility ranking inspection, and surgical subtree repair.

#include "Engine/AI/HTN/HtnCompiler.h"
#include "Engine/Persistence/Frontier/Sha256.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace engine::ai::htn {

namespace detail {

inline void appendHex4Lower( std::string& out, uint32_t v ) {
	static constexpr char kHex[] = "0123456789abcdef";
	out.push_back( kHex[( v >> 12u ) & 0xFu] );
	out.push_back( kHex[( v >> 8u ) & 0xFu] );
	out.push_back( kHex[( v >> 4u ) & 0xFu] );
	out.push_back( kHex[v & 0xFu] );
}

// Formats a string identically to Python's json.dumps(..., ensure_ascii=True).
inline void appendJsonEscapedAscii( std::string& out, std::string_view s ) {
	out.push_back( '"' );
	size_t i = 0u;
	while ( i < s.size() ) {
		const unsigned char c = static_cast<unsigned char>( s[i] );
		if ( c == '"' ) {
			out.append( "\\\"" );
			++i;
		} else if ( c == '\\' ) {
			out.append( "\\\\" );
			++i;
		} else if ( c == '\b' ) {
			out.append( "\\b" );
			++i;
		} else if ( c == '\f' ) {
			out.append( "\\f" );
			++i;
		} else if ( c == '\n' ) {
			out.append( "\\n" );
			++i;
		} else if ( c == '\r' ) {
			out.append( "\\r" );
			++i;
		} else if ( c == '\t' ) {
			out.append( "\\t" );
			++i;
		} else if ( c < 0x20u ) {
			out.append( "\\u" );
			appendHex4Lower( out, static_cast<uint32_t>( c ) );
			++i;
		} else if ( c < 0x80u ) {
			out.push_back( static_cast<char>( c ) );
			++i;
		} else {
			uint32_t cp = 0u;
			size_t adv = 1u;
			if ( ( c & 0xE0u ) == 0xC0u && i + 1u < s.size() ) {
				cp = ( static_cast<uint32_t>( c & 0x1Fu ) << 6u ) |
					 static_cast<uint32_t>( static_cast<unsigned char>( s[i + 1u] ) & 0x3Fu );
				adv = 2u;
			} else if ( ( c & 0xF0u ) == 0xE0u && i + 2u < s.size() ) {
				cp = ( static_cast<uint32_t>( c & 0x0Fu ) << 12u ) |
					 ( static_cast<uint32_t>( static_cast<unsigned char>( s[i + 1u] ) & 0x3Fu ) << 6u ) |
					 static_cast<uint32_t>( static_cast<unsigned char>( s[i + 2u] ) & 0x3Fu );
				adv = 3u;
			} else if ( ( c & 0xF8u ) == 0xF0u && i + 3u < s.size() ) {
				cp = ( static_cast<uint32_t>( c & 0x07u ) << 18u ) |
					 ( static_cast<uint32_t>( static_cast<unsigned char>( s[i + 1u] ) & 0x3Fu ) << 12u ) |
					 ( static_cast<uint32_t>( static_cast<unsigned char>( s[i + 2u] ) & 0x3Fu ) << 6u ) |
					 static_cast<uint32_t>( static_cast<unsigned char>( s[i + 3u] ) & 0x3Fu );
				adv = 4u;
			} else {
				cp = static_cast<uint32_t>( c );
			}
			i += adv;
			if ( cp <= 0xFFFFu ) {
				out.append( "\\u" );
				appendHex4Lower( out, cp );
			} else {
				const uint32_t u = cp - 0x10000u;
				const uint32_t hi = 0xD800u + ( u >> 10u );
				const uint32_t lo = 0xDC00u + ( u & 0x3FFu );
				out.append( "\\u" );
				appendHex4Lower( out, hi );
				out.append( "\\u" );
				appendHex4Lower( out, lo );
			}
		}
	}
	out.push_back( '"' );
}

inline void appendCanonicalJsonDouble( std::string& out, double d ) {
	if ( d == 0.0 ) {
		out.append( std::signbit( d ) ? "-0.0" : "0.0" );
		return;
	}
	std::array<char, 64> buf{};
	const auto [ptr, ec] = std::to_chars( buf.data(), buf.data() + buf.size(), d, std::chars_format::general );
	if ( ec != std::errc{} ) {
		out.append( "0.0" );
		return;
	}
	const std::string_view sv( buf.data(), static_cast<size_t>( ptr - buf.data() ) );
	out.append( sv );
	if ( sv.find( '.' ) == std::string_view::npos && sv.find( 'e' ) == std::string_view::npos &&
		 sv.find( 'E' ) == std::string_view::npos ) {
		out.append( ".0" );
	}
}

inline void appendCanonicalJson( std::string& out, const engine::core::ConfigValue& val ) {
	switch ( val.kind() ) {
		case engine::core::ConfigValueKind::Null:
			out.append( "null" );
			return;
		case engine::core::ConfigValueKind::Bool:
			out.append( val.asBool() ? "true" : "false" );
			return;
		case engine::core::ConfigValueKind::Int: {
			std::array<char, 32> buf{};
			const auto [ptr, ec] = std::to_chars( buf.data(), buf.data() + buf.size(), val.asInt() );
			if ( ec == std::errc{} )
				out.append( buf.data(), static_cast<size_t>( ptr - buf.data() ) );
			return;
		}
		case engine::core::ConfigValueKind::Double:
			appendCanonicalJsonDouble( out, val.asNumber() );
			return;
		case engine::core::ConfigValueKind::String:
			appendJsonEscapedAscii( out, val.asString() );
			return;
		case engine::core::ConfigValueKind::Array: {
			const auto& arr = val.asArray();
			out.push_back( '[' );
			for ( size_t i = 0u; i < arr.size(); ++i ) {
				if ( i > 0u )
					out.push_back( ',' );
				appendCanonicalJson( out, arr[i] );
			}
			out.push_back( ']' );
			return;
		}
		case engine::core::ConfigValueKind::Object: {
			const auto& obj = val.asObject();
			std::vector<size_t> indices( obj.size() );
			for ( size_t i = 0u; i < obj.size(); ++i )
				indices[i] = i;
			std::sort( indices.begin(), indices.end(), [&]( size_t a, size_t b ) {
				return obj.memberAt( a ).key < obj.memberAt( b ).key;
			} );
			out.push_back( '{' );
			for ( size_t i = 0u; i < indices.size(); ++i ) {
				if ( i > 0u )
					out.push_back( ',' );
				const auto& m = obj.memberAt( indices[i] );
				appendJsonEscapedAscii( out, m.key );
				out.push_back( ':' );
				appendCanonicalJson( out, m.value );
			}
			out.push_back( '}' );
			return;
		}
	}
}

[[nodiscard]] inline std::string formatCppFloat( float v ) {
	if ( v == 0.0f )
		return std::signbit( v ) ? "-0.0f" : "0.0f";
	std::array<char, 64> buf{};
	const auto [ptr, ec] =
		std::to_chars( buf.data(), buf.data() + buf.size(), v, std::chars_format::general, 7 );
	if ( ec != std::errc{} )
		return "0.0f";
	std::string s( buf.data(), static_cast<size_t>( ptr - buf.data() ) );
	if ( s.find( '.' ) == std::string::npos && s.find( 'e' ) == std::string::npos &&
		 s.find( 'E' ) == std::string::npos ) {
		s.append( ".0" );
	}
	s.push_back( 'f' );
	return s;
}

[[nodiscard]] inline std::string escapeCppStringLiteral( std::string_view s ) {
	std::string out;
	out.reserve( s.size() );
	for ( const char c : s ) {
		switch ( c ) {
			case '\\':
				out.append( "\\\\" );
				break;
			case '"':
				out.append( "\\\"" );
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
				out.push_back( c );
				break;
		}
	}
	return out;
}

[[nodiscard]] inline bool parseExprOp( std::string_view name, HtnExprOp& outOp, size_t& outArity,
									   bool& outBoolResult, bool& outBoolOperands ) noexcept {
	outBoolOperands = false;
	if ( name == "eq" ) {
		outOp = HtnExprOp::Eq;
		outArity = 2u;
		outBoolResult = true;
		return true;
	}
	if ( name == "ne" ) {
		outOp = HtnExprOp::Ne;
		outArity = 2u;
		outBoolResult = true;
		return true;
	}
	if ( name == "lt" ) {
		outOp = HtnExprOp::Lt;
		outArity = 2u;
		outBoolResult = true;
		return true;
	}
	if ( name == "le" ) {
		outOp = HtnExprOp::Le;
		outArity = 2u;
		outBoolResult = true;
		return true;
	}
	if ( name == "gt" ) {
		outOp = HtnExprOp::Gt;
		outArity = 2u;
		outBoolResult = true;
		return true;
	}
	if ( name == "ge" ) {
		outOp = HtnExprOp::Ge;
		outArity = 2u;
		outBoolResult = true;
		return true;
	}
	if ( name == "and" ) {
		outOp = HtnExprOp::And;
		outArity = 2u;
		outBoolResult = true;
		outBoolOperands = true;
		return true;
	}
	if ( name == "or" ) {
		outOp = HtnExprOp::Or;
		outArity = 2u;
		outBoolResult = true;
		outBoolOperands = true;
		return true;
	}
	if ( name == "not" ) {
		outOp = HtnExprOp::Not;
		outArity = 1u;
		outBoolResult = true;
		outBoolOperands = true;
		return true;
	}
	if ( name == "add" ) {
		outOp = HtnExprOp::Add;
		outArity = 2u;
		outBoolResult = false;
		return true;
	}
	if ( name == "sub_sat" ) {
		outOp = HtnExprOp::SubSat;
		outArity = 2u;
		outBoolResult = false;
		return true;
	}
	if ( name == "mul" ) {
		outOp = HtnExprOp::Mul;
		outArity = 2u;
		outBoolResult = false;
		return true;
	}
	if ( name == "min" ) {
		outOp = HtnExprOp::Min;
		outArity = 2u;
		outBoolResult = false;
		return true;
	}
	if ( name == "max" ) {
		outOp = HtnExprOp::Max;
		outArity = 2u;
		outBoolResult = false;
		return true;
	}
	return false;
}

[[nodiscard]] inline bool parseUtilityFeature( std::string_view name, HtnUtilityFeature& outFeat ) noexcept {
	if ( name == "threat_pressure" ) {
		outFeat = HtnUtilityFeature::ThreatPressure;
		return true;
	}
	if ( name == "fatigue" ) {
		outFeat = HtnUtilityFeature::Fatigue;
		return true;
	}
	if ( name == "stamina_ratio" ) {
		outFeat = HtnUtilityFeature::StaminaRatio;
		return true;
	}
	if ( name == "spacing_crowding" ) {
		outFeat = HtnUtilityFeature::SpacingCrowding;
		return true;
	}
	if ( name == "role_affinity" ) {
		outFeat = HtnUtilityFeature::RoleAffinity;
		return true;
	}
	if ( name == "alert_level" ) {
		outFeat = HtnUtilityFeature::AlertLevel;
		return true;
	}
	return false;
}

[[nodiscard]] inline std::string joinPath( std::string_view base, std::string_view key ) {
	if ( base.empty() )
		return std::string( key );
	std::string out;
	out.reserve( base.size() + 1u + key.size() );
	out.append( base );
	out.push_back( '.' );
	out.append( key );
	return out;
}

[[nodiscard]] inline std::string joinIndex( std::string_view base, size_t idx ) {
	std::string out;
	out.reserve( base.size() + 16u );
	out.append( base );
	out.push_back( '[' );
	out.append( std::to_string( idx ) );
	out.push_back( ']' );
	return out;
}

[[nodiscard]] inline bool keyInList( std::string_view key, std::span<const std::string_view> list ) noexcept {
	for ( const std::string_view item : list ) {
		if ( key == item )
			return true;
	}
	return false;
}

[[nodiscard]] inline std::optional<uint32_t> extractConstU32( const HtnExpr& expr ) noexcept {
	if ( expr.kind == HtnExprKind::LiteralU32 || expr.kind == HtnExprKind::SymbolRef )
		return expr.literalValue;
	return std::nullopt;
}

} // namespace detail

// ============================================================================
// Canonical JSON & FIPS 180-4 SHA-256 Digest Helpers
// ============================================================================

[[nodiscard]] inline std::string canonicalizeHtnJson( const engine::core::ConfigValue& root ) {
	std::string out;
	detail::appendCanonicalJson( out, root );
	return out;
}

[[nodiscard]] inline std::string computeHtnSha256Hex( std::string_view bytes ) {
	const auto digest = engine::persistence::frontier::Sha256::hash(
		std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( bytes.data() ), bytes.size() ) );
	static constexpr char kHex[] = "0123456789abcdef";
	std::string hex;
	hex.reserve( digest.size() * 2u );
	for ( const uint8_t b : digest ) {
		hex.push_back( kHex[( b >> 4u ) & 0xFu] );
		hex.push_back( kHex[b & 0xFu] );
	}
	return hex;
}

// ============================================================================
// Decima HGN/HTN Pure C++20 AOT Compiler
// ============================================================================

class HtnCompiler {
	HtnCompilerConfig config_{};

	struct CompileState {
		const HtnCompilerConfig& cfg;
		std::string sourcePath;
		HtnDomain& domain;
		std::vector<HtnDiagnostic>& diags;

		std::unordered_map<std::string, uint32_t> symbolMap{};
		std::unordered_map<std::string, size_t> relationMap{};
		std::unordered_map<std::string, size_t> primitiveMap{};
		std::unordered_map<std::string, size_t> taskMap{};

		CompileState( const HtnCompilerConfig& c, std::string sp, HtnDomain& d,
					  std::vector<HtnDiagnostic>& dg )
			: cfg( c ), sourcePath( std::move( sp ) ), domain( d ), diags( dg ) {}

		void addError( HtnDiagnosticCode code, std::string_view jsonPath, uint32_t line, uint32_t col,
					   std::string msg ) {
			diags.push_back( HtnDiagnostic{
				HtnDiagnosticSeverity::Error,
				code,
				sourcePath,
				std::string( jsonPath ),
				line,
				col,
				std::move( msg ),
			} );
		}

		bool checkObjectKeys( const engine::core::ConfigObject& obj,
							  std::span<const std::string_view> requiredKeys,
							  std::span<const std::string_view> optionalKeys, std::string_view jsonPath,
							  uint32_t objLine, uint32_t objCol ) {
			bool ok = true;
			for ( const std::string_view req : requiredKeys ) {
				if ( !obj.contains( req ) ) {
					addError( HtnDiagnosticCode::MissingRequiredField, detail::joinPath( jsonPath, req ),
							  objLine, objCol, "missing required field '" + std::string( req ) + "'" );
					ok = false;
				}
			}
			for ( size_t i = 0u; i < obj.size(); ++i ) {
				const auto& m = obj.memberAt( i );
				if ( !detail::keyInList( m.key, requiredKeys ) && !detail::keyInList( m.key, optionalKeys ) ) {
					addError( HtnDiagnosticCode::UnknownField, detail::joinPath( jsonPath, m.key ), m.keyLine,
							  m.keyColumn, "unknown field '" + m.key + "'" );
					ok = false;
				}
			}
			return ok;
		}

		bool validateIdent( std::string_view name, std::string_view jsonPath, uint32_t line, uint32_t col,
							std::string_view roleLabel ) {
			if ( !isValidHtnIdentifier( name, cfg.maxIdentifierLength ) ) {
				addError( HtnDiagnosticCode::InvalidIdentifier, jsonPath, line, col,
						  "invalid or reserved " + std::string( roleLabel ) + " identifier '" +
							  std::string( name ) + "'" );
				return false;
			}
			return true;
		}

		bool resolveValueExpr( const engine::core::ConfigValue& val,
							   const std::unordered_map<std::string, int32_t>& scopeSlots,
							   size_t paramCount, std::vector<uint8_t>& localVarRead,
							   std::string_view jsonPath, HtnExpr& outExpr ) {
			outExpr = HtnExpr{};
			outExpr.loc = HtnSourceLoc{ val.line(), val.column() };

			if ( val.isInt() ) {
				const int64_t raw = val.asInt();
				if ( raw < 0 || raw > 0xFFFFFFFFll ) {
					addError( HtnDiagnosticCode::RangeViolation, jsonPath, val.line(), val.column(),
							  "uint32 constant out of range: " + std::to_string( raw ) );
					return false;
				}
				const uint32_t u = static_cast<uint32_t>( raw );
				outExpr.kind = HtnExprKind::LiteralU32;
				outExpr.valueType = HtnValueType::Uint32;
				outExpr.literalValue = u;
				outExpr.emittedCpp = std::to_string( u ) + "u";
				return true;
			}

			if ( val.isString() ) {
				const std::string& s = val.asString();
				if ( !s.empty() && s[0] == '$' ) {
					const std::string vname = s.substr( 1u );
					const auto it = scopeSlots.find( vname );
					if ( it == scopeSlots.end() ) {
						addError( HtnDiagnosticCode::UndefinedVariable, jsonPath, val.line(), val.column(),
								  "unbound variable '$" + vname + "'" );
						return false;
					}
					const int32_t slot = it->second;
					if ( slot >= static_cast<int32_t>( paramCount ) ) {
						const size_t localIdx = static_cast<size_t>( slot ) - paramCount;
						if ( localIdx < localVarRead.size() )
							localVarRead[localIdx] = 1u;
					}
					outExpr.kind = HtnExprKind::VarRef;
					outExpr.valueType = HtnValueType::Uint32;
					outExpr.varSlot = slot;
					outExpr.name = vname;
					outExpr.emittedCpp = "v_" + vname;
					return true;
				}
				const auto symIt = symbolMap.find( s );
				if ( symIt == symbolMap.end() ) {
					addError( HtnDiagnosticCode::UndefinedSymbol, jsonPath, val.line(), val.column(),
							  "unknown symbol '" + s + "'" );
					return false;
				}
				outExpr.kind = HtnExprKind::SymbolRef;
				outExpr.valueType = HtnValueType::Uint32;
				outExpr.literalValue = symIt->second;
				outExpr.name = s;
				outExpr.emittedCpp = "uint32_t( Symbol::" + s + " )";
				return true;
			}

			if ( val.isObject() ) {
				const auto& obj = val.asObject();
				static constexpr std::array<std::string_view, 2u> kReq = { "op", "args" };
				static constexpr std::array<std::string_view, 0u> kOpt = {};
				if ( !checkObjectKeys( obj, kReq, kOpt, jsonPath, val.line(), val.column() ) )
					return false;

				const auto* opVal = obj.find( "op" );
				if ( !opVal || !opVal->isString() ) {
					addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( jsonPath, "op" ),
							  opVal ? opVal->line() : val.line(), opVal ? opVal->column() : val.column(),
							  "expression 'op' must be a string" );
					return false;
				}
				HtnExprOp op = HtnExprOp::None;
				size_t expectedArity = 0u;
				bool isBoolResult = false;
				bool boolOperands = false;
				if ( !detail::parseExprOp( opVal->asString(), op, expectedArity, isBoolResult, boolOperands ) ) {
					addError( HtnDiagnosticCode::InvalidExpressionOp, detail::joinPath( jsonPath, "op" ),
							  opVal->line(), opVal->column(),
							  "unknown expression op '" + opVal->asString() + "'" );
					return false;
				}

				const auto* argsVal = obj.find( "args" );
				if ( !argsVal || !argsVal->isArray() ) {
					addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( jsonPath, "args" ),
							  argsVal ? argsVal->line() : val.line(), argsVal ? argsVal->column() : val.column(),
							  "expression 'args' must be an array" );
					return false;
				}
				const auto& argsArr = argsVal->asArray();
				if ( argsArr.size() != expectedArity ) {
					addError( HtnDiagnosticCode::ArityMismatch, detail::joinPath( jsonPath, "args" ),
							  argsVal->line(), argsVal->column(),
							  "op '" + opVal->asString() + "' expects " + std::to_string( expectedArity ) +
								  " args, got " + std::to_string( argsArr.size() ) );
					return false;
				}

				outExpr.kind = ( expectedArity == 1u ) ? HtnExprKind::UnaryOp : HtnExprKind::BinaryOp;
				outExpr.op = op;
				outExpr.valueType = isBoolResult ? HtnValueType::Bool : HtnValueType::Uint32;
				outExpr.args.resize( expectedArity );

				const std::string argsPath = detail::joinPath( jsonPath, "args" );
				for ( size_t i = 0u; i < expectedArity; ++i ) {
					const std::string elemPath = detail::joinIndex( argsPath, i );
					if ( !resolveValueExpr( argsArr[i], scopeSlots, paramCount, localVarRead, elemPath,
											outExpr.args[i] ) ) {
						return false;
					}
					if ( boolOperands && outExpr.args[i].valueType != HtnValueType::Bool ) {
						addError( HtnDiagnosticCode::ExpressionTypeMismatch, elemPath, argsArr[i].line(),
								  argsArr[i].column(),
								  "logical op '" + opVal->asString() + "' requires boolean operands" );
						return false;
					}
					if ( !boolOperands && outExpr.args[i].valueType != HtnValueType::Uint32 ) {
						addError( HtnDiagnosticCode::ExpressionTypeMismatch, elemPath, argsArr[i].line(),
								  argsArr[i].column(),
								  "op '" + opVal->asString() + "' requires uint32 operands" );
						return false;
					}
				}

				const std::string& a0 = outExpr.args[0].emittedCpp;
				if ( op == HtnExprOp::Not ) {
					outExpr.emittedCpp = "( !( " + a0 + " ) )";
					return true;
				}
				const std::string& a1 = outExpr.args[1].emittedCpp;
				switch ( op ) {
					case HtnExprOp::And:
						outExpr.emittedCpp = "( " + a0 + " && " + a1 + " )";
						return true;
					case HtnExprOp::Or:
						outExpr.emittedCpp = "( " + a0 + " || " + a1 + " )";
						return true;
					case HtnExprOp::Eq:
						outExpr.emittedCpp = "( " + a0 + " == " + a1 + " )";
						return true;
					case HtnExprOp::Ne:
						outExpr.emittedCpp = "( " + a0 + " != " + a1 + " )";
						return true;
					case HtnExprOp::Lt:
						outExpr.emittedCpp = "( " + a0 + " < " + a1 + " )";
						return true;
					case HtnExprOp::Le:
						outExpr.emittedCpp = "( " + a0 + " <= " + a1 + " )";
						return true;
					case HtnExprOp::Gt:
						outExpr.emittedCpp = "( " + a0 + " > " + a1 + " )";
						return true;
					case HtnExprOp::Ge:
						outExpr.emittedCpp = "( " + a0 + " >= " + a1 + " )";
						return true;
					case HtnExprOp::Add:
						outExpr.emittedCpp = "uint32_t( " + a0 + " + " + a1 + " )";
						return true;
					case HtnExprOp::SubSat:
						outExpr.emittedCpp = "( ( " + a0 + " ) > ( " + a1 + " ) ? uint32_t( ( " + a0 +
											 " ) - ( " + a1 + " ) ) : 0u )";
						return true;
					case HtnExprOp::Mul:
						outExpr.emittedCpp = "uint32_t( " + a0 + " * " + a1 + " )";
						return true;
					case HtnExprOp::Min:
						outExpr.emittedCpp =
							"( ( " + a0 + " ) < ( " + a1 + " ) ? ( " + a0 + " ) : ( " + a1 + " ) )";
						return true;
					case HtnExprOp::Max:
						outExpr.emittedCpp =
							"( ( " + a0 + " ) > ( " + a1 + " ) ? ( " + a0 + " ) : ( " + a1 + " ) )";
						return true;
					case HtnExprOp::Not:
					case HtnExprOp::None:
						break;
				}
				return false;
			}

			addError( HtnDiagnosticCode::TypeMismatch, jsonPath, val.line(), val.column(),
					  "unsupported expression value of kind '" +
						  std::string( engine::core::configValueKindName( val.kind() ) ) + "'" );
			return false;
		}

		bool parseUtility( const engine::core::ConfigValue* utilVal, std::string_view jsonPath,
						   HtnUtilityExpr& outUtil ) {
			outUtil = HtnUtilityExpr{};
			if ( utilVal == nullptr || utilVal->isNull() )
				return true;
			if ( !utilVal->isObject() ) {
				addError( HtnDiagnosticCode::TypeMismatch, jsonPath, utilVal->line(), utilVal->column(),
						  "utility block must be an object" );
				return false;
			}
			const auto& obj = utilVal->asObject();
			static constexpr std::array<std::string_view, 0u> kReq = {};
			static constexpr std::array<std::string_view, 3u> kOpt = { "base", "hysteresis", "terms" };
			if ( !checkObjectKeys( obj, kReq, kOpt, jsonPath, utilVal->line(), utilVal->column() ) )
				return false;

			outUtil.present = true;
			outUtil.loc = HtnSourceLoc{ utilVal->line(), utilVal->column() };

			auto readFloatField = [&]( std::string_view key, float& target ) -> bool {
				const auto* fv = obj.find( key );
				if ( fv == nullptr )
					return true;
				if ( !fv->isNumber() ) {
					addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( jsonPath, key ), fv->line(),
							  fv->column(), "expected finite number for '" + std::string( key ) + "'" );
					return false;
				}
				const double d = fv->asNumber();
				if ( !std::isfinite( d ) || std::abs( d ) > static_cast<double>( std::numeric_limits<float>::max() ) ) {
					addError( HtnDiagnosticCode::RangeViolation, detail::joinPath( jsonPath, key ), fv->line(),
							  fv->column(), "utility number is out of finite float range" );
					return false;
				}
				target = static_cast<float>( d );
				return true;
			};

			bool ok = true;
			ok = readFloatField( "base", outUtil.base ) && ok;
			ok = readFloatField( "hysteresis", outUtil.hysteresis ) && ok;

			if ( const auto* termsVal = obj.find( "terms" ); termsVal != nullptr ) {
				const std::string termsPath = detail::joinPath( jsonPath, "terms" );
				if ( !termsVal->isArray() ) {
					addError( HtnDiagnosticCode::TypeMismatch, termsPath, termsVal->line(), termsVal->column(),
							  "utility 'terms' must be an array" );
					return false;
				}
				const auto& arr = termsVal->asArray();
				outUtil.terms.reserve( arr.size() );
				for ( size_t i = 0u; i < arr.size(); ++i ) {
					const std::string tp = detail::joinIndex( termsPath, i );
					const auto& item = arr[i];
					if ( !item.isObject() ) {
						addError( HtnDiagnosticCode::TypeMismatch, tp, item.line(), item.column(),
								  "utility term must be an object" );
						ok = false;
						continue;
					}
					const auto& tobj = item.asObject();
					static constexpr std::array<std::string_view, 2u> kTReq = { "weight", "feature" };
					static constexpr std::array<std::string_view, 1u> kTOpt = { "symbol" };
					if ( !checkObjectKeys( tobj, kTReq, kTOpt, tp, item.line(), item.column() ) ) {
						ok = false;
						continue;
					}
					HtnUtilityTerm term{};
					term.loc = HtnSourceLoc{ item.line(), item.column() };

					const auto* wv = tobj.find( "weight" );
					if ( !wv || !wv->isNumber() ) {
						addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( tp, "weight" ),
								  wv ? wv->line() : item.line(), wv ? wv->column() : item.column(),
								  "utility term 'weight' must be a number" );
						ok = false;
						continue;
					}
					const double wd = wv->asNumber();
					if ( !std::isfinite( wd ) ||
						 std::abs( wd ) > static_cast<double>( std::numeric_limits<float>::max() ) ) {
						addError( HtnDiagnosticCode::RangeViolation, detail::joinPath( tp, "weight" ),
								  wv->line(), wv->column(), "utility term weight out of float range" );
						ok = false;
						continue;
					}
					term.weight = static_cast<float>( wd );

					const auto* fv = tobj.find( "feature" );
					if ( !fv || !fv->isString() ) {
						addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( tp, "feature" ),
								  fv ? fv->line() : item.line(), fv ? fv->column() : item.column(),
								  "utility term 'feature' must be a string" );
						ok = false;
						continue;
					}
					if ( !detail::parseUtilityFeature( fv->asString(), term.feature ) ) {
						addError( HtnDiagnosticCode::InvalidUtilityFeature, detail::joinPath( tp, "feature" ),
								  fv->line(), fv->column(),
								  "unknown utility feature '" + fv->asString() + "'" );
						ok = false;
						continue;
					}

					const auto* sv = tobj.find( "symbol" );
					if ( term.feature == HtnUtilityFeature::RoleAffinity ) {
						if ( sv == nullptr || !sv->isString() ) {
							addError( HtnDiagnosticCode::MissingRequiredField, detail::joinPath( tp, "symbol" ),
									  sv ? sv->line() : item.line(), sv ? sv->column() : item.column(),
									  "role_affinity utility term requires valid string 'symbol'" );
							ok = false;
							continue;
						}
						const auto symIt = symbolMap.find( sv->asString() );
						if ( symIt == symbolMap.end() ) {
							addError( HtnDiagnosticCode::UndefinedSymbol, detail::joinPath( tp, "symbol" ),
									  sv->line(), sv->column(),
									  "role_affinity references unknown symbol '" + sv->asString() + "'" );
							ok = false;
							continue;
						}
						term.symbolName = sv->asString();
						term.symbolValue = symIt->second;
					} else if ( sv != nullptr && !sv->isNull() ) {
						if ( !sv->isString() ) {
							addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( tp, "symbol" ),
									  sv->line(), sv->column(), "utility term 'symbol' must be string or null" );
							ok = false;
							continue;
						}
						term.symbolName = sv->asString();
					}
					outUtil.terms.push_back( std::move( term ) );
				}
			}
			return ok;
		}

		bool validateTaskMethods( HtnCompoundTask& task, const engine::core::ConfigArray& methodsArr,
								  std::string_view taskPath ) {
			const std::string methodsPath = detail::joinPath( taskPath, "methods" );
			bool allOk = true;
			std::unordered_set<std::string> seenMethodNames;
			task.methods.clear();
			task.methods.reserve( methodsArr.size() );

			for ( size_t mIdx = 0u; mIdx < methodsArr.size(); ++mIdx ) {
				const std::string mPath = detail::joinIndex( methodsPath, mIdx );
				const auto& mv = methodsArr[mIdx];
				if ( !mv.isObject() ) {
					addError( HtnDiagnosticCode::TypeMismatch, mPath, mv.line(), mv.column(),
							  "method entry must be an object" );
					allOk = false;
					continue;
				}
				const auto& mObj = mv.asObject();
				static constexpr std::array<std::string_view, 1u> kMReq = { "name" };
				static constexpr std::array<std::string_view, 7u> kMOpt = {
					"preconditions", "let", "subtasks", "steps", "utility", "zone_var", "note"
				};
				if ( !checkObjectKeys( mObj, kMReq, kMOpt, mPath, mv.line(), mv.column() ) ) {
					allOk = false;
					continue;
				}

				HtnMethod method{};
				method.index = static_cast<uint16_t>( mIdx );
				method.loc = HtnSourceLoc{ mv.line(), mv.column() };

				const auto* nameVal = mObj.find( "name" );
				if ( !nameVal || !nameVal->isString() ) {
					addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( mPath, "name" ),
							  nameVal ? nameVal->line() : mv.line(), nameVal ? nameVal->column() : mv.column(),
							  "method 'name' must be a string" );
					allOk = false;
					continue;
				}
				if ( !validateIdent( nameVal->asString(), detail::joinPath( mPath, "name" ), nameVal->line(),
									 nameVal->column(), "method" ) ) {
					allOk = false;
					continue;
				}
				if ( !seenMethodNames.insert( nameVal->asString() ).second ) {
					addError( HtnDiagnosticCode::DuplicateMethod, detail::joinPath( mPath, "name" ),
							  nameVal->line(), nameVal->column(),
							  "duplicate method '" + nameVal->asString() + "' in task '" + task.name + "'" );
					allOk = false;
					continue;
				}
				method.name = nameVal->asString();

				if ( const auto* noteVal = mObj.find( "note" ); noteVal != nullptr ) {
					if ( !noteVal->isString() ) {
						addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( mPath, "note" ),
								  noteVal->line(), noteVal->column(), "method 'note' must be a string" );
						allOk = false;
					} else {
						method.note = noteVal->asString();
					}
				}

				const bool hasSteps = mObj.contains( "steps" );
				const bool hasSplit =
					mObj.contains( "preconditions" ) || mObj.contains( "let" ) || mObj.contains( "subtasks" );
				if ( hasSteps && hasSplit ) {
					addError( HtnDiagnosticCode::AmbiguousMethodBody, mPath, mv.line(), mv.column(),
							  "method '" + method.name +
								  "' cannot specify both 'steps' and 'preconditions'/'let'/'subtasks'" );
					allOk = false;
					continue;
				}

				// Build scope initialized with task parameters (slots 0..P-1)
				std::unordered_map<std::string, int32_t> scopeSlots;
				std::unordered_set<std::string> paramSet;
				for ( size_t pi = 0u; pi < task.params.size(); ++pi ) {
					scopeSlots.emplace( task.params[pi], static_cast<int32_t>( pi ) );
					paramSet.insert( task.params[pi] );
				}
				int32_t nextSlot = static_cast<int32_t>( task.params.size() );

				auto allocLocal = [&]( const std::string& vname ) -> int32_t {
					const auto it = scopeSlots.find( vname );
					if ( it != scopeSlots.end() )
						return it->second;
					const int32_t slot = nextSlot++;
					scopeSlots.emplace( vname, slot );
					method.localVars.push_back( vname );
					method.localVarRead.push_back( 0u );
					return slot;
				};

				auto processStepObject = [&]( const engine::core::ConfigValue& stVal,
											  std::string_view stPath ) -> bool {
					if ( !stVal.isObject() ) {
						addError( HtnDiagnosticCode::TypeMismatch, stPath, stVal.line(), stVal.column(),
								  "method step must be an object" );
						return false;
					}
					const auto& stObj = stVal.asObject();
					std::string op;
					if ( const auto* opv = stObj.find( "op" ); opv != nullptr ) {
						if ( !opv->isString() ) {
							addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( stPath, "op" ),
									  opv->line(), opv->column(), "step 'op' must be a string" );
							return false;
						}
						op = opv->asString();
					} else if ( stObj.contains( "relation" ) ) {
						op = "query";
					} else if ( stObj.contains( "task" ) ) {
						op = "task";
					} else if ( stObj.contains( "expr" ) && !stObj.contains( "var" ) ) {
						op = "guard";
					} else {
						addError( HtnDiagnosticCode::UnknownStepOp, stPath, stVal.line(), stVal.column(),
								  "cannot infer step op in method '" + method.name + "'" );
						return false;
					}

					if ( op == "query" || op == "not_exists" ) {
						static constexpr std::array<std::string_view, 2u> kQReq = { "relation", "args" };
						static constexpr std::array<std::string_view, 2u> kQOpt = { "op", "note" };
						if ( !checkObjectKeys( stObj, kQReq, kQOpt, stPath, stVal.line(), stVal.column() ) )
							return false;

						const auto* relVal = stObj.find( "relation" );
						if ( !relVal || !relVal->isString() ) {
							addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( stPath, "relation" ),
									  relVal ? relVal->line() : stVal.line(),
									  relVal ? relVal->column() : stVal.column(),
									  "query 'relation' must be a string" );
							return false;
						}
						const auto relIt = relationMap.find( relVal->asString() );
						if ( relIt == relationMap.end() ) {
							addError( HtnDiagnosticCode::UndefinedRelation,
									  detail::joinPath( stPath, "relation" ), relVal->line(), relVal->column(),
									  "unknown relation '" + relVal->asString() + "' in method '" + method.name +
										  "'" );
							return false;
						}
						const auto& rel = domain.stateVars[relIt->second];

						const auto* qargsVal = stObj.find( "args" );
						if ( !qargsVal || !qargsVal->isArray() ) {
							addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( stPath, "args" ),
									  qargsVal ? qargsVal->line() : stVal.line(),
									  qargsVal ? qargsVal->column() : stVal.column(),
									  "query 'args' must be an array" );
							return false;
						}
						const auto& qargs = qargsVal->asArray();
						if ( qargs.size() != static_cast<size_t>( rel.arity ) ) {
							addError( HtnDiagnosticCode::ArityMismatch, detail::joinPath( stPath, "args" ),
									  qargsVal->line(), qargsVal->column(),
									  "query '" + rel.name + "' expects " + std::to_string( rel.arity ) +
										  " args, got " + std::to_string( qargs.size() ) );
							return false;
						}

						HtnCondition cond{};
						cond.kind =
							( op == "query" ) ? HtnConditionKind::Query : HtnConditionKind::NotExists;
						cond.relationName = rel.name;
						cond.relationId = rel.id;
						cond.arity = rel.arity;
						cond.loc = HtnSourceLoc{ stVal.line(), stVal.column() };
						cond.queryArgs.reserve( qargs.size() );

						const std::string qargsPath = detail::joinPath( stPath, "args" );
						std::vector<std::string> pendingNewVars;
						std::unordered_map<std::string, uint8_t> pendingFirstField;

						for ( size_t fi = 0u; fi < qargs.size(); ++fi ) {
							const auto& qa = qargs[fi];
							const std::string qaPath = detail::joinIndex( qargsPath, fi );
							HtnQueryArg arg{};
							arg.fieldIndex = static_cast<uint8_t>( fi );
							arg.loc = HtnSourceLoc{ qa.line(), qa.column() };

							if ( qa.isString() && ( qa.asString() == "*" || qa.asString() == "_" ) ) {
								arg.kind = HtnQueryArgKind::Wildcard;
								arg.patternCpp = "::engine::ai::htn::kAny";
							} else if ( qa.isString() && !qa.asString().empty() && qa.asString()[0] == '?' ) {
								if ( op != "query" ) {
									addError( HtnDiagnosticCode::InvalidBinding, qaPath, qa.line(), qa.column(),
											  "not_exists cannot bind variable '" + qa.asString() +
												  "' in method '" + method.name + "'" );
									return false;
								}
								const std::string vname = qa.asString().substr( 1u );
								if ( !validateIdent( vname, qaPath, qa.line(), qa.column(), "binding variable" ) )
									return false;

								const auto existingIt = scopeSlots.find( vname );
								if ( existingIt != scopeSlots.end() ) {
									// Already bound -> unify directly in query pattern
									arg.kind = HtnQueryArgKind::Expr;
									arg.varSlot = existingIt->second;
									arg.varName = vname;
									arg.expr.kind = HtnExprKind::VarRef;
									arg.expr.valueType = HtnValueType::Uint32;
									arg.expr.varSlot = existingIt->second;
									arg.expr.name = vname;
									arg.expr.emittedCpp = "v_" + vname;
									arg.expr.loc = arg.loc;
									arg.patternCpp = "v_" + vname;
									if ( existingIt->second >= static_cast<int32_t>( task.params.size() ) ) {
										const size_t lIdx =
											static_cast<size_t>( existingIt->second ) - task.params.size();
										if ( lIdx < method.localVarRead.size() )
											method.localVarRead[lIdx] = 1u;
									}
								} else {
									arg.patternCpp = "::engine::ai::htn::kAny";
									arg.varName = vname;
									if ( pendingFirstField.contains( vname ) ) {
										arg.kind = HtnQueryArgKind::BindDuplicateVar;
										cond.extraEq.push_back(
											HtnQueryBinding{ static_cast<uint8_t>( fi ), -1, vname } );
									} else {
										arg.kind = HtnQueryArgKind::BindNewVar;
										pendingFirstField.emplace( vname, static_cast<uint8_t>( fi ) );
										pendingNewVars.push_back( vname );
										cond.bindings.push_back(
											HtnQueryBinding{ static_cast<uint8_t>( fi ), -1, vname } );
									}
								}
							} else {
								HtnExpr expr{};
								if ( !resolveValueExpr( qa, scopeSlots, task.params.size(), method.localVarRead,
														qaPath, expr ) ) {
									return false;
								}
								if ( expr.valueType != HtnValueType::Uint32 ) {
									addError( HtnDiagnosticCode::ExpressionTypeMismatch, qaPath, qa.line(),
											  qa.column(),
											  "query arg cannot be boolean in method '" + method.name + "'" );
									return false;
								}
								arg.kind = HtnQueryArgKind::Expr;
								arg.patternCpp = expr.emittedCpp;
								arg.expr = std::move( expr );
							}

							cond.patternsCpp[fi] = arg.patternCpp;
							cond.queryArgs.push_back( std::move( arg ) );
						}

						bool allBound = true;
						for ( size_t fi = 0u; fi < static_cast<size_t>( rel.arity ); ++fi ) {
							if ( cond.patternsCpp[fi] == "::engine::ai::htn::kAny" ) {
								allBound = false;
								break;
							}
						}

						if ( op == "query" ) {
							for ( const std::string& vname : pendingNewVars )
								(void)allocLocal( vname );
							for ( auto& b : cond.bindings )
								b.varSlot = scopeSlots.at( b.varName );
							for ( auto& eq : cond.extraEq ) {
								eq.varSlot = scopeSlots.at( eq.varName );
								const size_t lIdx = static_cast<size_t>( eq.varSlot ) - task.params.size();
								if ( lIdx < method.localVarRead.size() )
									method.localVarRead[lIdx] = 1u;
							}
							for ( auto& qa : cond.queryArgs ) {
								if ( qa.kind == HtnQueryArgKind::BindNewVar ||
									 qa.kind == HtnQueryArgKind::BindDuplicateVar ) {
									qa.varSlot = scopeSlots.at( qa.varName );
								}
							}
							cond.isGround = cond.bindings.empty() && cond.extraEq.empty() && allBound;
							cond.isExistsOnly = cond.bindings.empty() && cond.extraEq.empty() && !allBound;
							if ( !cond.isGround && !cond.isExistsOnly ) {
								cond.queryIndex = static_cast<int32_t>( method.queryCount );
								++method.queryCount;
							}
						} else {
							cond.isGround = allBound;
							cond.isExistsOnly = !allBound;
						}

						method.preconditions.push_back( cond );
						HtnMethodStep step{};
						step.kind = HtnStepKind::Condition;
						step.condition = std::move( cond );
						step.loc = HtnSourceLoc{ stVal.line(), stVal.column() };
						method.steps.push_back( std::move( step ) );
						return true;
					}

					if ( op == "guard" ) {
						static constexpr std::array<std::string_view, 1u> kGReq = { "expr" };
						static constexpr std::array<std::string_view, 2u> kGOpt = { "op", "note" };
						if ( !checkObjectKeys( stObj, kGReq, kGOpt, stPath, stVal.line(), stVal.column() ) )
							return false;

						const auto* exprVal = stObj.find( "expr" );
						HtnExpr expr{};
						if ( !exprVal || !resolveValueExpr( *exprVal, scopeSlots, task.params.size(),
															method.localVarRead, detail::joinPath( stPath, "expr" ),
															expr ) ) {
							return false;
						}
						if ( expr.valueType != HtnValueType::Bool ) {
							addError( HtnDiagnosticCode::ExpressionTypeMismatch, detail::joinPath( stPath, "expr" ),
									  exprVal->line(), exprVal->column(),
									  "guard expression must be boolean in method '" + method.name + "'" );
							return false;
						}
						HtnCondition cond{};
						cond.kind = HtnConditionKind::Guard;
						cond.guardExpr = std::move( expr );
						cond.loc = HtnSourceLoc{ stVal.line(), stVal.column() };
						method.preconditions.push_back( cond );
						HtnMethodStep step{};
						step.kind = HtnStepKind::Condition;
						step.condition = std::move( cond );
						step.loc = HtnSourceLoc{ stVal.line(), stVal.column() };
						method.steps.push_back( std::move( step ) );
						return true;
					}

					if ( op == "let" ) {
						static constexpr std::array<std::string_view, 2u> kLReq = { "var", "expr" };
						static constexpr std::array<std::string_view, 2u> kLOpt = { "op", "note" };
						if ( !checkObjectKeys( stObj, kLReq, kLOpt, stPath, stVal.line(), stVal.column() ) )
							return false;

						const auto* varVal = stObj.find( "var" );
						if ( !varVal || !varVal->isString() ) {
							addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( stPath, "var" ),
									  varVal ? varVal->line() : stVal.line(),
									  varVal ? varVal->column() : stVal.column(), "let 'var' must be a string" );
							return false;
						}
						const std::string& vname = varVal->asString();
						if ( !validateIdent( vname, detail::joinPath( stPath, "var" ), varVal->line(),
											 varVal->column(), "let variable" ) ) {
							return false;
						}
						if ( paramSet.contains( vname ) ) {
							addError( HtnDiagnosticCode::ShadowedParameter, detail::joinPath( stPath, "var" ),
									  varVal->line(), varVal->column(),
									  "let cannot shadow task parameter '" + vname + "' in method '" +
										  method.name + "'" );
							return false;
						}
						const auto* exprVal = stObj.find( "expr" );
						HtnExpr expr{};
						if ( !exprVal || !resolveValueExpr( *exprVal, scopeSlots, task.params.size(),
															method.localVarRead, detail::joinPath( stPath, "expr" ),
															expr ) ) {
							return false;
						}
						if ( expr.valueType != HtnValueType::Uint32 ) {
							addError( HtnDiagnosticCode::ExpressionTypeMismatch, detail::joinPath( stPath, "expr" ),
									  exprVal->line(), exprVal->column(),
									  "let expression must be uint32 in method '" + method.name + "'" );
							return false;
						}
						const int32_t slot = allocLocal( vname );
						HtnEffect eff{};
						eff.kind = HtnEffectKind::LetBinding;
						eff.varSlot = slot;
						eff.varName = vname;
						eff.expr = std::move( expr );
						eff.loc = HtnSourceLoc{ stVal.line(), stVal.column() };
						method.effects.push_back( eff );
						HtnMethodStep step{};
						step.kind = HtnStepKind::Effect;
						step.effect = std::move( eff );
						step.loc = HtnSourceLoc{ stVal.line(), stVal.column() };
						method.steps.push_back( std::move( step ) );
						return true;
					}

					if ( op == "task" ) {
						static constexpr std::array<std::string_view, 1u> kTReq = { "task" };
						static constexpr std::array<std::string_view, 3u> kTOpt = { "op", "args", "note" };
						if ( !checkObjectKeys( stObj, kTReq, kTOpt, stPath, stVal.line(), stVal.column() ) )
							return false;

						const auto* tgtVal = stObj.find( "task" );
						if ( !tgtVal || !tgtVal->isString() ) {
							addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( stPath, "task" ),
									  tgtVal ? tgtVal->line() : stVal.line(),
									  tgtVal ? tgtVal->column() : stVal.column(),
									  "subtask 'task' must be a string" );
							return false;
						}
						const std::string& target = tgtVal->asString();
						const auto pIt = primitiveMap.find( target );
						const auto tIt = taskMap.find( target );
						if ( pIt == primitiveMap.end() && tIt == taskMap.end() ) {
							addError( HtnDiagnosticCode::UndefinedTask, detail::joinPath( stPath, "task" ),
									  tgtVal->line(), tgtVal->column(),
									  "unknown subtask '" + target + "' in method '" + method.name + "'" );
							return false;
						}
						const bool isPrim = ( pIt != primitiveMap.end() );
						const size_t expectedArgCount =
							isPrim ? domain.primitives[pIt->second].params.size()
								   : domain.tasks[tIt->second].params.size();

						HtnSubtaskCall call{};
						call.kind = isPrim ? HtnSubtaskKind::Primitive : HtnSubtaskKind::Compound;
						call.targetName = target;
						call.targetId =
							isPrim ? domain.primitives[pIt->second].id : domain.tasks[tIt->second].id;
						call.loc = HtnSourceLoc{ stVal.line(), stVal.column() };

						const auto* argsVal = stObj.find( "args" );
						if ( argsVal != nullptr ) {
							if ( !argsVal->isArray() ) {
								addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( stPath, "args" ),
										  argsVal->line(), argsVal->column(), "subtask 'args' must be an array" );
								return false;
							}
							const auto& argsArr = argsVal->asArray();
							if ( argsArr.size() != expectedArgCount ) {
								addError( HtnDiagnosticCode::ArityMismatch, detail::joinPath( stPath, "args" ),
										  argsVal->line(), argsVal->column(),
										  "subtask '" + target + "' expects " + std::to_string( expectedArgCount ) +
											  " args, got " + std::to_string( argsArr.size() ) );
								return false;
							}
							const std::string ap = detail::joinPath( stPath, "args" );
							call.args.resize( argsArr.size() );
							for ( size_t ai = 0u; ai < argsArr.size(); ++ai ) {
								const std::string ep = detail::joinIndex( ap, ai );
								if ( !resolveValueExpr( argsArr[ai], scopeSlots, task.params.size(),
														method.localVarRead, ep, call.args[ai] ) ) {
									return false;
								}
								if ( call.args[ai].valueType != HtnValueType::Uint32 ) {
									addError( HtnDiagnosticCode::ExpressionTypeMismatch, ep, argsArr[ai].line(),
											  argsArr[ai].column(),
											  "subtask arg must be uint32 in method '" + method.name + "'" );
									return false;
								}
							}
						} else if ( expectedArgCount != 0u ) {
							addError( HtnDiagnosticCode::ArityMismatch, stPath, stVal.line(), stVal.column(),
									  "subtask '" + target + "' expects " + std::to_string( expectedArgCount ) +
										  " args, got 0" );
							return false;
						}

						method.subtasks.push_back( call );
						HtnMethodStep step{};
						step.kind = HtnStepKind::Subtask;
						step.subtask = std::move( call );
						step.loc = HtnSourceLoc{ stVal.line(), stVal.column() };
						method.steps.push_back( std::move( step ) );
						return true;
					}

					addError( HtnDiagnosticCode::UnknownStepOp, detail::joinPath( stPath, "op" ), stVal.line(),
							  stVal.column(), "unknown step op '" + op + "' in method '" + method.name + "'" );
					return false;
				};

				bool methodOk = true;
				if ( hasSteps ) {
					const auto* stepsVal = mObj.find( "steps" );
					const std::string stepsPath = detail::joinPath( mPath, "steps" );
					if ( !stepsVal || !stepsVal->isArray() ) {
						addError( HtnDiagnosticCode::TypeMismatch, stepsPath,
								  stepsVal ? stepsVal->line() : mv.line(),
								  stepsVal ? stepsVal->column() : mv.column(), "method 'steps' must be an array" );
						methodOk = false;
					} else {
						const auto& arr = stepsVal->asArray();
						for ( size_t si = 0u; si < arr.size(); ++si ) {
							if ( !processStepObject( arr[si], detail::joinIndex( stepsPath, si ) ) )
								methodOk = false;
						}
					}
				} else {
					if ( const auto* preVal = mObj.find( "preconditions" ); preVal != nullptr ) {
						const std::string prePath = detail::joinPath( mPath, "preconditions" );
						if ( !preVal->isArray() ) {
							addError( HtnDiagnosticCode::TypeMismatch, prePath, preVal->line(), preVal->column(),
									  "method 'preconditions' must be an array" );
							methodOk = false;
						} else {
							const auto& arr = preVal->asArray();
							for ( size_t pi = 0u; pi < arr.size(); ++pi ) {
								if ( !processStepObject( arr[pi], detail::joinIndex( prePath, pi ) ) )
									methodOk = false;
							}
						}
					}
					if ( const auto* letVal = mObj.find( "let" ); letVal != nullptr ) {
						const std::string letPath = detail::joinPath( mPath, "let" );
						if ( !letVal->isObject() ) {
							addError( HtnDiagnosticCode::TypeMismatch, letPath, letVal->line(), letVal->column(),
									  "method 'let' must be an object" );
							methodOk = false;
						} else {
							const auto& lObj = letVal->asObject();
							for ( size_t li = 0u; li < lObj.size(); ++li ) {
								const auto& mem = lObj.memberAt( li );
								const std::string lp = detail::joinPath( letPath, mem.key );
								if ( !validateIdent( mem.key, lp, mem.keyLine, mem.keyColumn, "let variable" ) ) {
									methodOk = false;
									continue;
								}
								if ( paramSet.contains( mem.key ) ) {
									addError( HtnDiagnosticCode::ShadowedParameter, lp, mem.keyLine, mem.keyColumn,
											  "let cannot shadow task parameter '" + mem.key + "' in method '" +
												  method.name + "'" );
									methodOk = false;
									continue;
								}
								HtnExpr expr{};
								if ( !resolveValueExpr( mem.value, scopeSlots, task.params.size(),
														method.localVarRead, lp, expr ) ) {
									methodOk = false;
									continue;
								}
								if ( expr.valueType != HtnValueType::Uint32 ) {
									addError( HtnDiagnosticCode::ExpressionTypeMismatch, lp, mem.value.line(),
											  mem.value.column(),
											  "let expression must be uint32 in method '" + method.name + "'" );
									methodOk = false;
									continue;
								}
								const int32_t slot = allocLocal( mem.key );
								HtnEffect eff{};
								eff.kind = HtnEffectKind::LetBinding;
								eff.varSlot = slot;
								eff.varName = mem.key;
								eff.expr = std::move( expr );
								eff.loc = HtnSourceLoc{ mem.keyLine, mem.keyColumn };
								method.effects.push_back( eff );
								HtnMethodStep step{};
								step.kind = HtnStepKind::Effect;
								step.effect = std::move( eff );
								step.loc = HtnSourceLoc{ mem.keyLine, mem.keyColumn };
								method.steps.push_back( std::move( step ) );
							}
						}
					}
					if ( const auto* subVal = mObj.find( "subtasks" ); subVal != nullptr ) {
						const std::string subPath = detail::joinPath( mPath, "subtasks" );
						if ( !subVal->isArray() ) {
							addError( HtnDiagnosticCode::TypeMismatch, subPath, subVal->line(), subVal->column(),
									  "method 'subtasks' must be an array" );
							methodOk = false;
						} else {
							const auto& arr = subVal->asArray();
							for ( size_t si = 0u; si < arr.size(); ++si ) {
								if ( !processStepObject( arr[si], detail::joinIndex( subPath, si ) ) )
									methodOk = false;
							}
						}
					}
				}

				if ( const auto* zv = mObj.find( "zone_var" ); zv != nullptr && !zv->isNull() ) {
					const std::string zp = detail::joinPath( mPath, "zone_var" );
					if ( !zv->isString() ) {
						addError( HtnDiagnosticCode::TypeMismatch, zp, zv->line(), zv->column(),
								  "method 'zone_var' must be a string" );
						methodOk = false;
					} else {
						const auto zIt = scopeSlots.find( zv->asString() );
						if ( zIt == scopeSlots.end() ) {
							addError( HtnDiagnosticCode::InvalidZoneVar, zp, zv->line(), zv->column(),
									  "zone_var '" + zv->asString() + "' not in scope of method '" + method.name +
										  "'" );
							methodOk = false;
						} else {
							method.zoneVar = zv->asString();
							method.zoneVarSlot = zIt->second;
							if ( zIt->second >= static_cast<int32_t>( task.params.size() ) ) {
								const size_t lIdx = static_cast<size_t>( zIt->second ) - task.params.size();
								if ( lIdx < method.localVarRead.size() )
									method.localVarRead[lIdx] = 1u;
							}
							HtnEffect zEff{};
							zEff.kind = HtnEffectKind::ZoneBind;
							zEff.varSlot = zIt->second;
							zEff.varName = zv->asString();
							zEff.loc = HtnSourceLoc{ zv->line(), zv->column() };
							method.effects.push_back( std::move( zEff ) );
						}
					}
				}

				if ( !parseUtility( mObj.find( "utility" ), detail::joinPath( mPath, "utility" ), method.utility ) )
					methodOk = false;

				if ( !methodOk )
					allOk = false;
				task.methods.push_back( std::move( method ) );
			}
			return allOk;
		}

		void validateCycles() {
			if ( !cfg.rejectCycles || domain.tasks.empty() )
				return;

			const size_t n = domain.tasks.size();
			struct CallEdge {
				size_t target = 0u;
				uint16_t methodIndex = 0u;
				bool guarded = false;
				HtnSourceLoc loc{};
			};
			std::vector<std::vector<CallEdge>> adj( n );
			std::vector<bool> hasNonRecursiveMethod( n, false );

			for ( size_t ti = 0u; ti < n; ++ti ) {
				const auto& task = domain.tasks[ti];
				for ( const auto& m : task.methods ) {
					bool seenCondition = false;
					bool callsSelf = false;
					for ( const auto& st : m.steps ) {
						if ( st.kind == HtnStepKind::Condition ) {
							seenCondition = true;
						} else if ( st.kind == HtnStepKind::Subtask &&
									st.subtask.kind == HtnSubtaskKind::Compound ) {
							const size_t targetIdx = static_cast<size_t>( st.subtask.targetId );
							if ( targetIdx == ti )
								callsSelf = true;
							adj[ti].push_back( CallEdge{ targetIdx, m.index, seenCondition, st.loc } );
						}
					}
					if ( !callsSelf )
						hasNonRecursiveMethod[ti] = true;
				}
			}

			// 3-color DFS: 0 = unvisited, 1 = visiting (on stack), 2 = finished
			std::vector<uint8_t> color( n, 0u );
			std::vector<size_t> stack;
			std::unordered_set<uint64_t> reportedCycles;

			auto dfs = [&]( auto& self, size_t u ) -> void {
				color[u] = 1u;
				stack.push_back( u );
				for ( const auto& edge : adj[u] ) {
					const size_t v = edge.target;
					if ( v >= n )
						continue;
					if ( color[v] == 1u ) {
						const bool isDirectSelf = ( u == v );
						bool permitted = false;
						if ( cfg.allowGuardedSelfRecursion && isDirectSelf && hasNonRecursiveMethod[u] ) {
							bool allSelfCallsGuarded = true;
							for ( const auto& se : adj[u] ) {
								if ( se.target == u && !se.guarded ) {
									allSelfCallsGuarded = false;
									break;
								}
							}
							permitted = allSelfCallsGuarded;
						}
						if ( !permitted ) {
							const uint64_t key =
								( static_cast<uint64_t>( u ) << 32u ) | static_cast<uint64_t>( v );
							if ( reportedCycles.insert( key ).second ) {
								std::ostringstream chain;
								bool inCycle = false;
								for ( const size_t node : stack ) {
									if ( node == v )
										inCycle = true;
									if ( inCycle )
										chain << domain.tasks[node].name << " -> ";
								}
								chain << domain.tasks[v].name;
								addError( HtnDiagnosticCode::RecursiveCycle,
										  "tasks[" + std::to_string( u ) + "].methods[" +
											  std::to_string( edge.methodIndex ) + "]",
										  edge.loc.line, edge.loc.column,
										  "recursive compound task cycle detected: " + chain.str() );
							}
						}
					} else if ( color[v] == 0u ) {
						self( self, v );
					}
				}
				stack.pop_back();
				color[u] = 2u;
			};

			for ( size_t i = 0u; i < n; ++i ) {
				if ( color[i] == 0u )
					dfs( dfs, i );
			}
		}
	};

	struct KeyedDispatchGroup {
		std::string valueCpp{};
		std::vector<uint16_t> methodIndices{};
	};

	struct KeyedDispatchPlan {
		std::string relationName{};
		std::string key0Cpp{};
		std::vector<std::pair<uint16_t, std::string>> cases{};
		std::vector<KeyedDispatchGroup> switchGroups{};
	};

	[[nodiscard]] std::optional<KeyedDispatchPlan> detectKeyedDispatch( const HtnCompoundTask& task ) const {
		if ( !config_.enableKeyedDispatch || task.utilityOrdered || task.methods.size() < 2u )
			return std::nullopt;
		const auto& m0 = task.methods[0];
		if ( m0.steps.empty() )
			return std::nullopt;
		const auto& s0 = m0.steps[0];
		if ( s0.kind != HtnStepKind::Condition || s0.condition.kind != HtnConditionKind::Query ||
			 !s0.condition.isGround || s0.condition.arity != 2u ) {
			return std::nullopt;
		}
		const std::string& rel = s0.condition.relationName;
		const std::string& key0 = s0.condition.patternsCpp[0];
		if ( key0.size() < 2u || key0[0] != 'v' || key0[1] != '_' )
			return std::nullopt;

		const size_t maxCases = std::min<size_t>( config_.maxKeyedDispatchCases, 32u );
		KeyedDispatchPlan plan{};
		plan.relationName = rel;
		plan.key0Cpp = key0;

		std::unordered_map<uint32_t, size_t> numToGroup;
		for ( const auto& m : task.methods ) {
			if ( m.steps.empty() || plan.cases.size() >= maxCases )
				break;
			const auto& st = m.steps[0];
			if ( st.kind != HtnStepKind::Condition || st.condition.kind != HtnConditionKind::Query ||
				 !st.condition.isGround || st.condition.arity != 2u || st.condition.relationName != rel ||
				 st.condition.patternsCpp[0] != key0 ) {
				break;
			}
			if ( st.condition.queryArgs.size() < 2u ||
				 st.condition.queryArgs[1].kind != HtnQueryArgKind::Expr ) {
				break;
			}
			const auto numVal = detail::extractConstU32( st.condition.queryArgs[1].expr );
			if ( !numVal.has_value() )
				break;

			const std::string& valCpp = st.condition.patternsCpp[1];
			plan.cases.emplace_back( m.index, valCpp );
			const auto gIt = numToGroup.find( *numVal );
			if ( gIt == numToGroup.end() ) {
				numToGroup.emplace( *numVal, plan.switchGroups.size() );
				plan.switchGroups.push_back( KeyedDispatchGroup{ valCpp, { m.index } } );
			} else {
				plan.switchGroups[gIt->second].methodIndices.push_back( m.index );
			}
		}

		if ( plan.cases.size() < 2u )
			return std::nullopt;
		return plan;
	}

	void emitTraceHook( std::vector<std::string>& out, std::string_view indent, std::string_view port,
						std::string_view kind, std::string_view taskName, std::string_view midxExpr,
						std::string_view depthExpr, std::string_view planSizeExpr, std::string_view label,
						std::string_view argsLit, size_t arity ) const {
		if ( !config_.emitByrdTraceHooks )
			return;
		out.push_back( std::string( indent ) +
					   "if constexpr ( !std::is_same_v<Trace, ::engine::ai::htn::NullTrace> ) {" );
		out.push_back( std::string( indent ) + "\tif ( trace.enabled() ) [[unlikely]]" );
		std::ostringstream oss;
		oss << indent << "\t\ttrace.record( ::engine::ai::htn::Port::" << port
			<< ", ::engine::ai::htn::TraceKind::" << kind << ", uint16_t( TaskId::" << taskName << " ), "
			<< midxExpr << ", " << depthExpr << ", " << planSizeExpr << ", \"" << label << "\", " << argsLit
			<< ", " << arity << "u );";
		out.push_back( oss.str() );
		out.push_back( std::string( indent ) + "}" );
	}

	void emitTask( std::vector<std::string>& rows, const HtnCompoundTask& task ) const {
		const std::string& tname = task.name;
		std::string pdecl;
		std::string pcall;
		std::array<std::string, 4> pargsArr{ "0u", "0u", "0u", "0u" };
		for ( size_t i = 0u; i < task.params.size(); ++i ) {
			pdecl += ", uint32_t v_" + task.params[i];
			pcall += ", v_" + task.params[i];
			pargsArr[i] = "v_" + task.params[i];
		}
		const std::string pargsLit =
			"{ " + pargsArr[0] + ", " + pargsArr[1] + ", " + pargsArr[2] + ", " + pargsArr[3] + " }";
		const size_t parity = task.params.size();
		const std::string ownerDefault =
			task.subjectParam.has_value()
				? ( "v_" + *task.subjectParam )
				: ( !task.params.empty() ? ( "v_" + task.params[0] ) : std::string( "0u" ) );

		const auto dispatch = detectKeyedDispatch( task );
		std::unordered_set<uint16_t> dispatchIndices;
		if ( dispatch.has_value() ) {
			for ( const auto& dc : dispatch->cases )
				dispatchIndices.insert( dc.first );
		}
		std::unordered_set<uint16_t> skipCapable;

		for ( const auto& m : task.methods ) {
			const uint16_t midx = m.index;
			const std::string& mname = m.name;
			bool canSkipFirst = dispatchIndices.contains( midx );
			if ( canSkipFirst ) {
				bool laterCanFail = false;
				for ( size_t si = 1u; si < m.steps.size(); ++si ) {
					const auto& st = m.steps[si];
					if ( st.kind == HtnStepKind::Condition || st.kind == HtnStepKind::Subtask ) {
						laterCanFail = true;
						break;
					}
				}
				if ( laterCanFail )
					skipCapable.insert( midx );
				else
					canSkipFirst = false;
			}

			const std::string tparam =
				canSkipFirst
					? "template <class Trace = ::engine::ai::htn::NullTrace, bool SkipFirstPrecond = false>"
					: "template <class Trace = ::engine::ai::htn::NullTrace>";
			rows.push_back( tparam + " inline bool method_" + tname + "_" + std::to_string( midx ) +
							"( const ::engine::ai::htn::WorldState& world, Plan& plan, Trace trace, "
							"const UtilityContext* utility, uint16_t depth" +
							pdecl + " ) noexcept {" );
			rows.push_back( "\t(void)world;" );
			rows.push_back( "\t(void)plan;" );
			rows.push_back( "\t(void)trace;" );
			rows.push_back( "\t(void)utility;" );
			rows.push_back( "\t(void)depth;" );
			for ( const auto& p : task.params )
				rows.push_back( "\t(void)v_" + p + ";" );
			rows.push_back( "\tconst uint16_t entryPlanSize = plan.size;" );
			rows.push_back( "\tconst uint16_t entryBranchCount = plan.branchCount;" );
			rows.push_back( "\t(void)entryPlanSize;" );
			rows.push_back( "\t(void)entryBranchCount;" );

			// Declare ALL locals up front so no goto ever jumps across initialization
			for ( uint32_t q = 0u; q < m.queryCount; ++q ) {
				const std::string qs = std::to_string( q );
				rows.push_back( "\t::engine::ai::htn::QueryCursor cur_" + qs + "{};" );
				rows.push_back( "\tstd::array<uint32_t, 4> row_" + qs + "{};" );
				rows.push_back( "\tuint16_t savedPlan_" + qs + " = entryPlanSize;" );
				rows.push_back( "\tuint16_t savedBranch_" + qs + " = entryBranchCount;" );
			}
			for ( const auto& lv : m.localVars )
				rows.push_back( "\tuint32_t v_" + lv + " = 0u;" );

			emitTraceHook( rows, "\t", "Call", "Method", tname, std::to_string( midx ) + "u", "depth", "plan.size",
						   mname, pargsLit, parity );

			struct BodyLine {
				bool isLabel = false;
				std::string text{};
			};
			std::vector<BodyLine> body;
			std::unordered_set<std::string> usedLabels;
			int32_t activeChoice = -1;

			auto failTarget = [&]() -> std::string {
				std::string lbl = ( activeChoice >= 0 ) ? ( "retry_" + std::to_string( activeChoice ) )
														: std::string( "fail_method" );
				usedLabels.insert( lbl );
				return lbl;
			};

			auto appendBodyLine = [&]( std::string line ) { body.push_back( BodyLine{ false, std::move( line ) } ); };
			auto appendBodyTrace = [&]( std::string_view indent, std::string_view port, std::string_view kind,
										std::string_view midxExpr, std::string_view depthExpr,
										std::string_view planSizeExpr, std::string_view label,
										std::string_view argsLit, size_t arity ) {
				std::vector<std::string> tmp;
				emitTraceHook( tmp, indent, port, kind, tname, midxExpr, depthExpr, planSizeExpr, label, argsLit,
							   arity );
				for ( auto& ln : tmp )
					appendBodyLine( std::move( ln ) );
			};

			for ( size_t sIdx = 0u; sIdx < m.steps.size(); ++sIdx ) {
				const auto& st = m.steps[sIdx];
				if ( st.kind == HtnStepKind::Condition ) {
					const auto& cond = st.condition;
					if ( cond.kind == HtnConditionKind::Query ) {
						const std::string prevFail = failTarget();
						if ( cond.isGround ) {
							std::string boundArgs;
							for ( uint8_t fi = 0u; fi < cond.arity; ++fi ) {
								if ( fi > 0u )
									boundArgs += ", ";
								boundArgs += cond.patternsCpp[fi];
							}
							std::string indent = "\t";
							if ( sIdx == 0u && canSkipFirst ) {
								appendBodyLine( "\tif constexpr ( !SkipFirstPrecond ) {" );
								indent = "\t\t";
							}
							if ( prevFail == "fail_method" ) {
								appendBodyLine( indent + "if ( !world.containsExact<" +
												std::to_string( cond.arity ) + "u>( uint16_t( Relation::" +
												cond.relationName + " ), " + boundArgs + " ) ) goto " + prevFail +
												";" );
							} else {
								appendBodyLine( indent + "if ( !world.containsExact<" +
												std::to_string( cond.arity ) + "u>( uint16_t( Relation::" +
												cond.relationName + " ), " + boundArgs + " ) ) {" );
								appendBodyTrace( indent + "\t", "Redo", "Method", std::to_string( midx ) + "u",
												 "depth", "plan.size", mname, pargsLit, parity );
								appendBodyLine( indent + "\tgoto " + prevFail + ";" );
								appendBodyLine( indent + "}" );
							}
							if ( sIdx == 0u && canSkipFirst )
								appendBodyLine( "\t}" );
						} else if ( cond.isExistsOnly ) {
							const std::string pat = cond.patternsCpp[0] + ", " + cond.patternsCpp[1] + ", " +
													cond.patternsCpp[2] + ", " + cond.patternsCpp[3];
							if ( prevFail == "fail_method" ) {
								appendBodyLine( "\tif ( !world.exists( uint16_t( Relation::" + cond.relationName +
												" ), " + std::to_string( cond.arity ) + "u, " + pat +
												" ) ) goto " + prevFail + ";" );
							} else {
								appendBodyLine( "\tif ( !world.exists( uint16_t( Relation::" + cond.relationName +
												" ), " + std::to_string( cond.arity ) + "u, " + pat + " ) ) {" );
								appendBodyTrace( "\t\t", "Redo", "Method", std::to_string( midx ) + "u", "depth",
												 "plan.size", mname, pargsLit, parity );
								appendBodyLine( "\t\tgoto " + prevFail + ";" );
								appendBodyLine( "\t}" );
							}
						} else {
							const std::string qs = std::to_string( cond.queryIndex );
							const std::string pat = cond.patternsCpp[0] + ", " + cond.patternsCpp[1] + ", " +
													cond.patternsCpp[2] + ", " + cond.patternsCpp[3];
							appendBodyLine( "\tsavedPlan_" + qs + " = plan.size;" );
							appendBodyLine( "\tsavedBranch_" + qs + " = plan.branchCount;" );
							appendBodyLine( "\tcur_" + qs + " = world.openQuery( uint16_t( Relation::" +
											cond.relationName + " ), " + std::to_string( cond.arity ) + "u, " +
											pat + " );" );
							body.push_back( BodyLine{ true, "retry_" + qs } );
							appendBodyLine( "\tplan.size = savedPlan_" + qs + ";" );
							appendBodyLine( "\tplan.branchCount = savedBranch_" + qs + ";" );
							appendBodyLine( "\tif ( !world.next( cur_" + qs + ", row_" + qs + " ) ) {" );
							if ( prevFail != "fail_method" ) {
								appendBodyTrace( "\t\t", "Redo", "Method", std::to_string( midx ) + "u", "depth",
												 "plan.size", mname, pargsLit, parity );
							}
							appendBodyLine( "\t\tgoto " + prevFail + ";" );
							appendBodyLine( "\t}" );
							for ( const auto& b : cond.bindings ) {
								appendBodyLine( "\tv_" + b.varName + " = row_" + qs + "[" +
												std::to_string( b.fieldIndex ) + "u];" );
							}
							activeChoice = cond.queryIndex;
							for ( const auto& eq : cond.extraEq ) {
								const std::string tgt = failTarget();
								appendBodyLine( "\tif ( row_" + qs + "[" + std::to_string( eq.fieldIndex ) +
												"u] != v_" + eq.varName + " ) goto " + tgt + ";" );
							}
						}
					} else if ( cond.kind == HtnConditionKind::NotExists ) {
						const std::string tgt = failTarget();
						if ( cond.isGround ) {
							std::string boundArgs;
							for ( uint8_t fi = 0u; fi < cond.arity; ++fi ) {
								if ( fi > 0u )
									boundArgs += ", ";
								boundArgs += cond.patternsCpp[fi];
							}
							appendBodyLine( "\tif ( world.containsExact<" + std::to_string( cond.arity ) +
											"u>( uint16_t( Relation::" + cond.relationName + " ), " + boundArgs +
											" ) ) goto " + tgt + ";" );
						} else {
							const std::string pat = cond.patternsCpp[0] + ", " + cond.patternsCpp[1] + ", " +
													cond.patternsCpp[2] + ", " + cond.patternsCpp[3];
							appendBodyLine( "\tif ( world.exists( uint16_t( Relation::" + cond.relationName +
											" ), " + std::to_string( cond.arity ) + "u, " + pat + " ) ) goto " +
											tgt + ";" );
						}
					} else if ( cond.kind == HtnConditionKind::Guard ) {
						const std::string tgt = failTarget();
						appendBodyLine( "\tif ( !( " + cond.guardExpr.emittedCpp + " ) ) goto " + tgt + ";" );
					}
				} else if ( st.kind == HtnStepKind::Effect ) {
					if ( st.effect.kind == HtnEffectKind::LetBinding ) {
						appendBodyLine( "\tv_" + st.effect.varName + " = " + st.effect.expr.emittedCpp + ";" );
					}
				} else if ( st.kind == HtnStepKind::Subtask ) {
					const auto& sub = st.subtask;
					const std::string tgt = failTarget();
					if ( sub.kind == HtnSubtaskKind::Primitive ) {
						const size_t pArity = sub.args.size();
						std::array<std::string, 4> padded{ "0u", "0u", "0u", "0u" };
						for ( size_t i = 0u; i < pArity; ++i )
							padded[i] = sub.args[i].emittedCpp;
						const std::string arrLit =
							"{ " + padded[0] + ", " + padded[1] + ", " + padded[2] + ", " + padded[3] + " }";
						const std::string ownerId = ( pArity > 0u ) ? sub.args[0].emittedCpp : ownerDefault;
						appendBodyTrace( "\t", "Call", "Primitive", std::to_string( midx ) + "u",
										 "uint16_t( depth + 1u )", "plan.size", sub.targetName, arrLit, pArity );
						appendBodyLine( "\tif ( !plan.push( Action::" + sub.targetName + ", " + arrLit + ", " +
										std::to_string( pArity ) + "u, uint16_t( TaskId::" + tname + " ), " +
										std::to_string( midx ) + "u, " + ownerId + " ) ) {" );
						appendBodyTrace( "\t\t", "Fail", "Primitive", std::to_string( midx ) + "u",
										 "uint16_t( depth + 1u )", "plan.size", sub.targetName, arrLit, pArity );
						appendBodyLine( "\t\tgoto " + tgt + ";" );
						appendBodyLine( "\t}" );
						appendBodyTrace( "\t", "Exit", "Primitive", std::to_string( midx ) + "u",
										 "uint16_t( depth + 1u )", "plan.size", sub.targetName, arrLit, pArity );
					} else {
						std::string cargs;
						for ( const auto& a : sub.args )
							cargs += ", " + a.emittedCpp;
						appendBodyLine( "\tif ( !task_" + sub.targetName +
										"<Trace>( world, plan, trace, utility, uint16_t( depth + 1u )" + cargs +
										" ) ) {" );
						if ( tgt != "fail_method" ) {
							appendBodyTrace( "\t\t", "Redo", "Method", std::to_string( midx ) + "u", "depth",
											 "savedPlan_" + std::to_string( activeChoice ), mname, pargsLit,
											 parity );
						}
						appendBodyLine( "\t\tgoto " + tgt + ";" );
						appendBodyLine( "\t}" );
					}
				}
			}

			// Emit body with dead-label elimination (zero -Wunused-label!)
			for ( const auto& item : body ) {
				if ( item.isLabel ) {
					if ( usedLabels.contains( item.text ) )
						rows.push_back( item.text + ":" );
				} else {
					rows.push_back( item.text );
				}
			}

			// Suppress -Wunused-but-set-variable for bound local variables never read downstream
			for ( size_t li = 0u; li < m.localVars.size(); ++li ) {
				if ( li < m.localVarRead.size() && m.localVarRead[li] == 0u )
					rows.push_back( "\t(void)v_" + m.localVars[li] + ";" );
			}

			if ( m.zoneVar.has_value() )
				rows.push_back( "\tplan.lastBoundZone = v_" + *m.zoneVar + ";" );
			emitTraceHook( rows, "\t", "Exit", "Method", tname, std::to_string( midx ) + "u", "depth", "plan.size",
						   mname, pargsLit, parity );
			rows.push_back( "\treturn true;" );

			if ( usedLabels.contains( "fail_method" ) ) {
				rows.push_back( "fail_method:" );
				rows.push_back( "\tplan.size = entryPlanSize;" );
				rows.push_back( "\tplan.branchCount = entryBranchCount;" );
				emitTraceHook( rows, "\t", "Fail", "Method", tname, std::to_string( midx ) + "u", "depth",
							   "plan.size", mname, pargsLit, parity );
				rows.push_back( "\treturn false;" );
			}
			rows.push_back( "}" );
			rows.push_back( "" );
		}

		// Emit compound task dispatcher
		rows.push_back( "template <class Trace> inline bool task_" + tname +
						"( const ::engine::ai::htn::WorldState& world, Plan& plan, Trace trace, "
						"const UtilityContext* utility, uint16_t depth" +
						pdecl + " ) noexcept {" );
		rows.push_back( "\t(void)trace;" );
		rows.push_back( "\tif ( depth >= kMaxPlanDepth )" );
		rows.push_back( "\t\treturn false;" );
		emitTraceHook( rows, "\t", "Call", "Compound", tname, "0xFFFFu", "depth", "plan.size", tname, pargsLit,
					   parity );
		rows.push_back( "\tconst uint16_t startStep = plan.size;" );
		rows.push_back( "\tconst uint16_t startBranches = plan.branchCount;" );
		rows.push_back( "\t(void)startStep;" );
		rows.push_back( "\t(void)startBranches;" );

		const size_t numM = task.methods.size();
		if ( task.utilityOrdered && numM > 1u ) {
			rows.push_back( "\tstd::array<uint8_t, " + std::to_string( numM ) + "u> order{};" );
			rows.push_back( "\tfor ( uint8_t i = 0u; i < " + std::to_string( numM ) + "u; ++i ) order[i] = i;" );
			rows.push_back( "\tif ( utility != nullptr ) {" );
			bool usesStamina = false;
			for ( const auto& m : task.methods ) {
				for ( const auto& term : m.utility.terms ) {
					if ( term.feature == HtnUtilityFeature::StaminaRatio ) {
						usesStamina = true;
						break;
					}
				}
				if ( usesStamina )
					break;
			}
			if ( usesStamina )
				rows.push_back( "\t\tconst float staminaRatio = 1.0f - utility->fatigue;" );
			rows.push_back( "\t\tstd::array<float, " + std::to_string( numM ) + "u> scores{};" );
			for ( const auto& m : task.methods ) {
				const auto& u = m.utility;
				std::string expr = detail::formatCppFloat( u.base );
				if ( u.hysteresis != 0.0f ) {
					expr += " + ( utility->previousMethod == " + std::to_string( m.index ) + "u ? " +
							detail::formatCppFloat( u.hysteresis ) + " : 0.0f )";
				}
				for ( const auto& term : u.terms ) {
					const std::string w = detail::formatCppFloat( term.weight );
					switch ( term.feature ) {
						case HtnUtilityFeature::ThreatPressure:
							expr += " + ( " + w + " * utility->threatPressure )";
							break;
						case HtnUtilityFeature::Fatigue:
							expr += " + ( " + w + " * utility->fatigue )";
							break;
						case HtnUtilityFeature::StaminaRatio:
							expr += " + ( " + w + " * staminaRatio )";
							break;
						case HtnUtilityFeature::SpacingCrowding:
							expr += " + ( " + w + " * utility->spacingCrowding )";
							break;
						case HtnUtilityFeature::AlertLevel:
							expr += " + ( " + w + " * utility->alertLevel )";
							break;
						case HtnUtilityFeature::RoleAffinity:
							expr += " + ( utility->activeRole == uint32_t( Symbol::" + term.symbolName + " ) ? " +
									w + " : 0.0f )";
							break;
					}
				}
				rows.push_back( "\t\tscores[" + std::to_string( m.index ) + "u] = " + expr + ";" );
			}
			if ( numM <= 4u ) {
				rows.push_back( "\t\tauto cmpSwap = [&]( uint8_t a, uint8_t b ) noexcept {" );
				rows.push_back( "\t\t\tconst float sa = scores[a];" );
				rows.push_back( "\t\t\tconst float sb = scores[b];" );
				rows.push_back( "\t\t\tconst uint8_t ia = order[a];" );
				rows.push_back( "\t\t\tconst uint8_t ib = order[b];" );
				rows.push_back( "\t\t\tconst bool doSwap = ( sa < sb ) || ( sa == sb && ia > ib );" );
				rows.push_back( "\t\t\tscores[a] = doSwap ? sb : sa;" );
				rows.push_back( "\t\t\tscores[b] = doSwap ? sa : sb;" );
				rows.push_back( "\t\t\torder[a] = doSwap ? ib : ia;" );
				rows.push_back( "\t\t\torder[b] = doSwap ? ia : ib;" );
				rows.push_back( "\t\t};" );
				if ( numM == 2u ) {
					rows.push_back( "\t\tcmpSwap( 0u, 1u );" );
				} else if ( numM == 3u ) {
					rows.push_back( "\t\tcmpSwap( 0u, 1u );" );
					rows.push_back( "\t\tcmpSwap( 1u, 2u );" );
					rows.push_back( "\t\tcmpSwap( 0u, 1u );" );
				} else {
					rows.push_back( "\t\tcmpSwap( 0u, 1u );" );
					rows.push_back( "\t\tcmpSwap( 2u, 3u );" );
					rows.push_back( "\t\tcmpSwap( 0u, 2u );" );
					rows.push_back( "\t\tcmpSwap( 1u, 3u );" );
					rows.push_back( "\t\tcmpSwap( 1u, 2u );" );
				}
			} else {
				rows.push_back( "\t\tfor ( uint8_t i = 1u; i < " + std::to_string( numM ) + "u; ++i ) {" );
				rows.push_back( "\t\t\tconst uint8_t keyIdx = order[i];" );
				rows.push_back( "\t\t\tconst float keyScore = scores[keyIdx];" );
				rows.push_back( "\t\t\tuint8_t j = i;" );
				rows.push_back( "\t\t\twhile ( j > 0u && scores[order[j - 1u]] < keyScore ) {" );
				rows.push_back( "\t\t\t\torder[j] = order[j - 1u];" );
				rows.push_back( "\t\t\t\t--j;" );
				rows.push_back( "\t\t\t}" );
				rows.push_back( "\t\t\torder[j] = keyIdx;" );
				rows.push_back( "\t\t}" );
			}
			rows.push_back( "\t}" );
			rows.push_back( "\tfor ( uint8_t k = 0u; k < " + std::to_string( numM ) + "u; ++k ) {" );
			rows.push_back( "\t\tconst uint8_t m = order[k];" );
			rows.push_back( "\t\tplan.lastBoundZone = ::engine::ai::htn::kAny;" );
			rows.push_back( "\t\tbool ok = false;" );
			rows.push_back( "\t\tswitch ( m ) {" );
			for ( const auto& m : task.methods ) {
				rows.push_back( "\t\t\tcase " + std::to_string( m.index ) + "u: ok = method_" + tname + "_" +
								std::to_string( m.index ) +
								"<Trace>( world, plan, trace, utility, uint16_t( depth + 1u )" + pcall +
								" ); break;" );
			}
			rows.push_back( "\t\t\tdefault: break;" );
			rows.push_back( "\t\t}" );
			rows.push_back( "\t\tif ( ok ) {" );
			rows.push_back( "\t\t\tplan.chosenMethod[uint16_t( TaskId::" + tname + " )] = m;" );
			if ( task.repairable ) {
				rows.push_back( "\t\t\tplan.recordBranch( uint16_t( TaskId::" + tname +
								" ), m, startStep, uint16_t( plan.size - startStep ), " + ownerDefault +
								", plan.lastBoundZone, " + pargsLit + ", " + std::to_string( parity ) +
								"u, depth );" );
			}
			emitTraceHook( rows, "\t\t\t", "Exit", "Compound", tname, "m", "depth", "plan.size", tname, pargsLit,
						   parity );
			rows.push_back( "\t\t\treturn true;" );
			rows.push_back( "\t\t}" );
			rows.push_back( "\t\tplan.size = startStep;" );
			rows.push_back( "\t\tplan.branchCount = startBranches;" );
			rows.push_back( "\t}" );
		} else if ( dispatch.has_value() ) {
			rows.push_back( "\tif constexpr ( std::is_same_v<Trace, ::engine::ai::htn::NullTrace> ) {" );
			rows.push_back( "\t\tuint32_t dispatchMask = 0u;" );
			rows.push_back( "\t\tworld.forEachKeyed2( uint16_t( Relation::" + dispatch->relationName + " ), " +
							dispatch->key0Cpp + ", [&]( uint32_t keyVal ) noexcept {" );
			rows.push_back( "\t\t\tswitch ( keyVal ) {" );
			for ( const auto& grp : dispatch->switchGroups ) {
				std::string maskExpr;
				for ( size_t i = 0u; i < grp.methodIndices.size(); ++i ) {
					if ( i > 0u )
						maskExpr += " | ";
					maskExpr += "( 1u << " + std::to_string( grp.methodIndices[i] ) + "u )";
				}
				rows.push_back( "\t\t\t\tcase " + grp.valueCpp + ": dispatchMask |= " + maskExpr + "; break;" );
			}
			rows.push_back( "\t\t\t\tdefault: break;" );
			rows.push_back( "\t\t\t}" );
			rows.push_back( "\t\t} );" );
			rows.push_back( "\t\tfor ( uint32_t dm = dispatchMask; dm != 0u; dm &= dm - 1u ) {" );
			rows.push_back( "\t\t\tconst uint32_t m = static_cast<uint32_t>( std::countr_zero( dm ) );" );
			rows.push_back( "\t\t\tplan.lastBoundZone = ::engine::ai::htn::kAny;" );
			rows.push_back( "\t\t\tbool ok = false;" );
			rows.push_back( "\t\t\tswitch ( m ) {" );
			for ( const auto& dc : dispatch->cases ) {
				const uint16_t mi = dc.first;
				const std::string targs = skipCapable.contains( mi ) ? "<Trace, true>" : "<Trace>";
				rows.push_back( "\t\t\t\tcase " + std::to_string( mi ) + "u: ok = method_" + tname + "_" +
								std::to_string( mi ) + targs +
								"( world, plan, trace, utility, uint16_t( depth + 1u )" + pcall + " ); break;" );
			}
			rows.push_back( "\t\t\t\tdefault: break;" );
			rows.push_back( "\t\t\t}" );
			rows.push_back( "\t\t\tif ( ok ) {" );
			rows.push_back( "\t\t\t\tplan.chosenMethod[uint16_t( TaskId::" + tname +
							" )] = static_cast<uint16_t>( m );" );
			if ( task.repairable ) {
				rows.push_back( "\t\t\t\tplan.recordBranch( uint16_t( TaskId::" + tname +
								" ), static_cast<uint16_t>( m ), startStep, uint16_t( plan.size - startStep ), " +
								ownerDefault + ", plan.lastBoundZone, " + pargsLit + ", " +
								std::to_string( parity ) + "u, depth );" );
			}
			rows.push_back( "\t\t\t\treturn true;" );
			rows.push_back( "\t\t\t}" );
			rows.push_back( "\t\t\tplan.size = startStep;" );
			rows.push_back( "\t\t\tplan.branchCount = startBranches;" );
			rows.push_back( "\t\t}" );
			for ( size_t mi = dispatch->cases.size(); mi < task.methods.size(); ++mi ) {
				const uint16_t midx = task.methods[mi].index;
				rows.push_back( "\t\tplan.lastBoundZone = ::engine::ai::htn::kAny;" );
				rows.push_back( "\t\tif ( method_" + tname + "_" + std::to_string( midx ) +
								"<Trace>( world, plan, trace, utility, uint16_t( depth + 1u )" + pcall + " ) ) {" );
				rows.push_back( "\t\t\tplan.chosenMethod[uint16_t( TaskId::" + tname +
								" )] = " + std::to_string( midx ) + "u;" );
				if ( task.repairable ) {
					rows.push_back( "\t\t\tplan.recordBranch( uint16_t( TaskId::" + tname + " ), " +
									std::to_string( midx ) + "u, startStep, uint16_t( plan.size - startStep ), " +
									ownerDefault + ", plan.lastBoundZone, " + pargsLit + ", " +
									std::to_string( parity ) + "u, depth );" );
				}
				rows.push_back( "\t\t\treturn true;" );
				rows.push_back( "\t\t}" );
				rows.push_back( "\t\tplan.size = startStep;" );
				rows.push_back( "\t\tplan.branchCount = startBranches;" );
			}
			rows.push_back( "\t} else {" );
			for ( const auto& m : task.methods ) {
				const uint16_t midx = m.index;
				const std::string targs = skipCapable.contains( midx ) ? "<Trace, false>" : "<Trace>";
				rows.push_back( "\t\tplan.lastBoundZone = ::engine::ai::htn::kAny;" );
				rows.push_back( "\t\tif ( method_" + tname + "_" + std::to_string( midx ) + targs +
								"( world, plan, trace, utility, uint16_t( depth + 1u )" + pcall + " ) ) {" );
				rows.push_back( "\t\t\tplan.chosenMethod[uint16_t( TaskId::" + tname +
								" )] = " + std::to_string( midx ) + "u;" );
				if ( task.repairable ) {
					rows.push_back( "\t\t\tplan.recordBranch( uint16_t( TaskId::" + tname + " ), " +
									std::to_string( midx ) + "u, startStep, uint16_t( plan.size - startStep ), " +
									ownerDefault + ", plan.lastBoundZone, " + pargsLit + ", " +
									std::to_string( parity ) + "u, depth );" );
				}
				emitTraceHook( rows, "\t\t\t", "Exit", "Compound", tname, std::to_string( midx ) + "u", "depth",
							   "plan.size", tname, pargsLit, parity );
				rows.push_back( "\t\t\treturn true;" );
				rows.push_back( "\t\t}" );
				rows.push_back( "\t\tplan.size = startStep;" );
				rows.push_back( "\t\tplan.branchCount = startBranches;" );
			}
			rows.push_back( "\t}" );
		} else {
			for ( const auto& m : task.methods ) {
				const uint16_t midx = m.index;
				rows.push_back( "\tplan.lastBoundZone = ::engine::ai::htn::kAny;" );
				rows.push_back( "\tif ( method_" + tname + "_" + std::to_string( midx ) +
								"<Trace>( world, plan, trace, utility, uint16_t( depth + 1u )" + pcall + " ) ) {" );
				rows.push_back( "\t\tplan.chosenMethod[uint16_t( TaskId::" + tname +
								" )] = " + std::to_string( midx ) + "u;" );
				if ( task.repairable ) {
					rows.push_back( "\t\tplan.recordBranch( uint16_t( TaskId::" + tname + " ), " +
									std::to_string( midx ) + "u, startStep, uint16_t( plan.size - startStep ), " +
									ownerDefault + ", plan.lastBoundZone, " + pargsLit + ", " +
									std::to_string( parity ) + "u, depth );" );
				}
				emitTraceHook( rows, "\t\t", "Exit", "Compound", tname, std::to_string( midx ) + "u", "depth",
							   "plan.size", tname, pargsLit, parity );
				rows.push_back( "\t\treturn true;" );
				rows.push_back( "\t}" );
				rows.push_back( "\tplan.size = startStep;" );
				rows.push_back( "\tplan.branchCount = startBranches;" );
			}
		}

		emitTraceHook( rows, "\t", "Fail", "Compound", tname, "0xFFFFu", "depth", "plan.size", tname, pargsLit,
					   parity );
		rows.push_back( "\treturn false;" );
		rows.push_back( "}" );
		rows.push_back( "" );
	}

	void emitRepairEngine( std::vector<std::string>& rows, const HtnDomain& domain ) const {
		bool hasRepairable = false;
		for ( const auto& t : domain.tasks ) {
			if ( t.repairable ) {
				hasRepairable = true;
				break;
			}
		}
		rows.push_back( "// Incremental Subtree Plan Repair: re-grounds ONLY one invalidated branch" );
		rows.push_back( "// on the stack and splices its replacement steps in place without disturbing" );
		rows.push_back( "// unaffected sibling branches or allocating on the heap." );
		rows.push_back( "template <class Trace = ::engine::ai::htn::NullTrace>" );
		rows.push_back( "inline bool repairBranchImpl( const ::engine::ai::htn::WorldState& world, Plan& plan, "
						"size_t branchIdx," );
		rows.push_back( "\t\t\t\t\t\t\t  Trace trace, const UtilityContext* utility = nullptr ) noexcept {" );
		rows.push_back( "\t(void)trace;" );
		if ( !hasRepairable ) {
			rows.push_back( "\t(void)world;" );
			rows.push_back( "\t(void)utility;" );
		}
		rows.push_back( "\tif ( branchIdx >= plan.branchCount || !plan.branches[branchIdx].valid )" );
		rows.push_back( "\t\treturn false;" );
		rows.push_back( "\tconst BranchSpan target = plan.branches[branchIdx];" );
		rows.push_back( "\tif ( target.startStep > plan.size || size_t( target.startStep ) + target.stepCount > "
						"plan.size )" );
		rows.push_back( "\t\treturn false;" );
		if ( config_.emitByrdTraceHooks ) {
			rows.push_back( "\tif constexpr ( !std::is_same_v<Trace, ::engine::ai::htn::NullTrace> ) {" );
			rows.push_back( "\t\tif ( trace.enabled() ) [[unlikely]]" );
			rows.push_back( "\t\t\ttrace.record( ::engine::ai::htn::Port::Call, ::engine::ai::htn::TraceKind::Repair, "
							"target.taskId, target.methodIndex, 0u, plan.size, \"Branch\", target.params, "
							"target.paramArity );" );
			rows.push_back( "\t}" );
		}
		rows.push_back( "\t// Header-only initialization: avoids 2.4 KiB memset of replacement.steps/branches." );
		rows.push_back( "\tPlan replacement;" );
		rows.push_back( "\tbool ok = false;" );
		rows.push_back( "\tswitch ( static_cast<TaskId>( target.taskId ) ) {" );
		for ( const auto& t : domain.tasks ) {
			if ( !t.repairable )
				continue;
			std::string pargs;
			for ( size_t i = 0u; i < t.params.size(); ++i )
				pargs += ", target.params[" + std::to_string( i ) + "u]";
			rows.push_back( "\t\tcase TaskId::" + t.name + ": ok = task_" + t.name +
							"<Trace>( world, replacement, trace, utility, target.depth" + pargs + " ); break;" );
		}
		rows.push_back( "\t\tdefault: ok = false; break;" );
		rows.push_back( "\t}" );
		rows.push_back( "\tif ( !ok ) {" );
		if ( config_.emitByrdTraceHooks ) {
			rows.push_back( "\t\tif constexpr ( !std::is_same_v<Trace, ::engine::ai::htn::NullTrace> ) {" );
			rows.push_back( "\t\t\tif ( trace.enabled() ) [[unlikely]]" );
			rows.push_back( "\t\t\t\ttrace.record( ::engine::ai::htn::Port::Fail, "
							"::engine::ai::htn::TraceKind::Repair, target.taskId, target.methodIndex, 0u, "
							"plan.size, \"Branch\", target.params, target.paramArity );" );
			rows.push_back( "\t\t}" );
		}
		rows.push_back( "\t\treturn false;" );
		rows.push_back( "\t}" );
		rows.push_back( "\tconst size_t newTotal = size_t( plan.size ) - target.stepCount + replacement.size;" );
		rows.push_back( "\tif ( newTotal > kMaxPlanSteps )" );
		rows.push_back( "\t\treturn false;" );
		rows.push_back( "\tconst size_t tailStart = size_t( target.startStep ) + target.stepCount;" );
		rows.push_back( "\tconst size_t tailCount = size_t( plan.size ) - tailStart;" );
		rows.push_back( "\tconst size_t newTailStart = size_t( target.startStep ) + replacement.size;" );
		rows.push_back( "\tif ( newTailStart > tailStart ) {" );
		rows.push_back( "\t\tfor ( size_t k = tailCount; k > 0u; --k )" );
		rows.push_back( "\t\t\tplan.steps[newTailStart + k - 1u] = plan.steps[tailStart + k - 1u];" );
		rows.push_back( "\t} else if ( newTailStart < tailStart ) {" );
		rows.push_back( "\t\tfor ( size_t k = 0u; k < tailCount; ++k )" );
		rows.push_back( "\t\t\tplan.steps[newTailStart + k] = plan.steps[tailStart + k];" );
		rows.push_back( "\t}" );
		rows.push_back( "\tfor ( uint16_t k = 0u; k < replacement.size; ++k )" );
		rows.push_back( "\t\tplan.steps[target.startStep + k] = replacement.steps[k];" );
		rows.push_back( "\tconst int32_t delta = int32_t( replacement.size ) - int32_t( target.stepCount );" );
		rows.push_back( "\tplan.size = static_cast<uint16_t>( newTotal );" );
		rows.push_back( "\tplan.branches[branchIdx].stepCount = replacement.size;" );
		rows.push_back( "\tplan.branches[branchIdx].methodIndex = replacement.chosenMethod[target.taskId];" );
		rows.push_back( "\tplan.branches[branchIdx].zoneId = replacement.lastBoundZone;" );
		rows.push_back( "\tplan.chosenMethod[target.taskId] = replacement.chosenMethod[target.taskId];" );
		rows.push_back( "\tfor ( size_t i = 0u; i < plan.branchCount; ++i ) {" );
		rows.push_back( "\t\tif ( i == branchIdx || !plan.branches[i].valid )" );
		rows.push_back( "\t\t\tcontinue;" );
		rows.push_back( "\t\tconst size_t bStart = plan.branches[i].startStep;" );
		rows.push_back( "\t\tconst size_t bEnd = bStart + plan.branches[i].stepCount;" );
		rows.push_back( "\t\tif ( bStart >= target.startStep && bEnd <= tailStart && plan.branches[i].depth > "
						"target.depth ) {" );
		rows.push_back( "\t\t\t// Descendant branch inside repaired subtree: invalidate obsolete child metadata!" );
		rows.push_back( "\t\t\tplan.branches[i].valid = 0u;" );
		rows.push_back( "\t\t} else if ( bStart >= tailStart ) {" );
		rows.push_back( "\t\t\tplan.branches[i].startStep = static_cast<uint16_t>( int32_t( "
						"plan.branches[i].startStep ) + delta );" );
		rows.push_back( "\t\t} else if ( bStart <= target.startStep && bEnd >= tailStart && "
						"plan.branches[i].depth < target.depth ) {" );
		rows.push_back( "\t\t\tplan.branches[i].stepCount = static_cast<uint16_t>( int32_t( "
						"plan.branches[i].stepCount ) + delta );" );
		rows.push_back( "\t\t}" );
		rows.push_back( "\t}" );
		rows.push_back( "\t// Register any newly generated descendant repairable branches from replacement subtree." );
		rows.push_back( "\tfor ( size_t r = 0u; r < replacement.branchCount; ++r ) {" );
		rows.push_back( "\t\tBranchSpan rb = replacement.branches[r];" );
		rows.push_back( "\t\tif ( !rb.valid || rb.depth <= target.depth )" );
		rows.push_back( "\t\t\tcontinue;" );
		rows.push_back( "\t\trb.startStep = static_cast<uint16_t>( target.startStep + rb.startStep );" );
		rows.push_back( "\t\tbool placed = false;" );
		rows.push_back( "\t\tfor ( size_t i = 0u; i < plan.branchCount; ++i ) {" );
		rows.push_back( "\t\t\tif ( !plan.branches[i].valid ) {" );
		rows.push_back( "\t\t\t\tplan.branches[i] = rb;" );
		rows.push_back( "\t\t\t\tplaced = true;" );
		rows.push_back( "\t\t\t\tbreak;" );
		rows.push_back( "\t\t\t}" );
		rows.push_back( "\t\t}" );
		rows.push_back( "\t\tif ( !placed && plan.branchCount < kMaxBranches )" );
		rows.push_back( "\t\t\tplan.branches[plan.branchCount++] = rb;" );
		rows.push_back( "\t}" );
		rows.push_back( "\t++plan.repairCount;" );
		if ( config_.emitByrdTraceHooks ) {
			rows.push_back( "\tif constexpr ( !std::is_same_v<Trace, ::engine::ai::htn::NullTrace> ) {" );
			rows.push_back( "\t\tif ( trace.enabled() ) [[unlikely]]" );
			rows.push_back( "\t\t\ttrace.record( ::engine::ai::htn::Port::Exit, "
							"::engine::ai::htn::TraceKind::Repair, target.taskId, "
							"plan.branches[branchIdx].methodIndex, 0u, plan.size, \"Branch\", target.params, "
							"target.paramArity );" );
			rows.push_back( "\t}" );
		}
		rows.push_back( "\treturn true;" );
		rows.push_back( "}" );
		rows.push_back( "" );
		rows.push_back( "inline bool repairBranch( const ::engine::ai::htn::WorldState& world, Plan& plan, size_t "
						"branchIdx," );
		rows.push_back( "\t\t\t\t\t\t  ::engine::ai::htn::ByrdTrace* trace = nullptr," );
		rows.push_back( "\t\t\t\t\t\t  const UtilityContext* utility = nullptr ) noexcept {" );
		rows.push_back( "\tif ( trace != nullptr && trace->enabled() ) [[unlikely]]" );
		rows.push_back( "\t\treturn repairBranchImpl<TracePtrAdapter>( world, plan, branchIdx, TracePtrAdapter{ "
						"trace }, utility );" );
		rows.push_back( "\treturn repairBranchImpl<::engine::ai::htn::NullTrace>( world, plan, branchIdx, "
						"::engine::ai::htn::NullTrace{}, utility );" );
		rows.push_back( "}" );
		rows.push_back( "" );
		rows.push_back( "// Repair all recorded branches matching subjectId and/or zoneId (pass kAny as wildcard)." );
		rows.push_back( "// Returns count of branches surgically repaired; sets anyFailed if a branch could not be "
						"repaired." );
		rows.push_back( "template <class Trace = ::engine::ai::htn::NullTrace>" );
		rows.push_back( "inline uint32_t repairMatchingBranchesImpl( const ::engine::ai::htn::WorldState& world, "
						"Plan& plan," );
		rows.push_back( "\t\t\t\t\t\t\t\t\t\t\tuint32_t matchSubject, uint32_t matchZone," );
		rows.push_back( "\t\t\t\t\t\t\t\t\t\t\tbool& anyFailed, Trace trace," );
		rows.push_back( "\t\t\t\t\t\t\t\t\t\t\tconst UtilityContext* utility = nullptr ) noexcept {" );
		rows.push_back( "\tanyFailed = false;" );
		rows.push_back( "\tuint32_t repaired = 0u;" );
		rows.push_back( "\tfor ( size_t i = 0u; i < plan.branchCount; ++i ) {" );
		rows.push_back( "\t\tconst auto& b = plan.branches[i];" );
		rows.push_back( "\t\tif ( !b.valid )" );
		rows.push_back( "\t\t\tcontinue;" );
		rows.push_back( "\t\tconst bool subHit = ( matchSubject == ::engine::ai::htn::kAny || b.subjectId == "
						"matchSubject );" );
		rows.push_back( "\t\tconst bool zoneHit = ( matchZone == ::engine::ai::htn::kAny || b.zoneId == matchZone );" );
		rows.push_back( "\t\tif ( !( subHit && zoneHit ) )" );
		rows.push_back( "\t\t\tcontinue;" );
		rows.push_back( "\t\tif ( repairBranchImpl<Trace>( world, plan, i, trace, utility ) )" );
		rows.push_back( "\t\t\t++repaired;" );
		rows.push_back( "\t\telse" );
		rows.push_back( "\t\t\tanyFailed = true;" );
		rows.push_back( "\t}" );
		rows.push_back( "\treturn repaired;" );
		rows.push_back( "}" );
		rows.push_back( "" );
		rows.push_back( "inline uint32_t repairMatchingBranches( const ::engine::ai::htn::WorldState& world, Plan& "
						"plan," );
		rows.push_back( "\t\t\t\t\t\t\t\t\t\tuint32_t matchSubject, uint32_t matchZone," );
		rows.push_back( "\t\t\t\t\t\t\t\t\t\tbool& anyFailed, ::engine::ai::htn::ByrdTrace* trace = nullptr," );
		rows.push_back( "\t\t\t\t\t\t\t\t\t\tconst UtilityContext* utility = nullptr ) noexcept {" );
		rows.push_back( "\tif ( trace != nullptr && trace->enabled() ) [[unlikely]]" );
		rows.push_back( "\t\treturn repairMatchingBranchesImpl<TracePtrAdapter>( world, plan, matchSubject, "
						"matchZone, anyFailed, TracePtrAdapter{ trace }, utility );" );
		rows.push_back( "\treturn repairMatchingBranchesImpl<::engine::ai::htn::NullTrace>( world, plan, "
						"matchSubject, matchZone, anyFailed, ::engine::ai::htn::NullTrace{}, utility );" );
		rows.push_back( "}" );
		rows.push_back( "" );
	}

public:
	HtnCompiler() = default;
	explicit HtnCompiler( HtnCompilerConfig config ) : config_( std::move( config ) ) {}

	[[nodiscard]] const HtnCompilerConfig& config() const noexcept { return config_; }
	void setConfig( HtnCompilerConfig config ) { config_ = std::move( config ); }

	[[nodiscard]] HtnCompileResult compileJson( std::string_view jsonText,
												const HtnCompileOptions& options = {} ) const {
		HtnCompileResult result{};
		const std::string srcPath = options.sourcePath.empty() ? std::string( "<memory>" ) : options.sourcePath;

		if ( jsonText.size() > static_cast<size_t>( config_.maxSourceBytes ) ) {
			result.diagnostics.push_back( HtnDiagnostic{
				HtnDiagnosticSeverity::Error,
				HtnDiagnosticCode::SourceTooLarge,
				srcPath,
				{},
				0u,
				0u,
				"HTN domain exceeds max_source_bytes (" + std::to_string( jsonText.size() ) + " > " +
					std::to_string( config_.maxSourceBytes ) + ")",
			} );
			return result;
		}

		auto parsed = engine::core::parseConfigJson( jsonText, srcPath );
		if ( !parsed ) {
			const auto& err = parsed.error();
			result.diagnostics.push_back( HtnDiagnostic{
				HtnDiagnosticSeverity::Error,
				HtnDiagnosticCode::JsonParseError,
				err.filePath.empty() ? srcPath : err.filePath,
				err.keyPath,
				err.line,
				err.column,
				err.message,
			} );
			return result;
		}

		const auto& rootVal = parsed.value();
		if ( !rootVal.isObject() ) {
			result.diagnostics.push_back( HtnDiagnostic{
				HtnDiagnosticSeverity::Error,
				HtnDiagnosticCode::TypeMismatch,
				srcPath,
				{},
				rootVal.line(),
				rootVal.column(),
				"expected HTN domain JSON object at root",
			} );
			return result;
		}

		result.domain.canonicalJson = canonicalizeHtnJson( rootVal );
		result.domain.sha256Hex = computeHtnSha256Hex( result.domain.canonicalJson );
		result.sha256Hex = result.domain.sha256Hex;

		CompileState st( config_, srcPath, result.domain, result.diagnostics );
		const auto& root = rootVal.asObject();

		static constexpr std::array<std::string_view, 6u> kDomainReq = {
			"version", "name", "relations", "primitives", "tasks", "entry_points"
		};
		static constexpr std::array<std::string_view, 6u> kDomainOpt = {
			"about", "namespace", "symbols", "max_plan_steps", "max_depth", "max_branches"
		};
		(void)st.checkObjectKeys( root, kDomainReq, kDomainOpt, {}, rootVal.line(), rootVal.column() );

		// version
		if ( const auto* verVal = root.find( "version" ); verVal != nullptr ) {
			if ( !verVal->isInt() ) {
				st.addError( HtnDiagnosticCode::TypeMismatch, "version", verVal->line(), verVal->column(),
							 "domain 'version' must be integer 1" );
			} else if ( verVal->asInt() != static_cast<int64_t>( kHtnDomainSchemaVersion ) ) {
				st.addError( HtnDiagnosticCode::SchemaVersionMismatch, "version", verVal->line(),
							 verVal->column(),
							 "unsupported HTN schema version " + std::to_string( verVal->asInt() ) );
			} else {
				result.domain.schemaVersion = static_cast<uint32_t>( verVal->asInt() );
			}
		}

		// name
		if ( const auto* nameVal = root.find( "name" ); nameVal != nullptr ) {
			if ( !nameVal->isString() ) {
				st.addError( HtnDiagnosticCode::TypeMismatch, "name", nameVal->line(), nameVal->column(),
							 "domain 'name' must be a string" );
			} else if ( st.validateIdent( nameVal->asString(), "name", nameVal->line(), nameVal->column(),
										  "domain" ) ) {
				if ( !isAsciiUpper( nameVal->asString()[0] ) ) {
					st.addError( HtnDiagnosticCode::InvalidIdentifier, "name", nameVal->line(),
								 nameVal->column(), "domain name must start with a capital letter" );
				} else {
					result.domain.name = nameVal->asString();
				}
			}
		}

		// about
		if ( const auto* aboutVal = root.find( "about" ); aboutVal != nullptr ) {
			if ( !aboutVal->isString() ) {
				st.addError( HtnDiagnosticCode::TypeMismatch, "about", aboutVal->line(), aboutVal->column(),
							 "domain 'about' must be a string" );
			} else {
				result.domain.about = aboutVal->asString();
			}
		}

		// namespace
		std::string ns = config_.defaultNamespace;
		uint32_t nsLine = 0u;
		uint32_t nsCol = 0u;
		if ( options.namespaceOverride.has_value() ) {
			ns = *options.namespaceOverride;
		} else if ( const auto* nsVal = root.find( "namespace" ); nsVal != nullptr ) {
			if ( !nsVal->isString() ) {
				st.addError( HtnDiagnosticCode::TypeMismatch, "namespace", nsVal->line(), nsVal->column(),
							 "domain 'namespace' must be a string" );
			} else {
				ns = nsVal->asString();
				nsLine = nsVal->line();
				nsCol = nsVal->column();
			}
		}
		if ( !isValidCppNamespace( ns ) ) {
			st.addError( HtnDiagnosticCode::InvalidNamespace, "namespace", nsLine, nsCol,
						 "invalid C++ namespace '" + ns + "'" );
		} else {
			result.domain.cppNamespace = std::move( ns );
		}

		// Bounds: max_plan_steps, max_depth, max_branches
		auto readBound = [&]( std::string_view key, uint32_t defaultVal, uint32_t minVal, uint32_t maxVal,
							  uint32_t& out ) {
			out = defaultVal;
			const auto* bv = root.find( key );
			if ( bv == nullptr )
				return;
			if ( !bv->isInt() ) {
				st.addError( HtnDiagnosticCode::TypeMismatch, key, bv->line(), bv->column(),
							 "'" + std::string( key ) + "' must be an integer" );
				return;
			}
			const int64_t raw = bv->asInt();
			if ( raw < static_cast<int64_t>( minVal ) || raw > static_cast<int64_t>( maxVal ) ) {
				st.addError( HtnDiagnosticCode::RangeViolation, key, bv->line(), bv->column(),
							 "'" + std::string( key ) + "' value " + std::to_string( raw ) +
								 " out of allowed range [" + std::to_string( minVal ) + ", " +
								 std::to_string( maxVal ) + "]" );
				return;
			}
			out = static_cast<uint32_t>( raw );
		};
		readBound( "max_plan_steps", config_.defaultMaxPlanSteps, config_.minPlanSteps,
				   config_.maxPlanStepsLimit, result.domain.maxPlanSteps );
		readBound( "max_depth", config_.defaultMaxDepth, config_.minDepth, config_.maxDepthLimit,
				   result.domain.maxDepth );
		readBound( "max_branches", config_.defaultMaxBranches, config_.minBranches, config_.maxBranchesLimit,
				   result.domain.maxBranches );

		// Symbols
		if ( const auto* symsVal = root.find( "symbols" ); symsVal != nullptr ) {
			if ( !symsVal->isObject() ) {
				st.addError( HtnDiagnosticCode::TypeMismatch, "symbols", symsVal->line(), symsVal->column(),
							 "'symbols' must be an object" );
			} else {
				const auto& symObj = symsVal->asObject();
				result.domain.symbols.reserve( symObj.size() );
				for ( size_t i = 0u; i < symObj.size(); ++i ) {
					const auto& m = symObj.memberAt( i );
					const std::string sp = detail::joinPath( "symbols", m.key );
					if ( !st.validateIdent( m.key, sp, m.keyLine, m.keyColumn, "symbol" ) )
						continue;
					if ( st.symbolMap.contains( m.key ) ) {
						st.addError( HtnDiagnosticCode::DuplicateSymbol, sp, m.keyLine, m.keyColumn,
									 "duplicate symbol '" + m.key + "'" );
						continue;
					}
					if ( !m.value.isInt() ) {
						st.addError( HtnDiagnosticCode::TypeMismatch, sp, m.value.line(), m.value.column(),
									 "symbol '" + m.key + "' value must be an integer" );
						continue;
					}
					const int64_t sv = m.value.asInt();
					if ( sv < 0 || sv > 0xFFFFFFFFll ) {
						st.addError( HtnDiagnosticCode::RangeViolation, sp, m.value.line(), m.value.column(),
									 "symbol '" + m.key + "' value out of uint32 range" );
						continue;
					}
					const uint32_t uval = static_cast<uint32_t>( sv );
					st.symbolMap.emplace( m.key, uval );
					result.domain.symbols.push_back(
						HtnSymbol{ m.key, uval, HtnSourceLoc{ m.keyLine, m.keyColumn } } );
				}
			}
		}

		// Relations (HtnStateVar)
		if ( const auto* relsVal = root.find( "relations" ); relsVal != nullptr ) {
			if ( !relsVal->isArray() ) {
				st.addError( HtnDiagnosticCode::TypeMismatch, "relations", relsVal->line(), relsVal->column(),
							 "'relations' must be an array" );
			} else {
				const auto& relsArr = relsVal->asArray();
				result.domain.stateVars.reserve( relsArr.size() );
				for ( size_t idx = 0u; idx < relsArr.size(); ++idx ) {
					const std::string rp = detail::joinIndex( "relations", idx );
					const auto& rv = relsArr[idx];
					if ( !rv.isObject() ) {
						st.addError( HtnDiagnosticCode::TypeMismatch, rp, rv.line(), rv.column(),
									 "relation definition must be an object" );
						continue;
					}
					const auto& rObj = rv.asObject();
					static constexpr std::array<std::string_view, 2u> kRReq = { "name", "fields" };
					static constexpr std::array<std::string_view, 1u> kROpt = { "note" };
					if ( !st.checkObjectKeys( rObj, kRReq, kROpt, rp, rv.line(), rv.column() ) )
						continue;

					const auto* rnVal = rObj.find( "name" );
					if ( !rnVal || !rnVal->isString() ) {
						st.addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( rp, "name" ),
									 rnVal ? rnVal->line() : rv.line(), rnVal ? rnVal->column() : rv.column(),
									 "relation 'name' must be a string" );
						continue;
					}
					if ( !st.validateIdent( rnVal->asString(), detail::joinPath( rp, "name" ), rnVal->line(),
											rnVal->column(), "relation" ) ) {
						continue;
					}
					if ( st.relationMap.contains( rnVal->asString() ) ) {
						st.addError( HtnDiagnosticCode::DuplicateRelation, detail::joinPath( rp, "name" ),
									 rnVal->line(), rnVal->column(),
									 "duplicate relation '" + rnVal->asString() + "'" );
						continue;
					}

					const auto* fieldsVal = rObj.find( "fields" );
					if ( !fieldsVal || !fieldsVal->isArray() ) {
						st.addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( rp, "fields" ),
									 fieldsVal ? fieldsVal->line() : rv.line(),
									 fieldsVal ? fieldsVal->column() : rv.column(),
									 "relation 'fields' must be an array" );
						continue;
					}
					const auto& fieldsArr = fieldsVal->asArray();
					if ( fieldsArr.empty() || fieldsArr.size() > static_cast<size_t>( config_.maxTupleArity ) ) {
						st.addError( HtnDiagnosticCode::ArityMismatch, detail::joinPath( rp, "fields" ),
									 fieldsVal->line(), fieldsVal->column(),
									 "relation '" + rnVal->asString() + "' needs 1.." +
										 std::to_string( config_.maxTupleArity ) + " fields" );
						continue;
					}

					HtnStateVar sv{};
					sv.id = static_cast<uint16_t>( result.domain.stateVars.size() );
					sv.arity = static_cast<uint8_t>( fieldsArr.size() );
					sv.kind = HtnStateVarKind::Relation;
					sv.name = rnVal->asString();
					sv.loc = HtnSourceLoc{ rv.line(), rv.column() };
					sv.fields.reserve( fieldsArr.size() );

					std::unordered_set<std::string> seenFields;
					const std::string fp = detail::joinPath( rp, "fields" );
					bool fieldsOk = true;
					for ( size_t fi = 0u; fi < fieldsArr.size(); ++fi ) {
						const auto& fv = fieldsArr[fi];
						const std::string fep = detail::joinIndex( fp, fi );
						if ( !fv.isString() ) {
							st.addError( HtnDiagnosticCode::TypeMismatch, fep, fv.line(), fv.column(),
										 "relation field must be a string" );
							fieldsOk = false;
							continue;
						}
						if ( !st.validateIdent( fv.asString(), fep, fv.line(), fv.column(), "relation field" ) ) {
							fieldsOk = false;
							continue;
						}
						if ( !seenFields.insert( fv.asString() ).second ) {
							st.addError( HtnDiagnosticCode::DuplicateField, fep, fv.line(), fv.column(),
										 "duplicate field '" + fv.asString() + "' in relation '" + sv.name + "'" );
							fieldsOk = false;
							continue;
						}
						sv.fields.push_back( fv.asString() );
					}

					if ( const auto* noteVal = rObj.find( "note" ); noteVal != nullptr ) {
						if ( !noteVal->isString() ) {
							st.addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( rp, "note" ),
										 noteVal->line(), noteVal->column(), "relation 'note' must be a string" );
							fieldsOk = false;
						} else {
							sv.note = noteVal->asString();
						}
					}

					if ( fieldsOk ) {
						st.relationMap.emplace( sv.name, result.domain.stateVars.size() );
						result.domain.stateVars.push_back( std::move( sv ) );
					}
				}
			}
		}

		// Primitives
		if ( const auto* primsVal = root.find( "primitives" ); primsVal != nullptr ) {
			if ( !primsVal->isArray() ) {
				st.addError( HtnDiagnosticCode::TypeMismatch, "primitives", primsVal->line(), primsVal->column(),
							 "'primitives' must be an array" );
			} else {
				const auto& primsArr = primsVal->asArray();
				result.domain.primitives.reserve( primsArr.size() );
				for ( size_t idx = 0u; idx < primsArr.size(); ++idx ) {
					const std::string pp = detail::joinIndex( "primitives", idx );
					const auto& pv = primsArr[idx];
					if ( !pv.isObject() ) {
						st.addError( HtnDiagnosticCode::TypeMismatch, pp, pv.line(), pv.column(),
									 "primitive task must be an object" );
						continue;
					}
					const auto& pObj = pv.asObject();
					static constexpr std::array<std::string_view, 2u> kPReq = { "name", "params" };
					static constexpr std::array<std::string_view, 3u> kPOpt = { "graph", "message", "note" };
					if ( !st.checkObjectKeys( pObj, kPReq, kPOpt, pp, pv.line(), pv.column() ) )
						continue;

					const auto* pnVal = pObj.find( "name" );
					if ( !pnVal || !pnVal->isString() ) {
						st.addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( pp, "name" ),
									 pnVal ? pnVal->line() : pv.line(), pnVal ? pnVal->column() : pv.column(),
									 "primitive 'name' must be a string" );
						continue;
					}
					if ( !st.validateIdent( pnVal->asString(), detail::joinPath( pp, "name" ), pnVal->line(),
											pnVal->column(), "primitive" ) ) {
						continue;
					}
					if ( st.primitiveMap.contains( pnVal->asString() ) ) {
						st.addError( HtnDiagnosticCode::DuplicatePrimitive, detail::joinPath( pp, "name" ),
									 pnVal->line(), pnVal->column(),
									 "duplicate primitive '" + pnVal->asString() + "'" );
						continue;
					}

					const auto* paramsVal = pObj.find( "params" );
					if ( !paramsVal || !paramsVal->isArray() ) {
						st.addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( pp, "params" ),
									 paramsVal ? paramsVal->line() : pv.line(),
									 paramsVal ? paramsVal->column() : pv.column(),
									 "primitive 'params' must be an array" );
						continue;
					}
					const auto& paramsArr = paramsVal->asArray();
					if ( paramsArr.size() > static_cast<size_t>( config_.maxTupleArity ) ) {
						st.addError( HtnDiagnosticCode::ArityMismatch, detail::joinPath( pp, "params" ),
									 paramsVal->line(), paramsVal->column(),
									 "primitive '" + pnVal->asString() + "' supports 0.." +
										 std::to_string( config_.maxTupleArity ) + " params" );
						continue;
					}

					HtnPrimitiveTask prim{};
					prim.id = static_cast<uint16_t>( result.domain.primitives.size() + 1u );
					prim.name = pnVal->asString();
					prim.loc = HtnSourceLoc{ pv.line(), pv.column() };
					prim.params.reserve( paramsArr.size() );

					std::unordered_set<std::string> seenP;
					const std::string parPath = detail::joinPath( pp, "params" );
					bool pOk = true;
					for ( size_t pi = 0u; pi < paramsArr.size(); ++pi ) {
						const auto& item = paramsArr[pi];
						const std::string pep = detail::joinIndex( parPath, pi );
						if ( !item.isString() ) {
							st.addError( HtnDiagnosticCode::TypeMismatch, pep, item.line(), item.column(),
										 "primitive param must be a string" );
							pOk = false;
							continue;
						}
						if ( !st.validateIdent( item.asString(), pep, item.line(), item.column(),
												"primitive parameter" ) ) {
							pOk = false;
							continue;
						}
						if ( !seenP.insert( item.asString() ).second ) {
							st.addError( HtnDiagnosticCode::DuplicateParameter, pep, item.line(), item.column(),
										 "duplicate param '" + item.asString() + "' in primitive '" + prim.name +
											 "'" );
							pOk = false;
							continue;
						}
						prim.params.push_back( item.asString() );
					}

					auto readOptStr = [&]( std::string_view key, std::string& dst ) {
						if ( const auto* v = pObj.find( key ); v != nullptr ) {
							if ( !v->isString() ) {
								st.addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( pp, key ),
											 v->line(), v->column(),
											 "primitive '" + std::string( key ) + "' must be a string" );
								pOk = false;
							} else {
								dst = v->asString();
							}
						}
					};
					readOptStr( "graph", prim.graph );
					readOptStr( "message", prim.message );
					readOptStr( "note", prim.note );

					if ( pOk ) {
						st.primitiveMap.emplace( prim.name, result.domain.primitives.size() );
						result.domain.primitives.push_back( std::move( prim ) );
					}
				}
			}
		}

		// Compound Tasks Pass 1: signatures & declarations
		struct PendingTaskMethods {
			size_t taskIndex = 0u;
			const engine::core::ConfigArray* methodsArr = nullptr;
			std::string taskPath{};
		};
		std::vector<PendingTaskMethods> pendingMethods;

		if ( const auto* tasksVal = root.find( "tasks" ); tasksVal != nullptr ) {
			if ( !tasksVal->isArray() ) {
				st.addError( HtnDiagnosticCode::TypeMismatch, "tasks", tasksVal->line(), tasksVal->column(),
							 "'tasks' must be an array" );
			} else {
				const auto& tasksArr = tasksVal->asArray();
				result.domain.tasks.reserve( tasksArr.size() );
				for ( size_t idx = 0u; idx < tasksArr.size(); ++idx ) {
					const std::string tp = detail::joinIndex( "tasks", idx );
					const auto& tv = tasksArr[idx];
					if ( !tv.isObject() ) {
						st.addError( HtnDiagnosticCode::TypeMismatch, tp, tv.line(), tv.column(),
									 "compound task must be an object" );
						continue;
					}
					const auto& tObj = tv.asObject();
					static constexpr std::array<std::string_view, 3u> kTReq = { "name", "params", "methods" };
					static constexpr std::array<std::string_view, 4u> kTOpt = {
						"utility_ordered", "repairable", "subject_param", "note"
					};
					if ( !st.checkObjectKeys( tObj, kTReq, kTOpt, tp, tv.line(), tv.column() ) )
						continue;

					const auto* tnVal = tObj.find( "name" );
					if ( !tnVal || !tnVal->isString() ) {
						st.addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( tp, "name" ),
									 tnVal ? tnVal->line() : tv.line(), tnVal ? tnVal->column() : tv.column(),
									 "task 'name' must be a string" );
						continue;
					}
					if ( !st.validateIdent( tnVal->asString(), detail::joinPath( tp, "name" ), tnVal->line(),
											tnVal->column(), "task" ) ) {
						continue;
					}
					if ( st.taskMap.contains( tnVal->asString() ) || st.primitiveMap.contains( tnVal->asString() ) ) {
						st.addError( HtnDiagnosticCode::DuplicateTask, detail::joinPath( tp, "name" ),
									 tnVal->line(), tnVal->column(),
									 "duplicate or colliding task name '" + tnVal->asString() + "'" );
						continue;
					}

					const auto* paramsVal = tObj.find( "params" );
					if ( !paramsVal || !paramsVal->isArray() ) {
						st.addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( tp, "params" ),
									 paramsVal ? paramsVal->line() : tv.line(),
									 paramsVal ? paramsVal->column() : tv.column(),
									 "task 'params' must be an array" );
						continue;
					}
					const auto& paramsArr = paramsVal->asArray();
					if ( paramsArr.size() > static_cast<size_t>( config_.maxTupleArity ) ) {
						st.addError( HtnDiagnosticCode::ArityMismatch, detail::joinPath( tp, "params" ),
									 paramsVal->line(), paramsVal->column(),
									 "task '" + tnVal->asString() + "' supports 0.." +
										 std::to_string( config_.maxTupleArity ) + " params" );
						continue;
					}

					const auto* methodsVal = tObj.find( "methods" );
					if ( !methodsVal || !methodsVal->isArray() ) {
						st.addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( tp, "methods" ),
									 methodsVal ? methodsVal->line() : tv.line(),
									 methodsVal ? methodsVal->column() : tv.column(),
									 "task 'methods' must be an array" );
						continue;
					}
					const auto& methodsArr = methodsVal->asArray();
					if ( methodsArr.empty() || methodsArr.size() > static_cast<size_t>( config_.maxMethodsPerTask ) ) {
						st.addError( HtnDiagnosticCode::RangeViolation, detail::joinPath( tp, "methods" ),
									 methodsVal->line(), methodsVal->column(),
									 "task '" + tnVal->asString() + "' needs 1.." +
										 std::to_string( config_.maxMethodsPerTask ) + " methods" );
						continue;
					}

					HtnCompoundTask task{};
					task.id = static_cast<uint16_t>( result.domain.tasks.size() );
					task.name = tnVal->asString();
					task.loc = HtnSourceLoc{ tv.line(), tv.column() };
					task.params.reserve( paramsArr.size() );

					std::unordered_map<std::string, int32_t> paramIndexMap;
					const std::string parPath = detail::joinPath( tp, "params" );
					bool tOk = true;
					for ( size_t pi = 0u; pi < paramsArr.size(); ++pi ) {
						const auto& item = paramsArr[pi];
						const std::string pep = detail::joinIndex( parPath, pi );
						if ( !item.isString() ) {
							st.addError( HtnDiagnosticCode::TypeMismatch, pep, item.line(), item.column(),
										 "task param must be a string" );
							tOk = false;
							continue;
						}
						if ( !st.validateIdent( item.asString(), pep, item.line(), item.column(),
												"task parameter" ) ) {
							tOk = false;
							continue;
						}
						if ( !paramIndexMap.emplace( item.asString(), static_cast<int32_t>( pi ) ).second ) {
							st.addError( HtnDiagnosticCode::DuplicateParameter, pep, item.line(), item.column(),
										 "duplicate param '" + item.asString() + "' in task '" + task.name + "'" );
							tOk = false;
							continue;
						}
						task.params.push_back( item.asString() );
					}

					if ( const auto* uo = tObj.find( "utility_ordered" ); uo != nullptr ) {
						if ( !uo->isBool() ) {
							st.addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( tp, "utility_ordered" ),
										 uo->line(), uo->column(), "'utility_ordered' must be a boolean" );
							tOk = false;
						} else {
							task.utilityOrdered = uo->asBool();
						}
					}
					if ( const auto* rep = tObj.find( "repairable" ); rep != nullptr ) {
						if ( !rep->isBool() ) {
							st.addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( tp, "repairable" ),
										 rep->line(), rep->column(), "'repairable' must be a boolean" );
							tOk = false;
						} else {
							task.repairable = rep->asBool();
						}
					}
					if ( const auto* spv = tObj.find( "subject_param" ); spv != nullptr && !spv->isNull() ) {
						const std::string spp = detail::joinPath( tp, "subject_param" );
						if ( !spv->isString() ) {
							st.addError( HtnDiagnosticCode::TypeMismatch, spp, spv->line(), spv->column(),
										 "'subject_param' must be a string" );
							tOk = false;
						} else {
							const auto pIt = paramIndexMap.find( spv->asString() );
							if ( pIt == paramIndexMap.end() ) {
								st.addError( HtnDiagnosticCode::InvalidSubjectParam, spp, spv->line(),
											 spv->column(),
											 "subject_param '" + spv->asString() + "' not in task '" + task.name +
												 "' params" );
								tOk = false;
							} else {
								task.subjectParam = spv->asString();
								task.subjectParamIndex = pIt->second;
							}
						}
					}
					if ( const auto* nv = tObj.find( "note" ); nv != nullptr ) {
						if ( !nv->isString() ) {
							st.addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( tp, "note" ),
										 nv->line(), nv->column(), "task 'note' must be a string" );
							tOk = false;
						} else {
							task.note = nv->asString();
						}
					}

					if ( tOk ) {
						const size_t tIdx = result.domain.tasks.size();
						st.taskMap.emplace( task.name, tIdx );
						result.domain.tasks.push_back( std::move( task ) );
						pendingMethods.push_back( PendingTaskMethods{ tIdx, &methodsArr, tp } );
					}
				}
			}
		}

		// Entry Points
		if ( const auto* epsVal = root.find( "entry_points" ); epsVal != nullptr ) {
			if ( !epsVal->isArray() ) {
				st.addError( HtnDiagnosticCode::TypeMismatch, "entry_points", epsVal->line(), epsVal->column(),
							 "'entry_points' must be an array" );
			} else {
				const auto& epsArr = epsVal->asArray();
				std::unordered_set<std::string> seenEpNames;
				result.domain.entryPoints.reserve( epsArr.size() );
				for ( size_t idx = 0u; idx < epsArr.size(); ++idx ) {
					const std::string epp = detail::joinIndex( "entry_points", idx );
					const auto& ev = epsArr[idx];
					if ( !ev.isObject() ) {
						st.addError( HtnDiagnosticCode::TypeMismatch, epp, ev.line(), ev.column(),
									 "entry_point must be an object" );
						continue;
					}
					const auto& eObj = ev.asObject();
					static constexpr std::array<std::string_view, 3u> kEReq = { "name", "task", "tier" };
					static constexpr std::array<std::string_view, 1u> kEOpt = { "note" };
					if ( !st.checkObjectKeys( eObj, kEReq, kEOpt, epp, ev.line(), ev.column() ) )
						continue;

					const auto* enVal = eObj.find( "name" );
					if ( !enVal || !enVal->isString() ) {
						st.addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( epp, "name" ),
									 enVal ? enVal->line() : ev.line(), enVal ? enVal->column() : ev.column(),
									 "entry_point 'name' must be a string" );
						continue;
					}
					if ( !st.validateIdent( enVal->asString(), detail::joinPath( epp, "name" ), enVal->line(),
											enVal->column(), "entry_point" ) ) {
						continue;
					}
					if ( !seenEpNames.insert( enVal->asString() ).second ) {
						st.addError( HtnDiagnosticCode::DuplicateEntryPoint, detail::joinPath( epp, "name" ),
									 enVal->line(), enVal->column(),
									 "duplicate entry_point '" + enVal->asString() + "'" );
						continue;
					}

					const auto* etVal = eObj.find( "task" );
					if ( !etVal || !etVal->isString() ) {
						st.addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( epp, "task" ),
									 etVal ? etVal->line() : ev.line(), etVal ? etVal->column() : ev.column(),
									 "entry_point 'task' must be a string" );
						continue;
					}
					const auto tIt = st.taskMap.find( etVal->asString() );
					if ( tIt == st.taskMap.end() ) {
						st.addError( HtnDiagnosticCode::UndefinedTask, detail::joinPath( epp, "task" ),
									 etVal->line(), etVal->column(),
									 "entry_point '" + enVal->asString() + "' references unknown task '" +
										 etVal->asString() + "'" );
						continue;
					}

					const auto* tierVal = eObj.find( "tier" );
					if ( !tierVal || !tierVal->isInt() ) {
						st.addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( epp, "tier" ),
									 tierVal ? tierVal->line() : ev.line(),
									 tierVal ? tierVal->column() : ev.column(),
									 "entry_point 'tier' must be integer 1 or 2" );
						continue;
					}
					if ( tierVal->asInt() != 1 && tierVal->asInt() != 2 ) {
						st.addError( HtnDiagnosticCode::RangeViolation, detail::joinPath( epp, "tier" ),
									 tierVal->line(), tierVal->column(),
									 "entry_point '" + enVal->asString() + "' tier must be 1 or 2" );
						continue;
					}

					HtnEntryPoint ep{};
					ep.name = enVal->asString();
					ep.taskName = etVal->asString();
					ep.taskId = result.domain.tasks[tIt->second].id;
					ep.tier = static_cast<uint8_t>( tierVal->asInt() );
					ep.loc = HtnSourceLoc{ ev.line(), ev.column() };
					if ( const auto* nv = eObj.find( "note" ); nv != nullptr ) {
						if ( !nv->isString() ) {
							st.addError( HtnDiagnosticCode::TypeMismatch, detail::joinPath( epp, "note" ),
										 nv->line(), nv->column(), "entry_point 'note' must be a string" );
							continue;
						}
						ep.note = nv->asString();
					}
					result.domain.entryPoints.push_back( std::move( ep ) );
				}
			}
		}

		// Compound Tasks Pass 2: normalize & validate all methods
		for ( const auto& pm : pendingMethods ) {
			(void)st.validateTaskMethods( result.domain.tasks[pm.taskIndex], *pm.methodsArr, pm.taskPath );
		}

		// Pass 3: Compound task call-graph recursive cycle validation
		st.validateCycles();

		if ( result.hasErrors() ) {
			result.ok = false;
			return result;
		}

		if ( options.emitCpp )
			result.generatedCpp = emitCpp( result.domain, options );
		result.ok = true;
		return result;
	}

	[[nodiscard]] HtnCompileResult compileFile( const std::filesystem::path& filePath,
												const HtnCompileOptions& options = {} ) const {
		HtnCompileResult result{};
		const std::string pathStr = filePath.string();
		std::error_code ec;
		if ( !std::filesystem::exists( filePath, ec ) || !std::filesystem::is_regular_file( filePath, ec ) ) {
			result.diagnostics.push_back( HtnDiagnostic{
				HtnDiagnosticSeverity::Error,
				HtnDiagnosticCode::IoError,
				pathStr,
				{},
				0u,
				0u,
				"HTN domain file does not exist or is not a regular file",
			} );
			return result;
		}
		std::ifstream in( filePath, std::ios::binary );
		if ( !in ) {
			result.diagnostics.push_back( HtnDiagnostic{
				HtnDiagnosticSeverity::Error,
				HtnDiagnosticCode::IoError,
				pathStr,
				{},
				0u,
				0u,
				"failed to open HTN domain file for reading",
			} );
			return result;
		}
		std::ostringstream ss;
		ss << in.rdbuf();
		if ( in.bad() ) {
			result.diagnostics.push_back( HtnDiagnostic{
				HtnDiagnosticSeverity::Error,
				HtnDiagnosticCode::IoError,
				pathStr,
				{},
				0u,
				0u,
				"I/O error while reading HTN domain file",
			} );
			return result;
		}
		HtnCompileOptions fileOpts = options;
		if ( fileOpts.sourcePath.empty() || fileOpts.sourcePath == "<memory>" )
			fileOpts.sourcePath = pathStr;
		return compileJson( ss.str(), fileOpts );
	}

	[[nodiscard]] std::string emitCpp( const HtnDomain& domain, const HtnCompileOptions& options = {} ) const {
		std::vector<std::string> rows;
		rows.reserve( 256u );

		if ( config_.emitProvenanceHeader ) {
			const std::string tag =
				options.generatorTag.empty() ? std::string( "AI/HTN/HtnCompiler" ) : options.generatorTag;
			rows.push_back( "// Generated by " + tag + " from " + domain.name + ".htn.json  " +
							domain.sha256Hex );
		}
		rows.push_back( "#pragma once" );
		rows.push_back( "#include \"Engine/AI/HTN/Trace.hpp\"" );
		rows.push_back( "#include \"Engine/AI/HTN/WorldState.hpp\"" );
		rows.push_back( "" );
		rows.push_back( "#include <array>" );
		rows.push_back( "#include <bit>" );
		rows.push_back( "#include <cstddef>" );
		rows.push_back( "#include <cstdint>" );
		rows.push_back( "#include <type_traits>" );
		rows.push_back( "" );
		rows.push_back( "namespace " + domain.cppNamespace + "::" + domain.name + " {" );
		rows.push_back( "" );
		rows.push_back( "inline constexpr size_t kMaxPlanSteps = " + std::to_string( domain.maxPlanSteps ) + "u;" );
		rows.push_back( "inline constexpr uint16_t kMaxPlanDepth = " + std::to_string( domain.maxDepth ) + "u;" );
		rows.push_back( "inline constexpr size_t kMaxBranches = " + std::to_string( domain.maxBranches ) + "u;" );
		rows.push_back( "inline constexpr size_t kCompoundTaskCount = " + std::to_string( domain.tasks.size() ) +
						"u;" );
		rows.push_back( "" );

		// Symbol enum
		if ( !domain.symbols.empty() ) {
			rows.push_back( "enum class Symbol : uint32_t {" );
			for ( const auto& sym : domain.symbols )
				rows.push_back( "\t" + sym.name + " = " + std::to_string( sym.value ) + "u," );
			rows.push_back( "};" );
			rows.push_back( "" );
		}

		// Relation enum + typed assert/retract helpers
		rows.push_back( "enum class Relation : uint16_t {" );
		for ( const auto& rel : domain.stateVars )
			rows.push_back( "\t" + rel.name + " = " + std::to_string( rel.id ) + "u," );
		rows.push_back( "\tCount = " + std::to_string( domain.stateVars.size() ) + "u," );
		rows.push_back( "};" );
		rows.push_back( "" );

		for ( const auto& rel : domain.stateVars ) {
			std::string params;
			std::string args;
			for ( size_t i = 0u; i < rel.fields.size(); ++i ) {
				if ( i > 0u ) {
					params += ", ";
					args += ", ";
				}
				params += "uint32_t " + rel.fields[i];
				args += rel.fields[i];
			}
			rows.push_back( "inline bool assert" + rel.name + "( ::engine::ai::htn::WorldState& world, " + params +
							" ) noexcept {" );
			rows.push_back( "\treturn world.assertFact( uint16_t( Relation::" + rel.name + " ), " +
							std::to_string( rel.arity ) + "u, " + args + " );" );
			rows.push_back( "}" );
			rows.push_back( "inline bool retract" + rel.name + "( ::engine::ai::htn::WorldState& world, " + params +
							" ) noexcept {" );
			rows.push_back( "\treturn world.retractFact( uint16_t( Relation::" + rel.name + " ), " +
							std::to_string( rel.arity ) + "u, " + args + " );" );
			rows.push_back( "}" );
		}
		rows.push_back( "" );

		// Primitive Action enum + metadata lookup tables
		rows.push_back( "enum class Action : uint16_t {" );
		rows.push_back( "\tNone = 0u," );
		for ( const auto& p : domain.primitives )
			rows.push_back( "\t" + p.name + " = " + std::to_string( p.id ) + "u," );
		rows.push_back( "\tCount = " + std::to_string( domain.primitives.size() + 1u ) + "u," );
		rows.push_back( "};" );
		rows.push_back( "" );

		rows.push_back( "inline constexpr const char* actionName( Action a ) noexcept {" );
		rows.push_back( "\tswitch ( a ) {" );
		rows.push_back( "\t\tcase Action::None: return \"None\";" );
		for ( const auto& p : domain.primitives )
			rows.push_back( "\t\tcase Action::" + p.name + ": return \"" + p.name + "\";" );
		rows.push_back( "\t\tdefault: return \"Unknown\";" );
		rows.push_back( "\t}" );
		rows.push_back( "}" );

		rows.push_back( "inline constexpr const char* actionGraph( Action a ) noexcept {" );
		rows.push_back( "\tswitch ( a ) {" );
		for ( const auto& p : domain.primitives ) {
			if ( !p.graph.empty() ) {
				rows.push_back( "\t\tcase Action::" + p.name + ": return \"" +
								detail::escapeCppStringLiteral( p.graph ) + "\";" );
			}
		}
		rows.push_back( "\t\tdefault: return \"\";" );
		rows.push_back( "\t}" );
		rows.push_back( "}" );

		rows.push_back( "inline constexpr const char* actionMessage( Action a ) noexcept {" );
		rows.push_back( "\tswitch ( a ) {" );
		for ( const auto& p : domain.primitives ) {
			if ( !p.message.empty() ) {
				rows.push_back( "\t\tcase Action::" + p.name + ": return \"" +
								detail::escapeCppStringLiteral( p.message ) + "\";" );
			}
		}
		rows.push_back( "\t\tdefault: return \"\";" );
		rows.push_back( "\t}" );
		rows.push_back( "}" );
		rows.push_back( "" );

		// Compound TaskId enum
		rows.push_back( "enum class TaskId : uint16_t {" );
		for ( const auto& t : domain.tasks )
			rows.push_back( "\t" + t.name + " = " + std::to_string( t.id ) + "u," );
		rows.push_back( "\tCount = " + std::to_string( domain.tasks.size() ) + "u," );
		rows.push_back( "};" );
		rows.push_back( "" );

		// Runtime structs: UtilityContext, PlanStep, BranchSpan, Plan, TracePtrAdapter
		rows.push_back( "// Runtime context for utility-weighted dynamic method ordering with hysteresis." );
		rows.push_back( "struct UtilityContext {" );
		rows.push_back( "\tfloat threatPressure = 0.0f;" );
		rows.push_back( "\tfloat fatigue = 0.0f;" );
		rows.push_back( "\tfloat spacingCrowding = 0.0f;" );
		rows.push_back( "\tfloat alertLevel = 0.0f;" );
		rows.push_back( "\tuint32_t activeRole = 0u;" );
		rows.push_back( "\tuint16_t previousMethod = 0xFFFFu;" );
		rows.push_back( "};" );
		rows.push_back( "" );

		rows.push_back( "struct PlanStep {" );
		rows.push_back( "\tAction action;" );
		rows.push_back( "\tuint8_t arity;" );
		rows.push_back( "\tuint8_t reserved;" );
		rows.push_back( "\tuint16_t sourceTaskId;" );
		rows.push_back( "\tuint16_t sourceMethod;" );
		rows.push_back( "\tuint32_t ownerEntityId;" );
		rows.push_back( "\tstd::array<uint32_t, 4> args;" );
		rows.push_back( "};" );
		rows.push_back( "" );

		rows.push_back( "// Recorded subtree span enabling surgical incremental plan repair without" );
		rows.push_back( "// discarding unaffected sibling branches." );
		rows.push_back( "struct BranchSpan {" );
		rows.push_back( "\tuint16_t taskId;" );
		rows.push_back( "\tuint16_t methodIndex;" );
		rows.push_back( "\tuint16_t startStep;" );
		rows.push_back( "\tuint16_t stepCount;" );
		rows.push_back( "\tuint32_t subjectId;" );
		rows.push_back( "\tuint32_t zoneId;" );
		rows.push_back( "\tuint8_t paramArity;" );
		rows.push_back( "\tuint8_t valid;" );
		rows.push_back( "\tuint16_t depth;" );
		rows.push_back( "\tstd::array<uint32_t, 4> params;" );
		rows.push_back( "};" );
		rows.push_back( "" );

		rows.push_back( "struct Plan {" );
		rows.push_back( "\tstd::array<PlanStep, kMaxPlanSteps> steps;" );
		rows.push_back( "\tstd::array<BranchSpan, kMaxBranches> branches;" );
		rows.push_back( "\tstd::array<uint16_t, kCompoundTaskCount> chosenMethod;" );
		rows.push_back( "\tuint16_t size = 0u;" );
		rows.push_back( "\tuint16_t branchCount = 0u;" );
		rows.push_back( "\tuint32_t lastBoundZone = ::engine::ai::htn::kAny;" );
		rows.push_back( "\tuint32_t repairCount = 0u;" );
		rows.push_back( "" );
		rows.push_back( "\tPlan() noexcept { chosenMethod.fill( 0xFFFFu ); }" );
		rows.push_back( "\tvoid clear() noexcept {" );
		rows.push_back( "\t\tsize = 0u;" );
		rows.push_back( "\t\tbranchCount = 0u;" );
		rows.push_back( "\t\tlastBoundZone = ::engine::ai::htn::kAny;" );
		rows.push_back( "\t\tchosenMethod.fill( 0xFFFFu );" );
		rows.push_back( "\t}" );
		rows.push_back( "\tbool empty() const noexcept { return size == 0u; }" );
		rows.push_back( "\tbool push( Action action, std::array<uint32_t, 4> args, uint8_t arity, uint16_t taskId," );
		rows.push_back( "\t\t\t   uint16_t methodIdx, uint32_t ownerEntity ) noexcept {" );
		rows.push_back( "\t\tif ( size >= kMaxPlanSteps )" );
		rows.push_back( "\t\t\treturn false;" );
		rows.push_back( "\t\tsteps[size++] = PlanStep{ action, arity, 0u, taskId, methodIdx, ownerEntity, args };" );
		rows.push_back( "\t\treturn true;" );
		rows.push_back( "\t}" );
		rows.push_back( "\tvoid recordBranch( uint16_t taskId, uint16_t methodIdx, uint16_t startStep, uint16_t "
						"count," );
		rows.push_back( "\t\t\t\t\t   uint32_t subjectId, uint32_t zoneId, std::array<uint32_t, 4> params," );
		rows.push_back( "\t\t\t\t\t   uint8_t paramArity, uint16_t depth = 0u ) noexcept {" );
		rows.push_back( "\t\tif ( branchCount >= kMaxBranches )" );
		rows.push_back( "\t\t\treturn;" );
		rows.push_back( "\t\tbranches[branchCount++] = BranchSpan{" );
		rows.push_back( "\t\t\ttaskId, methodIdx, startStep, count, subjectId, zoneId, paramArity, 1u, depth, "
						"params };" );
		rows.push_back( "\t}" );
		rows.push_back( "};" );
		rows.push_back( "" );

		rows.push_back( "// Lightweight adapter forwarding templated trace hooks to a non-null ByrdTrace*." );
		rows.push_back( "struct TracePtrAdapter {" );
		rows.push_back( "\t::engine::ai::htn::ByrdTrace* ptr = nullptr;" );
		rows.push_back( "\tbool enabled() const noexcept { return ptr != nullptr && ptr->enabled(); }" );
		rows.push_back( "\tvoid record( ::engine::ai::htn::Port port, ::engine::ai::htn::TraceKind kind, uint16_t "
						"taskId," );
		rows.push_back( "\t\t\t\t uint16_t methodIndex, uint16_t depth, uint16_t planSize, const char* label," );
		rows.push_back( "\t\t\t\t std::array<uint32_t, 4> args = { 0u, 0u, 0u, 0u }, uint8_t arity = 0u ) const "
						"noexcept {" );
		rows.push_back( "\t\tptr->record( port, kind, taskId, methodIndex, depth, planSize, label, args, arity );" );
		rows.push_back( "\t}" );
		rows.push_back( "};" );
		rows.push_back( "" );

		// Forward declarations of compound tasks
		for ( const auto& t : domain.tasks ) {
			std::string pdecl;
			for ( const auto& p : t.params )
				pdecl += ", uint32_t v_" + p;
			rows.push_back( "template <class Trace = ::engine::ai::htn::NullTrace> inline bool task_" + t.name +
							"( const ::engine::ai::htn::WorldState& world, Plan& plan, Trace trace, "
							"const UtilityContext* utility, uint16_t depth" +
							pdecl + " ) noexcept;" );
		}
		rows.push_back( "" );

		// Emit each compound task's methods + dispatcher
		for ( const auto& t : domain.tasks )
			emitTask( rows, t );

		// Emit incremental subtree plan repair engine
		emitRepairEngine( rows, domain );

		// Emit dual-tier entry points
		for ( const auto& ep : domain.entryPoints ) {
			const auto& t = domain.tasks[ep.taskId];
			std::string pdecl;
			std::string pcall;
			for ( const auto& p : t.params ) {
				pdecl += ", uint32_t " + p;
				pcall += ", " + p;
			}
			rows.push_back( "// Tier " + std::to_string( ep.tier ) + " HTN entry point -> " + t.name );
			rows.push_back( "inline bool plan" + ep.name +
							"( const ::engine::ai::htn::WorldState& world, Plan& outPlan" + pdecl +
							", ::engine::ai::htn::ByrdTrace* trace = nullptr, const UtilityContext* utility = "
							"nullptr ) noexcept {" );
			rows.push_back( "\toutPlan.clear();" );
			rows.push_back( "\tif ( trace != nullptr && trace->enabled() ) [[unlikely]]" );
			rows.push_back( "\t\treturn task_" + t.name +
							"<TracePtrAdapter>( world, outPlan, TracePtrAdapter{ trace }, utility, 0u" + pcall +
							" );" );
			rows.push_back( "\treturn task_" + t.name +
							"<::engine::ai::htn::NullTrace>( world, outPlan, ::engine::ai::htn::NullTrace{}, "
							"utility, 0u" +
							pcall + " );" );
			rows.push_back( "}" );
		}
		rows.push_back( "" );
		rows.push_back( "} // namespace " + domain.cppNamespace + "::" + domain.name );

		std::string out;
		size_t totalBytes = 0u;
		for ( const auto& r : rows )
			totalBytes += r.size() + 1u;
		out.reserve( totalBytes );
		for ( const auto& r : rows ) {
			out.append( r );
			out.push_back( '\n' );
		}
		return out;
	}

	// Atomic header output helper mirroring htn_compile.py's put(path, value, check=False).
	[[nodiscard]] static HtnWriteStatus writeGeneratedHeader( const std::filesystem::path& destPath,
															  std::string_view content, bool checkOnly,
															  std::string* errorOut = nullptr ) {
		std::error_code ec;
		const auto st = std::filesystem::symlink_status( destPath, ec );
		if ( !ec && std::filesystem::is_symlink( st ) ) {
			if ( errorOut )
				*errorOut = "redirected HTN output symlink: " + destPath.string();
			return HtnWriteStatus::Error;
		}
		if ( !ec && std::filesystem::is_regular_file( st ) ) {
			std::ifstream existing( destPath, std::ios::binary );
			if ( existing ) {
				std::ostringstream ss;
				ss << existing.rdbuf();
				if ( ss.str() == content )
					return HtnWriteStatus::Unchanged;
			}
		}
		if ( checkOnly ) {
			if ( errorOut )
				*errorOut = "stale generated HTN header: " + destPath.string();
			return HtnWriteStatus::Stale;
		}
		if ( destPath.has_parent_path() ) {
			std::filesystem::create_directories( destPath.parent_path(), ec );
			if ( ec ) {
				if ( errorOut )
					*errorOut = "failed to create output directory: " + ec.message();
				return HtnWriteStatus::Error;
			}
		}

		static std::atomic<uint64_t> sTmpSeq{ 1u };
		const uint64_t seq = sTmpSeq.fetch_add( 1u, std::memory_order_relaxed );
		const std::string tmpName = destPath.filename().string() + ".tmp." + std::to_string( seq );
		const std::filesystem::path tmpPath =
			destPath.has_parent_path() ? ( destPath.parent_path() / tmpName ) : std::filesystem::path( tmpName );
		{
			std::ofstream out( tmpPath, std::ios::binary | std::ios::trunc );
			if ( !out ) {
				if ( errorOut )
					*errorOut = "failed to open temp HTN output file: " + tmpPath.string();
				return HtnWriteStatus::Error;
			}
			out.write( content.data(), static_cast<std::streamsize>( content.size() ) );
			out.flush();
			if ( !out.good() ) {
				if ( errorOut )
					*errorOut = "failed to write temp HTN output file: " + tmpPath.string();
				std::filesystem::remove( tmpPath, ec );
				return HtnWriteStatus::Error;
			}
		}
		std::filesystem::rename( tmpPath, destPath, ec );
		if ( ec ) {
			std::filesystem::remove( tmpPath, ec );
			if ( errorOut )
				*errorOut = "failed to atomically replace HTN header: " + ec.message();
			return HtnWriteStatus::Error;
		}
		return HtnWriteStatus::Written;
	}
};

// ============================================================================
// In-Memory HTN Domain Evaluator (Instant Studio/MCP Dry-Run & Step-Tracing)
//
// Executes any validated HtnDomain AST directly against const WorldState with
// 100% semantic parity to AOT-generated C++20 code: Prolog-style backtracking,
// stateless future-state let/param threading, utility-weighted dynamic method
// ordering with hysteresis, incremental subtree plan repair, ByrdTrace output,
// and detailed HtnEvalStepRecord step tracing.
// ============================================================================

class HtnDomainEvaluator {
	HtnDomain domain_{};
	uint32_t maxEvalSteps_ = 8192u;

	struct EvalCtx {
		const WorldState& world;
		HtnEvalPlan& plan;
		ByrdTrace* trace = nullptr;
		const HtnEvalUtilityContext* utility = nullptr;
		bool recordStepTrace = false;
		uint32_t maxEvalSteps = 8192u;

		bool consumeBudget() noexcept {
			++plan.executedEvalSteps;
			if ( plan.executedEvalSteps > maxEvalSteps ) {
				plan.hitStepBudget = true;
				return false;
			}
			return true;
		}

		void recordByrd( Port port, TraceKind kind, uint16_t taskId, uint16_t methodIdx, uint16_t depth,
						 uint16_t planSize, const char* label, std::array<uint32_t, 4> args = { 0u, 0u, 0u, 0u },
						 uint8_t arity = 0u ) const noexcept {
			if ( trace != nullptr && trace->enabled() )
				trace->record( port, kind, taskId, methodIdx, depth, planSize, label, args, arity );
		}

		void recordStep( HtnEvalEventKind ev, uint16_t taskId, uint16_t methodIdx, uint16_t depth,
						 uint16_t planSize, std::string_view label,
						 std::array<uint32_t, 4> args = { 0u, 0u, 0u, 0u }, uint8_t arity = 0u,
						 float score = 0.0f ) const {
			if ( !recordStepTrace )
				return;
			plan.stepTrace.push_back( HtnEvalStepRecord{
				static_cast<uint32_t>( plan.stepTrace.size() ),
				ev,
				taskId,
				methodIdx,
				depth,
				planSize,
				std::string( label ),
				args,
				arity,
				score,
			} );
		}
	};

	[[nodiscard]] static uint32_t evalExpr( const HtnExpr& expr, const std::vector<uint32_t>& vars ) noexcept {
		switch ( expr.kind ) {
			case HtnExprKind::LiteralU32:
			case HtnExprKind::SymbolRef:
				return expr.literalValue;
			case HtnExprKind::VarRef:
				return ( expr.varSlot >= 0 && static_cast<size_t>( expr.varSlot ) < vars.size() )
						   ? vars[static_cast<size_t>( expr.varSlot )]
						   : 0u;
			case HtnExprKind::UnaryOp:
				if ( expr.op == HtnExprOp::Not && !expr.args.empty() )
					return evalExpr( expr.args[0], vars ) == 0u ? 1u : 0u;
				return 0u;
			case HtnExprKind::BinaryOp: {
				if ( expr.args.size() < 2u )
					return 0u;
				if ( expr.op == HtnExprOp::And ) {
					if ( evalExpr( expr.args[0], vars ) == 0u )
						return 0u;
					return evalExpr( expr.args[1], vars ) != 0u ? 1u : 0u;
				}
				if ( expr.op == HtnExprOp::Or ) {
					if ( evalExpr( expr.args[0], vars ) != 0u )
						return 1u;
					return evalExpr( expr.args[1], vars ) != 0u ? 1u : 0u;
				}
				const uint32_t a = evalExpr( expr.args[0], vars );
				const uint32_t b = evalExpr( expr.args[1], vars );
				switch ( expr.op ) {
					case HtnExprOp::Eq:
						return a == b ? 1u : 0u;
					case HtnExprOp::Ne:
						return a != b ? 1u : 0u;
					case HtnExprOp::Lt:
						return a < b ? 1u : 0u;
					case HtnExprOp::Le:
						return a <= b ? 1u : 0u;
					case HtnExprOp::Gt:
						return a > b ? 1u : 0u;
					case HtnExprOp::Ge:
						return a >= b ? 1u : 0u;
					case HtnExprOp::Add:
						return static_cast<uint32_t>( a + b );
					case HtnExprOp::SubSat:
						return ( a > b ) ? static_cast<uint32_t>( a - b ) : 0u;
					case HtnExprOp::Mul:
						return static_cast<uint32_t>( a * b );
					case HtnExprOp::Min:
						return a < b ? a : b;
					case HtnExprOp::Max:
						return a > b ? a : b;
					case HtnExprOp::And:
					case HtnExprOp::Or:
					case HtnExprOp::Not:
					case HtnExprOp::None:
						return 0u;
				}
			}
		}
		return 0u;
	}

	[[nodiscard]] static float scoreMethodUtility( const HtnMethod& m,
												   const HtnEvalUtilityContext& utility ) noexcept {
		const auto& u = m.utility;
		float score = u.base;
		if ( u.hysteresis != 0.0f && utility.previousMethod == m.index )
			score += u.hysteresis;
		const float staminaRatio = 1.0f - utility.fatigue;
		for ( const auto& term : u.terms ) {
			switch ( term.feature ) {
				case HtnUtilityFeature::ThreatPressure:
					score += term.weight * utility.threatPressure;
					break;
				case HtnUtilityFeature::Fatigue:
					score += term.weight * utility.fatigue;
					break;
				case HtnUtilityFeature::StaminaRatio:
					score += term.weight * staminaRatio;
					break;
				case HtnUtilityFeature::SpacingCrowding:
					score += term.weight * utility.spacingCrowding;
					break;
				case HtnUtilityFeature::AlertLevel:
					score += term.weight * utility.alertLevel;
					break;
				case HtnUtilityFeature::RoleAffinity:
					score += ( utility.activeRole == term.symbolValue ) ? term.weight : 0.0f;
					break;
			}
		}
		return score;
	}

	[[nodiscard]] bool evalMethodSteps( const HtnCompoundTask& task, const HtnMethod& method, size_t stepIdx,
										EvalCtx& ctx, std::vector<uint32_t>& vars, uint16_t depth,
										const std::array<uint32_t, 4>& taskArgs, uint8_t taskArity,
										uint32_t ownerDefault,
										std::optional<uint16_t> activeChoicePlanSize ) const {
		if ( !ctx.consumeBudget() )
			return false;

		if ( stepIdx >= method.steps.size() ) {
			if ( method.zoneVarSlot >= 0 && static_cast<size_t>( method.zoneVarSlot ) < vars.size() )
				ctx.plan.lastBoundZone = vars[static_cast<size_t>( method.zoneVarSlot )];
			const uint16_t ps = static_cast<uint16_t>( ctx.plan.steps.size() );
			ctx.recordByrd( Port::Exit, TraceKind::Method, task.id, method.index, depth, ps, method.name.c_str(),
							taskArgs, taskArity );
			ctx.recordStep( HtnEvalEventKind::MethodExit, task.id, method.index, depth, ps, method.name, taskArgs,
							taskArity );
			return true;
		}

		const auto& step = method.steps[stepIdx];
		if ( step.kind == HtnStepKind::Condition ) {
			const auto& cond = step.condition;
			if ( cond.kind == HtnConditionKind::Query ) {
				std::array<uint32_t, 4> pat{ kAny, kAny, kAny, kAny };
				for ( const auto& qa : cond.queryArgs ) {
					if ( qa.kind == HtnQueryArgKind::Expr )
						pat[qa.fieldIndex] = evalExpr( qa.expr, vars );
					else
						pat[qa.fieldIndex] = kAny;
				}
				const uint16_t ps = static_cast<uint16_t>( ctx.plan.steps.size() );

				if ( cond.isGround ) {
					const bool hit = ctx.world.containsExact( cond.relationId, cond.arity, pat );
					if ( !hit ) {
						ctx.recordStep( HtnEvalEventKind::QueryMiss, task.id, method.index, depth, ps,
										cond.relationName, pat, cond.arity );
						if ( activeChoicePlanSize.has_value() ) {
							ctx.recordByrd( Port::Redo, TraceKind::Method, task.id, method.index, depth, ps,
											method.name.c_str(), taskArgs, taskArity );
							ctx.recordStep( HtnEvalEventKind::MethodRedo, task.id, method.index, depth, ps,
											method.name, taskArgs, taskArity );
						}
						return false;
					}
					ctx.recordStep( HtnEvalEventKind::QueryMatch, task.id, method.index, depth, ps,
									cond.relationName, pat, cond.arity );
					return evalMethodSteps( task, method, stepIdx + 1u, ctx, vars, depth, taskArgs, taskArity,
											ownerDefault, activeChoicePlanSize );
				}

				if ( cond.isExistsOnly ) {
					const bool hit =
						ctx.world.exists( cond.relationId, cond.arity, pat[0], pat[1], pat[2], pat[3] );
					if ( !hit ) {
						ctx.recordStep( HtnEvalEventKind::QueryMiss, task.id, method.index, depth, ps,
										cond.relationName, pat, cond.arity );
						if ( activeChoicePlanSize.has_value() ) {
							ctx.recordByrd( Port::Redo, TraceKind::Method, task.id, method.index, depth, ps,
											method.name.c_str(), taskArgs, taskArity );
							ctx.recordStep( HtnEvalEventKind::MethodRedo, task.id, method.index, depth, ps,
											method.name, taskArgs, taskArity );
						}
						return false;
					}
					ctx.recordStep( HtnEvalEventKind::QueryMatch, task.id, method.index, depth, ps,
									cond.relationName, pat, cond.arity );
					return evalMethodSteps( task, method, stepIdx + 1u, ctx, vars, depth, taskArgs, taskArity,
											ownerDefault, activeChoicePlanSize );
				}

				// Binding query choice point
				const size_t savedPlanSize = ctx.plan.steps.size();
				const size_t savedBranchCount = ctx.plan.branches.size();
				QueryCursor cur =
					ctx.world.openQuery( cond.relationId, cond.arity, pat[0], pat[1], pat[2], pat[3] );
				std::array<uint32_t, 4> row{};
				while ( true ) {
					ctx.plan.steps.resize( savedPlanSize );
					ctx.plan.branches.resize( savedBranchCount );
					if ( !ctx.world.next( cur, row ) ) {
						const uint16_t curPs = static_cast<uint16_t>( ctx.plan.steps.size() );
						ctx.recordStep( HtnEvalEventKind::QueryMiss, task.id, method.index, depth, curPs,
										cond.relationName, pat, cond.arity );
						if ( activeChoicePlanSize.has_value() ) {
							ctx.recordByrd( Port::Redo, TraceKind::Method, task.id, method.index, depth, curPs,
											method.name.c_str(), taskArgs, taskArity );
							ctx.recordStep( HtnEvalEventKind::MethodRedo, task.id, method.index, depth, curPs,
											method.name, taskArgs, taskArity );
						}
						return false;
					}
					for ( const auto& b : cond.bindings )
						vars[static_cast<size_t>( b.varSlot )] = row[b.fieldIndex];

					bool extraOk = true;
					for ( const auto& eq : cond.extraEq ) {
						if ( row[eq.fieldIndex] != vars[static_cast<size_t>( eq.varSlot )] ) {
							extraOk = false;
							break;
						}
					}
					if ( !extraOk )
						continue;

					ctx.recordStep( HtnEvalEventKind::QueryMatch, task.id, method.index, depth,
									static_cast<uint16_t>( savedPlanSize ), cond.relationName, row, cond.arity );
					if ( evalMethodSteps( task, method, stepIdx + 1u, ctx, vars, depth, taskArgs, taskArity,
										  ownerDefault, static_cast<uint16_t>( savedPlanSize ) ) ) {
						return true;
					}
					if ( ctx.plan.hitStepBudget )
						return false;
				}
			}

			if ( cond.kind == HtnConditionKind::NotExists ) {
				std::array<uint32_t, 4> pat{ kAny, kAny, kAny, kAny };
				for ( const auto& qa : cond.queryArgs ) {
					if ( qa.kind == HtnQueryArgKind::Expr )
						pat[qa.fieldIndex] = evalExpr( qa.expr, vars );
					else
						pat[qa.fieldIndex] = kAny;
				}
				const bool found =
					cond.isGround ? ctx.world.containsExact( cond.relationId, cond.arity, pat )
								  : ctx.world.exists( cond.relationId, cond.arity, pat[0], pat[1], pat[2], pat[3] );
				const uint16_t ps = static_cast<uint16_t>( ctx.plan.steps.size() );
				if ( found ) {
					ctx.recordStep( HtnEvalEventKind::NotExistsFail, task.id, method.index, depth, ps,
									cond.relationName, pat, cond.arity );
					return false;
				}
				ctx.recordStep( HtnEvalEventKind::NotExistsPass, task.id, method.index, depth, ps,
								cond.relationName, pat, cond.arity );
				return evalMethodSteps( task, method, stepIdx + 1u, ctx, vars, depth, taskArgs, taskArity,
										ownerDefault, activeChoicePlanSize );
			}

			if ( cond.kind == HtnConditionKind::Guard ) {
				const bool pass = evalExpr( cond.guardExpr, vars ) != 0u;
				const uint16_t ps = static_cast<uint16_t>( ctx.plan.steps.size() );
				if ( !pass ) {
					ctx.recordStep( HtnEvalEventKind::GuardFail, task.id, method.index, depth, ps,
									cond.guardExpr.emittedCpp );
					return false;
				}
				ctx.recordStep( HtnEvalEventKind::GuardPass, task.id, method.index, depth, ps,
								cond.guardExpr.emittedCpp );
				return evalMethodSteps( task, method, stepIdx + 1u, ctx, vars, depth, taskArgs, taskArity,
										ownerDefault, activeChoicePlanSize );
			}
			return false;
		}

		if ( step.kind == HtnStepKind::Effect ) {
			if ( step.effect.kind == HtnEffectKind::LetBinding ) {
				const uint32_t val = evalExpr( step.effect.expr, vars );
				vars[static_cast<size_t>( step.effect.varSlot )] = val;
				ctx.recordStep( HtnEvalEventKind::LetAssign, task.id, method.index, depth,
								static_cast<uint16_t>( ctx.plan.steps.size() ), step.effect.varName,
								{ val, 0u, 0u, 0u }, 1u );
			}
			return evalMethodSteps( task, method, stepIdx + 1u, ctx, vars, depth, taskArgs, taskArity, ownerDefault,
									activeChoicePlanSize );
		}

		// Subtask
		const auto& sub = step.subtask;
		std::array<uint32_t, 4> evalArgs{ 0u, 0u, 0u, 0u };
		const uint8_t arity = static_cast<uint8_t>( sub.args.size() );
		for ( size_t i = 0u; i < sub.args.size(); ++i )
			evalArgs[i] = evalExpr( sub.args[i], vars );

		if ( sub.kind == HtnSubtaskKind::Primitive ) {
			const auto& prim = domain_.primitives[sub.targetId - 1u];
			const uint16_t nextDepth = static_cast<uint16_t>( depth + 1u );
			const uint16_t beforePs = static_cast<uint16_t>( ctx.plan.steps.size() );
			ctx.recordByrd( Port::Call, TraceKind::Primitive, task.id, method.index, nextDepth, beforePs,
							prim.name.c_str(), evalArgs, arity );
			if ( ctx.plan.steps.size() >= static_cast<size_t>( domain_.maxPlanSteps ) ) {
				ctx.recordByrd( Port::Fail, TraceKind::Primitive, task.id, method.index, nextDepth, beforePs,
								prim.name.c_str(), evalArgs, arity );
				ctx.recordStep( HtnEvalEventKind::PrimitiveFail, task.id, method.index, nextDepth, beforePs,
								prim.name, evalArgs, arity );
				return false;
			}
			const uint32_t ownerId = ( arity > 0u ) ? evalArgs[0] : ownerDefault;
			ctx.plan.steps.push_back( HtnEvalPlanStep{
				prim.id,
				prim.name,
				prim.graph,
				prim.message,
				arity,
				task.id,
				method.index,
				ownerId,
				evalArgs,
			} );
			const uint16_t afterPs = static_cast<uint16_t>( ctx.plan.steps.size() );
			ctx.recordByrd( Port::Exit, TraceKind::Primitive, task.id, method.index, nextDepth, afterPs,
							prim.name.c_str(), evalArgs, arity );
			ctx.recordStep( HtnEvalEventKind::PrimitivePush, task.id, method.index, nextDepth, afterPs, prim.name,
							evalArgs, arity );
			return evalMethodSteps( task, method, stepIdx + 1u, ctx, vars, depth, taskArgs, taskArity, ownerDefault,
									activeChoicePlanSize );
		}

		// Compound subtask
		if ( !evalTaskImpl( sub.targetId, ctx, std::span<const uint32_t>( evalArgs.data(), arity ),
							static_cast<uint16_t>( depth + 1u ) ) ) {
			if ( activeChoicePlanSize.has_value() ) {
				ctx.recordByrd( Port::Redo, TraceKind::Method, task.id, method.index, depth, *activeChoicePlanSize,
								method.name.c_str(), taskArgs, taskArity );
				ctx.recordStep( HtnEvalEventKind::MethodRedo, task.id, method.index, depth, *activeChoicePlanSize,
								method.name, taskArgs, taskArity );
			}
			return false;
		}
		return evalMethodSteps( task, method, stepIdx + 1u, ctx, vars, depth, taskArgs, taskArity, ownerDefault,
								activeChoicePlanSize );
	}

	[[nodiscard]] bool evalMethodImpl( const HtnCompoundTask& task, const HtnMethod& method, EvalCtx& ctx,
									   const std::array<uint32_t, 4>& taskArgs, uint8_t taskArity,
									   uint32_t ownerDefault, uint16_t depth ) const {
		const size_t entryPlanSize = ctx.plan.steps.size();
		const size_t entryBranchCount = ctx.plan.branches.size();

		std::vector<uint32_t> vars( task.params.size() + method.localVars.size(), 0u );
		for ( size_t i = 0u; i < task.params.size(); ++i )
			vars[i] = taskArgs[i];

		const uint16_t ps = static_cast<uint16_t>( entryPlanSize );
		ctx.recordByrd( Port::Call, TraceKind::Method, task.id, method.index, depth, ps, method.name.c_str(),
						taskArgs, taskArity );
		ctx.recordStep( HtnEvalEventKind::MethodCall, task.id, method.index, depth, ps, method.name, taskArgs,
						taskArity );

		if ( evalMethodSteps( task, method, 0u, ctx, vars, depth, taskArgs, taskArity, ownerDefault,
							  std::nullopt ) ) {
			return true;
		}

		ctx.plan.steps.resize( entryPlanSize );
		ctx.plan.branches.resize( entryBranchCount );
		const uint16_t failPs = static_cast<uint16_t>( ctx.plan.steps.size() );
		ctx.recordByrd( Port::Fail, TraceKind::Method, task.id, method.index, depth, failPs, method.name.c_str(),
						taskArgs, taskArity );
		ctx.recordStep( HtnEvalEventKind::MethodFail, task.id, method.index, depth, failPs, method.name, taskArgs,
						taskArity );
		return false;
	}

	[[nodiscard]] bool evalTaskImpl( uint16_t taskId, EvalCtx& ctx, std::span<const uint32_t> args,
									 uint16_t depth ) const {
		if ( taskId >= domain_.tasks.size() || depth >= domain_.maxDepth )
			return false;
		const auto& task = domain_.tasks[taskId];
		if ( args.size() != task.params.size() )
			return false;

		std::array<uint32_t, 4> taskArgs{ 0u, 0u, 0u, 0u };
		for ( size_t i = 0u; i < args.size(); ++i )
			taskArgs[i] = args[i];
		const uint8_t arity = static_cast<uint8_t>( args.size() );
		const uint32_t ownerDefault =
			( task.subjectParamIndex >= 0 && static_cast<size_t>( task.subjectParamIndex ) < args.size() )
				? args[static_cast<size_t>( task.subjectParamIndex )]
				: ( !args.empty() ? args[0] : 0u );

		const uint16_t startStep = static_cast<uint16_t>( ctx.plan.steps.size() );
		const size_t startBranches = ctx.plan.branches.size();

		ctx.recordByrd( Port::Call, TraceKind::Compound, task.id, kInvalidMethodIndex, depth, startStep,
						task.name.c_str(), taskArgs, arity );
		ctx.recordStep( HtnEvalEventKind::TaskCall, task.id, kInvalidMethodIndex, depth, startStep, task.name,
						taskArgs, arity );

		const size_t numM = task.methods.size();
		std::vector<uint16_t> order( numM );
		for ( size_t i = 0u; i < numM; ++i )
			order[i] = static_cast<uint16_t>( i );

		if ( task.utilityOrdered && numM > 1u && ctx.utility != nullptr ) {
			std::vector<float> scores( numM, 0.0f );
			for ( size_t i = 0u; i < numM; ++i )
				scores[i] = scoreMethodUtility( task.methods[i], *ctx.utility );
			std::sort( order.begin(), order.end(), [&]( uint16_t a, uint16_t b ) {
				if ( scores[a] != scores[b] )
					return scores[a] > scores[b];
				return a < b;
			} );
			for ( const uint16_t mi : order ) {
				ctx.recordStep( HtnEvalEventKind::UtilityRank, task.id, mi, depth, startStep,
								task.methods[mi].name, taskArgs, arity, scores[mi] );
			}
		}

		for ( const uint16_t mi : order ) {
			ctx.plan.lastBoundZone = kAny;
			if ( evalMethodImpl( task, task.methods[mi], ctx, taskArgs, arity, ownerDefault,
								 static_cast<uint16_t>( depth + 1u ) ) ) {
				if ( task.id < ctx.plan.chosenMethod.size() )
					ctx.plan.chosenMethod[task.id] = mi;
				if ( task.repairable && ctx.plan.branches.size() < static_cast<size_t>( domain_.maxBranches ) ) {
					ctx.plan.branches.push_back( HtnEvalBranchSpan{
						task.id,
						mi,
						startStep,
						static_cast<uint16_t>( ctx.plan.steps.size() - static_cast<size_t>( startStep ) ),
						ownerDefault,
						ctx.plan.lastBoundZone,
						arity,
						true,
						depth,
						taskArgs,
					} );
				}
				const uint16_t exitPs = static_cast<uint16_t>( ctx.plan.steps.size() );
				ctx.recordByrd( Port::Exit, TraceKind::Compound, task.id, mi, depth, exitPs, task.name.c_str(),
								taskArgs, arity );
				ctx.recordStep( HtnEvalEventKind::TaskExit, task.id, mi, depth, exitPs, task.name, taskArgs,
								arity );
				return true;
			}
			ctx.plan.steps.resize( startStep );
			ctx.plan.branches.resize( startBranches );
			if ( ctx.plan.hitStepBudget )
				break;
		}

		const uint16_t failPs = static_cast<uint16_t>( ctx.plan.steps.size() );
		ctx.recordByrd( Port::Fail, TraceKind::Compound, task.id, kInvalidMethodIndex, depth, failPs,
						task.name.c_str(), taskArgs, arity );
		ctx.recordStep( HtnEvalEventKind::TaskFail, task.id, kInvalidMethodIndex, depth, failPs, task.name,
						taskArgs, arity );
		return false;
	}

public:
	HtnDomainEvaluator() = default;
	explicit HtnDomainEvaluator( HtnDomain domain, uint32_t maxEvalSteps = 8192u )
		: domain_( std::move( domain ) ), maxEvalSteps_( maxEvalSteps ) {}
	HtnDomainEvaluator( HtnDomain domain, const HtnCompilerConfig& cfg )
		: domain_( std::move( domain ) ), maxEvalSteps_( cfg.maxEvaluatorSteps ) {}

	[[nodiscard]] const HtnDomain& domain() const noexcept { return domain_; }
	[[nodiscard]] uint32_t maxEvalSteps() const noexcept { return maxEvalSteps_; }
	void setMaxEvalSteps( uint32_t maxSteps ) noexcept { maxEvalSteps_ = maxSteps; }

	[[nodiscard]] std::optional<uint32_t> symbolValue( std::string_view name ) const noexcept {
		if ( const auto* s = domain_.findSymbol( name ) )
			return s->value;
		return std::nullopt;
	}

	[[nodiscard]] std::optional<uint16_t> relationId( std::string_view name ) const noexcept {
		if ( const auto* sv = domain_.findStateVar( name ) )
			return sv->id;
		return std::nullopt;
	}

	bool assertFact( WorldState& world, std::string_view relationName,
					 std::span<const uint32_t> fields ) const noexcept {
		const auto* sv = domain_.findStateVar( relationName );
		if ( sv == nullptr || fields.size() != static_cast<size_t>( sv->arity ) )
			return false;
		const uint32_t f0 = fields.size() >= 1u ? fields[0] : 0u;
		const uint32_t f1 = fields.size() >= 2u ? fields[1] : 0u;
		const uint32_t f2 = fields.size() >= 3u ? fields[2] : 0u;
		const uint32_t f3 = fields.size() >= 4u ? fields[3] : 0u;
		return world.assertFact( sv->id, sv->arity, f0, f1, f2, f3 );
	}

	bool retractFact( WorldState& world, std::string_view relationName,
					  std::span<const uint32_t> fields ) const noexcept {
		const auto* sv = domain_.findStateVar( relationName );
		if ( sv == nullptr || fields.size() != static_cast<size_t>( sv->arity ) )
			return false;
		const uint32_t f0 = fields.size() >= 1u ? fields[0] : 0u;
		const uint32_t f1 = fields.size() >= 2u ? fields[1] : 0u;
		const uint32_t f2 = fields.size() >= 3u ? fields[2] : 0u;
		const uint32_t f3 = fields.size() >= 4u ? fields[3] : 0u;
		return world.retractFact( sv->id, sv->arity, f0, f1, f2, f3 );
	}

	[[nodiscard]] bool planTask( uint16_t taskId, const WorldState& world, HtnEvalPlan& outPlan,
								 std::span<const uint32_t> args = {}, ByrdTrace* trace = nullptr,
								 const HtnEvalUtilityContext* utility = nullptr,
								 bool recordStepTrace = false ) const {
		outPlan.clear( domain_.tasks.size() );
		EvalCtx ctx{ world, outPlan, trace, utility, recordStepTrace, maxEvalSteps_ };
		return evalTaskImpl( taskId, ctx, args, 0u );
	}

	[[nodiscard]] bool planTaskByName( std::string_view taskName, const WorldState& world, HtnEvalPlan& outPlan,
									   std::span<const uint32_t> args = {}, ByrdTrace* trace = nullptr,
									   const HtnEvalUtilityContext* utility = nullptr,
									   bool recordStepTrace = false ) const {
		const auto* task = domain_.findTask( taskName );
		if ( task == nullptr ) {
			outPlan.clear( domain_.tasks.size() );
			return false;
		}
		return planTask( task->id, world, outPlan, args, trace, utility, recordStepTrace );
	}

	[[nodiscard]] bool planEntry( std::string_view entryPointName, const WorldState& world, HtnEvalPlan& outPlan,
								  std::span<const uint32_t> args = {}, ByrdTrace* trace = nullptr,
								  const HtnEvalUtilityContext* utility = nullptr,
								  bool recordStepTrace = false ) const {
		const auto* ep = domain_.findEntryPoint( entryPointName );
		if ( ep == nullptr ) {
			outPlan.clear( domain_.tasks.size() );
			return false;
		}
		return planTask( ep->taskId, world, outPlan, args, trace, utility, recordStepTrace );
	}

	[[nodiscard]] bool repairBranch( const WorldState& world, HtnEvalPlan& plan, size_t branchIdx,
									 ByrdTrace* trace = nullptr, const HtnEvalUtilityContext* utility = nullptr,
									 bool recordStepTrace = false ) const {
		if ( branchIdx >= plan.branches.size() || !plan.branches[branchIdx].valid )
			return false;
		const HtnEvalBranchSpan target = plan.branches[branchIdx];
		if ( target.taskId >= domain_.tasks.size() || !domain_.tasks[target.taskId].repairable )
			return false;
		if ( static_cast<size_t>( target.startStep ) > plan.steps.size() ||
			 static_cast<size_t>( target.startStep ) + static_cast<size_t>( target.stepCount ) >
				 plan.steps.size() ) {
			return false;
		}

		const uint16_t beforeSize = static_cast<uint16_t>( plan.steps.size() );
		if ( trace != nullptr && trace->enabled() ) {
			trace->record( Port::Call, TraceKind::Repair, target.taskId, target.methodIndex, 0u, beforeSize,
						   "Branch", target.params, target.paramArity );
		}
		if ( recordStepTrace ) {
			plan.stepTrace.push_back( HtnEvalStepRecord{
				static_cast<uint32_t>( plan.stepTrace.size() ),
				HtnEvalEventKind::RepairCall,
				target.taskId,
				target.methodIndex,
				0u,
				beforeSize,
				"Branch",
				target.params,
				target.paramArity,
				0.0f,
			} );
		}

		HtnEvalPlan replacement{};
		replacement.clear( domain_.tasks.size() );
		EvalCtx rCtx{ world, replacement, trace, utility, recordStepTrace, maxEvalSteps_ };
		const bool ok = evalTaskImpl(
			target.taskId, rCtx, std::span<const uint32_t>( target.params.data(), target.paramArity ),
			target.depth );
		plan.executedEvalSteps += replacement.executedEvalSteps;
		if ( replacement.hitStepBudget )
			plan.hitStepBudget = true;

		if ( recordStepTrace ) {
			for ( auto rec : replacement.stepTrace ) {
				rec.sequence = static_cast<uint32_t>( plan.stepTrace.size() );
				plan.stepTrace.push_back( std::move( rec ) );
			}
		}

		if ( !ok ) {
			if ( trace != nullptr && trace->enabled() ) {
				trace->record( Port::Fail, TraceKind::Repair, target.taskId, target.methodIndex, 0u, beforeSize,
							   "Branch", target.params, target.paramArity );
			}
			if ( recordStepTrace ) {
				plan.stepTrace.push_back( HtnEvalStepRecord{
					static_cast<uint32_t>( plan.stepTrace.size() ),
					HtnEvalEventKind::RepairFail,
					target.taskId,
					target.methodIndex,
					0u,
					beforeSize,
					"Branch",
					target.params,
					target.paramArity,
					0.0f,
				} );
			}
			return false;
		}

		const size_t newTotal =
			plan.steps.size() - static_cast<size_t>( target.stepCount ) + replacement.steps.size();
		if ( newTotal > static_cast<size_t>( domain_.maxPlanSteps ) )
			return false;

		const size_t tailStart = static_cast<size_t>( target.startStep ) + static_cast<size_t>( target.stepCount );
		const int32_t delta = static_cast<int32_t>( replacement.steps.size() ) - static_cast<int32_t>( target.stepCount );

		// In-place splice preserving prefix and tail steps untouched
		std::vector<HtnEvalPlanStep> spliced;
		spliced.reserve( newTotal );
		for ( size_t k = 0u; k < static_cast<size_t>( target.startStep ); ++k )
			spliced.push_back( std::move( plan.steps[k] ) );
		for ( auto& rs : replacement.steps )
			spliced.push_back( std::move( rs ) );
		for ( size_t k = tailStart; k < plan.steps.size(); ++k )
			spliced.push_back( std::move( plan.steps[k] ) );
		plan.steps = std::move( spliced );

		const uint16_t chosen =
			( target.taskId < replacement.chosenMethod.size() ) ? replacement.chosenMethod[target.taskId]
																: kInvalidMethodIndex;
		plan.branches[branchIdx].stepCount = static_cast<uint16_t>( replacement.steps.size() );
		plan.branches[branchIdx].methodIndex = chosen;
		plan.branches[branchIdx].zoneId = replacement.lastBoundZone;
		if ( target.taskId < plan.chosenMethod.size() )
			plan.chosenMethod[target.taskId] = chosen;

		for ( size_t i = 0u; i < plan.branches.size(); ++i ) {
			if ( i == branchIdx || !plan.branches[i].valid )
				continue;
			const size_t bStart = static_cast<size_t>( plan.branches[i].startStep );
			const size_t bEnd = bStart + static_cast<size_t>( plan.branches[i].stepCount );
			if ( bStart >= static_cast<size_t>( target.startStep ) && bEnd <= tailStart &&
				 plan.branches[i].depth > target.depth ) {
				plan.branches[i].valid = false;
			} else if ( bStart >= tailStart ) {
				plan.branches[i].startStep =
					static_cast<uint16_t>( static_cast<int32_t>( plan.branches[i].startStep ) + delta );
			} else if ( bStart <= static_cast<size_t>( target.startStep ) && bEnd >= tailStart &&
						plan.branches[i].depth < target.depth ) {
				plan.branches[i].stepCount =
					static_cast<uint16_t>( static_cast<int32_t>( plan.branches[i].stepCount ) + delta );
			}
		}

		for ( auto rb : replacement.branches ) {
			if ( !rb.valid || rb.depth <= target.depth )
				continue;
			rb.startStep = static_cast<uint16_t>( target.startStep + rb.startStep );
			bool placed = false;
			for ( auto& slot : plan.branches ) {
				if ( !slot.valid ) {
					slot = rb;
					placed = true;
					break;
				}
			}
			if ( !placed && plan.branches.size() < static_cast<size_t>( domain_.maxBranches ) )
				plan.branches.push_back( rb );
		}

		++plan.repairCount;
		const uint16_t afterSize = static_cast<uint16_t>( plan.steps.size() );
		if ( trace != nullptr && trace->enabled() ) {
			trace->record( Port::Exit, TraceKind::Repair, target.taskId, plan.branches[branchIdx].methodIndex, 0u,
						   afterSize, "Branch", target.params, target.paramArity );
		}
		if ( recordStepTrace ) {
			plan.stepTrace.push_back( HtnEvalStepRecord{
				static_cast<uint32_t>( plan.stepTrace.size() ),
				HtnEvalEventKind::RepairExit,
				target.taskId,
				plan.branches[branchIdx].methodIndex,
				0u,
				afterSize,
				"Branch",
				target.params,
				target.paramArity,
				0.0f,
			} );
		}
		return true;
	}

	[[nodiscard]] uint32_t repairMatchingBranches( const WorldState& world, HtnEvalPlan& plan,
												   uint32_t matchSubject, uint32_t matchZone, bool& anyFailed,
												   ByrdTrace* trace = nullptr,
												   const HtnEvalUtilityContext* utility = nullptr,
												   bool recordStepTrace = false ) const {
		anyFailed = false;
		uint32_t repaired = 0u;
		const size_t initialBranchCount = plan.branches.size();
		for ( size_t i = 0u; i < initialBranchCount; ++i ) {
			const auto& b = plan.branches[i];
			if ( !b.valid )
				continue;
			const bool subHit = ( matchSubject == kAny || b.subjectId == matchSubject );
			const bool zoneHit = ( matchZone == kAny || b.zoneId == matchZone );
			if ( !( subHit && zoneHit ) )
				continue;
			if ( repairBranch( world, plan, i, trace, utility, recordStepTrace ) )
				++repaired;
			else
				anyFailed = true;
		}
		return repaired;
	}
};

} // namespace engine::ai::htn

#endif // ORRA_ENGINE_AI_HTN_HTN_COMPILER_HPP_INCLUDED
