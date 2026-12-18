#pragma once

#include "Engine/Build/FeatureShaderGraph.h"
#include "Engine/Build/OrraDag.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::build {

namespace fsg_detail {

[[nodiscard]] inline bool isIdentStart( char ch ) noexcept {
	const unsigned char u = static_cast<unsigned char>( ch );
	return std::isalpha( u ) != 0 || u == '_';
}

[[nodiscard]] inline bool isIdentChar( char ch ) noexcept {
	const unsigned char u = static_cast<unsigned char>( ch );
	return std::isalnum( u ) != 0 || u == '_';
}

[[nodiscard]] inline std::vector<std::string_view> splitLinesView( std::string_view text ) {
	std::vector<std::string_view> lines;
	if ( text.empty() )
		return lines;
	size_t pos = 0u;
	while ( pos <= text.size() ) {
		const size_t nl = text.find( '\n', pos );
		std::string_view line =
			( nl == std::string_view::npos ) ? text.substr( pos ) : text.substr( pos, nl - pos );
		if ( !line.empty() && line.back() == '\r' )
			line.remove_suffix( 1u );
		lines.push_back( line );
		if ( nl == std::string_view::npos )
			break;
		pos = nl + 1u;
		if ( pos == text.size() )
			break;
	}
	return lines;
}

[[nodiscard]] inline std::string escapeLineDirectivePath( std::string_view path ) {
	std::string out;
	out.reserve( path.size() + 8u );
	for ( const char ch : path ) {
		if ( ch == '\\' || ch == '"' )
			out.push_back( '\\' );
		out.push_back( ch );
	}
	return out;
}

// Replaces C/C++/MSL comments and string/char literals with spaces while preserving
// exact 1-based line and column positions.
[[nodiscard]] inline std::string stripCommentsAndStrings( std::string_view src ) {
	std::string out;
	out.reserve( src.size() );
	const size_t n = src.size();
	size_t i = 0u;
	while ( i < n ) {
		const char ch = src[i];
		if ( ch == '/' && i + 1u < n && src[i + 1u] == '/' ) {
			while ( i < n && src[i] != '\n' ) {
				out.push_back( ' ' );
				++i;
			}
			continue;
		}
		if ( ch == '/' && i + 1u < n && src[i + 1u] == '*' ) {
			out.push_back( ' ' );
			out.push_back( ' ' );
			i += 2u;
			while ( i < n ) {
				if ( src[i] == '*' && i + 1u < n && src[i + 1u] == '/' ) {
					out.push_back( ' ' );
					out.push_back( ' ' );
					i += 2u;
					break;
				}
				out.push_back( src[i] == '\n' ? '\n' : ' ' );
				++i;
			}
			continue;
		}
		if ( ch == '"' ) {
			out.push_back( ' ' );
			++i;
			while ( i < n ) {
				if ( src[i] == '\\' && i + 1u < n ) {
					out.push_back( ' ' );
					out.push_back( src[i + 1u] == '\n' ? '\n' : ' ' );
					i += 2u;
					continue;
				}
				const char c = src[i];
				out.push_back( c == '\n' ? '\n' : ' ' );
				++i;
				if ( c == '"' )
					break;
			}
			continue;
		}
		if ( ch == '\'' ) {
			// Preserve C++14 numeric digit separator (e.g., 60'000).
			if ( i > 0u && i + 1u < n && std::isxdigit( static_cast<unsigned char>( src[i - 1u] ) ) != 0 &&
				 std::isxdigit( static_cast<unsigned char>( src[i + 1u] ) ) != 0 ) {
				out.push_back( ch );
				++i;
				continue;
			}
			out.push_back( ' ' );
			++i;
			while ( i < n ) {
				if ( src[i] == '\\' && i + 1u < n ) {
					out.push_back( ' ' );
					out.push_back( src[i + 1u] == '\n' ? '\n' : ' ' );
					i += 2u;
					continue;
				}
				const char c = src[i];
				out.push_back( c == '\n' ? '\n' : ' ' );
				++i;
				if ( c == '\'' )
					break;
			}
			continue;
		}
		out.push_back( ch );
		++i;
	}
	return out;
}

struct LexToken {
	std::string text{};
	uint32_t line = 1u;
	uint32_t col = 1u;
	bool isIdent = false;
};

[[nodiscard]] inline std::vector<LexToken> tokenizeCode( std::string_view stripped ) {
	std::vector<LexToken> tokens;
	tokens.reserve( stripped.size() / 4u + 16u );
	uint32_t line = 1u;
	uint32_t col = 1u;
	const size_t n = stripped.size();
	size_t i = 0u;
	while ( i < n ) {
		const char ch = stripped[i];
		if ( ch == '\n' ) {
			++line;
			col = 1u;
			++i;
			continue;
		}
		if ( ch == ' ' || ch == '\t' || ch == '\r' || ch == '\f' || ch == '\v' ) {
			++col;
			++i;
			continue;
		}
		if ( isIdentStart( ch ) ) {
			const size_t start = i;
			const uint32_t startCol = col;
			while ( i < n && isIdentChar( stripped[i] ) ) {
				++i;
				++col;
			}
			tokens.push_back( LexToken{ std::string( stripped.substr( start, i - start ) ), line, startCol, true } );
			continue;
		}
		if ( std::isdigit( static_cast<unsigned char>( ch ) ) != 0 ) {
			const size_t start = i;
			const uint32_t startCol = col;
			while ( i < n && ( std::isalnum( static_cast<unsigned char>( stripped[i] ) ) != 0 ||
							   stripped[i] == '.' || stripped[i] == '\'' || stripped[i] == '_' ) ) {
				++i;
				++col;
			}
			tokens.push_back(
				LexToken{ std::string( stripped.substr( start, i - start ) ), line, startCol, false } );
			continue;
		}
		if ( i + 1u < n ) {
			const char next = stripped[i + 1u];
			if ( ( ch == ':' && next == ':' ) || ( ch == '-' && next == '>' ) || ( ch == '[' && next == '[' ) ||
				 ( ch == ']' && next == ']' ) ) {
				tokens.push_back( LexToken{ std::string( stripped.substr( i, 2u ) ), line, col, false } );
				i += 2u;
				col += 2u;
				continue;
			}
		}
		tokens.push_back( LexToken{ std::string( 1u, ch ), line, col, false } );
		++i;
		++col;
	}
	return tokens;
}

[[nodiscard]] inline bool isPreprocessorDefineOf( std::string_view stripped, std::string_view symbolName ) {
	const auto lines = splitLinesView( stripped );
	for ( const std::string_view line : lines ) {
		size_t p = 0u;
		while ( p < line.size() && ( line[p] == ' ' || line[p] == '\t' ) )
			++p;
		if ( p >= line.size() || line[p] != '#' )
			continue;
		++p;
		while ( p < line.size() && ( line[p] == ' ' || line[p] == '\t' ) )
			++p;
		if ( line.substr( p, 6u ) != "define" )
			continue;
		p += 6u;
		if ( p < line.size() && isIdentChar( line[p] ) )
			continue;
		while ( p < line.size() && ( line[p] == ' ' || line[p] == '\t' ) )
			++p;
		const size_t nameStart = p;
		while ( p < line.size() && isIdentChar( line[p] ) )
			++p;
		if ( line.substr( nameStart, p - nameStart ) == symbolName )
			return true;
	}
	return false;
}

// Verifies whether `shaderSource` genuinely defines `symbolName` (function body,
// struct/class/union/enum body, type alias, global constant, or #define macro) —
// rejecting commented-out code, forward declarations, and mere call sites.
[[nodiscard]] inline bool sourceDefinesSymbol( std::string_view shaderSource, std::string_view symbolName ) {
	if ( symbolName.empty() || shaderSource.empty() )
		return false;

	const std::string stripped = stripCommentsAndStrings( shaderSource );
	if ( isPreprocessorDefineOf( stripped, symbolName ) )
		return true;

	const std::vector<LexToken> toks = tokenizeCode( stripped );
	const size_t n = toks.size();

	enum class ScopeKind : uint8_t { Namespace, Type, Body };
	std::vector<ScopeKind> scopes;
	auto inModuleScope = [&]() noexcept -> bool {
		for ( const ScopeKind s : scopes ) {
			if ( s != ScopeKind::Namespace )
				return false;
		}
		return true;
	};

	size_t stmtStart = 0u;
	int parenDepth = 0;

	for ( size_t i = 0u; i < n; ++i ) {
		const std::string& t = toks[i].text;
		if ( t == "(" ) {
			++parenDepth;
			continue;
		}
		if ( t == ")" ) {
			if ( parenDepth > 0 )
				--parenDepth;
			continue;
		}
		if ( t == "{" ) {
			ScopeKind kind = ScopeKind::Body;
			if ( stmtStart < i && toks[stmtStart].text == "namespace" ) {
				kind = ScopeKind::Namespace;
			} else {
				int localParen = 0;
				for ( size_t k = stmtStart; k < i; ++k ) {
					if ( toks[k].text == "(" ) {
						++localParen;
					} else if ( toks[k].text == ")" ) {
						if ( localParen > 0 )
							--localParen;
					} else if ( localParen == 0 && ( toks[k].text == "struct" || toks[k].text == "class" ||
													 toks[k].text == "union" || toks[k].text == "enum" ) ) {
						kind = ScopeKind::Type;
						break;
					}
				}
			}
			scopes.push_back( kind );
			stmtStart = i + 1u;
			continue;
		}
		if ( t == "}" ) {
			if ( !scopes.empty() )
				scopes.pop_back();
			stmtStart = i + 1u;
			continue;
		}
		if ( t == ";" && parenDepth == 0 ) {
			stmtStart = i + 1u;
			continue;
		}

		if ( !toks[i].isIdent || t != symbolName || parenDepth != 0 || !inModuleScope() )
			continue;

		// 1. Type definition: struct/class/union/enum [class/struct] <symbol> ... {
		if ( i > stmtStart ) {
			const std::string& prev = toks[i - 1u].text;
			const bool isEnumClass = ( prev == "class" || prev == "struct" ) && i >= stmtStart + 2u &&
									 toks[i - 2u].text == "enum";
			if ( prev == "struct" || prev == "class" || prev == "union" || prev == "enum" || isEnumClass ) {
				for ( size_t k = i + 1u; k < n; ++k ) {
					if ( toks[k].text == "{" )
						return true;
					if ( toks[k].text == ";" || toks[k].text == "(" )
						break;
				}
			}
		}

		// 2. Type alias: using <symbol> = ...;
		if ( i > stmtStart && toks[i - 1u].text == "using" && i + 1u < n && toks[i + 1u].text == "=" )
			return true;

		// 3. Typedef: typedef ... <symbol>;
		if ( stmtStart < i && toks[stmtStart].text == "typedef" && i + 1u < n && toks[i + 1u].text == ";" )
			return true;

		// 4. Function definition: <retType> <symbol>(...) [quals/attrs] {
		if ( i > stmtStart && i + 1u < n && toks[i + 1u].text == "(" ) {
			const std::string& prev = toks[i - 1u].text;
			const bool validPredecessor =
				toks[i - 1u].isIdent || prev == ">" || prev == "*" || prev == "&" || prev == "]]" || prev == "::";
			const bool isKeywordCall =
				( prev == "return" || prev == "if" || prev == "while" || prev == "for" || prev == "switch" );
			if ( validPredecessor && !isKeywordCall ) {
				size_t p = i + 1u;
				int depth = 0;
				bool closed = false;
				for ( ; p < n; ++p ) {
					if ( toks[p].text == "(" ) {
						++depth;
					} else if ( toks[p].text == ")" ) {
						--depth;
						if ( depth == 0 ) {
							closed = true;
							++p;
							break;
						}
					}
				}
				if ( closed ) {
					// Scan optional trailing qualifiers/attributes up to '{' or ';'.
					while ( p < n ) {
						if ( toks[p].text == "{" )
							return true;
						if ( toks[p].text == ";" )
							break;
						++p;
					}
				}
			}
		}

		// 5. Global constant / [[function_constant]] variable definition (not extern).
		if ( i > stmtStart && toks[stmtStart].text != "extern" && i + 1u < n ) {
			const std::string& next = toks[i + 1u].text;
			if ( next == "=" || next == "[[" || next == "[" ) {
				for ( size_t k = i + 1u; k < n; ++k ) {
					if ( toks[k].text == ";" )
						return true;
					if ( toks[k].text == "{" && next != "=" )
						break;
				}
			}
		}
	}

	return false;
}

[[nodiscard]] inline bool configObjectHasKeyPath( const engine::core::ConfigObject& root,
												  std::string_view dottedKey ) noexcept {
	if ( dottedKey.empty() )
		return false;
	const engine::core::ConfigObject* cur = &root;
	size_t pos = 0u;
	while ( pos <= dottedKey.size() ) {
		const size_t dot = dottedKey.find( '.', pos );
		const std::string_view part =
			( dot == std::string_view::npos ) ? dottedKey.substr( pos ) : dottedKey.substr( pos, dot - pos );
		if ( part.empty() )
			return false;
		const engine::core::ConfigValue* val = cur->find( part );
		if ( val == nullptr )
			return false;
		if ( dot == std::string_view::npos )
			return true;
		if ( !val->isObject() )
			return false;
		cur = &val->asObject();
		pos = dot + 1u;
	}
	return false;
}

[[nodiscard]] inline std::string extractQuotedSymbol( std::string_view message ) {
	const size_t q1 = message.find( '\'' );
	if ( q1 != std::string_view::npos ) {
		const size_t q2 = message.find( '\'', q1 + 1u );
		if ( q2 != std::string_view::npos && q2 > q1 + 1u ) {
			const std::string_view candidate = message.substr( q1 + 1u, q2 - q1 - 1u );
			if ( !candidate.empty() && candidate.size() <= 128u )
				return std::string( candidate );
		}
	}
	const size_t b1 = message.find( '`' );
	if ( b1 != std::string_view::npos ) {
		const size_t b2 = message.find( '\'', b1 + 1u );
		if ( b2 != std::string_view::npos && b2 > b1 + 1u )
			return std::string( message.substr( b1 + 1u, b2 - b1 - 1u ) );
	}
	return {};
}

[[nodiscard]] inline bool isMissingSymbolCompilerMessage( std::string_view msg ) noexcept {
	return msg.find( "undeclared identifier" ) != std::string_view::npos ||
		   msg.find( "use of undeclared" ) != std::string_view::npos ||
		   msg.find( "no matching function" ) != std::string_view::npos ||
		   msg.find( "unknown type name" ) != std::string_view::npos ||
		   msg.find( "unresolved" ) != std::string_view::npos ||
		   msg.find( "undefined symbol" ) != std::string_view::npos;
}

[[nodiscard]] inline bool parseUint32Strict( std::string_view s, uint32_t& out ) noexcept {
	if ( s.empty() )
		return false;
	uint64_t val = 0u;
	for ( const char ch : s ) {
		if ( ch < '0' || ch > '9' )
			return false;
		val = val * 10u + static_cast<uint64_t>( ch - '0' );
		if ( val > static_cast<uint64_t>( std::numeric_limits<uint32_t>::max() ) )
			return false;
	}
	out = static_cast<uint32_t>( val );
	return true;
}

[[nodiscard]] inline bool endsWith( std::string_view s, std::string_view suffix ) noexcept {
	return s.size() >= suffix.size() && s.substr( s.size() - suffix.size() ) == suffix;
}

inline void hashFunctionConstantValue( Sha256& h, FunctionConstantType type,
									   const FeatureFunctionConstantValue& val ) noexcept {
	h.updateU32( static_cast<uint32_t>( type ) );
	switch ( type ) {
		case FunctionConstantType::Bool: {
			const bool b = std::holds_alternative<bool>( val ) ? std::get<bool>( val ) : false;
			h.updateBool( b );
			break;
		}
		case FunctionConstantType::Int32: {
			const int32_t v = std::holds_alternative<int32_t>( val ) ? std::get<int32_t>( val ) : 0;
			h.updateI32( v );
			break;
		}
		case FunctionConstantType::UInt32: {
			const uint32_t v = std::holds_alternative<uint32_t>( val ) ? std::get<uint32_t>( val ) : 0u;
			h.updateU32( v );
			break;
		}
		case FunctionConstantType::Float32: {
			const float f = std::holds_alternative<float>( val ) ? std::get<float>( val ) : 0.0f;
			uint32_t bits = 0u;
			std::memcpy( &bits, &f, sizeof( bits ) );
			h.updateU32( bits );
			break;
		}
	}
}

inline void appendUniqueSorted( std::vector<std::string>& vec, const std::string& item ) {
	if ( item.empty() )
		return;
	if ( std::find( vec.begin(), vec.end(), item ) == vec.end() ) {
		vec.push_back( item );
		std::sort( vec.begin(), vec.end() );
	}
}

struct TransparentStringHash {
	using is_transparent = void;

	[[nodiscard]] size_t operator()( std::string_view sv ) const noexcept {
		return std::hash<std::string_view>{}( sv );
	}
	[[nodiscard]] size_t operator()( const std::string& s ) const noexcept {
		return std::hash<std::string_view>{}( s );
	}
	[[nodiscard]] size_t operator()( const char* s ) const noexcept {
		return std::hash<std::string_view>{}( s != nullptr ? std::string_view( s ) : std::string_view{} );
	}
};

} // namespace fsg_detail

// ============================================================================
// 1. Atomic Feature Cartridge Registry
// ============================================================================

class FeatureCartridgeRegistry {
public:
	using CartridgeMap =
		std::unordered_map<std::string, FeatureCartridgeSpec, fsg_detail::TransparentStringHash, std::equal_to<>>;

private:
	CartridgeMap cartridges_{};

public:
	FeatureCartridgeRegistry() = default;

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, FeatureGraphDiagnostic>
	registerCartridge( FeatureCartridgeSpec spec ) {
		if ( spec.featureId.empty() ) {
			FeatureGraphDiagnostic d{};
			d.severity = FeatureGraphDiagnosticSeverity::Error;
			d.code = FeatureGraphErrorCode::InvalidSpec;
			d.file = spec.sourceFile;
			d.line = spec.sourceLine;
			d.rawMessage = "FeatureCartridgeSpec must specify a non-empty featureId";
			d.fixHint = "Populate spec.featureId with a unique snake_case feature identifier";
			return engine::fx::Result<engine::fx::Unit, FeatureGraphDiagnostic>::failure( std::move( d ) );
		}
		if ( const auto existingIt = cartridges_.find( spec.featureId ); existingIt != cartridges_.end() ) {
			const auto& existing = existingIt->second;
			FeatureGraphDiagnostic d{};
			d.severity = FeatureGraphDiagnosticSeverity::Error;
			d.code = FeatureGraphErrorCode::DuplicateFeatureRegistration;
			d.feature = spec.featureId;
			d.file = spec.sourceFile;
			d.line = spec.sourceLine;
			d.symbol = spec.featureId;
			d.rawMessage = "Duplicate feature cartridge '" + spec.featureId + "' (previously registered from " +
						   existing.sourceFile + ":" + std::to_string( existing.sourceLine ) + ")";
			d.fixHint = "Give each feature cartridge a unique featureId or call replaceCartridge()";
			return engine::fx::Result<engine::fx::Unit, FeatureGraphDiagnostic>::failure( std::move( d ) );
		}
		if ( spec.displayName.empty() )
			spec.displayName = spec.featureId;
		if ( spec.sourceLine == 0u )
			spec.sourceLine = 1u;
		const std::string key = spec.featureId;
		cartridges_.emplace( key, std::move( spec ) );
		return engine::fx::Result<engine::fx::Unit, FeatureGraphDiagnostic>::success( engine::fx::Unit{} );
	}

	bool replaceCartridge( FeatureCartridgeSpec spec ) {
		if ( spec.featureId.empty() )
			return false;
		if ( spec.displayName.empty() )
			spec.displayName = spec.featureId;
		if ( spec.sourceLine == 0u )
			spec.sourceLine = 1u;
		const std::string key = spec.featureId;
		cartridges_.insert_or_assign( key, std::move( spec ) );
		return true;
	}

	bool unregisterCartridge( std::string_view featureId ) {
		const auto it = cartridges_.find( featureId );
		if ( it == cartridges_.end() )
			return false;
		cartridges_.erase( it );
		return true;
	}

	[[nodiscard]] const FeatureCartridgeSpec* find( std::string_view featureId ) const noexcept {
		const auto it = cartridges_.find( featureId );
		return it == cartridges_.end() ? nullptr : &it->second;
	}

	[[nodiscard]] bool contains( std::string_view featureId ) const noexcept {
		return cartridges_.contains( featureId );
	}

	[[nodiscard]] size_t size() const noexcept { return cartridges_.size(); }
	[[nodiscard]] bool empty() const noexcept { return cartridges_.empty(); }
	void clear() noexcept { cartridges_.clear(); }

	[[nodiscard]] std::vector<std::string> registeredFeatureIds() const {
		std::vector<std::string> ids;
		ids.reserve( cartridges_.size() );
		for ( const auto& kv : cartridges_ )
			ids.push_back( kv.first );
		std::sort( ids.begin(), ids.end() );
		return ids;
	}

	[[nodiscard]] const CartridgeMap& all() const noexcept { return cartridges_; }
};

// ============================================================================
// 2. < 1 ms Pre-Compile Feature, Symbol, Slot, Config & ABI Linker
// ============================================================================

class FeatureGraphResolver {
	FeatureShaderGraphConfig cfg_{};

	[[nodiscard]] auto emitTo( FeatureGraphDiagnosticReport& report ) const {
		return [this, &report]( FeatureGraphDiagnostic d ) -> size_t {
			++report.totalRawCount;
			if ( report.diagnostics.size() < cfg_.maxDiagnosticsEmitted ) {
				report.diagnostics.push_back( std::move( d ) );
				return report.diagnostics.size() - 1u;
			}
			report.truncatedByMaxDiagnostics = true;
			return std::numeric_limits<size_t>::max();
		};
	}

public:
	enum class Order { Canonical, Declared };
	struct Dependencies {
		std::vector<std::string> roots, topoOrder;
		std::unordered_map<std::string, std::vector<std::string>> reverseDependents;
		bool disabledBypass = false;
	};
	using DependencyResult = engine::fx::Result<Dependencies, FeatureGraphDiagnosticReport>;

	// File-backed clients must resolve the active subset before expanding
	// wildcards or consulting the compiler's header dependency graph.
	[[nodiscard]] DependencyResult dependencies( const FeatureCartridgeRegistry& registry,
												 std::span<const std::string> selectedFeatures,
												 Order order = Order::Canonical ) const {
		if ( !cfg_.enabled )
			return DependencyResult::success( Dependencies{ {}, {}, {}, true } );
		FeatureGraphDiagnosticReport report;
		auto emitDiag = emitTo( report );
		if ( selectedFeatures.empty() ) {
			FeatureGraphDiagnostic d{};
			d.severity = FeatureGraphDiagnosticSeverity::Error;
			d.code = FeatureGraphErrorCode::InvalidSpec;
			d.feature = "<selection>";
			d.rawMessage = "No feature cartridges were selected for resolution";
			d.fixHint = "Pass one or more registered featureIds to FeatureGraphResolver::resolve()";
			(void)emitDiag( std::move( d ) );
			return DependencyResult::failure( std::move( report ) );
		}

		// Independent features are canonical by default. Ordered includes form a
		// single translation unit, where swapping sibling declarations changes meaning.
		auto unique = [order]( std::vector<std::string>& ids ) {
			if ( order == Order::Canonical ) {
				std::sort( ids.begin(), ids.end() );
				ids.erase( std::unique( ids.begin(), ids.end() ), ids.end() );
			} else {
				std::unordered_set<std::string> seen;
				std::erase_if( ids, [&]( const std::string& id ) { return !seen.insert( id ).second; } );
			}
		};
		std::vector<std::string> roots( selectedFeatures.begin(), selectedFeatures.end() );
		if ( order == Order::Canonical )
			std::erase( roots, std::string{} );
		unique( roots );

		if ( roots.size() > cfg_.maxFeatures ) {
			FeatureGraphDiagnostic d{};
			d.severity = FeatureGraphDiagnosticSeverity::Error;
			d.code = FeatureGraphErrorCode::FeatureLimitExceeded;
			d.feature = "<selection>";
			d.rawMessage = "Selected feature count (" + std::to_string( roots.size() ) +
						   ") exceeds configured max_features (" + std::to_string( cfg_.maxFeatures ) + ")";
			d.fixHint = "Raise max_features in Engine/Config/Build/feature_shader_graph_config.json or reduce "
						"selection";
			(void)emitDiag( std::move( d ) );
			return DependencyResult::failure( std::move( report ) );
		}

		// Verify all requested root features exist before DFS.
		for ( const auto& rootId : roots ) {
			if ( !registry.contains( rootId ) ) {
				FeatureGraphDiagnostic d{};
				d.severity = FeatureGraphDiagnosticSeverity::Error;
				d.code = FeatureGraphErrorCode::MissingFeatureDependency;
				d.feature = "<selection>";
				d.symbol = rootId;
				d.rawMessage = "Requested feature cartridge '" + rootId + "' is not registered";
				d.fixHint =
					"Register feature cartridge '" + rootId + "' in FeatureCartridgeRegistry before resolving";
				(void)emitDiag( std::move( d ) );
			}
		}
		if ( report.hasErrors() )
			return DependencyResult::failure( std::move( report ) );

		// Deterministic 3-color DFS for transitive closure, topological sort & exact cycle chain detection.
		std::unordered_map<std::string, uint8_t> color; // 0 = unvisited, 1 = visiting, 2 = done
		std::vector<std::string> topoOrder;
		std::unordered_map<std::string, std::vector<std::string>> directDependents;
		struct Frame {
			const FeatureCartridgeSpec* spec;
			std::vector<std::string> deps;
			size_t next = 0;
		};
		std::vector<Frame> stack;
		auto enter = [&]( const std::string& id ) {
			const auto* spec = registry.find( id );
			color[id] = 1u;
			auto deps = spec->dependsOnFeatures;
			unique( deps );
			stack.push_back( { spec, std::move( deps ) } );
		};
		for ( const auto& rootId : roots ) {
			if ( color[rootId] == 2u )
				continue;
			enter( rootId );
			while ( !stack.empty() ) {
				auto& frame = stack.back();
				const auto* spec = frame.spec;
				const auto& fid = spec->featureId;
				if ( frame.next == frame.deps.size() ) {
					color[fid] = 2u;
					topoOrder.push_back( fid );
					stack.pop_back();
					continue;
				}
				const auto& dep = frame.deps[frame.next++];
				if ( !registry.contains( dep ) ) {
					FeatureGraphDiagnostic d{};
					d.severity = FeatureGraphDiagnosticSeverity::Error;
					d.code = FeatureGraphErrorCode::MissingFeatureDependency;
					d.feature = fid;
					d.file = spec->sourceFile;
					d.line = spec->sourceLine;
					d.column = 1u;
					d.symbol = dep;
					d.rawMessage = "Feature '" + fid + "' depends on unregistered feature '" + dep + "'";
					d.fixHint = "Register missing dependency cartridge '" + dep + "' or remove it from '" +
								fid + "' (" + spec->sourceFile + ":" + std::to_string( spec->sourceLine ) + ")";
					(void)emitDiag( std::move( d ) );
					continue;
				}
				directDependents[dep].push_back( fid );
				const uint8_t depColor = color[dep];
				if ( depColor == 1u ) {
					// Extract exact cycle chain from stack.
					std::vector<std::string> cycleNodes;
					bool capturing = false;
					for ( const auto& node : stack ) {
						if ( node.spec->featureId == dep )
							capturing = true;
						if ( capturing )
							cycleNodes.push_back( node.spec->featureId );
					}
					cycleNodes.push_back( dep );
					std::string chain;
					for ( size_t k = 0u; k < cycleNodes.size(); ++k ) {
						if ( k > 0u )
							chain += " -> ";
						chain += cycleNodes[k];
					}
					FeatureGraphDiagnostic d{};
					d.severity = FeatureGraphDiagnosticSeverity::Error;
					d.code = FeatureGraphErrorCode::CircularFeatureDependency;
					d.feature = fid;
					d.dependentFeatures = cycleNodes;
					d.file = spec->sourceFile;
					d.line = spec->sourceLine;
					d.column = 1u;
					d.symbol = chain;
					d.rawMessage = "Circular feature dependency detected: " + chain;
					d.fixHint =
						"Break cycle (" + chain + ") by factoring shared symbols into a leaf helper cartridge";
					(void)emitDiag( std::move( d ) );
					continue;
				}
				if ( depColor == 0u )
					enter( dep );
			}
		}

		if ( report.hasErrors() )
			return DependencyResult::failure( std::move( report ) );

		if ( topoOrder.size() > cfg_.maxFeatures ) {
			FeatureGraphDiagnostic d{};
			d.severity = FeatureGraphDiagnosticSeverity::Error;
			d.code = FeatureGraphErrorCode::FeatureLimitExceeded;
			d.feature = "<closure>";
			d.rawMessage = "Transitive feature closure size (" + std::to_string( topoOrder.size() ) +
						   ") exceeds configured max_features (" + std::to_string( cfg_.maxFeatures ) + ")";
			d.fixHint = "Raise max_features in Engine/Config/Build/feature_shader_graph_config.json";
			(void)emitDiag( std::move( d ) );
			return DependencyResult::failure( std::move( report ) );
		}

		// Compute full transitive reverse dependents for crisp error attribution.
		std::unordered_map<std::string, std::vector<std::string>> reverseDependents;
		for ( const auto& fid : topoOrder ) {
			std::vector<std::string> transDeps;
			std::vector<std::string> queue;
			std::unordered_set<std::string> seen;
			if ( auto it = directDependents.find( fid ); it != directDependents.end() ) {
				for ( const auto& d : it->second ) {
					if ( seen.insert( d ).second )
						queue.push_back( d );
				}
			}
			for ( size_t qi = 0u; qi < queue.size(); ++qi ) {
				const std::string cur = queue[qi];
				transDeps.push_back( cur );
				if ( auto it = directDependents.find( cur ); it != directDependents.end() ) {
					for ( const auto& next : it->second ) {
						if ( seen.insert( next ).second )
							queue.push_back( next );
					}
				}
			}
			std::sort( transDeps.begin(), transDeps.end() );
			reverseDependents.emplace( fid, std::move( transDeps ) );
		}

		return DependencyResult::success(
			Dependencies{ std::move( roots ), std::move( topoOrder ), std::move( reverseDependents ) } );
	}

private:
	[[nodiscard]] FeatureResolveResult resolveImpl( const FeatureCartridgeRegistry& registry,
													std::span<const std::string> selectedFeatures,
													const FeatureValidationEnvironment& env,
													bool skipSymbolChecks ) const {
		if ( !cfg_.enabled ) {
			ResolvedFeatureBundle bypass{};
			bypass.disabledBypass = true;
			return FeatureResolveResult::success( std::move( bypass ) );
		}

		const uint64_t t0Ns = detail::monotonicNowNs();
		FeatureGraphDiagnosticReport report{};

		auto emitDiag = emitTo( report );
		auto linked = dependencies( registry, selectedFeatures );
		if ( !linked )
			return FeatureResolveResult::failure( std::move( linked ).error() );
		auto dependencyPlan = std::move( linked ).value();
		const auto& roots = dependencyPlan.roots;
		const auto& topoOrder = dependencyPlan.topoOrder;
		auto& reverseDependents = dependencyPlan.reverseDependents;

		// Per-feature symbol and binding cap enforcement.
		for ( const auto& fid : topoOrder ) {
			const FeatureCartridgeSpec& c = *registry.find( fid );
			const size_t totalSyms = c.exportedSymbols.size() + c.requiredSymbols.size();
			if ( totalSyms > cfg_.maxSymbolsPerFeature ) {
				FeatureGraphDiagnostic d{};
				d.severity = FeatureGraphDiagnosticSeverity::Error;
				d.code = FeatureGraphErrorCode::SymbolLimitExceeded;
				d.feature = fid;
				d.file = c.sourceFile;
				d.line = c.sourceLine;
				d.column = 1u;
				d.rawMessage = "Feature '" + fid + "' declares " + std::to_string( totalSyms ) +
							   " symbols, exceeding max_symbols_per_feature (" +
							   std::to_string( cfg_.maxSymbolsPerFeature ) + ")";
				d.fixHint = "Split cartridge '" + fid + "' or increase max_symbols_per_feature in config";
				(void)emitDiag( std::move( d ) );
			}
			const size_t totalBindings = c.bufferBindings.size() + c.textureBindings.size();
			if ( totalBindings > cfg_.maxBindingsPerFeature ) {
				FeatureGraphDiagnostic d{};
				d.severity = FeatureGraphDiagnosticSeverity::Error;
				d.code = FeatureGraphErrorCode::BindingLimitExceeded;
				d.feature = fid;
				d.file = c.sourceFile;
				d.line = c.sourceLine;
				d.column = 1u;
				d.rawMessage = "Feature '" + fid + "' declares " + std::to_string( totalBindings ) +
							   " bindings, exceeding max_bindings_per_feature (" +
							   std::to_string( cfg_.maxBindingsPerFeature ) + ")";
				d.fixHint = "Consolidate bindings in '" + fid + "' or increase max_bindings_per_feature in config";
				(void)emitDiag( std::move( d ) );
			}
		}

		// Exported symbol ODR collision check + strict shaderSource body verification.
		struct SymbolOwner {
			std::string featureId{};
			std::string file{};
			uint32_t line = 1u;
		};
		std::unordered_map<std::string, SymbolOwner> symbolOwners;
		std::unordered_map<std::string, size_t> brokenBodyDiagIndex;

		for ( const auto& fid : topoOrder ) {
			const FeatureCartridgeSpec& c = *registry.find( fid );
			for ( const std::string& sym : c.exportedSymbols ) {
				if ( sym.empty() )
					continue;
				if ( const auto it = symbolOwners.find( sym ); it != symbolOwners.end() ) {
					if ( !skipSymbolChecks ) {
						FeatureGraphDiagnostic d{};
						d.severity = FeatureGraphDiagnosticSeverity::Error;
						d.code = FeatureGraphErrorCode::DuplicateExportedSymbolOdr;
						d.feature = fid;
						d.dependentFeatures = { it->second.featureId };
						d.file = c.sourceFile;
						d.line = c.sourceLine;
						d.column = 1u;
						d.symbol = sym;
						d.rawMessage = "ODR collision: symbol '" + sym + "' is exported by both '" +
									   it->second.featureId + "' (" + it->second.file + ":" +
									   std::to_string( it->second.line ) + ") and '" + fid + "' (" + c.sourceFile +
									   ":" + std::to_string( c.sourceLine ) + ")";
						d.fixHint = "Remove duplicate definition of '" + sym + "' from '" + fid +
									"' and depend on '" + it->second.featureId + "' instead";
						(void)emitDiag( std::move( d ) );
					}
					continue;
				}
				symbolOwners.emplace( sym, SymbolOwner{ fid, c.sourceFile, c.sourceLine } );

				if ( !skipSymbolChecks && cfg_.strictSymbolBodyVerification &&
					 !fsg_detail::sourceDefinesSymbol( c.shaderSource, sym ) ) {
					FeatureGraphDiagnostic d{};
					d.severity = FeatureGraphDiagnosticSeverity::Error;
					d.code = FeatureGraphErrorCode::DeclaredSymbolMissingInSource;
					d.feature = fid;
					d.dependentFeatures = reverseDependents[fid];
					d.file = c.sourceFile;
					d.line = c.sourceLine;
					d.column = 1u;
					d.symbol = sym;
					d.rawMessage = "Exported symbol '" + sym + "' declared by feature '" + fid +
								   "' is missing its definition in shaderSource (" + c.sourceFile + ":" +
								   std::to_string( c.sourceLine ) + ")";
					std::string depList;
					for ( size_t k = 0u; k < d.dependentFeatures.size(); ++k ) {
						if ( k > 0u )
							depList += ", ";
						depList += d.dependentFeatures[k];
					}
					d.fixHint = "Restore definition of '" + sym + "' in feature '" + fid + "' (" + c.sourceFile +
								":" + std::to_string( c.sourceLine ) + ")" +
								( depList.empty() ? std::string{} : ( " required by: " + depList ) );
					const size_t idx = emitDiag( std::move( d ) );
					brokenBodyDiagIndex.emplace( sym, idx );
				}
			}
		}

		// Required symbol verification (collapsing cascades from deleted exported symbols).
		if ( !skipSymbolChecks ) {
			for ( const auto& fid : topoOrder ) {
				const FeatureCartridgeSpec& c = *registry.find( fid );
				for ( const std::string& reqSym : c.requiredSymbols ) {
					if ( reqSym.empty() )
						continue;
					if ( const auto brokenIt = brokenBodyDiagIndex.find( reqSym );
						 brokenIt != brokenBodyDiagIndex.end() ) {
						if ( cfg_.deduplicateCascadedDiagnostics ) {
							++report.totalRawCount;
							++report.deduplicatedCount;
							if ( brokenIt->second < report.diagnostics.size() ) {
								auto& rootDiag = report.diagnostics[brokenIt->second];
								fsg_detail::appendUniqueSorted( rootDiag.dependentFeatures, fid );
								++rootDiag.collapsedCascadeCount;
							}
							continue;
						}
					}
					if ( !symbolOwners.contains( reqSym ) ) {
						FeatureGraphDiagnostic d{};
						d.severity = FeatureGraphDiagnosticSeverity::Error;
						d.code = FeatureGraphErrorCode::MissingRequiredSymbol;
						d.feature = fid;
						d.file = c.sourceFile;
						d.line = c.sourceLine;
						d.column = 1u;
						d.symbol = reqSym;
						d.rawMessage = "Feature '" + fid + "' requires symbol '" + reqSym +
									   "', which is not exported by any active feature in its dependency closure";
						d.fixHint = "Add the feature cartridge exporting '" + reqSym +
									"' to dependsOnFeatures of '" + fid + "' or define '" + reqSym + "'";
						(void)emitDiag( std::move( d ) );
					}
				}
			}
		}

		// Buffer, Texture, and [[function_constant]] slot collision checks.
		struct SlotClaim {
			std::string featureId{};
			std::string bindingName{};
			std::string file{};
			uint32_t line = 1u;
		};
		std::map<std::pair<std::string, uint32_t>, SlotClaim> bufferSlots;
		std::map<std::pair<std::string, uint32_t>, SlotClaim> textureSlots;
		std::map<uint32_t, SlotClaim> funcConstSlots;

		if ( cfg_.strictSlotCollisionCheck ) {
			for ( const auto& fid : topoOrder ) {
				const FeatureCartridgeSpec& c = *registry.find( fid );
				for ( const auto& b : c.bufferBindings ) {
					const std::string stage = b.stageName.empty() ? c.renderStageName : b.stageName;
					const auto key = std::make_pair( stage, b.slotIndex );
					if ( const auto it = bufferSlots.find( key ); it != bufferSlots.end() ) {
						FeatureGraphDiagnostic d{};
						d.severity = FeatureGraphDiagnosticSeverity::Error;
						d.code = FeatureGraphErrorCode::BufferSlotCollision;
						d.feature = fid;
						d.dependentFeatures = { it->second.featureId };
						d.file = c.sourceFile;
						d.line = c.sourceLine;
						d.column = 1u;
						d.symbol = "buffer(" + std::to_string( b.slotIndex ) + ")";
						d.rawMessage = "Buffer slot collision on stage '" + stage + "' [[buffer(" +
									   std::to_string( b.slotIndex ) + ")]]: claimed by '" + it->second.featureId +
									   "' (" + it->second.bindingName + ", " + it->second.file + ":" +
									   std::to_string( it->second.line ) + ") and '" + fid + "' (" + b.name + ", " +
									   c.sourceFile + ":" + std::to_string( c.sourceLine ) + ")";
						d.fixHint = "Reassign buffer slot index for '" + b.name + "' in '" + fid +
									"' to a free slot in stage '" + stage + "'";
						(void)emitDiag( std::move( d ) );
					} else {
						bufferSlots.emplace( key, SlotClaim{ fid, b.name, c.sourceFile, c.sourceLine } );
					}
				}
				for ( const auto& tx : c.textureBindings ) {
					const std::string stage = tx.stageName.empty() ? c.renderStageName : tx.stageName;
					const auto key = std::make_pair( stage, tx.slotIndex );
					if ( const auto it = textureSlots.find( key ); it != textureSlots.end() ) {
						FeatureGraphDiagnostic d{};
						d.severity = FeatureGraphDiagnosticSeverity::Error;
						d.code = FeatureGraphErrorCode::TextureSlotCollision;
						d.feature = fid;
						d.dependentFeatures = { it->second.featureId };
						d.file = c.sourceFile;
						d.line = c.sourceLine;
						d.column = 1u;
						d.symbol = "texture(" + std::to_string( tx.slotIndex ) + ")";
						d.rawMessage = "Texture slot collision on stage '" + stage + "' [[texture(" +
									   std::to_string( tx.slotIndex ) + ")]]: claimed by '" + it->second.featureId +
									   "' (" + it->second.bindingName + ", " + it->second.file + ":" +
									   std::to_string( it->second.line ) + ") and '" + fid + "' (" + tx.name + ", " +
									   c.sourceFile + ":" + std::to_string( c.sourceLine ) + ")";
						d.fixHint = "Reassign texture slot index for '" + tx.name + "' in '" + fid +
									"' to a free slot in stage '" + stage + "'";
						(void)emitDiag( std::move( d ) );
					} else {
						textureSlots.emplace( key, SlotClaim{ fid, tx.name, c.sourceFile, c.sourceLine } );
					}
				}
				for ( const auto& fc : c.functionConstants ) {
					if ( const auto it = funcConstSlots.find( fc.index ); it != funcConstSlots.end() ) {
						FeatureGraphDiagnostic d{};
						d.severity = FeatureGraphDiagnosticSeverity::Error;
						d.code = FeatureGraphErrorCode::FunctionConstantSlotCollision;
						d.feature = fid;
						d.dependentFeatures = { it->second.featureId };
						d.file = c.sourceFile;
						d.line = c.sourceLine;
						d.column = 1u;
						d.symbol = "function_constant(" + std::to_string( fc.index ) + ")";
						d.rawMessage = "Function constant index collision on [[function_constant(" +
									   std::to_string( fc.index ) + ")]]: claimed by '" + it->second.featureId +
									   "' (" + it->second.bindingName + ") and '" + fid + "' (" + fc.name + ")";
						d.fixHint = "Assign a distinct [[function_constant]] index to '" + fc.name + "' in '" + fid +
									"'";
						(void)emitDiag( std::move( d ) );
					} else {
						funcConstSlots.emplace( fc.index, SlotClaim{ fid, fc.name, c.sourceFile, c.sourceLine } );
					}
				}
			}
		}

		// Config keys, POD ABI strides, and required framework verification.
		std::unordered_map<std::string, engine::core::ConfigValue> parsedConfigCache;
		for ( const auto& fid : topoOrder ) {
			const FeatureCartridgeSpec& c = *registry.find( fid );

			// Config keys validation.
			if ( env.enforceConfigKeys && !c.requiredConfigKeys.empty() ) {
				const std::string& modPath = c.configModulePath;
				if ( modPath.empty() ) {
					FeatureGraphDiagnostic d{};
					d.severity = FeatureGraphDiagnosticSeverity::Error;
					d.code = FeatureGraphErrorCode::MissingRequiredConfigKey;
					d.feature = fid;
					d.file = c.sourceFile;
					d.line = c.sourceLine;
					d.column = 1u;
					d.symbol = c.requiredConfigKeys.front();
					d.rawMessage = "Feature '" + fid + "' declares requiredConfigKeys without configModulePath";
					d.fixHint = "Set configModulePath on feature cartridge '" + fid + "'";
					(void)emitDiag( std::move( d ) );
				} else {
					const engine::core::ConfigObject* cfgObj = nullptr;
					auto cacheIt = parsedConfigCache.find( modPath );
					if ( cacheIt != parsedConfigCache.end() && cacheIt->second.isObject() ) {
						cfgObj = &cacheIt->second.asObject();
					} else {
						std::optional<engine::core::ConfigResult<engine::core::ConfigValue>> parsed;
						if ( const auto inl = env.inlineConfigJsonByModule.find( modPath );
							 inl != env.inlineConfigJsonByModule.end() ) {
							parsed = engine::core::parseConfigJson( inl->second, modPath );
						} else if ( !env.configRoot.empty() ) {
							std::error_code ec;
							const std::filesystem::path direct = env.configRoot / modPath;
							if ( std::filesystem::is_regular_file( direct, ec ) && !ec ) {
								parsed = engine::core::parseConfigFile( direct );
							} else {
								auto resolved = engine::core::detail::resolveMirroredConfigPathResult(
									"Engine", modPath, env.configRoot );
								if ( resolved && std::filesystem::is_regular_file( resolved.value(), ec ) && !ec ) {
									parsed = engine::core::parseConfigFile( resolved.value() );
								}
							}
						}

						if ( !parsed.has_value() ) {
							FeatureGraphDiagnostic d{};
							d.severity = FeatureGraphDiagnosticSeverity::Error;
							d.code = FeatureGraphErrorCode::MissingRequiredConfigKey;
							d.feature = fid;
							d.file = c.sourceFile;
							d.line = c.sourceLine;
							d.column = 1u;
							d.symbol = modPath;
							d.rawMessage = "Config module '" + modPath + "' required by feature '" + fid +
										   "' was not found in validation environment";
							d.fixHint = "Create mirrored Engine config for '" + modPath +
										"' or supply it in FeatureValidationEnvironment::inlineConfigJsonByModule";
							(void)emitDiag( std::move( d ) );
						} else if ( !parsed.value() || !parsed.value().value().isObject() ) {
							FeatureGraphDiagnostic d{};
							d.severity = FeatureGraphDiagnosticSeverity::Error;
							d.code = FeatureGraphErrorCode::ConfigParseOrTypeError;
							d.feature = fid;
							d.file = c.sourceFile;
							d.line = c.sourceLine;
							d.column = 1u;
							d.symbol = modPath;
							d.rawMessage = !parsed.value()
											   ? ( "Failed parsing config '" + modPath +
												   "': " + parsed.value().error().format() )
											   : ( "Config module '" + modPath + "' root JSON value must be an object" );
							d.fixHint = "Fix RFC 8259 JSON syntax in config module '" + modPath + "'";
							(void)emitDiag( std::move( d ) );
						} else {
							auto ins =
								parsedConfigCache.emplace( modPath, std::move( parsed.value() ).value() );
							cfgObj = &ins.first->second.asObject();
						}
					}

					if ( cfgObj != nullptr ) {
						for ( const std::string& leafKey : c.requiredConfigKeys ) {
							if ( !fsg_detail::configObjectHasKeyPath( *cfgObj, leafKey ) ) {
								FeatureGraphDiagnostic d{};
								d.severity = FeatureGraphDiagnosticSeverity::Error;
								d.code = FeatureGraphErrorCode::MissingRequiredConfigKey;
								d.feature = fid;
								d.file = c.sourceFile;
								d.line = c.sourceLine;
								d.column = 1u;
								d.symbol = modPath + ":" + leafKey;
								d.rawMessage = "Required config key '" + leafKey + "' is missing from config module '" +
											   modPath + "' (required by feature '" + fid + "')";
								d.fixHint = "Add key '" + leafKey + "' to config module '" + modPath +
											"' and its C++ ConfigReader schema";
								(void)emitDiag( std::move( d ) );
							}
						}
					}
				}
			}

			// POD ABI struct & buffer binding stride verification.
			if ( env.enforceAbiStrides ) {
				if ( !c.podAbiStructName.empty() && c.podAbiSizeBytes > 0u ) {
					if ( const auto hostIt = env.hostAbiStructSizes.find( c.podAbiStructName );
						 hostIt != env.hostAbiStructSizes.end() && hostIt->second != c.podAbiSizeBytes ) {
						FeatureGraphDiagnostic d{};
						d.severity = FeatureGraphDiagnosticSeverity::Error;
						d.code = FeatureGraphErrorCode::AbiStrideMismatch;
						d.feature = fid;
						d.file = c.sourceFile;
						d.line = c.sourceLine;
						d.column = 1u;
						d.symbol = c.podAbiStructName;
						d.rawMessage = "POD ABI size mismatch for '" + c.podAbiStructName + "' in feature '" + fid +
									   "': cartridge declares " + std::to_string( c.podAbiSizeBytes ) +
									   " bytes, host C++ sizeof is " + std::to_string( hostIt->second ) + " bytes";
						d.fixHint = "Align GPU/host layout of '" + c.podAbiStructName +
									"' and verify static_assert(sizeof(" + c.podAbiStructName + ") == " +
									std::to_string( c.podAbiSizeBytes ) + ")";
						(void)emitDiag( std::move( d ) );
					}
				}
				for ( const auto& b : c.bufferBindings ) {
					if ( b.expectedStrideBytes == 0u )
						continue;
					if ( !b.structTypeName.empty() && b.structTypeName == c.podAbiStructName &&
						 c.podAbiSizeBytes > 0u && b.expectedStrideBytes != c.podAbiSizeBytes ) {
						FeatureGraphDiagnostic d{};
						d.severity = FeatureGraphDiagnosticSeverity::Error;
						d.code = FeatureGraphErrorCode::AbiStrideMismatch;
						d.feature = fid;
						d.file = c.sourceFile;
						d.line = c.sourceLine;
						d.column = 1u;
						d.symbol = b.structTypeName;
						d.rawMessage = "Buffer binding '" + b.name + "' (slot " + std::to_string( b.slotIndex ) +
									   ") stride (" + std::to_string( b.expectedStrideBytes ) +
									   " B) disagrees with podAbiSizeBytes (" + std::to_string( c.podAbiSizeBytes ) +
									   " B) for '" + b.structTypeName + "'";
						d.fixHint = "Update expectedStrideBytes on buffer binding '" + b.name + "' to " +
									std::to_string( c.podAbiSizeBytes );
						(void)emitDiag( std::move( d ) );
					}
					if ( !b.structTypeName.empty() ) {
						if ( const auto hostIt = env.hostAbiStructSizes.find( b.structTypeName );
							 hostIt != env.hostAbiStructSizes.end() && hostIt->second != b.expectedStrideBytes ) {
							FeatureGraphDiagnostic d{};
							d.severity = FeatureGraphDiagnosticSeverity::Error;
							d.code = FeatureGraphErrorCode::AbiStrideMismatch;
							d.feature = fid;
							d.file = c.sourceFile;
							d.line = c.sourceLine;
							d.column = 1u;
							d.symbol = b.structTypeName;
							d.rawMessage = "Buffer binding '" + b.name + "' expects stride " +
										   std::to_string( b.expectedStrideBytes ) + " B for '" + b.structTypeName +
										   "', but host C++ sizeof is " + std::to_string( hostIt->second ) + " B";
							d.fixHint = "Synchronize buffer stride of '" + b.structTypeName + "' between C++ and MSL";
							(void)emitDiag( std::move( d ) );
						}
					}
				}
			}

			// Required framework verification.
			if ( env.enforceFrameworks ) {
				for ( const std::string& fw : c.requiredFrameworks ) {
					if ( !env.availableFrameworks.contains( fw ) ) {
						FeatureGraphDiagnostic d{};
						d.severity = FeatureGraphDiagnosticSeverity::Error;
						d.code = FeatureGraphErrorCode::MissingRequiredFramework;
						d.feature = fid;
						d.file = c.sourceFile;
						d.line = c.sourceLine;
						d.column = 1u;
						d.symbol = fw;
						d.rawMessage = "Feature '" + fid + "' requires framework/library '" + fw +
									   "', which is not linked in the current target";
						d.fixHint = "Add '-framework " + fw + "' (or '-l" + fw + "') to link flags for '" + fid + "'";
						(void)emitDiag( std::move( d ) );
					}
				}
			}
		}

		if ( report.hasErrors() )
			return FeatureResolveResult::failure( std::move( report ) );

		// Build ResolvedFeatureBundle with deterministic topological order, #line directives,
		// bidirectional SourceMap, MTLDynamicLibrary split sources, and SHA-256 bundleActionKey.
		ResolvedFeatureBundle bundle{};
		bundle.requestedFeatures = roots;
		bundle.resolvedTopoOrder = topoOrder;
		bundle.reverseDependents = std::move( reverseDependents );
		bundle.sourceMap.virtualGeneratedFile = "<orra_feature_bundle.metal>";

		for ( const auto& [sym, owner] : symbolOwners )
			bundle.symbolToOwnerFeature.emplace( sym, owner.featureId );

		std::set<std::string> frameworkSet;
		std::set<std::string> fieldBusPortSet;
		std::set<std::pair<std::string, std::string>> configKeySet;

		for ( const auto& fid : topoOrder ) {
			const FeatureCartridgeSpec& c = *registry.find( fid );
			bundle.featureOrigins.emplace( fid, std::make_pair( c.sourceFile, c.sourceLine ) );
			for ( const auto& fw : c.requiredFrameworks )
				frameworkSet.insert( fw );
			for ( const auto& port : c.physicalFieldBusPorts )
				fieldBusPortSet.insert( port );
			for ( const auto& k : c.requiredConfigKeys )
				configKeySet.emplace( c.configModulePath, k );
			for ( const auto& fc : c.functionConstants )
				bundle.activeFunctionConstants.push_back( ResolvedFunctionConstant{ fid, fc } );
			for ( const auto& b : c.bufferBindings ) {
				bundle.bindingManifest.push_back( ResolvedBindingEntry{
					fid,
					b.stageName.empty() ? c.renderStageName : b.stageName,
					b.slotIndex,
					b.name,
					b.accessMode,
					b.expectedStrideBytes,
					b.structTypeName,
					false,
				} );
			}
			for ( const auto& tx : c.textureBindings ) {
				bundle.bindingManifest.push_back( ResolvedBindingEntry{
					fid,
					tx.stageName.empty() ? c.renderStageName : tx.stageName,
					tx.slotIndex,
					tx.name,
					tx.accessMode,
					tx.expectedStrideBytes,
					tx.structTypeName,
					true,
				} );
			}
		}

		bundle.requiredFrameworks.assign( frameworkSet.begin(), frameworkSet.end() );
		bundle.physicalFieldBusPorts.assign( fieldBusPortSet.begin(), fieldBusPortSet.end() );
		bundle.requiredConfigKeys.assign( configKeySet.begin(), configKeySet.end() );
		std::sort( bundle.activeFunctionConstants.begin(), bundle.activeFunctionConstants.end(),
				   []( const ResolvedFunctionConstant& a, const ResolvedFunctionConstant& b ) {
					   if ( a.spec.index != b.spec.index )
						   return a.spec.index < b.spec.index;
					   return a.spec.name < b.spec.name;
				   } );

		// Emit composed Metal 3.1 source + exact line-accurate bidirectional SourceMap.
		std::ostringstream composed;
		uint32_t genLine = 1u;
		auto appendGenLine = [&]( std::string_view lineText ) {
			composed << lineText << '\n';
			++genLine;
		};

		appendGenLine( "// Auto-generated by OrraMetal FeatureShaderGraph (deterministic topological order)" );
		appendGenLine( "#include <metal_stdlib>" );
		appendGenLine( "using namespace metal;" );

		if ( cfg_.enableFunctionConstantSpecialization && !bundle.activeFunctionConstants.empty() ) {
			for ( const auto& rfc : bundle.activeFunctionConstants ) {
				const FeatureCartridgeSpec& owner = *registry.find( rfc.featureId );
				if ( cfg_.enableSourceMapLineDirectives ) {
					appendGenLine( "#line " + std::to_string( owner.sourceLine ) + " \"" +
								   fsg_detail::escapeLineDirectivePath( owner.sourceFile ) + "\"" );
				}
				bundle.sourceMap.entries.push_back( SourceMapEntry{
					genLine,
					rfc.featureId,
					owner.sourceFile,
					owner.sourceLine,
					rfc.spec.name,
				} );
				appendGenLine( "constant " + std::string( functionConstantMslTypeName( rfc.spec.type ) ) + " " +
							   rfc.spec.name + " [[function_constant(" + std::to_string( rfc.spec.index ) + ")]];" );
			}
		}

		bool hasDynamicHelpers = false;
		bool hasEntryModules = false;
		for ( const auto& fid : topoOrder ) {
			const FeatureCartridgeSpec& c = *registry.find( fid );
			if ( c.exportAsDynamicLibrary )
				hasDynamicHelpers = true;
			else
				hasEntryModules = true;

			appendGenLine( "// --- feature: " + fid + " (" + c.sourceFile + ":" + std::to_string( c.sourceLine ) +
						   ") ---" );
			if ( cfg_.enableSourceMapLineDirectives ) {
				appendGenLine( "#line " + std::to_string( c.sourceLine ) + " \"" +
							   fsg_detail::escapeLineDirectivePath( c.sourceFile ) + "\"" );
			}

			const auto lines = fsg_detail::splitLinesView( c.shaderSource );
			std::string activeHint = c.exportedSymbols.empty() ? fid : c.exportedSymbols.front();
			for ( size_t k = 0u; k < lines.size(); ++k ) {
				for ( const auto& sym : c.exportedSymbols ) {
					if ( !sym.empty() && lines[k].find( sym ) != std::string_view::npos ) {
						activeHint = sym;
						break;
					}
				}
				bundle.sourceMap.entries.push_back( SourceMapEntry{
					genLine,
					fid,
					c.sourceFile,
					c.sourceLine + static_cast<uint32_t>( k ),
					activeHint,
				} );
				appendGenLine( lines[k] );
			}
		}
		bundle.composedMetalSource = composed.str();

		// Optionally emit Metal 3.1 MTLDynamicLibrary split sources when helper cartridges opt in.
		if ( cfg_.enableDynamicLibraryLinking && hasDynamicHelpers && hasEntryModules ) {
			std::ostringstream dynSrc;
			dynSrc << "#include <metal_stdlib>\nusing namespace metal;\n";
			std::ostringstream entrySrc;
			entrySrc << "#include <metal_stdlib>\nusing namespace metal;\n";

			if ( cfg_.enableFunctionConstantSpecialization ) {
				for ( const auto& rfc : bundle.activeFunctionConstants ) {
					entrySrc << "constant " << functionConstantMslTypeName( rfc.spec.type ) << ' ' << rfc.spec.name
							 << " [[function_constant(" << rfc.spec.index << ")]];\n";
				}
			}

			for ( const auto& fid : topoOrder ) {
				const FeatureCartridgeSpec& c = *registry.find( fid );
				if ( c.exportAsDynamicLibrary ) {
					if ( !c.dynamicLibraryDecls.empty() ) {
						dynSrc << c.dynamicLibraryDecls << '\n';
						entrySrc << c.dynamicLibraryDecls << '\n';
					}
					if ( cfg_.enableSourceMapLineDirectives ) {
						dynSrc << "#line " << c.sourceLine << " \""
							   << fsg_detail::escapeLineDirectivePath( c.sourceFile ) << "\"\n";
					}
					dynSrc << c.shaderSource << '\n';
				} else {
					if ( cfg_.enableSourceMapLineDirectives ) {
						entrySrc << "#line " << c.sourceLine << " \""
								 << fsg_detail::escapeLineDirectivePath( c.sourceFile ) << "\"\n";
					}
					entrySrc << c.shaderSource << '\n';
				}
			}
			bundle.dynamicLibrarySource = dynSrc.str();
			bundle.entryPointLinkSource = entrySrc.str();
		}

		// Compute deterministic SHA-256 bundleActionKey (+ 64-bit fast key) for OrraDag CAS.
		Sha256 keyHash;
		keyHash.updateString( "OrraMetal.FeatureShaderGraph.BundleKey.v1" );
		keyHash.updateBool( cfg_.enableSourceMapLineDirectives );
		keyHash.updateBool( cfg_.enableFunctionConstantSpecialization );
		keyHash.updateBool( cfg_.enableDynamicLibraryLinking );

		std::vector<std::string> sortedFlags = env.compilerFlags;
		std::sort( sortedFlags.begin(), sortedFlags.end() );
		keyHash.updateU64( static_cast<uint64_t>( sortedFlags.size() ) );
		for ( const auto& flag : sortedFlags )
			keyHash.updateString( flag );

		keyHash.updateU64( static_cast<uint64_t>( topoOrder.size() ) );
		for ( const auto& fid : topoOrder ) {
			const FeatureCartridgeSpec& c = *registry.find( fid );
			keyHash.updateString( c.featureId );
			keyHash.updateString( c.sourceFile );
			keyHash.updateU32( c.sourceLine );
			keyHash.updateString( c.renderStageName );
			keyHash.updateString( c.podAbiStructName );
			keyHash.updateU32( c.podAbiSizeBytes );
			keyHash.updateBool( c.exportAsDynamicLibrary );
			keyHash.updateString( c.shaderSource );
			keyHash.updateString( c.dynamicLibraryDecls );
			keyHash.updateString( c.configModulePath );
			keyHash.updateU64( static_cast<uint64_t>( c.requiredConfigKeys.size() ) );
			for ( const auto& k : c.requiredConfigKeys )
				keyHash.updateString( k );
			keyHash.updateU64( static_cast<uint64_t>( c.bufferBindings.size() ) );
			for ( const auto& b : c.bufferBindings ) {
				keyHash.updateU32( b.slotIndex );
				keyHash.updateString( b.name );
				keyHash.updateU32( static_cast<uint32_t>( b.accessMode ) );
				keyHash.updateU32( b.expectedStrideBytes );
				keyHash.updateString( b.stageName );
				keyHash.updateString( b.structTypeName );
			}
			keyHash.updateU64( static_cast<uint64_t>( c.textureBindings.size() ) );
			for ( const auto& tx : c.textureBindings ) {
				keyHash.updateU32( tx.slotIndex );
				keyHash.updateString( tx.name );
				keyHash.updateU32( static_cast<uint32_t>( tx.accessMode ) );
				keyHash.updateString( tx.stageName );
			}
		}

		keyHash.updateU64( static_cast<uint64_t>( bundle.activeFunctionConstants.size() ) );
		for ( const auto& rfc : bundle.activeFunctionConstants ) {
			keyHash.updateString( rfc.featureId );
			keyHash.updateString( rfc.spec.name );
			keyHash.updateU32( rfc.spec.index );
			fsg_detail::hashFunctionConstantValue( keyHash, rfc.spec.type, rfc.spec.defaultValue );
		}
		keyHash.updateString( bundle.composedMetalSource );

		bundle.bundleActionKey = keyHash.finish();
		std::memcpy( &bundle.bundleActionKey64, bundle.bundleActionKey.bytes.data(),
					 sizeof( bundle.bundleActionKey64 ) );
		bundle.resolveElapsedMs = static_cast<double>( detail::monotonicNowNs() - t0Ns ) * 1e-6;
		return FeatureResolveResult::success( std::move( bundle ) );
	}

public:
	explicit FeatureGraphResolver( const FeatureShaderGraphConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	void configure( const FeatureShaderGraphConfig& cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const FeatureShaderGraphConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] FeatureResolveResult resolve( const FeatureCartridgeRegistry& registry,
												std::span<const std::string> selectedFeatures,
												const FeatureValidationEnvironment& env = {} ) const {
		return resolveImpl( registry, selectedFeatures, env, false );
	}

	[[nodiscard]] FeatureResolveResult resolve( const FeatureCartridgeRegistry& registry,
												const std::vector<std::string>& selectedFeatures,
												const FeatureValidationEnvironment& env = {} ) const {
		return resolveImpl( registry, std::span<const std::string>( selectedFeatures ), env, false );
	}

	// Composes a bundle bypassing pre-compile symbol checks specifically for feeding broken shaders
	// into the live Metal compiler to verify DiagnosticRemapper round-trip accuracy.
	[[nodiscard]] FeatureResolveResult
	composeUncheckedForDiagnosticProbe( const FeatureCartridgeRegistry& registry,
										std::span<const std::string> selectedFeatures,
										const FeatureValidationEnvironment& env = {} ) const {
		return resolveImpl( registry, selectedFeatures, env, true );
	}
};

// ============================================================================
// 3. Bidirectional Compiler Diagnostic Remapper (Terminal + --format=json)
// ============================================================================

class DiagnosticRemapper {
	FeatureShaderGraphConfig cfg_{};

	struct ParsedCompilerLine {
		std::string file{};
		uint32_t line = 0u;
		uint32_t col = 0u;
		FeatureGraphDiagnosticSeverity severity = FeatureGraphDiagnosticSeverity::Error;
		bool isNote = false;
		std::string message{};
	};

	[[nodiscard]] static std::optional<ParsedCompilerLine> parseDiagnosticLine( std::string_view line ) {
		struct SevToken {
			std::string_view marker{};
			FeatureGraphDiagnosticSeverity sev = FeatureGraphDiagnosticSeverity::Error;
			bool isNote = false;
		};
		static constexpr std::array<SevToken, 4> kMarkers = { {
			{ ": fatal error: ", FeatureGraphDiagnosticSeverity::Error, false },
			{ ": error: ", FeatureGraphDiagnosticSeverity::Error, false },
			{ ": warning: ", FeatureGraphDiagnosticSeverity::Warning, false },
			{ ": note: ", FeatureGraphDiagnosticSeverity::Info, true },
		} };

		size_t markerPos = std::string_view::npos;
		SevToken matched{};
		for ( const auto& m : kMarkers ) {
			const size_t pos = line.find( m.marker );
			if ( pos != std::string_view::npos && ( markerPos == std::string_view::npos || pos < markerPos ) ) {
				markerPos = pos;
				matched = m;
			}
		}
		if ( markerPos == std::string_view::npos )
			return std::nullopt;

		const std::string_view locPart = line.substr( 0u, markerPos );
		const std::string_view msgPart = line.substr( markerPos + matched.marker.size() );

		// Parse trailing :<line>:<col> or :<line> from right to preserve colons in paths.
		const size_t lastColon = locPart.rfind( ':' );
		if ( lastColon == std::string_view::npos )
			return std::nullopt;

		uint32_t lastNum = 0u;
		if ( !fsg_detail::parseUint32Strict( locPart.substr( lastColon + 1u ), lastNum ) )
			return std::nullopt;

		uint32_t lineNum = lastNum;
		uint32_t colNum = 1u;
		std::string_view filePart = locPart.substr( 0u, lastColon );

		const size_t prevColon = filePart.rfind( ':' );
		if ( prevColon != std::string_view::npos ) {
			uint32_t maybeLine = 0u;
			if ( fsg_detail::parseUint32Strict( filePart.substr( prevColon + 1u ), maybeLine ) ) {
				lineNum = maybeLine;
				colNum = lastNum;
				filePart = filePart.substr( 0u, prevColon );
			}
		}

		// Trim leading whitespace on filePart (Metal NSError sometimes prefixes lines).
		while ( !filePart.empty() && ( filePart.front() == ' ' || filePart.front() == '\t' ) )
			filePart.remove_prefix( 1u );

		ParsedCompilerLine out{};
		out.file = std::string( filePart );
		out.line = lineNum;
		out.col = colNum;
		out.severity = matched.sev;
		out.isNote = matched.isNote;
		out.message = std::string( msgPart );
		return out;
	}

public:
	explicit DiagnosticRemapper( const FeatureShaderGraphConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	void configure( const FeatureShaderGraphConfig& cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const FeatureShaderGraphConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] FeatureGraphDiagnosticReport
	remapMetalCompilerOutput( std::string_view rawCompilerOutput, const ResolvedFeatureBundle& bundle ) const {
		if ( !cfg_.enabled ) {
			FeatureGraphDiagnosticReport bypass{};
			bypass.disabledBypass = true;
			return bypass;
		}

		FeatureGraphDiagnosticReport report{};
		const auto lines = fsg_detail::splitLinesView( rawCompilerOutput );

		// Deduplication maps: missing root symbol -> diagnostic index, and (file, line) -> index.
		std::unordered_map<std::string, size_t> rootByMissingSymbol;
		std::map<std::pair<std::string, uint32_t>, size_t> rootByLocation;

		for ( const std::string_view rawLine : lines ) {
			auto parsedOpt = parseDiagnosticLine( rawLine );
			if ( !parsedOpt.has_value() )
				continue;
			const ParsedCompilerLine& p = *parsedOpt;
			if ( p.isNote )
				continue;

			++report.totalRawCount;

			FeatureGraphDiagnostic diag{};
			diag.severity = p.severity;
			diag.code = FeatureGraphErrorCode::MetalCompileError;
			diag.file = p.file;
			diag.line = p.line;
			diag.column = p.col;
			diag.rawMessage = p.message;
			diag.symbol = fsg_detail::extractQuotedSymbol( p.message );

			// Remap through bidirectional SourceMap:
			//   1) If compiler already emitted originalFile via #line, resolve feature/origin directly.
			//   2) Otherwise map generated line (program_source / <orra_feature_bundle.metal>) back.
			const SourceMapEntry* mapped = bundle.sourceMap.findByOriginalLocation( p.file, p.line );
			if ( mapped != nullptr ) {
				diag.feature = mapped->featureId;
				diag.file = mapped->originalFile;
				diag.line = p.line;
				diag.generatedLine = mapped->generatedLine;
				if ( diag.symbol.empty() )
					diag.symbol = mapped->symbolHint;
			} else if ( const SourceMapEntry* genMapped = bundle.sourceMap.mapGeneratedLine( p.line );
						genMapped != nullptr ) {
				diag.feature = genMapped->featureId;
				diag.file = genMapped->originalFile;
				diag.line = genMapped->originalLine;
				diag.generatedLine = genMapped->generatedLine;
				if ( diag.symbol.empty() )
					diag.symbol = genMapped->symbolHint;
			} else {
				diag.feature = "<unknown>";
			}

			if ( const auto revIt = bundle.reverseDependents.find( diag.feature );
				 revIt != bundle.reverseDependents.end() ) {
				diag.dependentFeatures = revIt->second;
			}

			// Attribute root missing-symbol owner and build actionable fix hint.
			const bool missingSymErr = fsg_detail::isMissingSymbolCompilerMessage( p.message );
			std::string providerFeature;
			if ( !diag.symbol.empty() ) {
				if ( const auto ownerIt = bundle.symbolToOwnerFeature.find( diag.symbol );
					 ownerIt != bundle.symbolToOwnerFeature.end() ) {
					providerFeature = ownerIt->second;
				}
			}

			if ( missingSymErr && !diag.symbol.empty() ) {
				if ( !providerFeature.empty() && providerFeature != diag.feature ) {
					std::string originSuffix;
					if ( const auto origIt = bundle.featureOrigins.find( providerFeature );
						 origIt != bundle.featureOrigins.end() ) {
						originSuffix =
							" (" + origIt->second.first + ":" + std::to_string( origIt->second.second ) + ")";
					}
					diag.fixHint = "Symbol '" + diag.symbol + "' is declared by dependency feature '" +
								   providerFeature + "'" + originSuffix +
								   " but missing from compiled body; restore its definition or update '" +
								   diag.feature + "'";
				} else {
					diag.fixHint = "Define or import missing symbol '" + diag.symbol + "' in feature '" +
								   diag.feature + "' (" + diag.file + ":" + std::to_string( diag.line ) + ")";
				}
			} else {
				diag.fixHint = "Inspect feature '" + diag.feature + "' at " + diag.file + ":" +
							   std::to_string( diag.line ) + ":" + std::to_string( diag.column );
			}

			// Collapse cascaded duplicate diagnostics caused by one root missing symbol or same line.
			if ( cfg_.deduplicateCascadedDiagnostics && diag.severity == FeatureGraphDiagnosticSeverity::Error ) {
				if ( missingSymErr && !diag.symbol.empty() ) {
					if ( const auto symIt = rootByMissingSymbol.find( diag.symbol );
						 symIt != rootByMissingSymbol.end() ) {
						++report.deduplicatedCount;
						auto& rootDiag = report.diagnostics[symIt->second];
						++rootDiag.collapsedCascadeCount;
						if ( diag.feature != rootDiag.feature )
							fsg_detail::appendUniqueSorted( rootDiag.dependentFeatures, diag.feature );
						continue;
					}
				}
				const auto locKey = std::make_pair( diag.file, diag.line );
				if ( const auto locIt = rootByLocation.find( locKey ); locIt != rootByLocation.end() ) {
					++report.deduplicatedCount;
					++report.diagnostics[locIt->second].collapsedCascadeCount;
					continue;
				}
			}

			if ( report.diagnostics.size() >= cfg_.maxDiagnosticsEmitted ) {
				report.truncatedByMaxDiagnostics = true;
				continue;
			}

			const size_t insertedIdx = report.diagnostics.size();
			if ( diag.severity == FeatureGraphDiagnosticSeverity::Error ) {
				if ( missingSymErr && !diag.symbol.empty() )
					rootByMissingSymbol.emplace( diag.symbol, insertedIdx );
				rootByLocation.emplace( std::make_pair( diag.file, diag.line ), insertedIdx );
			}
			report.diagnostics.push_back( std::move( diag ) );
		}

		return report;
	}

	[[nodiscard]] static std::string formatTerminal( const FeatureGraphDiagnosticReport& report ) {
		std::ostringstream oss;
		for ( size_t i = 0u; i < report.diagnostics.size(); ++i ) {
			const auto& d = report.diagnostics[i];
			if ( i > 0u )
				oss << '\n';
			oss << '[' << featureGraphSeverityName( d.severity ) << "][" << featureGraphErrorCodeName( d.code ) << "] ";
			if ( !d.file.empty() ) {
				oss << d.file;
				if ( d.line > 0u ) {
					oss << ':' << d.line;
					if ( d.column > 0u )
						oss << ':' << d.column;
				}
			} else {
				oss << "<no-file>";
			}
			oss << "\n  feature: " << ( d.feature.empty() ? "<none>" : d.feature );
			if ( !d.dependentFeatures.empty() ) {
				oss << "\n  dependents: ";
				for ( size_t k = 0u; k < d.dependentFeatures.size(); ++k ) {
					if ( k > 0u )
						oss << ", ";
					oss << d.dependentFeatures[k];
				}
			}
			if ( !d.symbol.empty() )
				oss << "\n  symbol: " << d.symbol;
			oss << "\n  message: " << d.rawMessage;
			if ( !d.fixHint.empty() )
				oss << "\n  fix: " << d.fixHint;
			if ( d.collapsedCascadeCount > 0u )
				oss << "\n  collapsed_cascades: " << d.collapsedCascadeCount;
			oss << '\n';
		}
		if ( report.truncatedByMaxDiagnostics )
			oss << "... (truncated to configured max_diagnostics_emitted)\n";
		return oss.str();
	}

	// Emits strict RFC 8259 JSON matching --format=json schema:
	//   {severity, code, feature, dependent_features, file, line, col, symbol, raw_message, fix_hint}
	[[nodiscard]] static std::string formatJson( const FeatureGraphDiagnosticReport& report ) {
		std::ostringstream oss;
		oss << "{\n"
			<< "  \"schema_version\": 1,\n"
			<< "  \"total_raw\": " << report.totalRawCount << ",\n"
			<< "  \"deduplicated\": " << report.deduplicatedCount << ",\n"
			<< "  \"truncated\": " << ( report.truncatedByMaxDiagnostics ? "true" : "false" ) << ",\n"
			<< "  \"diagnostics\": [";
		for ( size_t i = 0u; i < report.diagnostics.size(); ++i ) {
			const auto& d = report.diagnostics[i];
			if ( i > 0u )
				oss << ',';
			oss << "\n    {\n";
			oss << "      \"severity\": ";
			detail::appendJsonEscaped( oss, featureGraphSeverityName( d.severity ) );
			oss << ",\n      \"code\": ";
			detail::appendJsonEscaped( oss, featureGraphErrorCodeName( d.code ) );
			oss << ",\n      \"feature\": ";
			detail::appendJsonEscaped( oss, d.feature );
			oss << ",\n      \"dependent_features\": [";
			for ( size_t k = 0u; k < d.dependentFeatures.size(); ++k ) {
				if ( k > 0u )
					oss << ", ";
				detail::appendJsonEscaped( oss, d.dependentFeatures[k] );
			}
			oss << "],\n      \"file\": ";
			detail::appendJsonEscaped( oss, d.file );
			oss << ",\n      \"line\": " << d.line;
			oss << ",\n      \"col\": " << d.column;
			oss << ",\n      \"symbol\": ";
			detail::appendJsonEscaped( oss, d.symbol );
			oss << ",\n      \"raw_message\": ";
			detail::appendJsonEscaped( oss, d.rawMessage );
			oss << ",\n      \"fix_hint\": ";
			detail::appendJsonEscaped( oss, d.fixHint );
			oss << "\n    }";
		}
		if ( !report.diagnostics.empty() )
			oss << "\n  ";
		oss << "]\n}\n";
		return oss.str();
	}
};

// ============================================================================
// 4. Tri-Mode Header Hygiene & ODR Pre-Flight Analyzer
// ============================================================================

class HeaderHygieneScanner {
	FeatureShaderGraphConfig cfg_{};

	enum class GuardState : uint8_t {
		Neutral = 0u,
		TrueBranch = 1u,
		FalseBranch = 2u,
	};

	[[nodiscard]] static GuardState classifyPreprocGuard( std::string_view directive, std::string_view expr,
														  std::string_view macroName ) noexcept {
		if ( directive == "ifdef" ) {
			return expr.find( macroName ) != std::string_view::npos ? GuardState::TrueBranch : GuardState::Neutral;
		}
		if ( directive == "ifndef" ) {
			return expr.find( macroName ) != std::string_view::npos ? GuardState::FalseBranch : GuardState::Neutral;
		}
		if ( directive == "if" || directive == "elif" ) {
			const size_t pos = expr.find( macroName );
			if ( pos == std::string_view::npos )
				return GuardState::Neutral;
			// Check for "!defined(<macro>)" or "! defined(<macro>)" before macroName.
			const std::string_view prefix = expr.substr( 0u, pos );
			const size_t defPos = prefix.rfind( "defined" );
			if ( defPos != std::string_view::npos ) {
				size_t p = defPos;
				while ( p > 0u && ( prefix[p - 1u] == ' ' || prefix[p - 1u] == '\t' || prefix[p - 1u] == '(' ) )
					--p;
				if ( p > 0u && prefix[p - 1u] == '!' )
					return GuardState::FalseBranch;
				if ( expr.find( "||" ) != std::string_view::npos )
					return GuardState::Neutral;
				return GuardState::TrueBranch;
			}
			// Bare `#if __OBJC__` or `#if !__METAL_VERSION__`
			size_t p = pos;
			while ( p > 0u && ( prefix[p - 1u] == ' ' || prefix[p - 1u] == '\t' || prefix[p - 1u] == '(' ) )
				--p;
			if ( p > 0u && prefix[p - 1u] == '!' )
				return GuardState::FalseBranch;
			if ( expr.find( "||" ) != std::string_view::npos )
				return GuardState::Neutral;
			return GuardState::TrueBranch;
		}
		return GuardState::Neutral;
	}

	static void updateGuardStack( std::vector<GuardState>& stack, std::string_view directive,
								  std::string_view expr, std::string_view macroName ) {
		if ( directive == "if" || directive == "ifdef" || directive == "ifndef" ) {
			stack.push_back( classifyPreprocGuard( directive, expr, macroName ) );
		} else if ( directive == "else" ) {
			if ( !stack.empty() ) {
				if ( stack.back() == GuardState::TrueBranch )
					stack.back() = GuardState::FalseBranch;
				else if ( stack.back() == GuardState::FalseBranch )
					stack.back() = GuardState::TrueBranch;
			}
		} else if ( directive == "elif" ) {
			if ( !stack.empty() )
				stack.back() = classifyPreprocGuard( directive, expr, macroName );
		} else if ( directive == "endif" ) {
			if ( !stack.empty() )
				stack.pop_back();
		}
	}

	[[nodiscard]] static bool isGuardActive( const std::vector<GuardState>& stack, GuardState desired ) noexcept {
		bool sawDesired = false;
		const GuardState opposite =
			( desired == GuardState::TrueBranch ) ? GuardState::FalseBranch : GuardState::TrueBranch;
		for ( const GuardState s : stack ) {
			if ( s == opposite )
				return false;
			if ( s == desired )
				sawDesired = true;
		}
		return sawDesired;
	}

	[[nodiscard]] static bool looksLikeMslSharedHeader( const HeaderHygieneInput& input ) noexcept {
		if ( input.isMslSharedHeader || fsg_detail::endsWith( input.filePath, ".metal" ) )
			return true;
		if ( !fsg_detail::endsWith( input.filePath, ".h" ) )
			return false;
		const std::string_view c = input.content;
		return c.find( "__METAL_VERSION__" ) != std::string_view::npos ||
			   c.find( "metal_stdlib" ) != std::string_view::npos ||
			   c.find( "using namespace metal" ) != std::string_view::npos ||
			   c.find( "[[buffer(" ) != std::string_view::npos ||
			   c.find( "[[texture(" ) != std::string_view::npos ||
			   c.find( "[[function_constant(" ) != std::string_view::npos ||
			   c.find( "threadgroup " ) != std::string_view::npos ||
			   c.find( "simd_float" ) != std::string_view::npos;
	}

	struct SiblingDef {
		std::string file{};
		uint32_t line = 0u;
		uint32_t col = 0u;
		std::string shortName{};
	};

	static void collectDefinedHeaderSymbols( const HeaderHygieneInput& input, std::string_view stripped,
											 std::map<std::pair<std::string, std::string>, SiblingDef>& siblingIndex,
											 HeaderHygieneReport& report ) {
		if ( !fsg_detail::endsWith( input.filePath, ".h" ) && !fsg_detail::endsWith( input.filePath, ".hpp" ) &&
			 !fsg_detail::endsWith( input.filePath, ".inl" ) ) {
			return;
		}

		const std::string parentDir = std::filesystem::path( input.filePath ).parent_path().generic_string();
		const std::vector<fsg_detail::LexToken> toks = fsg_detail::tokenizeCode( stripped );
		const size_t n = toks.size();

		enum class ScopeKind : uint8_t { Namespace, Type, Body };
		struct ScopeFrame {
			ScopeKind kind = ScopeKind::Body;
			std::string nsSegment{};
		};
		std::vector<ScopeFrame> scopes;

		auto inNsOnlyScope = [&]() noexcept -> bool {
			for ( const auto& f : scopes ) {
				if ( f.kind != ScopeKind::Namespace )
					return false;
			}
			return true;
		};

		auto currentQualifiedPrefix = [&]() -> std::string {
			std::string out;
			for ( const auto& f : scopes ) {
				if ( f.kind == ScopeKind::Namespace && !f.nsSegment.empty() ) {
					if ( !out.empty() )
						out += "::";
					out += f.nsSegment;
				}
			}
			return out;
		};

		auto recordSymbol = [&]( const std::string& name, uint32_t line, uint32_t col ) {
			const std::string nsPrefix = currentQualifiedPrefix();
			const std::string fqName = nsPrefix.empty() ? name : ( nsPrefix + "::" + name );
			const auto key = std::make_pair( parentDir, fqName );
			if ( const auto it = siblingIndex.find( key ); it != siblingIndex.end() ) {
				if ( it->second.file != input.filePath ) {
					HeaderHygieneFinding f{};
					f.kind = HeaderHygieneKind::DuplicateSiblingHelperSymbol;
					f.file = input.filePath;
					f.line = line;
					f.column = col;
					f.secondaryFile = it->second.file;
					f.secondaryLine = it->second.line;
					f.symbol = fqName;
					f.message = "Duplicate sibling helper definition '" + fqName + "' defined in both '" +
								it->second.file + ":" + std::to_string( it->second.line ) + "' and '" + input.filePath +
								":" + std::to_string( line ) + "'";
					f.fixHint = "Consolidate '" + fqName +
								"' into one shared header or isolate it in a unique module-specific namespace";
					report.findings.push_back( std::move( f ) );
				}
			} else {
				siblingIndex.emplace( key, SiblingDef{ input.filePath, line, col, name } );
			}
		};

		size_t stmtStart = 0u;
		int parenDepth = 0;

		for ( size_t i = 0u; i < n; ++i ) {
			const std::string& t = toks[i].text;
			if ( t == "(" ) {
				++parenDepth;
				continue;
			}
			if ( t == ")" ) {
				if ( parenDepth > 0 )
					--parenDepth;
				continue;
			}
			if ( t == "{" ) {
				ScopeFrame frame{};
				size_t nsTokIdx = i;
				for ( size_t k = stmtStart; k < i; ++k ) {
					if ( toks[k].text == "(" )
						break;
					if ( toks[k].text == "namespace" ) {
						nsTokIdx = k;
						break;
					}
				}
				if ( nsTokIdx < i ) {
					frame.kind = ScopeKind::Namespace;
					std::string nsName;
					for ( size_t k = nsTokIdx + 1u; k < i; ++k ) {
						if ( toks[k].isIdent || toks[k].text == "::" )
							nsName += toks[k].text;
					}
					frame.nsSegment = nsName.empty() ? "<anon>" : nsName;
				} else {
					frame.kind = ScopeKind::Body;
					int localParen = 0;
					for ( size_t k = stmtStart; k < i; ++k ) {
						if ( toks[k].text == "(" ) {
							++localParen;
						} else if ( toks[k].text == ")" ) {
							if ( localParen > 0 )
								--localParen;
						} else if ( localParen == 0 && ( toks[k].text == "struct" || toks[k].text == "class" ||
														 toks[k].text == "union" || toks[k].text == "enum" ) ) {
							frame.kind = ScopeKind::Type;
							if ( k + 1u < i && inNsOnlyScope() ) {
								size_t nameIdx = k + 1u;
								if ( nameIdx < i && ( toks[nameIdx].text == "class" || toks[nameIdx].text == "struct" ) )
									++nameIdx;
								while ( nameIdx < i && ( toks[nameIdx].text == "[[" || toks[nameIdx].text == "alignas" ) ) {
									if ( toks[nameIdx].text == "[[" ) {
										while ( nameIdx < i && toks[nameIdx].text != "]]" )
											++nameIdx;
										if ( nameIdx < i )
											++nameIdx;
									} else {
										++nameIdx;
										if ( nameIdx < i && toks[nameIdx].text == "(" ) {
											int ad = 0;
											while ( nameIdx < i ) {
												if ( toks[nameIdx].text == "(" )
													++ad;
												else if ( toks[nameIdx].text == ")" && --ad == 0 ) {
													++nameIdx;
													break;
												}
												++nameIdx;
											}
										}
									}
								}
								if ( nameIdx < i && toks[nameIdx].isIdent )
									recordSymbol( toks[nameIdx].text, toks[nameIdx].line, toks[nameIdx].col );
							}
							break;
						}
					}
					if ( frame.kind == ScopeKind::Body && inNsOnlyScope() ) {
						// Walk forward from stmtStart skipping [[attrs]] to find the function name before '('.
						bool inAttr = false;
						int fnParen = 0;
						bool sawEquals = false;
						for ( size_t k = stmtStart; k < i; ++k ) {
							if ( toks[k].text == "[[" ) {
								inAttr = true;
								continue;
							}
							if ( toks[k].text == "]]" ) {
								inAttr = false;
								continue;
							}
							if ( inAttr )
								continue;
							if ( toks[k].text == "=" && fnParen == 0 ) {
								sawEquals = true;
								break;
							}
							if ( toks[k].text == "(" ) {
								if ( fnParen == 0 && k > stmtStart && toks[k - 1u].isIdent ) {
									const auto& fnTok = toks[k - 1u];
									if ( fnTok.text != "if" && fnTok.text != "for" && fnTok.text != "while" &&
										 fnTok.text != "switch" && fnTok.text != "catch" && fnTok.text != "operator" &&
										 fnTok.text != "alignas" && fnTok.text != "decltype" &&
										 fnTok.text != "noexcept" && fnTok.text != "requires" &&
										 fnTok.text != "sizeof" && fnTok.text != "static_assert" ) {
										recordSymbol( fnTok.text, fnTok.line, fnTok.col );
										break;
									}
								}
								++fnParen;
							} else if ( toks[k].text == ")" ) {
								if ( fnParen > 0 )
									--fnParen;
							}
						}
						(void)sawEquals;
					}
				}
				scopes.push_back( std::move( frame ) );
				stmtStart = i + 1u;
				continue;
			}
			if ( t == "}" ) {
				if ( !scopes.empty() )
					scopes.pop_back();
				stmtStart = i + 1u;
				continue;
			}
			if ( t == ";" && parenDepth == 0 ) {
				stmtStart = i + 1u;
				continue;
			}
		}
	}

public:
	explicit HeaderHygieneScanner( const FeatureShaderGraphConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	void configure( const FeatureShaderGraphConfig& cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const FeatureShaderGraphConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] HeaderHygieneReport scanFiles( std::span<const HeaderHygieneInput> inputs ) const {
		if ( !cfg_.enabled ) {
			HeaderHygieneReport bypass{};
			bypass.disabledBypass = true;
			return bypass;
		}

		const uint64_t t0Ns = detail::monotonicNowNs();
		HeaderHygieneReport report{};
		std::map<std::pair<std::string, std::string>, SiblingDef> siblingIndex;

		for ( const auto& input : inputs ) {
			++report.filesScanned;
			const std::string stripped = fsg_detail::stripCommentsAndStrings( input.content );
			const auto rawLines = fsg_detail::splitLinesView( input.content );
			const auto strippedLines = fsg_detail::splitLinesView( stripped );

			const bool isCppHeader =
				fsg_detail::endsWith( input.filePath, ".hpp" ) || fsg_detail::endsWith( input.filePath, ".h" );
			const bool isMslHeader = looksLikeMslSharedHeader( input );

			// (a) Duplicate sibling helper namespaces/symbols across headers in same directory.
			collectDefinedHeaderSymbols( input, stripped, siblingIndex, report );

			std::vector<GuardState> objcStack;
			std::vector<GuardState> metalExcludedStack;

			const size_t lineCount = std::max( rawLines.size(), strippedLines.size() );
			for ( size_t idx = 0u; idx < lineCount; ++idx ) {
				const uint32_t lineNo = static_cast<uint32_t>( idx + 1u );
				const std::string_view rawLine = idx < rawLines.size() ? rawLines[idx] : std::string_view{};
				const std::string_view codeLine = idx < strippedLines.size() ? strippedLines[idx] : std::string_view{};

				// Parse preprocessor directive on codeLine.
				size_t p = 0u;
				while ( p < codeLine.size() && ( codeLine[p] == ' ' || codeLine[p] == '\t' ) )
					++p;
				if ( p < codeLine.size() && codeLine[p] == '#' ) {
					++p;
					while ( p < codeLine.size() && ( codeLine[p] == ' ' || codeLine[p] == '\t' ) )
						++p;
					const size_t dirStart = p;
					while ( p < codeLine.size() && fsg_detail::isIdentChar( codeLine[p] ) )
						++p;
					const std::string_view dir = codeLine.substr( dirStart, p - dirStart );
					const std::string_view expr = codeLine.substr( p );

					updateGuardStack( objcStack, dir, expr, "__OBJC__" );
					updateGuardStack( metalExcludedStack, dir, expr, "__METAL_VERSION__" );

					// (c.1) Unguarded #import in .hpp/.h headers.
					if ( isCppHeader && dir == "import" && !isGuardActive( objcStack, GuardState::TrueBranch ) ) {
						HeaderHygieneFinding f{};
						f.kind = HeaderHygieneKind::UnguardedObjcInCppHeader;
						f.file = input.filePath;
						f.line = lineNo;
						f.column = static_cast<uint32_t>( dirStart + 1u );
						f.symbol = "#import";
						f.message = "Unguarded Objective-C '#import' outside '#ifdef __OBJC__' in C++ header '" +
									input.filePath + "'";
						f.fixHint = "Wrap '#import' inside '#ifdef __OBJC__ ... #endif' for pure C++20 compatibility";
						report.findings.push_back( std::move( f ) );
					}
				}

				const bool inObjcGuard = isGuardActive( objcStack, GuardState::TrueBranch );
				const bool metalExcluded = isGuardActive( metalExcludedStack, GuardState::FalseBranch );

				// (b) C++17 nested `namespace a::b` in MSL-shared .h/.metal headers outside `#ifndef __METAL_VERSION__`.
				if ( isMslHeader && !metalExcluded ) {
					size_t nsPos = codeLine.find( "namespace" );
					while ( nsPos != std::string_view::npos ) {
						const bool leftOk = ( nsPos == 0u ) || !fsg_detail::isIdentChar( codeLine[nsPos - 1u] );
						const size_t afterNs = nsPos + 9u;
						const bool rightOk = afterNs < codeLine.size() && !fsg_detail::isIdentChar( codeLine[afterNs] );
						if ( leftOk && rightOk ) {
							size_t q = afterNs;
							while ( q < codeLine.size() && ( codeLine[q] == ' ' || codeLine[q] == '\t' ) )
								++q;
							const size_t id1Start = q;
							while ( q < codeLine.size() && fsg_detail::isIdentChar( codeLine[q] ) )
								++q;
							const std::string_view id1 = codeLine.substr( id1Start, q - id1Start );
							while ( q < codeLine.size() && ( codeLine[q] == ' ' || codeLine[q] == '\t' ) )
								++q;
							if ( !id1.empty() && q + 1u < codeLine.size() && codeLine[q] == ':' &&
								 codeLine[q + 1u] == ':' ) {
								q += 2u;
								while ( q < codeLine.size() && ( codeLine[q] == ' ' || codeLine[q] == '\t' ) )
									++q;
								const size_t id2Start = q;
								while ( q < codeLine.size() && fsg_detail::isIdentChar( codeLine[q] ) )
									++q;
								const std::string_view id2 = codeLine.substr( id2Start, q - id2Start );
								if ( !id2.empty() ) {
									HeaderHygieneFinding f{};
									f.kind = HeaderHygieneKind::Cpp17NestedNamespaceInMslHeader;
									f.file = input.filePath;
									f.line = lineNo;
									f.column = static_cast<uint32_t>( nsPos + 1u );
									f.symbol = std::string( id1 ) + "::" + std::string( id2 );
									f.message = "C++17 nested 'namespace " + f.symbol +
												"' breaks MSL C++14 compilation in shared header '" + input.filePath +
												"'";
									f.fixHint = "Use nested 'namespace " + std::string( id1 ) + " { namespace " +
												std::string( id2 ) + " {' or guard under '#ifndef __METAL_VERSION__'";
									report.findings.push_back( std::move( f ) );
								}
							}
						}
						nsPos = codeLine.find( "namespace", nsPos + 9u );
					}
				}

				// (c.2) Unguarded `id<MTL*>` or Objective-C @-constructs outside `#ifdef __OBJC__`.
				if ( isCppHeader && !inObjcGuard ) {
					size_t idPos = codeLine.find( "id" );
					while ( idPos != std::string_view::npos ) {
						const bool leftOk = ( idPos == 0u ) || !fsg_detail::isIdentChar( codeLine[idPos - 1u] );
						size_t q = idPos + 2u;
						const bool rightOk = q < codeLine.size() && !fsg_detail::isIdentChar( codeLine[q] );
						if ( leftOk && rightOk ) {
							while ( q < codeLine.size() && ( codeLine[q] == ' ' || codeLine[q] == '\t' ) )
								++q;
							if ( q < codeLine.size() && codeLine[q] == '<' ) {
								++q;
								while ( q < codeLine.size() && ( codeLine[q] == ' ' || codeLine[q] == '\t' ) )
									++q;
								if ( codeLine.substr( q, 3u ) == "MTL" ) {
									const size_t protoStart = q;
									while ( q < codeLine.size() && fsg_detail::isIdentChar( codeLine[q] ) )
										++q;
									HeaderHygieneFinding f{};
									f.kind = HeaderHygieneKind::UnguardedObjcInCppHeader;
									f.file = input.filePath;
									f.line = lineNo;
									f.column = static_cast<uint32_t>( idPos + 1u );
									f.symbol = "id<" + std::string( codeLine.substr( protoStart, q - protoStart ) ) + ">";
									f.message = "Unguarded Metal Objective-C type '" + f.symbol +
												"' outside '#ifdef __OBJC__' in C++ header '" + input.filePath + "'";
									f.fixHint =
										"Move '" + f.symbol + "' inside '#ifdef __OBJC__ ... #endif' for -x c++ hygiene";
									report.findings.push_back( std::move( f ) );
								}
							}
						}
						idPos = codeLine.find( "id", idPos + 2u );
					}
				}

				// (d) `::sigemptyset` / `::sigfillset` / `::sigaddset` / `::sigdelset` Darwin macro trap.
				static constexpr std::array<std::string_view, 4> kSignalMacros = {
					"sigemptyset",
					"sigfillset",
					"sigaddset",
					"sigdelset",
				};
				for ( const std::string_view macro : kSignalMacros ) {
					size_t pos = codeLine.find( macro );
					while ( pos != std::string_view::npos ) {
						const size_t endPos = pos + macro.size();
						const bool rightOk = endPos >= codeLine.size() || !fsg_detail::isIdentChar( codeLine[endPos] );
						if ( rightOk ) {
							size_t back = pos;
							while ( back > 0u && ( codeLine[back - 1u] == ' ' || codeLine[back - 1u] == '\t' ) )
								--back;
							if ( back >= 2u && codeLine[back - 1u] == ':' && codeLine[back - 2u] == ':' ) {
								HeaderHygieneFinding f{};
								f.kind = HeaderHygieneKind::SigemptysetMacroTrap;
								f.file = input.filePath;
								f.line = lineNo;
								f.column = static_cast<uint32_t>( back - 1u );
								f.symbol = "::" + std::string( macro );
								f.message = "Scope-qualified '" + f.symbol +
											"(...)' breaks on macOS because Darwin <signal.h> defines '" +
											std::string( macro ) + "' as a function-like macro";
								f.fixHint = "Call unqualified '" + std::string( macro ) + "(...)' without '::'";
								report.findings.push_back( std::move( f ) );
							}
						}
						pos = codeLine.find( macro, endPos );
					}
				}

				// (e) Forbidden OSL `ShaderNodeScript` / script nodes in shader graphs (even nested!).
				// Scan rawLine so JSON/Python string literals ("ShaderNodeScript", "type": "SCRIPT") are caught,
				// while skipping pure C++ line comments (`//`).
				size_t rawTrim = 0u;
				while ( rawTrim < rawLine.size() && ( rawLine[rawTrim] == ' ' || rawLine[rawTrim] == '\t' ) )
					++rawTrim;
				const bool isLineComment = rawTrim + 1u < rawLine.size() && rawLine[rawTrim] == '/' &&
										   rawLine[rawTrim + 1u] == '/';
				if ( !isLineComment ) {
					size_t oslPos = rawLine.find( "ShaderNodeScript" );
					std::string matchedToken = "ShaderNodeScript";
					if ( oslPos == std::string_view::npos ) {
						oslPos = rawLine.find( "\"osl_bytecode\"" );
						matchedToken = "osl_bytecode";
					}
					if ( oslPos == std::string_view::npos ) {
						const size_t typeKey = rawLine.find( "\"type\"" );
						if ( typeKey != std::string_view::npos ) {
							const size_t scriptVal = rawLine.find( "\"SCRIPT\"", typeKey );
							if ( scriptVal != std::string_view::npos ) {
								oslPos = scriptVal;
								matchedToken = "SCRIPT";
							}
						}
					}
					if ( oslPos != std::string_view::npos ) {
						HeaderHygieneFinding f{};
						f.kind = HeaderHygieneKind::ForbiddenOslShaderNodeScript;
						f.file = input.filePath;
						f.line = lineNo;
						f.column = static_cast<uint32_t>( oslPos + 1u );
						f.symbol = matchedToken;
						f.message = "Forbidden OSL script node ('" + matchedToken + "') detected in '" +
									input.filePath + "' (forces CPU fallback and breaks native Metal graph export)";
						f.fixHint = "Replace OSL script node with native shader math/BSDF/texture nodes";
						report.findings.push_back( std::move( f ) );
					}
				}
			}
		}

		report.elapsedMs = static_cast<double>( detail::monotonicNowNs() - t0Ns ) * 1e-6;
		return report;
	}
};

// ============================================================================
// 5. Live Metal 3.1 Compiler & [[function_constant]] / MTLDynamicLibrary Runtime
//    (Strictly guarded under #ifdef __OBJC__ so pure -x c++ builds cleanly!)
// ============================================================================

#ifdef __OBJC__

struct FeatureMetalCompileOptions {
	std::string entryPointName{};
	std::unordered_map<std::string, FeatureFunctionConstantValue> constantOverrides{};
	bool tryDynamicLibrary = true;
	bool useSafeMathMode = true;
	std::string dynamicLibraryInstallName{};
};

struct CompiledFeatureMetalPipeline {
	id<MTLLibrary> library = nil;
	id<MTLDynamicLibrary> dynamicLibrary = nil;
	id<MTLFunction> specializedFunction = nil;
	id<MTLComputePipelineState> computePipeline = nil;
	Digest256 bundleActionKey{};
	bool usedDynamicLibrary = false;
	bool usedFunctionConstants = false;
	double compileElapsedMs = 0.0;
	std::string rawCompilerWarnings{};
	bool disabledBypass = false;
};

using FeatureMetalCompileResult = engine::fx::Result<CompiledFeatureMetalPipeline, FeatureGraphDiagnosticReport>;

class FeatureMetalRuntimeCompiler {
	FeatureShaderGraphConfig cfg_{};

	[[nodiscard]] FeatureGraphDiagnosticReport
	remapOrWrapMetalError( NSError* err, const ResolvedFeatureBundle& bundle, FeatureGraphErrorCode fallbackCode,
						   std::string_view contextSymbol ) const {
		const std::string rawText =
			( err != nil && err.localizedDescription != nil ) ? std::string( [err.localizedDescription UTF8String] )
															  : std::string( "Metal compilation returned nil" );
		DiagnosticRemapper remapper( cfg_ );
		FeatureGraphDiagnosticReport rep = remapper.remapMetalCompilerOutput( rawText, bundle );
		if ( !rep.hasErrors() ) {
			FeatureGraphDiagnostic d{};
			d.severity = FeatureGraphDiagnosticSeverity::Error;
			d.code = fallbackCode;
			d.feature = bundle.resolvedTopoOrder.empty() ? std::string( "<bundle>" ) : bundle.resolvedTopoOrder.back();
			d.symbol = std::string( contextSymbol );
			d.rawMessage = rawText;
			d.fixHint = "Inspect Metal 3.1 source and entry point '" + std::string( contextSymbol ) + "'";
			rep.diagnostics.push_back( std::move( d ) );
			++rep.totalRawCount;
		}
		return rep;
	}

	[[nodiscard]] MTLCompileOptions* makeBaseCompileOptions( bool useSafeMathMode ) const {
		MTLCompileOptions* opts = [MTLCompileOptions new];
		opts.languageVersion = MTLLanguageVersion3_1;
		if ( @available( macOS 15.0, * ) ) {
			opts.mathMode = useSafeMathMode ? MTLMathModeSafe : MTLMathModeFast;
		}
		return opts;
	}

public:
	explicit FeatureMetalRuntimeCompiler( const FeatureShaderGraphConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	void configure( const FeatureShaderGraphConfig& cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const FeatureShaderGraphConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] static MTLFunctionConstantValues*
	buildFunctionConstantValues( const ResolvedFeatureBundle& bundle,
								 const std::unordered_map<std::string, FeatureFunctionConstantValue>& overrides ) {
		MTLFunctionConstantValues* cv = [MTLFunctionConstantValues new];
		for ( const auto& rfc : bundle.activeFunctionConstants ) {
			FeatureFunctionConstantValue eff = rfc.spec.defaultValue;
			if ( const auto it = overrides.find( rfc.spec.name ); it != overrides.end() )
				eff = it->second;

			const NSUInteger idx = static_cast<NSUInteger>( rfc.spec.index );
			switch ( rfc.spec.type ) {
				case FunctionConstantType::Bool: {
					const bool v = std::holds_alternative<bool>( eff ) ? std::get<bool>( eff ) : false;
					[cv setConstantValue:&v type:MTLDataTypeBool atIndex:idx];
					break;
				}
				case FunctionConstantType::Int32: {
					const int32_t v = std::holds_alternative<int32_t>( eff ) ? std::get<int32_t>( eff ) : 0;
					[cv setConstantValue:&v type:MTLDataTypeInt atIndex:idx];
					break;
				}
				case FunctionConstantType::UInt32: {
					const uint32_t v = std::holds_alternative<uint32_t>( eff ) ? std::get<uint32_t>( eff ) : 0u;
					[cv setConstantValue:&v type:MTLDataTypeUInt atIndex:idx];
					break;
				}
				case FunctionConstantType::Float32: {
					const float v = std::holds_alternative<float>( eff ) ? std::get<float>( eff ) : 0.0f;
					[cv setConstantValue:&v type:MTLDataTypeFloat atIndex:idx];
					break;
				}
			}
		}
		return cv;
	}

	[[nodiscard]] FeatureMetalCompileResult
	compileComputePipeline( id<MTLDevice> device, const ResolvedFeatureBundle& bundle,
							const FeatureMetalCompileOptions& compileOpts ) const {
		if ( !cfg_.enabled || bundle.disabledBypass ) {
			CompiledFeatureMetalPipeline bypass{};
			bypass.disabledBypass = true;
			return FeatureMetalCompileResult::success( std::move( bypass ) );
		}

		if ( device == nil ) {
			FeatureGraphDiagnosticReport rep{};
			FeatureGraphDiagnostic d{};
			d.severity = FeatureGraphDiagnosticSeverity::Error;
			d.code = FeatureGraphErrorCode::MetalPipelineError;
			d.feature = "<metal_device>";
			d.rawMessage = "MTLDevice is nil";
			d.fixHint = "Acquire a valid MTLDevice via MTLCreateSystemDefaultDevice() before compiling";
			rep.diagnostics.push_back( std::move( d ) );
			rep.totalRawCount = 1u;
			return FeatureMetalCompileResult::failure( std::move( rep ) );
		}

		const uint64_t t0Ns = detail::monotonicNowNs();
		CompiledFeatureMetalPipeline out{};
		out.bundleActionKey = bundle.bundleActionKey;

		// With no entry point there is no pipeline to resolve dynamic imports.
		const bool wantDynamicLib = !compileOpts.entryPointName.empty() && cfg_.enableDynamicLibraryLinking &&
									compileOpts.tryDynamicLibrary && !bundle.dynamicLibrarySource.empty() &&
									!bundle.entryPointLinkSource.empty() && [device supportsDynamicLibraries];

		id<MTLLibrary> execLib = nil;
		id<MTLDynamicLibrary> dynLib = nil;
		NSError* compileErr = nil;

		if ( wantDynamicLib ) {
			MTLCompileOptions* dynOpts = makeBaseCompileOptions( compileOpts.useSafeMathMode );
			dynOpts.libraryType = MTLLibraryTypeDynamic;
			const std::string installNameStr = compileOpts.dynamicLibraryInstallName.empty()
												   ? std::string( "@executable_path/liborra_feature_helpers.metallib" )
												   : compileOpts.dynamicLibraryInstallName;
			dynOpts.installName = [NSString stringWithUTF8String:installNameStr.c_str()];

			NSString* dynSrc = [[NSString alloc] initWithBytes:bundle.dynamicLibrarySource.data()
														length:bundle.dynamicLibrarySource.size()
													  encoding:NSUTF8StringEncoding];
			id<MTLLibrary> dynMtlLib = [device newLibraryWithSource:dynSrc options:dynOpts error:&compileErr];
			if ( dynMtlLib == nil ) {
				return FeatureMetalCompileResult::failure(
					remapOrWrapMetalError( compileErr, bundle, FeatureGraphErrorCode::MetalDynamicLibraryError,
										   compileOpts.entryPointName ) );
			}
			if ( compileErr != nil && compileErr.localizedDescription != nil )
				out.rawCompilerWarnings.append( [compileErr.localizedDescription UTF8String] );

			NSError* linkDynErr = nil;
			dynLib = [device newDynamicLibrary:dynMtlLib error:&linkDynErr];
			if ( dynLib == nil ) {
				return FeatureMetalCompileResult::failure(
					remapOrWrapMetalError( linkDynErr, bundle, FeatureGraphErrorCode::MetalDynamicLibraryError,
										   compileOpts.entryPointName ) );
			}

			MTLCompileOptions* exeOpts = makeBaseCompileOptions( compileOpts.useSafeMathMode );
			exeOpts.libraryType = MTLLibraryTypeExecutable;
			// This library exists only in memory. Defer helper resolution to the
			// pipeline descriptor that owns it, without registering an on-disk dependency.
			exeOpts.allowReferencingUndefinedSymbols = YES;

			NSString* entrySrc = [[NSString alloc] initWithBytes:bundle.entryPointLinkSource.data()
														  length:bundle.entryPointLinkSource.size()
														encoding:NSUTF8StringEncoding];
			compileErr = nil;
			execLib = [device newLibraryWithSource:entrySrc options:exeOpts error:&compileErr];
			if ( execLib == nil ) {
				return FeatureMetalCompileResult::failure(
					remapOrWrapMetalError( compileErr, bundle, FeatureGraphErrorCode::MetalCompileError,
										   compileOpts.entryPointName ) );
			}
			if ( compileErr != nil && compileErr.localizedDescription != nil )
				out.rawCompilerWarnings.append( [compileErr.localizedDescription UTF8String] );

			out.usedDynamicLibrary = true;
			out.dynamicLibrary = dynLib;
		} else {
			MTLCompileOptions* opts = makeBaseCompileOptions( compileOpts.useSafeMathMode );
			opts.libraryType = MTLLibraryTypeExecutable;

			NSString* src = [[NSString alloc] initWithBytes:bundle.composedMetalSource.data()
													 length:bundle.composedMetalSource.size()
												   encoding:NSUTF8StringEncoding];
			execLib = [device newLibraryWithSource:src options:opts error:&compileErr];
			if ( execLib == nil ) {
				return FeatureMetalCompileResult::failure(
					remapOrWrapMetalError( compileErr, bundle, FeatureGraphErrorCode::MetalCompileError,
										   compileOpts.entryPointName ) );
			}
			if ( compileErr != nil && compileErr.localizedDescription != nil )
				out.rawCompilerWarnings.append( [compileErr.localizedDescription UTF8String] );
		}

		out.library = execLib;

		if ( !compileOpts.entryPointName.empty() ) {
			NSString* fnName = [NSString stringWithUTF8String:compileOpts.entryPointName.c_str()];
			id<MTLFunction> fn = nil;
			if ( cfg_.enableFunctionConstantSpecialization && !bundle.activeFunctionConstants.empty() ) {
				MTLFunctionConstantValues* cv =
					buildFunctionConstantValues( bundle, compileOpts.constantOverrides );
				NSError* fnErr = nil;
				fn = [execLib newFunctionWithName:fnName constantValues:cv error:&fnErr];
				if ( fn == nil ) {
					return FeatureMetalCompileResult::failure(
						remapOrWrapMetalError( fnErr, bundle, FeatureGraphErrorCode::MetalPipelineError,
											   compileOpts.entryPointName ) );
				}
				out.usedFunctionConstants = true;
			} else {
				fn = [execLib newFunctionWithName:fnName];
				if ( fn == nil ) {
					return FeatureMetalCompileResult::failure(
						remapOrWrapMetalError( nil, bundle, FeatureGraphErrorCode::MetalPipelineError,
											   compileOpts.entryPointName ) );
				}
			}
			out.specializedFunction = fn;

			MTLComputePipelineDescriptor* cpd = [MTLComputePipelineDescriptor new];
			cpd.computeFunction = fn;
			if ( dynLib != nil ) {
				if ( @available( macOS 12.0, * ) ) {
					cpd.preloadedLibraries = @[ dynLib ];
				}
			}
			NSError* psoErr = nil;
			id<MTLComputePipelineState> pso = [device newComputePipelineStateWithDescriptor:cpd
																					options:MTLPipelineOptionNone
																				 reflection:nil
																					  error:&psoErr];
			if ( pso == nil ) {
				return FeatureMetalCompileResult::failure(
					remapOrWrapMetalError( psoErr, bundle, FeatureGraphErrorCode::MetalPipelineError,
										   compileOpts.entryPointName ) );
			}
			out.computePipeline = pso;
		}

		out.compileElapsedMs = static_cast<double>( detail::monotonicNowNs() - t0Ns ) * 1e-6;
		return FeatureMetalCompileResult::success( std::move( out ) );
	}

	// Compiles an arbitrary Metal 3.1 source string on live MTLDevice and remaps any NSError
	// through DiagnosticRemapper using `bundleForRemap`'s SourceMap.
	[[nodiscard]] FeatureMetalCompileResult
	compileRawSourceWithRemap( id<MTLDevice> device, std::string_view rawMetalSource,
							   const ResolvedFeatureBundle& bundleForRemap,
							   const FeatureMetalCompileOptions& compileOpts ) const {
		if ( !cfg_.enabled ) {
			CompiledFeatureMetalPipeline bypass{};
			bypass.disabledBypass = true;
			return FeatureMetalCompileResult::success( std::move( bypass ) );
		}
		if ( device == nil ) {
			return FeatureMetalCompileResult::failure(
				remapOrWrapMetalError( nil, bundleForRemap, FeatureGraphErrorCode::MetalPipelineError,
									   compileOpts.entryPointName ) );
		}
		const uint64_t t0Ns = detail::monotonicNowNs();
		MTLCompileOptions* opts = makeBaseCompileOptions( compileOpts.useSafeMathMode );
		opts.libraryType = MTLLibraryTypeExecutable;
		NSString* src = [[NSString alloc] initWithBytes:rawMetalSource.data()
												 length:rawMetalSource.size()
											   encoding:NSUTF8StringEncoding];
		NSError* err = nil;
		id<MTLLibrary> lib = [device newLibraryWithSource:src options:opts error:&err];
		if ( lib == nil ) {
			return FeatureMetalCompileResult::failure(
				remapOrWrapMetalError( err, bundleForRemap, FeatureGraphErrorCode::MetalCompileError,
									   compileOpts.entryPointName ) );
		}
		CompiledFeatureMetalPipeline out{};
		out.library = lib;
		out.bundleActionKey = bundleForRemap.bundleActionKey;
		out.compileElapsedMs = static_cast<double>( detail::monotonicNowNs() - t0Ns ) * 1e-6;
		return FeatureMetalCompileResult::success( std::move( out ) );
	}
};

#endif // __OBJC__

} // namespace engine::build
