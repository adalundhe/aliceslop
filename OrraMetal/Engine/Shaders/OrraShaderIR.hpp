#pragma once

// ============================================================================
// OrraShaderIR.hpp — Pure C++20 Strongly-Typed SSA Shader IR, Physical Type
// & Color-Space Validator, Slang-Class Modular Protocols, Automatic Toksvig
// Screen-Space Derivatives, Reverse-Mode Autodiff Tape, and Multi-Target
// Metal 3.1 + UE5 HLSL Code Generation.
//
// Compiles cleanly under:
//   - C++20:         -std=c++20 -Wall -Wextra -Werror
//   - Objective-C++: -x objective-c++ -std=c++20 -Wall -Wextra -Werror
//
// 100% Engine-generic: zero game-domain includes, symbols, or identifiers.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Shaders/OrraShaderIR.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine::shaders {

// ============================================================================
// 1. Mirrored Strict Engine Config Schema (Shaders/OrraShaderIR)
// ============================================================================

struct OrraShaderIRConfig {
	bool enabled = true;
	uint32_t maxNodes = 4096u;
	uint32_t maxProtocolBindings = 128u;
	uint32_t maxDiagnostics = 64u;
	bool strictPhysicalTypes = true;
	bool emitLineDirectives = true;
	bool enableToksvigDerivatives = true;
	bool enableAutodiffTape = true;
	float toksvigVarianceScale = 0.5f;
	float autodiffFdEpsilon = 0.0005f;
	float autodiffMaxGradError = 0.0001f;
	uint32_t defaultLoweringMode = 0u;
	float defaultMinAlphaRoughness = 0.0004f;

	[[nodiscard]] static engine::core::ConfigResult<OrraShaderIRConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		OrraShaderIRConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.maxNodes = r.requireUint( "max_nodes", 16u, 1048576u );
		c.maxProtocolBindings = r.requireUint( "max_protocol_bindings", 1u, 4096u );
		c.maxDiagnostics = r.requireUint( "max_diagnostics", 1u, 4096u );
		c.strictPhysicalTypes = r.requireBool( "strict_physical_types" );
		c.emitLineDirectives = r.requireBool( "emit_line_directives" );
		c.enableToksvigDerivatives = r.requireBool( "enable_toksvig_derivatives" );
		c.enableAutodiffTape = r.requireBool( "enable_autodiff_tape" );
		c.toksvigVarianceScale = r.requireFloat( "toksvig_variance_scale", 0.0f, 8.0f );
		c.autodiffFdEpsilon = r.requireFloat( "autodiff_fd_epsilon", 1.0e-6f, 1.0e-2f );
		c.autodiffMaxGradError = r.requireFloat( "autodiff_max_grad_error", 1.0e-6f, 1.0e-1f );
		c.defaultLoweringMode = r.requireUint( "default_lowering_mode", 0u, 2u );
		c.defaultMinAlphaRoughness = r.requireFloat( "default_min_alpha_roughness", 1.0e-6f, 0.25f );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<OrraShaderIRConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<OrraShaderIRConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OrraShaderIRConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OrraShaderIRConfig>( "Shaders/OrraShaderIR" );
	}
};

// ============================================================================
// 2. Name Helpers & Structured Diagnostics
// ============================================================================

[[nodiscard]] constexpr std::string_view physicalTypeName( PhysicalType t ) noexcept {
	switch ( t ) {
		case PhysicalType::LinearRec709:
			return "LinearRec709";
		case PhysicalType::ACEScg:
			return "ACEScg";
		case PhysicalType::Spectral4Band:
			return "Spectral4Band";
		case PhysicalType::sRGB:
			return "sRGB";
		case PhysicalType::NormalsWorld:
			return "NormalsWorld";
		case PhysicalType::NormalsTangent:
			return "NormalsTangent";
		case PhysicalType::Meters:
			return "Meters";
		case PhysicalType::RoughnessPerceptual:
			return "RoughnessPerceptual";
		case PhysicalType::AlphaRoughness:
			return "AlphaRoughness";
		case PhysicalType::RadianceNit:
			return "RadianceNit";
		case PhysicalType::Normalized01:
			return "Normalized01";
		case PhysicalType::ScalarDimensionless:
			return "ScalarDimensionless";
		case PhysicalType::IorComplex:
			return "IorComplex";
		case PhysicalType::UvCoord:
			return "UvCoord";
	}
	return "Unknown";
}

[[nodiscard]] constexpr bool isColorSpaceType( PhysicalType t ) noexcept {
	return t == PhysicalType::LinearRec709 || t == PhysicalType::ACEScg ||
		   t == PhysicalType::Spectral4Band || t == PhysicalType::sRGB;
}

[[nodiscard]] constexpr bool isLinearColorType( PhysicalType t ) noexcept {
	return t == PhysicalType::LinearRec709 || t == PhysicalType::ACEScg ||
		   t == PhysicalType::Spectral4Band || t == PhysicalType::RadianceNit;
}

[[nodiscard]] constexpr bool isNormalSpaceType( PhysicalType t ) noexcept {
	return t == PhysicalType::NormalsWorld || t == PhysicalType::NormalsTangent;
}

[[nodiscard]] constexpr bool isRoughnessType( PhysicalType t ) noexcept {
	return t == PhysicalType::RoughnessPerceptual || t == PhysicalType::AlphaRoughness;
}

[[nodiscard]] constexpr std::string_view protocolKindName( ShaderProtocolKind k ) noexcept {
	switch ( k ) {
		case ShaderProtocolKind::IBsdfLobe:
			return "IBsdfLobe";
		case ShaderProtocolKind::IDisplacementField:
			return "IDisplacementField";
		case ShaderProtocolKind::IVolumeMedium:
			return "IVolumeMedium";
		case ShaderProtocolKind::ILightEmitter:
			return "ILightEmitter";
		case ShaderProtocolKind::IPostStage:
			return "IPostStage";
	}
	return "UnknownProtocol";
}

[[nodiscard]] constexpr std::string_view irValueKindMslType( IrValueKind k ) noexcept {
	switch ( k ) {
		case IrValueKind::Float1:
			return "float";
		case IrValueKind::Float2:
			return "float2";
		case IrValueKind::Float3:
			return "float3";
		case IrValueKind::Float4:
			return "float4";
		case IrValueKind::Uint1:
			return "uint";
		case IrValueKind::Bool1:
			return "bool";
	}
	return "float";
}

[[nodiscard]] constexpr std::string_view irValueKindHlslType( IrValueKind k ) noexcept {
	switch ( k ) {
		case IrValueKind::Float1:
			return "float";
		case IrValueKind::Float2:
			return "float2";
		case IrValueKind::Float3:
			return "float3";
		case IrValueKind::Float4:
			return "float4";
		case IrValueKind::Uint1:
			return "uint";
		case IrValueKind::Bool1:
			return "bool";
	}
	return "float";
}

enum class ShaderIrSeverity : uint8_t {
	Info = 0u,
	Warning = 1u,
	Error = 2u,
};

enum class ShaderIrErrorCode : uint16_t {
	None = 0u,
	InvalidNodeRef = 1u,
	TypeMismatch = 2u,
	ColorSpaceMismatch = 3u,
	RoughnessUnitMismatch = 4u,
	NormalSpaceMismatch = 5u,
	PhysicalUnitMismatch = 6u,
	ArityMismatch = 7u,
	CycleDetected = 8u,
	ProtocolSignatureMismatch = 9u,
	MissingProtocolImplementation = 10u,
	GraphLimitExceeded = 11u,
	EmptyGraph = 12u,
	UnsupportedAutodiffOp = 13u,
};

struct ShaderIrDiagnostic {
	uint32_t nodeId = kIrInvalidValueId;
	std::string socketName{};
	std::string sourceFile{};
	uint32_t sourceLine = 1u;
	std::string fixHint{};
	ShaderIrSeverity severity = ShaderIrSeverity::Error;
	ShaderIrErrorCode code = ShaderIrErrorCode::None;
	PhysicalType expectedType = PhysicalType::ScalarDimensionless;
	PhysicalType actualType = PhysicalType::ScalarDimensionless;
	std::string message{};

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		oss << ( severity == ShaderIrSeverity::Error
					 ? "[ERROR] "
					 : ( severity == ShaderIrSeverity::Warning ? "[WARN] " : "[INFO] " ) );
		if ( !sourceFile.empty() ) {
			oss << sourceFile << ':' << sourceLine << ": ";
		}
		oss << "node#" << nodeId;
		if ( !socketName.empty() ) {
			oss << " socket '" << socketName << "'";
		}
		oss << ": " << message;
		if ( !fixHint.empty() ) {
			oss << " | fix: " << fixHint;
		}
		return oss.str();
	}
};

struct ShaderIrValidationReport {
	std::vector<ShaderIrDiagnostic> diagnostics{};
	bool truncated = false;

	[[nodiscard]] bool ok() const noexcept {
		for ( const auto& d : diagnostics ) {
			if ( d.severity == ShaderIrSeverity::Error ) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] size_t errorCount() const noexcept {
		size_t n = 0u;
		for ( const auto& d : diagnostics ) {
			if ( d.severity == ShaderIrSeverity::Error ) {
				++n;
			}
		}
		return n;
	}
};

// ============================================================================
// 3. Strongly Typed SSA IR Representation
// ============================================================================

struct IrValueId {
	uint32_t index = kIrInvalidValueId;

	[[nodiscard]] constexpr bool valid() const noexcept { return index != kIrInvalidValueId; }
	[[nodiscard]] constexpr bool operator==( const IrValueId& ) const noexcept = default;
	[[nodiscard]] constexpr auto operator<=>( const IrValueId& ) const noexcept = default;
};

struct IrSourceLocation {
	std::string file = "OrraShaderGraph.ir";
	uint32_t line = 1u;
};

struct IrSocketInput {
	std::string socketName{};
	IrValueId valueId{};
	std::optional<PhysicalType> requiredType{};
};

struct IrNode {
	IrValueId id{};
	IrOpcode opcode = IrOpcode::ConstScalar;
	PhysicalType physicalType = PhysicalType::ScalarDimensionless;
	IrValueKind valueKind = IrValueKind::Float1;
	std::string label{};
	IrSourceLocation loc{};
	std::vector<IrSocketInput> inputs{};
	std::array<float, 4> immediates{ 0.0f, 0.0f, 0.0f, 0.0f };
	uint32_t paramIndex = 0u;
	uint32_t swizzleLane = 0u;
	PhysicalType convertFromType = PhysicalType::LinearRec709;
	ShaderProtocolKind protocolKind = ShaderProtocolKind::IBsdfLobe;
	std::string protocolImplName{};
	bool isDifferentiableParam = false;
};

struct ProtocolImplSpec {
	ShaderProtocolKind kind = ShaderProtocolKind::IBsdfLobe;
	std::string implName{};
	uint32_t dispatchIndex = 0u;
	std::string metalBody{};
	std::string hlslBody{};
	IrSourceLocation loc{};
};

struct ProtocolSignatureInfo {
	ShaderProtocolKind kind = ShaderProtocolKind::IBsdfLobe;
	IrValueKind returnKind = IrValueKind::Float3;
	PhysicalType returnPhysType = PhysicalType::RadianceNit;
	uint32_t argCount = 0u;
	std::string_view mslReturnType{};
	std::string_view mslParamList{};
	std::string_view mslFnTypeArgs{};
	std::string_view hlslReturnType{};
	std::string_view hlslParamList{};
};

[[nodiscard]] inline ProtocolSignatureInfo protocolSignatureInfo( ShaderProtocolKind kind ) noexcept {
	switch ( kind ) {
		case ShaderProtocolKind::IBsdfLobe:
			return ProtocolSignatureInfo{
				kind,
				IrValueKind::Float3,
				PhysicalType::RadianceNit,
				6u,
				"float3",
				"float3 baseColor, float alpha, float ndotv, float ndotl, float ndoth, float vdoth",
				"float3, float, float, float, float, float",
				"float3",
				"float3 baseColor, float alpha, float ndotv, float ndotl, float ndoth, float vdoth",
			};
		case ShaderProtocolKind::IDisplacementField:
			return ProtocolSignatureInfo{
				kind,
				IrValueKind::Float3,
				PhysicalType::Meters,
				4u,
				"float3",
				"float3 worldPos, float3 worldNormal, float2 uv, float timeSec",
				"float3, float3, float2, float",
				"float3",
				"float3 worldPos, float3 worldNormal, float2 uv, float timeSec",
			};
		case ShaderProtocolKind::IVolumeMedium:
			return ProtocolSignatureInfo{
				kind,
				IrValueKind::Float4,
				PhysicalType::RadianceNit,
				4u,
				"float4",
				"float3 worldPos, float3 rayDir, float stepMeters, float densityScale",
				"float3, float3, float, float",
				"float4",
				"float3 worldPos, float3 rayDir, float stepMeters, float densityScale",
			};
		case ShaderProtocolKind::ILightEmitter:
			return ProtocolSignatureInfo{
				kind,
				IrValueKind::Float3,
				PhysicalType::RadianceNit,
				4u,
				"float3",
				"float3 worldPos, float3 surfaceNormal, float3 lightPos, float intensityNit",
				"float3, float3, float3, float",
				"float3",
				"float3 worldPos, float3 surfaceNormal, float3 lightPos, float intensityNit",
			};
		case ShaderProtocolKind::IPostStage:
			return ProtocolSignatureInfo{
				kind,
				IrValueKind::Float4,
				PhysicalType::LinearRec709,
				4u,
				"float4",
				"float4 hdrColor, float2 uv, float exposure, float timeSec",
				"float4, float2, float, float",
				"float4",
				"float4 hdrColor, float2 uv, float exposure, float timeSec",
			};
	}
	return ProtocolSignatureInfo{};
}

struct IrGraph {
	std::string graphName = "unnamed_orra_shader";
	std::vector<IrNode> nodes{};
	std::vector<ProtocolImplSpec> protocolImpls{};
	std::vector<IrValueId> outputNodeIds{};

	[[nodiscard]] const IrNode* findNode( IrValueId id ) const noexcept {
		if ( !id.valid() || id.index >= nodes.size() ) {
			return nullptr;
		}
		return &nodes[id.index];
	}

	[[nodiscard]] IrNode* findNodeMutable( IrValueId id ) noexcept {
		if ( !id.valid() || id.index >= nodes.size() ) {
			return nullptr;
		}
		return &nodes[id.index];
	}

	[[nodiscard]] size_t nodeCount() const noexcept { return nodes.size(); }

	[[nodiscard]] std::vector<const ProtocolImplSpec*>
	protocolImplsFor( ShaderProtocolKind kind ) const {
		std::vector<const ProtocolImplSpec*> out;
		for ( const auto& p : protocolImpls ) {
			if ( p.kind == kind ) {
				out.push_back( &p );
			}
		}
		std::sort( out.begin(), out.end(),
				   []( const ProtocolImplSpec* a, const ProtocolImplSpec* b ) {
					   return a->dispatchIndex < b->dispatchIndex;
				   } );
		return out;
	}
};

// ============================================================================
// 4. Ergonomic Strongly-Typed SSA Graph Builder
// ============================================================================

class IrBuilder {
	IrGraph graph_{};

	IrValueId pushNode( IrNode n ) {
		n.id = IrValueId{ static_cast<uint32_t>( graph_.nodes.size() ) };
		if ( n.loc.file.empty() ) {
			n.loc.file = graph_.graphName + ".ir";
		}
		if ( n.loc.line == 0u ) {
			n.loc.line = 1u;
		}
		const IrValueId id = n.id;
		graph_.nodes.push_back( std::move( n ) );
		return id;
	}

	[[nodiscard]] PhysicalType typeOf( IrValueId id ) const noexcept {
		const IrNode* n = graph_.findNode( id );
		return n ? n->physicalType : PhysicalType::ScalarDimensionless;
	}

	[[nodiscard]] IrValueKind kindOf( IrValueId id ) const noexcept {
		const IrNode* n = graph_.findNode( id );
		return n ? n->valueKind : IrValueKind::Float1;
	}

public:
	explicit IrBuilder( std::string graphName = "orra_shader_ir" ) {
		graph_.graphName = std::move( graphName );
	}

	[[nodiscard]] const IrGraph& graph() const noexcept { return graph_; }
	[[nodiscard]] IrGraph& graphMutable() noexcept { return graph_; }
	[[nodiscard]] IrGraph takeGraph() noexcept { return std::move( graph_ ); }

	void registerProtocolImpl( ProtocolImplSpec spec ) {
		if ( spec.loc.file.empty() ) {
			spec.loc.file = graph_.graphName + "_protocols.ir";
		}
		if ( spec.loc.line == 0u ) {
			spec.loc.line = 1u;
		}
		graph_.protocolImpls.push_back( std::move( spec ) );
	}

	IrValueId constScalar( float v, PhysicalType pt = PhysicalType::ScalarDimensionless,
						   std::string_view label = {}, IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::ConstScalar;
		n.physicalType = pt;
		n.valueKind = IrValueKind::Float1;
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.immediates = { v, v, v, v };
		return pushNode( std::move( n ) );
	}

	IrValueId constVec2( float x, float y, PhysicalType pt = PhysicalType::UvCoord,
						 std::string_view label = {}, IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::ConstVec2;
		n.physicalType = pt;
		n.valueKind = IrValueKind::Float2;
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.immediates = { x, y, 0.0f, 0.0f };
		return pushNode( std::move( n ) );
	}

	IrValueId constVec3( float x, float y, float z, PhysicalType pt = PhysicalType::LinearRec709,
						 std::string_view label = {}, IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::ConstVec3;
		n.physicalType = pt;
		n.valueKind = IrValueKind::Float3;
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.immediates = { x, y, z, 0.0f };
		return pushNode( std::move( n ) );
	}

	IrValueId constVec4( float x, float y, float z, float w, PhysicalType pt = PhysicalType::Spectral4Band,
						 std::string_view label = {}, IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::ConstVec4;
		n.physicalType = pt;
		n.valueKind = IrValueKind::Float4;
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.immediates = { x, y, z, w };
		return pushNode( std::move( n ) );
	}

	IrValueId param( uint32_t slotIndex, PhysicalType pt, std::string_view name,
					 bool differentiable = false, IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::Param;
		n.physicalType = pt;
		n.valueKind = physicalTypeDefaultKind( pt );
		n.label = std::string( name );
		n.loc = std::move( loc );
		n.paramIndex = slotIndex;
		n.isDifferentiableParam = differentiable;
		return pushNode( std::move( n ) );
	}

	IrValueId binaryOp( IrOpcode op, IrValueId lhs, IrValueId rhs, std::optional<PhysicalType> outType = {},
						std::string_view label = {}, IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = op;
		n.physicalType = outType.value_or( typeOf( lhs ) );
		const IrValueKind lk = kindOf( lhs );
		const IrValueKind rk = kindOf( rhs );
		n.valueKind = ( static_cast<uint32_t>( lk ) >= static_cast<uint32_t>( rk ) ) ? lk : rk;
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.inputs.push_back( IrSocketInput{ "lhs", lhs, std::nullopt } );
		n.inputs.push_back( IrSocketInput{ "rhs", rhs, std::nullopt } );
		return pushNode( std::move( n ) );
	}

	IrValueId add( IrValueId a, IrValueId b, std::string_view label = {}, IrSourceLocation loc = {} ) {
		return binaryOp( IrOpcode::Add, a, b, std::nullopt, label, std::move( loc ) );
	}
	IrValueId sub( IrValueId a, IrValueId b, std::string_view label = {}, IrSourceLocation loc = {} ) {
		return binaryOp( IrOpcode::Sub, a, b, std::nullopt, label, std::move( loc ) );
	}
	IrValueId mul( IrValueId a, IrValueId b, std::optional<PhysicalType> outType = {},
				   std::string_view label = {}, IrSourceLocation loc = {} ) {
		return binaryOp( IrOpcode::Mul, a, b, outType, label, std::move( loc ) );
	}
	IrValueId div( IrValueId a, IrValueId b, std::optional<PhysicalType> outType = {},
				   std::string_view label = {}, IrSourceLocation loc = {} ) {
		return binaryOp( IrOpcode::Div, a, b, outType, label, std::move( loc ) );
	}

	IrValueId unaryOp( IrOpcode op, IrValueId src, std::optional<PhysicalType> outType = {},
					   std::string_view label = {}, IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = op;
		n.physicalType = outType.value_or( typeOf( src ) );
		n.valueKind = kindOf( src );
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.inputs.push_back( IrSocketInput{ "x", src, std::nullopt } );
		return pushNode( std::move( n ) );
	}

	IrValueId mix( IrValueId a, IrValueId b, IrValueId t, std::string_view label = {},
				   IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::Mix;
		n.physicalType = typeOf( a );
		n.valueKind = kindOf( a );
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.inputs.push_back( IrSocketInput{ "a", a, std::nullopt } );
		n.inputs.push_back( IrSocketInput{ "b", b, std::nullopt } );
		n.inputs.push_back( IrSocketInput{ "t", t, std::nullopt } );
		return pushNode( std::move( n ) );
	}

	IrValueId dot( IrValueId a, IrValueId b, PhysicalType outType = PhysicalType::ScalarDimensionless,
				   std::string_view label = {}, IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::Dot;
		n.physicalType = outType;
		n.valueKind = IrValueKind::Float1;
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.inputs.push_back( IrSocketInput{ "a", a, std::nullopt } );
		n.inputs.push_back( IrSocketInput{ "b", b, std::nullopt } );
		return pushNode( std::move( n ) );
	}

	IrValueId swizzle( IrValueId vec, uint32_t lane, PhysicalType outType = PhysicalType::ScalarDimensionless,
					   std::string_view label = {}, IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::Swizzle;
		n.physicalType = outType;
		n.valueKind = IrValueKind::Float1;
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.swizzleLane = lane;
		n.inputs.push_back( IrSocketInput{ "vec", vec, std::nullopt } );
		return pushNode( std::move( n ) );
	}

	IrValueId combine3( IrValueId x, IrValueId y, IrValueId z, PhysicalType outType,
						std::string_view label = {}, IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::Combine3;
		n.physicalType = outType;
		n.valueKind = IrValueKind::Float3;
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.inputs.push_back( IrSocketInput{ "x", x, std::nullopt } );
		n.inputs.push_back( IrSocketInput{ "y", y, std::nullopt } );
		n.inputs.push_back( IrSocketInput{ "z", z, std::nullopt } );
		return pushNode( std::move( n ) );
	}

	// Explicit color-space conversion (e.g., sRGB -> LinearRec709 -> ACEScg -> Spectral4Band)
	IrValueId colorConvert( IrValueId src, PhysicalType dstColorSpace, std::string_view label = {},
							IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::ColorConvert;
		n.convertFromType = typeOf( src );
		n.physicalType = dstColorSpace;
		n.valueKind = physicalTypeDefaultKind( dstColorSpace );
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.inputs.push_back( IrSocketInput{ "color", src, std::nullopt } );
		return pushNode( std::move( n ) );
	}

	// Explicit RoughnessPerceptual -> AlphaRoughness conversion (alpha = max(r^2, alphaMin))
	IrValueId squareRoughness( IrValueId perceptualRoughness, std::string_view label = {},
							   IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::SquareRoughness;
		n.physicalType = PhysicalType::AlphaRoughness;
		n.valueKind = IrValueKind::Float1;
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.inputs.push_back( IrSocketInput{ "roughness", perceptualRoughness, PhysicalType::RoughnessPerceptual } );
		return pushNode( std::move( n ) );
	}

	IrValueId sqrtAlphaToRoughness( IrValueId alphaRoughness, std::string_view label = {},
									IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::SqrtAlphaToRoughness;
		n.physicalType = PhysicalType::RoughnessPerceptual;
		n.valueKind = IrValueKind::Float1;
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.inputs.push_back( IrSocketInput{ "alpha", alphaRoughness, PhysicalType::AlphaRoughness } );
		return pushNode( std::move( n ) );
	}

	IrValueId normalTangentToWorld( IrValueId tangentNormal, std::string_view label = {},
									IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::NormalTangentToWorld;
		n.physicalType = PhysicalType::NormalsWorld;
		n.valueKind = IrValueKind::Float3;
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.inputs.push_back( IrSocketInput{ "normal_ts", tangentNormal, PhysicalType::NormalsTangent } );
		return pushNode( std::move( n ) );
	}

	IrValueId normalWorldToTangent( IrValueId worldNormal, std::string_view label = {},
									IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::NormalWorldToTangent;
		n.physicalType = PhysicalType::NormalsTangent;
		n.valueKind = IrValueKind::Float3;
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.inputs.push_back( IrSocketInput{ "normal_ws", worldNormal, PhysicalType::NormalsWorld } );
		return pushNode( std::move( n ) );
	}

	IrValueId unitScale( IrValueId src, float factor, PhysicalType dstType, std::string_view label = {},
						 IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::UnitScale;
		n.physicalType = dstType;
		n.valueKind = kindOf( src );
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.immediates = { factor, 0.0f, 0.0f, 0.0f };
		n.inputs.push_back( IrSocketInput{ "value", src, std::nullopt } );
		return pushNode( std::move( n ) );
	}

	IrValueId dfdx( IrValueId src, std::string_view label = {}, IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::Dfdx;
		n.physicalType = PhysicalType::ScalarDimensionless;
		n.valueKind = kindOf( src );
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.inputs.push_back( IrSocketInput{ "value", src, std::nullopt } );
		return pushNode( std::move( n ) );
	}

	IrValueId dfdy( IrValueId src, std::string_view label = {}, IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::Dfdy;
		n.physicalType = PhysicalType::ScalarDimensionless;
		n.valueKind = kindOf( src );
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.inputs.push_back( IrSocketInput{ "value", src, std::nullopt } );
		return pushNode( std::move( n ) );
	}

	IrValueId toksvigVariance( IrValueId alphaRoughness, IrValueId dNdx, IrValueId dNdy, float scale,
							   std::string_view label = {}, IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::ToksvigVariance;
		n.physicalType = PhysicalType::AlphaRoughness;
		n.valueKind = IrValueKind::Float1;
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.immediates = { scale, 0.0f, 0.0f, 0.0f };
		n.inputs.push_back( IrSocketInput{ "alpha", alphaRoughness, PhysicalType::AlphaRoughness } );
		n.inputs.push_back( IrSocketInput{ "dNdx", dNdx, std::nullopt } );
		n.inputs.push_back( IrSocketInput{ "dNdy", dNdy, std::nullopt } );
		return pushNode( std::move( n ) );
	}

	IrValueId protocolCall( ShaderProtocolKind kind, std::span<const IrValueId> args,
							std::string_view implHint = {}, std::string_view label = {},
							IrSourceLocation loc = {} ) {
		const ProtocolSignatureInfo sig = protocolSignatureInfo( kind );
		IrNode n{};
		n.opcode = IrOpcode::ProtocolCall;
		n.protocolKind = kind;
		n.protocolImplName = std::string( implHint );
		n.physicalType = sig.returnPhysType;
		n.valueKind = sig.returnKind;
		n.label = std::string( label );
		n.loc = std::move( loc );
		for ( size_t i = 0u; i < args.size(); ++i ) {
			std::optional<PhysicalType> req{};
			if ( kind == ShaderProtocolKind::IBsdfLobe && i == 1u ) {
				req = PhysicalType::AlphaRoughness;
			}
			n.inputs.push_back( IrSocketInput{ "arg" + std::to_string( i ), args[i], req } );
		}
		return pushNode( std::move( n ) );
	}

	IrValueId ggxNdf( IrValueId ndoth, IrValueId alphaRoughness, std::string_view label = {},
					  IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::GgxNdf;
		n.physicalType = PhysicalType::ScalarDimensionless;
		n.valueKind = IrValueKind::Float1;
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.inputs.push_back( IrSocketInput{ "ndoth", ndoth, std::nullopt } );
		n.inputs.push_back( IrSocketInput{ "alpha", alphaRoughness, PhysicalType::AlphaRoughness } );
		return pushNode( std::move( n ) );
	}

	IrValueId smithGgxVis( IrValueId ndotv, IrValueId ndotl, IrValueId alphaRoughness,
						   std::string_view label = {}, IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::SmithGgxVis;
		n.physicalType = PhysicalType::ScalarDimensionless;
		n.valueKind = IrValueKind::Float1;
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.inputs.push_back( IrSocketInput{ "ndotv", ndotv, std::nullopt } );
		n.inputs.push_back( IrSocketInput{ "ndotl", ndotl, std::nullopt } );
		n.inputs.push_back( IrSocketInput{ "alpha", alphaRoughness, PhysicalType::AlphaRoughness } );
		return pushNode( std::move( n ) );
	}

	IrValueId fresnelSchlick( IrValueId f0, IrValueId vdoth, std::string_view label = {},
							  IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::FresnelSchlick;
		n.physicalType = typeOf( f0 );
		n.valueKind = kindOf( f0 );
		n.label = std::string( label );
		n.loc = std::move( loc );
		n.inputs.push_back( IrSocketInput{ "f0", f0, std::nullopt } );
		n.inputs.push_back( IrSocketInput{ "vdoth", vdoth, std::nullopt } );
		return pushNode( std::move( n ) );
	}

	IrValueId output( IrValueId src, PhysicalType expectedType, std::string_view outputName,
					  IrSourceLocation loc = {} ) {
		IrNode n{};
		n.opcode = IrOpcode::Output;
		n.physicalType = expectedType;
		n.valueKind = ( expectedType == PhysicalType::ScalarDimensionless )
						  ? kindOf( src )
						  : physicalTypeDefaultKind( expectedType );
		n.label = std::string( outputName );
		n.loc = std::move( loc );
		n.inputs.push_back( IrSocketInput{ "value", src, expectedType } );
		const IrValueId outId = pushNode( std::move( n ) );
		graph_.outputNodeIds.push_back( outId );
		return outId;
	}
};

// ============================================================================
// 5. Compile-Time Physical, Color-Space, Unit & DAG Validator
// ============================================================================

class IrValidator {
	OrraShaderIRConfig cfg_{};

	static bool typesCompatibleDirect( PhysicalType expected, PhysicalType actual ) noexcept {
		if ( expected == actual ) {
			return true;
		}
		// ScalarDimensionless and Normalized01 can feed generic dimensionless scalar math,
		// EXCEPT never bypass strict RoughnessPerceptual <-> AlphaRoughness or ColorSpace or NormalSpace.
		if ( expected == PhysicalType::ScalarDimensionless && actual == PhysicalType::Normalized01 ) {
			return true;
		}
		return false;
	}

	static ShaderIrErrorCode classifyMismatch( PhysicalType expected, PhysicalType actual,
											   std::string& outFixHint ) {
		if ( isColorSpaceType( expected ) || isColorSpaceType( actual ) ) {
			outFixHint = "Insert explicit IrBuilder::colorConvert(value, PhysicalType::" +
						 std::string( physicalTypeName( expected ) ) + ") to convert " +
						 std::string( physicalTypeName( actual ) ) + " -> " +
						 std::string( physicalTypeName( expected ) );
			return ShaderIrErrorCode::ColorSpaceMismatch;
		}
		if ( isRoughnessType( expected ) || isRoughnessType( actual ) ) {
			if ( actual == PhysicalType::RoughnessPerceptual && expected == PhysicalType::AlphaRoughness ) {
				outFixHint =
					"Insert explicit IrBuilder::squareRoughness(roughness) to convert RoughnessPerceptual -> AlphaRoughness";
			} else if ( actual == PhysicalType::AlphaRoughness &&
						expected == PhysicalType::RoughnessPerceptual ) {
				outFixHint =
					"Insert explicit IrBuilder::sqrtAlphaToRoughness(alpha) to convert AlphaRoughness -> RoughnessPerceptual";
			} else {
				outFixHint = "Provide an explicit roughness conversion node matching " +
							 std::string( physicalTypeName( expected ) );
			}
			return ShaderIrErrorCode::RoughnessUnitMismatch;
		}
		if ( isNormalSpaceType( expected ) || isNormalSpaceType( actual ) ) {
			if ( actual == PhysicalType::NormalsTangent && expected == PhysicalType::NormalsWorld ) {
				outFixHint = "Insert IrBuilder::normalTangentToWorld(normal) before wiring into NormalsWorld";
			} else if ( actual == PhysicalType::NormalsWorld && expected == PhysicalType::NormalsTangent ) {
				outFixHint = "Insert IrBuilder::normalWorldToTangent(normal) before wiring into NormalsTangent";
			} else {
				outFixHint = "Convert normal vector to " + std::string( physicalTypeName( expected ) );
			}
			return ShaderIrErrorCode::NormalSpaceMismatch;
		}
		outFixHint = "Insert explicit unit conversion (IrBuilder::unitScale) from " +
					 std::string( physicalTypeName( actual ) ) + " to " +
					 std::string( physicalTypeName( expected ) );
		return ShaderIrErrorCode::PhysicalUnitMismatch;
	}

public:
	explicit IrValidator( const OrraShaderIRConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	[[nodiscard]] ShaderIrValidationReport validate( const IrGraph& g ) const {
		ShaderIrValidationReport report{};
		auto emit = [&]( ShaderIrDiagnostic d ) {
			if ( report.diagnostics.size() < cfg_.maxDiagnostics ) {
				report.diagnostics.push_back( std::move( d ) );
			} else {
				report.truncated = true;
			}
		};

		if ( !cfg_.enabled ) {
			return report;
		}

		if ( g.nodes.empty() ) {
			ShaderIrDiagnostic d{};
			d.nodeId = 0u;
			d.socketName = "<graph>";
			d.sourceFile = g.graphName + ".ir";
			d.sourceLine = 1u;
			d.code = ShaderIrErrorCode::EmptyGraph;
			d.message = "Shader IR graph contains zero SSA nodes";
			d.fixHint = "Add input parameters, shader ops, and at least one output node via IrBuilder";
			emit( std::move( d ) );
			return report;
		}

		if ( g.nodes.size() > cfg_.maxNodes ) {
			ShaderIrDiagnostic d{};
			d.nodeId = static_cast<uint32_t>( g.nodes.size() );
			d.socketName = "<graph>";
			d.sourceFile = g.graphName + ".ir";
			d.sourceLine = 1u;
			d.code = ShaderIrErrorCode::GraphLimitExceeded;
			d.message = "Graph node count (" + std::to_string( g.nodes.size() ) + ") exceeds max_nodes (" +
						std::to_string( cfg_.maxNodes ) + ")";
			d.fixHint = "Increase max_nodes in Engine/Config/Shaders/orra_shader_ir_config.json or simplify graph";
			emit( std::move( d ) );
			return report;
		}

		if ( g.protocolImpls.size() > cfg_.maxProtocolBindings ) {
			ShaderIrDiagnostic d{};
			d.nodeId = 0u;
			d.socketName = "<protocols>";
			d.sourceFile = g.graphName + ".ir";
			d.sourceLine = 1u;
			d.code = ShaderIrErrorCode::GraphLimitExceeded;
			d.message = "Protocol binding count exceeds max_protocol_bindings";
			d.fixHint = "Increase max_protocol_bindings in Engine/Config/Shaders/orra_shader_ir_config.json";
			emit( std::move( d ) );
			return report;
		}

		// 1. Validate references, arity, physical types, color spaces, and protocol signatures.
		for ( size_t idx = 0u; idx < g.nodes.size(); ++idx ) {
			const IrNode& node = g.nodes[idx];

			for ( const IrSocketInput& sock : node.inputs ) {
				const IrNode* src = g.findNode( sock.valueId );
				if ( src == nullptr ) {
					ShaderIrDiagnostic d{};
					d.nodeId = node.id.index;
					d.socketName = sock.socketName;
					d.sourceFile = node.loc.file;
					d.sourceLine = node.loc.line;
					d.code = ShaderIrErrorCode::InvalidNodeRef;
					d.message = "Socket '" + sock.socketName + "' references invalid SSA value #" +
								std::to_string( sock.valueId.index );
					d.fixHint = "Connect a valid IrValueId created by the same IrBuilder";
					emit( std::move( d ) );
					continue;
				}

				if ( cfg_.strictPhysicalTypes && sock.requiredType.has_value() ) {
					const PhysicalType expT = *sock.requiredType;
					const PhysicalType actT = src->physicalType;
					if ( !typesCompatibleDirect( expT, actT ) ) {
						ShaderIrDiagnostic d{};
						d.nodeId = node.id.index;
						d.socketName = sock.socketName;
						d.sourceFile = node.loc.file;
						d.sourceLine = node.loc.line;
						d.expectedType = expT;
						d.actualType = actT;
						d.code = classifyMismatch( expT, actT, d.fixHint );
						d.message = "Incompatible physical type on socket '" + sock.socketName + "': expected " +
									std::string( physicalTypeName( expT ) ) + ", got " +
									std::string( physicalTypeName( actT ) );
						emit( std::move( d ) );
					}
				}
			}

			// Strict binary/ternary operand compatibility (no implicit sRGB+Linear, ACEScg+Rec709,
			// RoughnessPerceptual+AlphaRoughness, or NormalsWorld+NormalsTangent!).
			if ( cfg_.strictPhysicalTypes &&
				 ( node.opcode == IrOpcode::Add || node.opcode == IrOpcode::Sub ||
				   node.opcode == IrOpcode::Mix || node.opcode == IrOpcode::Min ||
				   node.opcode == IrOpcode::Max ) &&
				 node.inputs.size() >= 2u ) {
				const IrNode* a = g.findNode( node.inputs[0].valueId );
				const IrNode* b = g.findNode( node.inputs[1].valueId );
				if ( a != nullptr && b != nullptr && a->physicalType != b->physicalType ) {
					const bool bothDimensionless =
						( a->physicalType == PhysicalType::ScalarDimensionless ||
						  a->physicalType == PhysicalType::Normalized01 ) &&
						( b->physicalType == PhysicalType::ScalarDimensionless ||
						  b->physicalType == PhysicalType::Normalized01 );
					if ( !bothDimensionless ) {
						ShaderIrDiagnostic d{};
						d.nodeId = node.id.index;
						d.socketName = node.inputs[1].socketName;
						d.sourceFile = node.loc.file;
						d.sourceLine = node.loc.line;
						d.expectedType = a->physicalType;
						d.actualType = b->physicalType;
						d.code = classifyMismatch( a->physicalType, b->physicalType, d.fixHint );
						d.message = "Mismatched operand physical types: lhs is " +
									std::string( physicalTypeName( a->physicalType ) ) + ", rhs is " +
									std::string( physicalTypeName( b->physicalType ) );
						emit( std::move( d ) );
					}
				}
			}

			if ( cfg_.strictPhysicalTypes && node.opcode == IrOpcode::Mul && node.inputs.size() >= 2u ) {
				const IrNode* a = g.findNode( node.inputs[0].valueId );
				const IrNode* b = g.findNode( node.inputs[1].valueId );
				if ( a != nullptr && b != nullptr ) {
					const bool aColor = isColorSpaceType( a->physicalType );
					const bool bColor = isColorSpaceType( b->physicalType );
					if ( aColor && bColor && a->physicalType != b->physicalType ) {
						ShaderIrDiagnostic d{};
						d.nodeId = node.id.index;
						d.socketName = "rhs";
						d.sourceFile = node.loc.file;
						d.sourceLine = node.loc.line;
						d.expectedType = a->physicalType;
						d.actualType = b->physicalType;
						d.code = classifyMismatch( a->physicalType, b->physicalType, d.fixHint );
						d.message = "Cannot multiply distinct color spaces " +
									std::string( physicalTypeName( a->physicalType ) ) + " and " +
									std::string( physicalTypeName( b->physicalType ) ) + " without ColorConvert";
						emit( std::move( d ) );
					}
					if ( a->physicalType == PhysicalType::sRGB || b->physicalType == PhysicalType::sRGB ) {
						ShaderIrDiagnostic d{};
						d.nodeId = node.id.index;
						d.socketName = ( a->physicalType == PhysicalType::sRGB ) ? "lhs" : "rhs";
						d.sourceFile = node.loc.file;
						d.sourceLine = node.loc.line;
						d.expectedType = PhysicalType::LinearRec709;
						d.actualType = PhysicalType::sRGB;
						d.code = ShaderIrErrorCode::ColorSpaceMismatch;
						d.message = "Arithmetic multiply on non-linear sRGB signal is physically invalid";
						d.fixHint = "Insert IrBuilder::colorConvert(srgb, PhysicalType::LinearRec709) first";
						emit( std::move( d ) );
					}
				}
			}

			if ( node.opcode == IrOpcode::ColorConvert && !node.inputs.empty() ) {
				const IrNode* src = g.findNode( node.inputs[0].valueId );
				if ( src != nullptr && !isColorSpaceType( src->physicalType ) &&
					 src->physicalType != PhysicalType::RadianceNit ) {
					ShaderIrDiagnostic d{};
					d.nodeId = node.id.index;
					d.socketName = "color";
					d.sourceFile = node.loc.file;
					d.sourceLine = node.loc.line;
					d.expectedType = PhysicalType::LinearRec709;
					d.actualType = src->physicalType;
					d.code = ShaderIrErrorCode::ColorSpaceMismatch;
					d.message = "ColorConvert source must be a color-space or RadianceNit value, got " +
								std::string( physicalTypeName( src->physicalType ) );
					d.fixHint = "Wire an sRGB, LinearRec709, ACEScg, or Spectral4Band node into ColorConvert";
					emit( std::move( d ) );
				}
			}

			if ( node.opcode == IrOpcode::ProtocolCall ) {
				const ProtocolSignatureInfo sig = protocolSignatureInfo( node.protocolKind );
				if ( node.inputs.size() != sig.argCount ) {
					ShaderIrDiagnostic d{};
					d.nodeId = node.id.index;
					d.socketName = "args";
					d.sourceFile = node.loc.file;
					d.sourceLine = node.loc.line;
					d.code = ShaderIrErrorCode::ProtocolSignatureMismatch;
					d.message = "Protocol '" + std::string( protocolKindName( node.protocolKind ) ) +
								"' expects " + std::to_string( sig.argCount ) + " arguments, got " +
								std::to_string( node.inputs.size() );
					d.fixHint = "Match canonical protocol signature: (" + std::string( sig.mslParamList ) + ")";
					emit( std::move( d ) );
				}
				const auto impls = g.protocolImplsFor( node.protocolKind );
				if ( impls.empty() ) {
					ShaderIrDiagnostic d{};
					d.nodeId = node.id.index;
					d.socketName = "protocol";
					d.sourceFile = node.loc.file;
					d.sourceLine = node.loc.line;
					d.code = ShaderIrErrorCode::MissingProtocolImplementation;
					d.message = "No implementation registered for protocol '" +
								std::string( protocolKindName( node.protocolKind ) ) + "'";
					d.fixHint = "Register at least one ProtocolImplSpec via IrBuilder::registerProtocolImpl()";
					emit( std::move( d ) );
				}
			}
		}

		// 2. 3-color DFS cycle check to enforce strict SSA DAG acyclicity.
		std::vector<uint8_t> color( g.nodes.size(), 0u );
		auto dfs = [&]( auto&& self, uint32_t u ) -> void {
			color[u] = 1u;
			for ( const IrSocketInput& sock : g.nodes[u].inputs ) {
				if ( !sock.valueId.valid() || sock.valueId.index >= g.nodes.size() ) {
					continue;
				}
				const uint32_t v = sock.valueId.index;
				if ( color[v] == 1u ) {
					ShaderIrDiagnostic d{};
					d.nodeId = u;
					d.socketName = sock.socketName;
					d.sourceFile = g.nodes[u].loc.file;
					d.sourceLine = g.nodes[u].loc.line;
					d.code = ShaderIrErrorCode::CycleDetected;
					d.message = "Cyclic SSA dependency detected between node#" + std::to_string( u ) +
								" and node#" + std::to_string( v );
					d.fixHint = "Break feedback cycle; SSA IR graphs must be strictly acyclic DAGs";
					emit( std::move( d ) );
					continue;
				}
				if ( color[v] == 0u ) {
					self( self, v );
				}
			}
			color[u] = 2u;
		};
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( g.nodes.size() ); ++i ) {
			if ( color[i] == 0u ) {
				dfs( dfs, i );
			}
		}

		return report;
	}
};

// ============================================================================
// 6. Automatic Screen-Space Derivative & Toksvig / LEAN Anti-Aliasing Pass
// ============================================================================

struct IrDerivativePassResult {
	IrGraph graph{};
	uint32_t insertedDfdxNodes = 0u;
	uint32_t insertedDfdyNodes = 0u;
	uint32_t insertedToksvigNodes = 0u;
	IrValueId filteredAlphaNodeId{};
};

class IrDerivativePass {
	OrraShaderIRConfig cfg_{};

public:
	explicit IrDerivativePass( const OrraShaderIRConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	// Inserts analytical dfdx/dfdy normal-gradient nodes and Toksvig/LEAN roughness-variance
	// anti-aliasing nodes whenever a graph consumes both a surface normal and AlphaRoughness.
	[[nodiscard]] IrDerivativePassResult run( const IrGraph& inputGraph ) const {
		IrDerivativePassResult res{};
		res.graph = inputGraph;
		if ( !cfg_.enabled || !cfg_.enableToksvigDerivatives ) {
			return res;
		}

		IrValueId normalId{};
		IrValueId alphaId{};
		for ( const IrNode& n : res.graph.nodes ) {
			if ( !normalId.valid() &&
				 ( n.physicalType == PhysicalType::NormalsWorld ||
				   n.physicalType == PhysicalType::NormalsTangent ) ) {
				normalId = n.id;
			}
			if ( !alphaId.valid() && n.physicalType == PhysicalType::AlphaRoughness ) {
				alphaId = n.id;
			}
		}

		if ( !normalId.valid() || !alphaId.valid() ) {
			return res;
		}

		const IrNode normalCopy = *res.graph.findNode( normalId );
		const IrNode alphaCopy = *res.graph.findNode( alphaId );

		auto appendNode = [&]( IrNode node ) -> IrValueId {
			node.id = IrValueId{ static_cast<uint32_t>( res.graph.nodes.size() ) };
			const IrValueId id = node.id;
			res.graph.nodes.push_back( std::move( node ) );
			return id;
		};

		IrNode dNdx{};
		dNdx.opcode = IrOpcode::Dfdx;
		dNdx.physicalType = PhysicalType::ScalarDimensionless;
		dNdx.valueKind = IrValueKind::Float3;
		dNdx.label = "toksvig_dNdx";
		dNdx.loc = normalCopy.loc;
		dNdx.inputs.push_back( IrSocketInput{ "value", normalId, std::nullopt } );
		const IrValueId dNdxId = appendNode( std::move( dNdx ) );
		++res.insertedDfdxNodes;

		IrNode dNdy{};
		dNdy.opcode = IrOpcode::Dfdy;
		dNdy.physicalType = PhysicalType::ScalarDimensionless;
		dNdy.valueKind = IrValueKind::Float3;
		dNdy.label = "toksvig_dNdy";
		dNdy.loc = normalCopy.loc;
		dNdy.inputs.push_back( IrSocketInput{ "value", normalId, std::nullopt } );
		const IrValueId dNdyId = appendNode( std::move( dNdy ) );
		++res.insertedDfdyNodes;

		IrNode tok{};
		tok.opcode = IrOpcode::ToksvigVariance;
		tok.physicalType = PhysicalType::AlphaRoughness;
		tok.valueKind = IrValueKind::Float1;
		tok.label = "toksvig_alpha_aa";
		tok.loc = alphaCopy.loc;
		tok.immediates = { cfg_.toksvigVarianceScale, 0.0f, 0.0f, 0.0f };
		tok.inputs.push_back( IrSocketInput{ "alpha", alphaId, PhysicalType::AlphaRoughness } );
		tok.inputs.push_back( IrSocketInput{ "dNdx", dNdxId, std::nullopt } );
		tok.inputs.push_back( IrSocketInput{ "dNdy", dNdyId, std::nullopt } );
		const IrValueId tokId = appendNode( std::move( tok ) );
		++res.insertedToksvigNodes;
		res.filteredAlphaNodeId = tokId;

		// Rewire downstream consumers of the raw alpha node (e.g., GgxNdf, SmithGgxVis, ProtocolCall)
		// to consume the Toksvig anti-aliased alpha roughness automatically.
		for ( IrNode& n : res.graph.nodes ) {
			if ( n.id == tokId || n.id == dNdxId || n.id == dNdyId || n.id == alphaId ) {
				continue;
			}
			if ( n.opcode == IrOpcode::GgxNdf || n.opcode == IrOpcode::SmithGgxVis ||
				 n.opcode == IrOpcode::ProtocolCall ) {
				for ( IrSocketInput& sock : n.inputs ) {
					if ( sock.valueId == alphaId ) {
						sock.valueId = tokId;
					}
				}
			}
		}

		return res;
	}
};

// ============================================================================
// 7. Reverse-Mode Automatic Differentiation Pass (SSA Tape + InverseBrdfFitter)
// ============================================================================

struct IrAutodiffTapeResult {
	IrGraph adjointGraph{};
	std::unordered_map<std::string, IrValueId> paramGradientOutputs{};
	bool succeeded = false;
	std::string errorMessage{};
};

struct IrBrdfFiniteDiffGradients {
	float dBaseColor[3] = { 0.0f, 0.0f, 0.0f };
	float dRoughness = 0.0f;
	float dMetallic = 0.0f;
	float dCoatWeight = 0.0f;
	float dSheenWeight = 0.0f;
	float dThinFilmNm = 0.0f;
	float dIor = 0.0f;
};

[[nodiscard]] inline std::vector<uint32_t>
computeIrTopologicalOrder( const IrGraph& g, std::span<const IrValueId> roots ) {
	std::vector<uint32_t> order;
	order.reserve( g.nodes.size() );
	std::vector<uint8_t> visited( g.nodes.size(), 0u );
	auto dfs = [&]( auto&& self, uint32_t u ) -> void {
		if ( u >= g.nodes.size() || visited[u] != 0u ) {
			return;
		}
		visited[u] = 1u;
		for ( const IrSocketInput& sock : g.nodes[u].inputs ) {
			if ( sock.valueId.valid() && sock.valueId.index < g.nodes.size() &&
				 visited[sock.valueId.index] == 0u ) {
				self( self, sock.valueId.index );
			}
		}
		order.push_back( u );
	};
	if ( !roots.empty() ) {
		for ( const IrValueId rid : roots ) {
			if ( rid.valid() && rid.index < g.nodes.size() ) {
				dfs( dfs, rid.index );
			}
		}
	} else {
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( g.nodes.size() ); ++i ) {
			if ( visited[i] == 0u ) {
				dfs( dfs, i );
			}
		}
	}
	return order;
}

class IrAutodiffPass {
	OrraShaderIRConfig cfg_{};

public:
	explicit IrAutodiffPass( const OrraShaderIRConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	// Builds an explicit SSA reverse-mode adjoint tape graph computing d(loss)/d(param_i)
	// for every differentiable parameter in `forwardGraph`.
	[[nodiscard]] IrAutodiffTapeResult buildAdjointGraph( const IrGraph& forwardGraph,
														  IrValueId lossValueId ) const {
		IrAutodiffTapeResult res{};
		if ( !cfg_.enabled || !cfg_.enableAutodiffTape ) {
			res.errorMessage = "Autodiff tape generation is disabled by config";
			return res;
		}
		const IrNode* lossNode = forwardGraph.findNode( lossValueId );
		if ( lossNode == nullptr ) {
			res.errorMessage = "Invalid lossValueId for reverse-mode autodiff";
			return res;
		}

		IrBuilder b( forwardGraph.graphName + "_adjoint" );
		b.graphMutable().nodes = forwardGraph.nodes;
		b.graphMutable().protocolImpls = forwardGraph.protocolImpls;

		const size_t fwdCount = forwardGraph.nodes.size();
		std::vector<IrValueId> adj( fwdCount, IrValueId{} );

		auto addAdj = [&]( IrValueId target, IrValueId contrib ) {
			if ( !target.valid() || target.index >= fwdCount || !contrib.valid() ) {
				return;
			}
			if ( !adj[target.index].valid() ) {
				adj[target.index] = contrib;
			} else {
				adj[target.index] = b.binaryOp( IrOpcode::Add, adj[target.index], contrib,
												PhysicalType::ScalarDimensionless,
												"adj_acc_" + std::to_string( target.index ) );
			}
		};

		// Seed dL/dL = 1.0
		adj[lossValueId.index] = b.constScalar( 1.0f, PhysicalType::ScalarDimensionless, "seed_dL",
												lossNode->loc );

		// Reverse true topological sweep (def-before-use guaranteed even after graph rewrites).
		const std::array<IrValueId, 1> lossRoot = { lossValueId };
		const std::vector<uint32_t> topo = computeIrTopologicalOrder( forwardGraph, lossRoot );
		for ( size_t rev = topo.size(); rev > 0u; --rev ) {
			const uint32_t i = topo[rev - 1u];
			const IrValueId dOut = adj[i];
			if ( !dOut.valid() ) {
				continue;
			}
			const IrNode node = forwardGraph.nodes[i];
			const IrSourceLocation loc = node.loc;

			switch ( node.opcode ) {
				case IrOpcode::ConstScalar:
				case IrOpcode::ConstVec2:
				case IrOpcode::ConstVec3:
				case IrOpcode::ConstVec4:
				case IrOpcode::Param:
					break;
				case IrOpcode::Output:
					if ( !node.inputs.empty() ) {
						addAdj( node.inputs[0].valueId, dOut );
					}
					break;
				case IrOpcode::Add:
					if ( node.inputs.size() >= 2u ) {
						addAdj( node.inputs[0].valueId, dOut );
						addAdj( node.inputs[1].valueId, dOut );
					}
					break;
				case IrOpcode::Sub:
					if ( node.inputs.size() >= 2u ) {
						addAdj( node.inputs[0].valueId, dOut );
						addAdj( node.inputs[1].valueId,
								b.unaryOp( IrOpcode::Neg, dOut, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::Mul:
					if ( node.inputs.size() >= 2u ) {
						const IrValueId a = node.inputs[0].valueId;
						const IrValueId bb = node.inputs[1].valueId;
						addAdj( a, b.binaryOp( IrOpcode::Mul, dOut, bb, PhysicalType::ScalarDimensionless, {}, loc ) );
						addAdj( bb, b.binaryOp( IrOpcode::Mul, dOut, a, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::Div:
					if ( node.inputs.size() >= 2u ) {
						const IrValueId a = node.inputs[0].valueId;
						const IrValueId bb = node.inputs[1].valueId;
						addAdj( a, b.binaryOp( IrOpcode::Div, dOut, bb, PhysicalType::ScalarDimensionless, {}, loc ) );
						const IrValueId b2 =
							b.binaryOp( IrOpcode::Mul, bb, bb, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId num =
							b.binaryOp( IrOpcode::Mul, dOut, a, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId frac =
							b.binaryOp( IrOpcode::Div, num, b2, PhysicalType::ScalarDimensionless, {}, loc );
						addAdj( bb,
								b.unaryOp( IrOpcode::Neg, frac, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::Fma:
					if ( node.inputs.size() >= 3u ) {
						const IrValueId a = node.inputs[0].valueId;
						const IrValueId bb = node.inputs[1].valueId;
						const IrValueId cc = node.inputs[2].valueId;
						addAdj( a, b.binaryOp( IrOpcode::Mul, dOut, bb, PhysicalType::ScalarDimensionless, {}, loc ) );
						addAdj( bb, b.binaryOp( IrOpcode::Mul, dOut, a, PhysicalType::ScalarDimensionless, {}, loc ) );
						addAdj( cc, dOut );
					}
					break;
				case IrOpcode::Neg:
					if ( !node.inputs.empty() ) {
						addAdj( node.inputs[0].valueId,
								b.unaryOp( IrOpcode::Neg, dOut, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::Rcp:
					if ( !node.inputs.empty() ) {
						const IrValueId a = node.inputs[0].valueId;
						const IrValueId a2 =
							b.binaryOp( IrOpcode::Mul, a, a, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId frac =
							b.binaryOp( IrOpcode::Div, dOut, a2, PhysicalType::ScalarDimensionless, {}, loc );
						addAdj( a,
								b.unaryOp( IrOpcode::Neg, frac, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::Sqrt:
					if ( !node.inputs.empty() ) {
						const IrValueId two = b.constScalar( 2.0f, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId den =
							b.binaryOp( IrOpcode::Mul, two, node.id, PhysicalType::ScalarDimensionless, {}, loc );
						addAdj( node.inputs[0].valueId,
								b.binaryOp( IrOpcode::Div, dOut, den, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::Sin:
					if ( !node.inputs.empty() ) {
						const IrValueId c = b.unaryOp( IrOpcode::Cos, node.inputs[0].valueId,
													   PhysicalType::ScalarDimensionless, {}, loc );
						addAdj( node.inputs[0].valueId,
								b.binaryOp( IrOpcode::Mul, dOut, c, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::Cos:
					if ( !node.inputs.empty() ) {
						const IrValueId s = b.unaryOp( IrOpcode::Sin, node.inputs[0].valueId,
													   PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId prod =
							b.binaryOp( IrOpcode::Mul, dOut, s, PhysicalType::ScalarDimensionless, {}, loc );
						addAdj( node.inputs[0].valueId,
								b.unaryOp( IrOpcode::Neg, prod, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::Exp:
					if ( !node.inputs.empty() ) {
						addAdj( node.inputs[0].valueId,
								b.binaryOp( IrOpcode::Mul, dOut, node.id, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::Log:
					if ( !node.inputs.empty() ) {
						addAdj( node.inputs[0].valueId,
								b.binaryOp( IrOpcode::Div, dOut, node.inputs[0].valueId,
											PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::Pow:
					if ( node.inputs.size() >= 2u ) {
						const IrValueId a = node.inputs[0].valueId;
						const IrValueId bb = node.inputs[1].valueId;
						const IrValueId one = b.constScalar( 1.0f, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId bm1 =
							b.binaryOp( IrOpcode::Sub, bb, one, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId pBm1 =
							b.binaryOp( IrOpcode::Pow, a, bm1, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId bp =
							b.binaryOp( IrOpcode::Mul, bb, pBm1, PhysicalType::ScalarDimensionless, {}, loc );
						addAdj( a, b.binaryOp( IrOpcode::Mul, dOut, bp, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::Mix:
					if ( node.inputs.size() >= 3u ) {
						const IrValueId a = node.inputs[0].valueId;
						const IrValueId bb = node.inputs[1].valueId;
						const IrValueId t = node.inputs[2].valueId;
						const IrValueId one = b.constScalar( 1.0f, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId omt =
							b.binaryOp( IrOpcode::Sub, one, t, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId bma =
							b.binaryOp( IrOpcode::Sub, bb, a, PhysicalType::ScalarDimensionless, {}, loc );
						addAdj( a, b.binaryOp( IrOpcode::Mul, dOut, omt, PhysicalType::ScalarDimensionless, {}, loc ) );
						addAdj( bb, b.binaryOp( IrOpcode::Mul, dOut, t, PhysicalType::ScalarDimensionless, {}, loc ) );
						addAdj( t, b.binaryOp( IrOpcode::Mul, dOut, bma, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::Dot:
					if ( node.inputs.size() >= 2u ) {
						const IrValueId a = node.inputs[0].valueId;
						const IrValueId bb = node.inputs[1].valueId;
						addAdj( a, b.binaryOp( IrOpcode::Mul, dOut, bb, PhysicalType::ScalarDimensionless, {}, loc ) );
						addAdj( bb, b.binaryOp( IrOpcode::Mul, dOut, a, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::Combine3:
					if ( node.inputs.size() >= 3u ) {
						addAdj( node.inputs[0].valueId,
								b.swizzle( dOut, 0u, PhysicalType::ScalarDimensionless, {}, loc ) );
						addAdj( node.inputs[1].valueId,
								b.swizzle( dOut, 1u, PhysicalType::ScalarDimensionless, {}, loc ) );
						addAdj( node.inputs[2].valueId,
								b.swizzle( dOut, 2u, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::SquareRoughness:
					if ( !node.inputs.empty() ) {
						const IrValueId r = node.inputs[0].valueId;
						const IrValueId two = b.constScalar( 2.0f, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId twoR =
							b.binaryOp( IrOpcode::Mul, two, r, PhysicalType::ScalarDimensionless, {}, loc );
						addAdj( r, b.binaryOp( IrOpcode::Mul, dOut, twoR, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::FresnelSchlick:
					if ( node.inputs.size() >= 2u ) {
						const IrValueId vdoth = node.inputs[1].valueId;
						const IrValueId one = b.constScalar( 1.0f, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId five = b.constScalar( 5.0f, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId omv =
							b.binaryOp( IrOpcode::Sub, one, vdoth, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId s5 =
							b.binaryOp( IrOpcode::Pow, omv, five, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId oms5 =
							b.binaryOp( IrOpcode::Sub, one, s5, PhysicalType::ScalarDimensionless, {}, loc );
						addAdj( node.inputs[0].valueId,
								b.binaryOp( IrOpcode::Mul, dOut, oms5, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::GgxNdf:
					if ( node.inputs.size() >= 2u ) {
						// dD/dAlpha = 2 * alpha * D * (1/a2 - 2*ndoth^2 / dDen)
						const IrValueId ndh = node.inputs[0].valueId;
						const IrValueId al = node.inputs[1].valueId;
						const IrValueId one = b.constScalar( 1.0f, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId two = b.constScalar( 2.0f, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId a2 =
							b.binaryOp( IrOpcode::Mul, al, al, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId ndh2 =
							b.binaryOp( IrOpcode::Mul, ndh, ndh, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId a2m1 =
							b.binaryOp( IrOpcode::Sub, a2, one, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId dDen =
							b.binaryOp( IrOpcode::Add,
										b.binaryOp( IrOpcode::Mul, ndh2, a2m1, PhysicalType::ScalarDimensionless, {}, loc ),
										one, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId invA2 =
							b.binaryOp( IrOpcode::Div, one, a2, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId t2 =
							b.binaryOp( IrOpcode::Div,
										b.binaryOp( IrOpcode::Mul, two, ndh2, PhysicalType::ScalarDimensionless, {}, loc ),
										dDen, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId bracket =
							b.binaryOp( IrOpcode::Sub, invA2, t2, PhysicalType::ScalarDimensionless, {}, loc );
						const IrValueId dDda = b.binaryOp(
							IrOpcode::Mul,
							b.binaryOp( IrOpcode::Mul, two, al, PhysicalType::ScalarDimensionless, {}, loc ),
							b.binaryOp( IrOpcode::Mul, node.id, bracket, PhysicalType::ScalarDimensionless, {}, loc ),
							PhysicalType::ScalarDimensionless, {}, loc );
						addAdj( al, b.binaryOp( IrOpcode::Mul, dOut, dDda, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::UnitScale:
					if ( !node.inputs.empty() ) {
						const IrValueId sc =
							b.constScalar( node.immediates[0], PhysicalType::ScalarDimensionless, {}, loc );
						addAdj( node.inputs[0].valueId,
								b.binaryOp( IrOpcode::Mul, dOut, sc, PhysicalType::ScalarDimensionless, {}, loc ) );
					}
					break;
				case IrOpcode::BrdfCombine:
					if ( node.inputs.size() >= 2u ) {
						addAdj( node.inputs[0].valueId, dOut );
						addAdj( node.inputs[1].valueId, dOut );
					}
					break;
				default:
					break;
			}
		}

		// Attach named gradient outputs for every differentiable parameter.
		for ( size_t i = 0u; i < fwdCount; ++i ) {
			const IrNode& pNode = forwardGraph.nodes[i];
			if ( pNode.opcode == IrOpcode::Param && pNode.isDifferentiableParam ) {
				IrValueId gId = adj[i];
				if ( !gId.valid() ) {
					gId = b.constScalar( 0.0f, PhysicalType::ScalarDimensionless, "zero_grad_" + pNode.label,
										 pNode.loc );
				}
				const IrValueId outId =
					b.output( gId, PhysicalType::ScalarDimensionless, "grad_" + pNode.label, pNode.loc );
				res.paramGradientOutputs.emplace( pNode.label, outId );
			}
		}

		res.adjointGraph = b.takeGraph();
		res.succeeded = true;
		return res;
	}

	// Direct InverseBrdfFitter-compatible forward + exact reverse-mode adjoint evaluation on CPU.
	[[nodiscard]] static IrBrdfAdjointOutput
	evaluateBrdfAdjointCpu( const IrEvalVertexInput& geom, const IrDifferentiableBrdfParams& params,
							const IrTargetSample& target ) noexcept {
		return irEvaluateBrdfForwardAndAdjoint( geom, params, target );
	}

	// Central finite-difference oracle for verifying reverse-mode adjoint gradients to < 1e-4.
	[[nodiscard]] static IrBrdfFiniteDiffGradients
	evaluateFiniteDiffGradientsCpu( const IrEvalVertexInput& geom, const IrDifferentiableBrdfParams& params,
									const IrTargetSample& target, float epsUnit = 5.0e-4f,
									float epsThinFilmNm = 5.0e-2f ) noexcept {
		ORRA_SH_NO_FP_CONTRACT
		auto evalLoss = [&]( const IrDifferentiableBrdfParams& pp ) noexcept -> float {
			const ShF3 pred = irEvaluateBrdfForward( geom, pp );
			const float d0 = pred.x - target.targetBrdfAndWeight.x;
			const float d1 = pred.y - target.targetBrdfAndWeight.y;
			const float d2 = pred.z - target.targetBrdfAndWeight.z;
			return 0.5f * shMax( 0.0f, target.targetBrdfAndWeight.w ) * ( d0 * d0 + d1 * d1 + d2 * d2 );
		};

		IrBrdfFiniteDiffGradients g{};
		const float inv2Eps = 1.0f / ( 2.0f * epsUnit );
		const float inv2EpsNm = 1.0f / ( 2.0f * epsThinFilmNm );

		// baseColor.r
		{
			IrDifferentiableBrdfParams pp = params;
			IrDifferentiableBrdfParams pm = params;
			pp.baseColorAndRoughness.x += epsUnit;
			pm.baseColorAndRoughness.x -= epsUnit;
			g.dBaseColor[0] = ( evalLoss( pp ) - evalLoss( pm ) ) * inv2Eps;
		}
		// baseColor.g
		{
			IrDifferentiableBrdfParams pp = params;
			IrDifferentiableBrdfParams pm = params;
			pp.baseColorAndRoughness.y += epsUnit;
			pm.baseColorAndRoughness.y -= epsUnit;
			g.dBaseColor[1] = ( evalLoss( pp ) - evalLoss( pm ) ) * inv2Eps;
		}
		// baseColor.b
		{
			IrDifferentiableBrdfParams pp = params;
			IrDifferentiableBrdfParams pm = params;
			pp.baseColorAndRoughness.z += epsUnit;
			pm.baseColorAndRoughness.z -= epsUnit;
			g.dBaseColor[2] = ( evalLoss( pp ) - evalLoss( pm ) ) * inv2Eps;
		}
		// roughness
		{
			IrDifferentiableBrdfParams pp = params;
			IrDifferentiableBrdfParams pm = params;
			pp.baseColorAndRoughness.w += epsUnit;
			pm.baseColorAndRoughness.w -= epsUnit;
			g.dRoughness = ( evalLoss( pp ) - evalLoss( pm ) ) * inv2Eps;
		}
		// metallic
		{
			IrDifferentiableBrdfParams pp = params;
			IrDifferentiableBrdfParams pm = params;
			pp.metallicCoatSheenThinFilm.x += epsUnit;
			pm.metallicCoatSheenThinFilm.x -= epsUnit;
			g.dMetallic = ( evalLoss( pp ) - evalLoss( pm ) ) * inv2Eps;
		}
		// coatWeight
		{
			IrDifferentiableBrdfParams pp = params;
			IrDifferentiableBrdfParams pm = params;
			pp.metallicCoatSheenThinFilm.y += epsUnit;
			pm.metallicCoatSheenThinFilm.y -= epsUnit;
			g.dCoatWeight = ( evalLoss( pp ) - evalLoss( pm ) ) * inv2Eps;
		}
		// sheenWeight
		{
			IrDifferentiableBrdfParams pp = params;
			IrDifferentiableBrdfParams pm = params;
			pp.metallicCoatSheenThinFilm.z += epsUnit;
			pm.metallicCoatSheenThinFilm.z -= epsUnit;
			g.dSheenWeight = ( evalLoss( pp ) - evalLoss( pm ) ) * inv2Eps;
		}
		// thinFilmNm
		{
			IrDifferentiableBrdfParams pp = params;
			IrDifferentiableBrdfParams pm = params;
			pp.metallicCoatSheenThinFilm.w += epsThinFilmNm;
			pm.metallicCoatSheenThinFilm.w -= epsThinFilmNm;
			g.dThinFilmNm = ( evalLoss( pp ) - evalLoss( pm ) ) * inv2EpsNm;
		}
		// ior
		{
			IrDifferentiableBrdfParams pp = params;
			IrDifferentiableBrdfParams pm = params;
			pp.iorCoatRoughSheenRoughFilm.x += epsUnit;
			pm.iorCoatRoughSheenRoughFilm.x -= epsUnit;
			g.dIor = ( evalLoss( pp ) - evalLoss( pm ) ) * inv2Eps;
		}

		return g;
	}

	// Zero-coupling template adapter from engine::materials::frontier::FittedOrraMaterial.
	template <typename FittedMatT>
	[[nodiscard]] static IrDifferentiableBrdfParams fromFittedMaterial( const FittedMatT& m,
																		float dielectricIor = 1.5f,
																		float filmIor = 1.65f ) noexcept {
		IrDifferentiableBrdfParams p{};
		const float avgRough = 0.5f * ( m.roughnessX + m.roughnessY );
		p.baseColorAndRoughness = shMakeFloat4( m.baseColor[0], m.baseColor[1], m.baseColor[2], avgRough );
		p.metallicCoatSheenThinFilm = shMakeFloat4( m.metallic, m.clearcoat, m.sheen, m.thinFilmNm );
		p.iorCoatRoughSheenRoughFilm =
			shMakeFloat4( dielectricIor, m.clearcoatRoughness, m.sheenRoughness, filmIor );
		return p;
	}
};

// ============================================================================
// 8. Bidirectional #line SourceMap & Multi-Target Emission (Metal 3.1 + HLSL)
// ============================================================================

struct IrSourceMapEntry {
	uint32_t generatedLine = 1u;
	uint32_t nodeId = kIrInvalidValueId;
	std::string sourceFile{};
	uint32_t sourceLine = 1u;
	std::string label{};
};

struct IrSourceMap {
	std::vector<IrSourceMapEntry> entries{};

	[[nodiscard]] const IrSourceMapEntry* mapGeneratedLine( uint32_t genLine ) const noexcept {
		if ( genLine == 0u || entries.empty() ) {
			return nullptr;
		}
		const auto it = std::lower_bound(
			entries.begin(), entries.end(), genLine,
			[]( const IrSourceMapEntry& e, uint32_t target ) { return e.generatedLine < target; } );
		if ( it != entries.end() && it->generatedLine == genLine ) {
			return &*it;
		}
		if ( it != entries.begin() ) {
			return &*std::prev( it );
		}
		return nullptr;
	}

	[[nodiscard]] uint32_t mapOriginalLocation( std::string_view file, uint32_t origLine ) const noexcept {
		for ( const auto& e : entries ) {
			if ( e.sourceFile == file && e.sourceLine == origLine ) {
				return e.generatedLine;
			}
		}
		return 0u;
	}
};

struct IrCodegenOutput {
	bool ok = false;
	std::string source{};
	std::string dynamicLibrarySource{}; // populated for ProtocolLoweringMode::DynamicLibrary
	IrSourceMap sourceMap{};
	ShaderIrValidationReport validation{};
	std::vector<std::string> visibleFunctionNames{};
	std::vector<std::string> functionConstantNames{};
};

namespace ir_codegen_detail {

[[nodiscard]] inline std::string escapeQuotedPath( std::string_view p ) {
	std::string out;
	out.reserve( p.size() + 8u );
	for ( const char ch : p ) {
		if ( ch == '\\' || ch == '"' ) {
			out.push_back( '\\' );
		}
		out.push_back( ch );
	}
	return out;
}

[[nodiscard]] inline std::string formatFloatLiteral( float v ) {
	std::ostringstream oss;
	oss << std::fixed << std::setprecision( 6 ) << v << 'f';
	return oss.str();
}

[[nodiscard]] inline std::string ssaVarName( IrValueId id ) {
	return "v_" + std::to_string( id.index );
}

[[nodiscard]] inline std::string castExprToKind( std::string_view expr, IrValueKind fromKind,
												 IrValueKind toKind, bool isHlsl ) {
	(void)isHlsl;
	if ( fromKind == toKind ) {
		return std::string( expr );
	}
	if ( fromKind == IrValueKind::Float1 ) {
		if ( toKind == IrValueKind::Float2 )
			return "float2(" + std::string( expr ) + ")";
		if ( toKind == IrValueKind::Float3 )
			return "float3(" + std::string( expr ) + ")";
		if ( toKind == IrValueKind::Float4 )
			return "float4(" + std::string( expr ) + ")";
	}
	if ( toKind == IrValueKind::Float1 ) {
		return "(" + std::string( expr ) + ").x";
	}
	if ( toKind == IrValueKind::Float3 && fromKind == IrValueKind::Float4 ) {
		return "(" + std::string( expr ) + ").xyz";
	}
	if ( toKind == IrValueKind::Float3 && fromKind == IrValueKind::Float2 ) {
		return "float3(" + std::string( expr ) + ", 0.0f)";
	}
	if ( toKind == IrValueKind::Float4 && fromKind == IrValueKind::Float2 ) {
		return "float4(" + std::string( expr ) + ", 0.0f, 0.0f)";
	}
	if ( toKind == IrValueKind::Float4 && fromKind == IrValueKind::Float3 ) {
		return "float4(" + std::string( expr ) + ", 0.0f)";
	}
	return std::string( expr );
}

struct LineTracker {
	std::ostringstream oss{};
	uint32_t currentLine = 1u;
	IrSourceMap map{};

	void writeLine( std::string_view text ) {
		oss << text << '\n';
		++currentLine;
	}

	void writeMappedLine( std::string_view text, uint32_t nodeId, const IrSourceLocation& loc,
						  std::string_view label, bool emitLineDir ) {
		const uint32_t safeLine = ( loc.line > 0u ) ? loc.line : 1u;
		const std::string file = loc.file.empty() ? std::string( "OrraShaderGraph.ir" ) : loc.file;
		if ( emitLineDir ) {
			oss << "#line " << safeLine << " \"" << escapeQuotedPath( file ) << "\"\n";
			++currentLine;
		}
		map.entries.push_back( IrSourceMapEntry{ currentLine, nodeId, file, safeLine, std::string( label ) } );
		oss << text << '\n';
		++currentLine;
	}
};

} // namespace ir_codegen_detail

class IrCodegenMetal {
	OrraShaderIRConfig cfg_{};

public:
	explicit IrCodegenMetal( const OrraShaderIRConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	[[nodiscard]] IrCodegenOutput emit( const IrGraph& g,
										ProtocolLoweringMode loweringMode = ProtocolLoweringMode::FunctionConstant,
										IrTargetStage stage = IrTargetStage::Compute,
										std::string_view entryPointName = "orraIrGeneratedKernel" ) const {
		IrCodegenOutput out{};
		IrValidator validator( cfg_ );
		out.validation = validator.validate( g );
		if ( !out.validation.ok() ) {
			out.ok = false;
			return out;
		}

		// Identify which protocol kinds are called in this graph.
		std::array<bool, kIrProtocolKindCount> usedProtocols{};
		for ( const IrNode& n : g.nodes ) {
			if ( n.opcode == IrOpcode::ProtocolCall ) {
				const uint32_t pk = static_cast<uint32_t>( n.protocolKind );
				if ( pk < kIrProtocolKindCount ) {
					usedProtocols[pk] = true;
				}
			}
		}

		ir_codegen_detail::LineTracker lt{};
		ir_codegen_detail::LineTracker dynLt{};

		lt.writeLine( "// Generated by OrraShaderIR::IrCodegenMetal (Metal 3.1, zero preprocessor-variant explosion)" );
		lt.writeLine( "#include <metal_stdlib>" );
		lt.writeLine( "using namespace metal;" );
		lt.writeLine( "" );

		// Shared exact-parity color-space & BRDF helpers inside emitted Metal module.
		lt.writeLine( "inline float3 orra_ir_srgb_to_lin709(float3 c) {" );
		lt.writeLine( "    _Pragma(\"clang fp contract(off)\")" );
		lt.writeLine( "    float3 s = clamp(c, float3(0.0f), float3(1.0f));" );
		lt.writeLine( "    float3 lo = s / 12.92f;" );
		lt.writeLine( "    float3 hi = pow(max((s + 0.055f) / 1.055f, float3(1.0e-7f)), float3(2.4f));" );
		lt.writeLine( "    return select(hi, lo, s <= float3(0.04045f));" );
		lt.writeLine( "}" );
		lt.writeLine( "inline float3 orra_ir_lin709_to_srgb(float3 c) {" );
		lt.writeLine( "    _Pragma(\"clang fp contract(off)\")" );
		lt.writeLine( "    float3 l = clamp(c, float3(0.0f), float3(1.0f));" );
		lt.writeLine( "    float3 lo = l * 12.92f;" );
		lt.writeLine( "    float3 hi = 1.055f * pow(max(l, float3(1.0e-7f)), float3(1.0f / 2.4f)) - 0.055f;" );
		lt.writeLine( "    return select(hi, lo, l <= float3(0.0031308f));" );
		lt.writeLine( "}" );
		lt.writeLine( "inline float3 orra_ir_lin709_to_acescg(float3 rgb) {" );
		lt.writeLine( "    _Pragma(\"clang fp contract(off)\")" );
		lt.writeLine( "    return float3(" );
		lt.writeLine( "        0.61309740f * rgb.x + 0.33952315f * rgb.y + 0.04737945f * rgb.z," );
		lt.writeLine( "        0.07019372f * rgb.x + 0.91635388f * rgb.y + 0.01345240f * rgb.z," );
		lt.writeLine( "        0.02061559f * rgb.x + 0.10956977f * rgb.y + 0.86981464f * rgb.z);" );
		lt.writeLine( "}" );
		lt.writeLine( "inline float3 orra_ir_acescg_to_lin709(float3 acg) {" );
		lt.writeLine( "    _Pragma(\"clang fp contract(off)\")" );
		lt.writeLine( "    return float3(" );
		lt.writeLine( "        1.70505099f * acg.x - 0.62179212f * acg.y - 0.08325887f * acg.z," );
		lt.writeLine( "       -0.13025642f * acg.x + 1.14080474f * acg.y - 0.01054832f * acg.z," );
		lt.writeLine( "       -0.02400336f * acg.x - 0.12896898f * acg.y + 1.15297234f * acg.z);" );
		lt.writeLine( "}" );
		lt.writeLine( "inline float orra_ir_ggx_ndf(float ndoth, float alpha) {" );
		lt.writeLine( "    _Pragma(\"clang fp contract(off)\")" );
		lt.writeLine( "    float a2 = alpha * alpha;" );
		lt.writeLine( "    float d = ndoth * ndoth * (a2 - 1.0f) + 1.0f;" );
		lt.writeLine( "    return a2 / max(3.14159265f * d * d, 1.0e-7f);" );
		lt.writeLine( "}" );
		lt.writeLine( "inline float orra_ir_smith_vis(float ndotv, float ndotl, float alpha) {" );
		lt.writeLine( "    _Pragma(\"clang fp contract(off)\")" );
		lt.writeLine( "    float a2 = alpha * alpha;" );
		lt.writeLine( "    float qv = sqrt(ndotv * ndotv * (1.0f - a2) + a2);" );
		lt.writeLine( "    float ql = sqrt(ndotl * ndotl * (1.0f - a2) + a2);" );
		lt.writeLine( "    return 0.5f / max(ndotl * qv + ndotv * ql, 1.0e-7f);" );
		lt.writeLine( "}" );
		lt.writeLine( "inline float orra_ir_toksvig_alpha(float alpha, float3 dNdx, float3 dNdy, float sc) {" );
		lt.writeLine( "    _Pragma(\"clang fp contract(off)\")" );
		lt.writeLine( "    float varSq = max(0.0f, dot(dNdx, dNdx) + dot(dNdy, dNdy));" );
		lt.writeLine( "    return sqrt(clamp(alpha * alpha + sc * varSq, 0.0004f, 1.0f));" );
		lt.writeLine( "}" );
		lt.writeLine( "inline float3 orra_ir_airy_thin_film(float thicknessNm, float filmIor, float vdothIn, float f0Base) {" );
		lt.writeLine( "    _Pragma(\"clang fp contract(off)\")" );
		lt.writeLine( "    float dNm = max(0.0f, thicknessNm);" );
		lt.writeLine( "    float nf = clamp(filmIor, 1.1f, 2.5f);" );
		lt.writeLine( "    float vdoth = clamp(vdothIn, 0.02f, 1.0f);" );
		lt.writeLine( "    float sin2T = max(0.0f, 1.0f - vdoth * vdoth) / (nf * nf);" );
		lt.writeLine( "    float cosT = sqrt(max(1.0e-5f, 1.0f - sin2T));" );
		lt.writeLine( "    float opd = 2.0f * nf * dNm * cosT;" );
		lt.writeLine( "    float r01 = (nf - 1.0f) / (nf + 1.0f);" );
		lt.writeLine( "    float r01Sq = r01 * r01;" );
		lt.writeLine( "    float r12 = sqrt(max(f0Base, 1.0e-5f));" );
		lt.writeLine( "    float r12Sq = r12 * r12;" );
		lt.writeLine( "    float3 lambdas = float3(650.0f, 532.0f, 460.0f);" );
		lt.writeLine( "    float3 phi = (6.28318530f * opd) / lambdas + 3.14159265f;" );
		lt.writeLine( "    float3 cr = 2.0f * r01 * r12 * cos(phi);" );
		lt.writeLine( "    return (float3(r01Sq + r12Sq) + cr) / max(float3(1.0f + r01Sq * r12Sq) + cr, float3(1.0e-5f));" );
		lt.writeLine( "}" );
		lt.writeLine( "inline float orra_ir_charlie_sheen(float ndhIn, float roughIn) {" );
		lt.writeLine( "    _Pragma(\"clang fp contract(off)\")" );
		lt.writeLine( "    float ndh = clamp(ndhIn, 0.02f, 1.0f);" );
		lt.writeLine( "    float rs = clamp(roughIn, 0.15f, 1.0f);" );
		lt.writeLine( "    float invRs = 1.0f / rs;" );
		lt.writeLine( "    float sin2h = max(1.0e-5f, 1.0f - ndh * ndh);" );
		lt.writeLine( "    return (2.0f + invRs) * pow(sin2h, 0.5f * invRs) * (0.5f * 0.318309886f);" );
		lt.writeLine( "}" );
		lt.writeLine( "" );

		if ( loweringMode == ProtocolLoweringMode::DynamicLibrary ) {
			dynLt.writeLine( "// Generated MTLDynamicLibrary Protocol Exports by OrraShaderIR" );
			dynLt.writeLine( "#include <metal_stdlib>" );
			dynLt.writeLine( "using namespace metal;" );
			dynLt.writeLine( "" );
		}

		// Emit Slang-class protocol lowerings cleanly with ZERO #ifdef combinatorial explosion.
		uint32_t nextFnConstIdx = 0u;
		for ( uint32_t pk = 0u; pk < kIrProtocolKindCount; ++pk ) {
			if ( !usedProtocols[pk] ) {
				continue;
			}
			const ShaderProtocolKind kind = static_cast<ShaderProtocolKind>( pk );
			const ProtocolSignatureInfo sig = protocolSignatureInfo( kind );
			const auto impls = g.protocolImplsFor( kind );
			const std::string kName( protocolKindName( kind ) );

			if ( loweringMode == ProtocolLoweringMode::FunctionConstant ) {
				const std::string fcName = "kOrraProtoSelect_" + kName;
				out.functionConstantNames.push_back( fcName );
				lt.writeLine( "constant uint " + fcName + " [[function_constant(" +
							  std::to_string( nextFnConstIdx++ ) + ")]];" );
				for ( const ProtocolImplSpec* impl : impls ) {
					lt.writeLine( "inline " + std::string( sig.mslReturnType ) + " " + impl->implName + "(" +
								  std::string( sig.mslParamList ) + ") {" );
					lt.writeLine( "    _Pragma(\"clang fp contract(off)\")" );
					lt.writeLine( "    " + impl->metalBody );
					lt.writeLine( "}" );
				}
				lt.writeLine( "inline " + std::string( sig.mslReturnType ) + " orraDispatch_" + kName + "(" +
							  std::string( sig.mslParamList ) + ") {" );
				lt.writeLine( "    _Pragma(\"clang fp contract(off)\")" );
				lt.writeLine( "    switch (" + fcName + ") {" );
				for ( const ProtocolImplSpec* impl : impls ) {
					std::string fwdArgs;
					if ( kind == ShaderProtocolKind::IBsdfLobe ) {
						fwdArgs = "baseColor, alpha, ndotv, ndotl, ndoth, vdoth";
					} else if ( kind == ShaderProtocolKind::IDisplacementField ) {
						fwdArgs = "worldPos, worldNormal, uv, timeSec";
					} else if ( kind == ShaderProtocolKind::IVolumeMedium ) {
						fwdArgs = "worldPos, rayDir, stepMeters, densityScale";
					} else if ( kind == ShaderProtocolKind::ILightEmitter ) {
						fwdArgs = "worldPos, surfaceNormal, lightPos, intensityNit";
					} else {
						fwdArgs = "hdrColor, uv, exposure, timeSec";
					}
					lt.writeLine( "        case " + std::to_string( impl->dispatchIndex ) + "u: return " +
								  impl->implName + "(" + fwdArgs + ");" );
				}
				lt.writeLine( "        default: return " + std::string( sig.mslReturnType ) + "(0.0f);" );
				lt.writeLine( "    }" );
				lt.writeLine( "}" );
				lt.writeLine( "" );
			} else if ( loweringMode == ProtocolLoweringMode::DynamicLibrary ) {
				for ( const ProtocolImplSpec* impl : impls ) {
					const std::string proto = std::string( sig.mslReturnType ) + " " + impl->implName + "(" +
											  std::string( sig.mslParamList ) + ")";
					dynLt.writeLine( proto + ";" );
					dynLt.writeLine( proto + " {" );
					dynLt.writeLine( "    _Pragma(\"clang fp contract(off)\")" );
					dynLt.writeLine( "    " + impl->metalBody );
					dynLt.writeLine( "}" );
					dynLt.writeLine( "" );

					lt.writeLine( "extern " + proto + ";" );
				}
				lt.writeLine( "" );
			} else {
				// VisibleFunctionTable lowering: [[visible]] functions + visible_function_table<Sig>
				lt.writeLine( "using OrraProtoFn_" + kName + " = " + std::string( sig.mslReturnType ) + "(" +
							  std::string( sig.mslFnTypeArgs ) + ");" );
				for ( const ProtocolImplSpec* impl : impls ) {
					out.visibleFunctionNames.push_back( impl->implName );
					lt.writeLine( "[[visible]] " + std::string( sig.mslReturnType ) + " " + impl->implName +
								  "(" + std::string( sig.mslParamList ) + ") {" );
					lt.writeLine( "    _Pragma(\"clang fp contract(off)\")" );
					lt.writeLine( "    " + impl->metalBody );
					lt.writeLine( "}" );
				}
				lt.writeLine( "" );
			}
		}

		// Emit entry point signature.
		if ( stage == IrTargetStage::Compute ) {
			std::ostringstream sigOss;
			sigOss << "kernel void " << entryPointName << "(\n"
				   << "    device const float4* irParams [[buffer(0)]],\n"
				   << "    device float4* irOutputs [[buffer(1)]],\n"
				   << "    constant uint& irElemCount [[buffer(2)]]";
			if ( loweringMode == ProtocolLoweringMode::VisibleFunctionTable ) {
				uint32_t bufSlot = 3u;
				for ( uint32_t pk = 0u; pk < kIrProtocolKindCount; ++pk ) {
					if ( usedProtocols[pk] ) {
						const std::string kName( protocolKindName( static_cast<ShaderProtocolKind>( pk ) ) );
						sigOss << ",\n    visible_function_table<OrraProtoFn_" << kName << "> protoTable_"
							   << kName << " [[buffer(" << bufSlot++ << ")]]";
					}
				}
				sigOss << ",\n    constant uint& protoDispatchSlot [[buffer(" << bufSlot << ")]]";
			}
			sigOss << ",\n    uint tid [[thread_position_in_grid]]) {";
			lt.writeLine( sigOss.str() );
			lt.writeLine( "    _Pragma(\"clang fp contract(off)\")" );
			lt.writeLine( "    if (tid >= irElemCount) { return; }" );
			lt.writeLine( "    const uint baseIdx = tid * 16u;" );
			lt.writeLine( "    (void)baseIdx; (void)irParams; (void)irOutputs;" );
			if ( loweringMode == ProtocolLoweringMode::VisibleFunctionTable ) {
				lt.writeLine( "    (void)protoDispatchSlot;" );
			}
		} else {
			lt.writeLine( "struct OrraIrFragIn {" );
			lt.writeLine( "    float4 position [[position]];" );
			lt.writeLine( "    float3 worldNormal;" );
			lt.writeLine( "    float2 uv;" );
			lt.writeLine( "};" );
			std::ostringstream fragSig;
			fragSig << "fragment float4 " << entryPointName << "(\n"
					<< "    OrraIrFragIn in [[stage_in]],\n"
					<< "    device const float4* irParams [[buffer(0)]]";
			if ( loweringMode == ProtocolLoweringMode::VisibleFunctionTable ) {
				uint32_t bufSlot = 1u;
				for ( uint32_t pk = 0u; pk < kIrProtocolKindCount; ++pk ) {
					if ( usedProtocols[pk] ) {
						const std::string kName( protocolKindName( static_cast<ShaderProtocolKind>( pk ) ) );
						fragSig << ",\n    visible_function_table<OrraProtoFn_" << kName << "> protoTable_"
								<< kName << " [[buffer(" << bufSlot++ << ")]]";
					}
				}
				fragSig << ",\n    constant uint& protoDispatchSlot [[buffer(" << bufSlot << ")]]";
			}
			fragSig << ") {";
			lt.writeLine( fragSig.str() );
			lt.writeLine( "    _Pragma(\"clang fp contract(off)\")" );
			lt.writeLine( "    const uint baseIdx = 0u;" );
			lt.writeLine( "    (void)baseIdx; (void)in; (void)irParams;" );
			if ( loweringMode == ProtocolLoweringMode::VisibleFunctionTable ) {
				lt.writeLine( "    (void)protoDispatchSlot;" );
			}
		}

		// Compute true topological order of live reachable SSA nodes from outputs (guarantees
		// def-before-use after graph rewrites like IrDerivativePass and eliminates dead variables).
		const std::vector<uint32_t> topoOrder = computeIrTopologicalOrder( g, g.outputNodeIds );

		// Emit SSA body in strict topological order.
		uint32_t outIndex = 0u;
		for ( const uint32_t nodeIdx : topoOrder ) {
			const IrNode& node = g.nodes[nodeIdx];
			const std::string var = ir_codegen_detail::ssaVarName( node.id );
			const std::string mType( irValueKindMslType( node.valueKind ) );
			std::string rhs;

			auto argExpr = [&]( size_t i, IrValueKind wantKind ) -> std::string {
				const IrValueId vid = node.inputs[i].valueId;
				const IrNode* sn = g.findNode( vid );
				return ir_codegen_detail::castExprToKind( ir_codegen_detail::ssaVarName( vid ),
														  sn ? sn->valueKind : IrValueKind::Float1, wantKind, false );
			};

			switch ( node.opcode ) {
				case IrOpcode::ConstScalar:
					rhs = ir_codegen_detail::formatFloatLiteral( node.immediates[0] );
					break;
				case IrOpcode::ConstVec2:
					rhs = "float2(" + ir_codegen_detail::formatFloatLiteral( node.immediates[0] ) + ", " +
						  ir_codegen_detail::formatFloatLiteral( node.immediates[1] ) + ")";
					break;
				case IrOpcode::ConstVec3:
					rhs = "float3(" + ir_codegen_detail::formatFloatLiteral( node.immediates[0] ) + ", " +
						  ir_codegen_detail::formatFloatLiteral( node.immediates[1] ) + ", " +
						  ir_codegen_detail::formatFloatLiteral( node.immediates[2] ) + ")";
					break;
				case IrOpcode::ConstVec4:
					rhs = "float4(" + ir_codegen_detail::formatFloatLiteral( node.immediates[0] ) + ", " +
						  ir_codegen_detail::formatFloatLiteral( node.immediates[1] ) + ", " +
						  ir_codegen_detail::formatFloatLiteral( node.immediates[2] ) + ", " +
						  ir_codegen_detail::formatFloatLiteral( node.immediates[3] ) + ")";
					break;
				case IrOpcode::Param: {
					const std::string pLoad = "irParams[baseIdx + " + std::to_string( node.paramIndex ) + "u]";
					if ( stage == IrTargetStage::Fragment && node.physicalType == PhysicalType::NormalsWorld ) {
						rhs = "normalize(in.worldNormal)";
					} else if ( node.valueKind == IrValueKind::Float1 ) {
						rhs = pLoad + ".x";
					} else if ( node.valueKind == IrValueKind::Float2 ) {
						rhs = pLoad + ".xy";
					} else if ( node.valueKind == IrValueKind::Float3 ) {
						rhs = pLoad + ".xyz";
					} else {
						rhs = pLoad;
					}
					break;
				}
				case IrOpcode::Add:
					rhs = "(" + argExpr( 0u, node.valueKind ) + " + " + argExpr( 1u, node.valueKind ) + ")";
					break;
				case IrOpcode::Sub:
					rhs = "(" + argExpr( 0u, node.valueKind ) + " - " + argExpr( 1u, node.valueKind ) + ")";
					break;
				case IrOpcode::Mul:
					rhs = "(" + argExpr( 0u, node.valueKind ) + " * " + argExpr( 1u, node.valueKind ) + ")";
					break;
				case IrOpcode::Div: {
					const std::string denExpr = argExpr( 1u, node.valueKind );
					rhs = "(" + argExpr( 0u, node.valueKind ) + " / select(" + denExpr + ", " + mType +
						  "(1.0e-7f), abs(" + denExpr + ") < " + mType + "(1.0e-7f)))";
					break;
				}
				case IrOpcode::Fma:
					rhs = "(" + argExpr( 0u, node.valueKind ) + " * " + argExpr( 1u, node.valueKind ) + " + " +
						  argExpr( 2u, node.valueKind ) + ")";
					break;
				case IrOpcode::Neg:
					rhs = "(-" + argExpr( 0u, node.valueKind ) + ")";
					break;
				case IrOpcode::Abs:
					rhs = "abs(" + argExpr( 0u, node.valueKind ) + ")";
					break;
				case IrOpcode::Sqrt:
					rhs = "sqrt(max(" + argExpr( 0u, node.valueKind ) + ", " + mType + "(0.0f)))";
					break;
				case IrOpcode::Rcp:
					rhs = "(" + mType + "(1.0f) / max(" + argExpr( 0u, node.valueKind ) + ", " + mType +
						  "(1.0e-7f)))";
					break;
				case IrOpcode::Exp:
					rhs = "exp(clamp(" + argExpr( 0u, node.valueKind ) + ", " + mType + "(-80.0f), " + mType +
						  "(80.0f)))";
					break;
				case IrOpcode::Log:
					rhs = "log(max(" + argExpr( 0u, node.valueKind ) + ", " + mType + "(1.0e-20f)))";
					break;
				case IrOpcode::Sin:
					rhs = "sin(" + argExpr( 0u, node.valueKind ) + ")";
					break;
				case IrOpcode::Cos:
					rhs = "cos(" + argExpr( 0u, node.valueKind ) + ")";
					break;
				case IrOpcode::Pow:
					rhs = "pow(max(" + argExpr( 0u, node.valueKind ) + ", " + mType + "(1.0e-7f)), " +
						  argExpr( 1u, node.valueKind ) + ")";
					break;
				case IrOpcode::Min:
					rhs = "min(" + argExpr( 0u, node.valueKind ) + ", " + argExpr( 1u, node.valueKind ) + ")";
					break;
				case IrOpcode::Max:
					rhs = "max(" + argExpr( 0u, node.valueKind ) + ", " + argExpr( 1u, node.valueKind ) + ")";
					break;
				case IrOpcode::Clamp:
					rhs = "clamp(" + argExpr( 0u, node.valueKind ) + ", " + argExpr( 1u, node.valueKind ) + ", " +
						  argExpr( 2u, node.valueKind ) + ")";
					break;
				case IrOpcode::Saturate:
					rhs = "saturate(" + argExpr( 0u, node.valueKind ) + ")";
					break;
				case IrOpcode::Mix:
					rhs = "mix(" + argExpr( 0u, node.valueKind ) + ", " + argExpr( 1u, node.valueKind ) + ", " +
						  argExpr( 2u, node.valueKind ) + ")";
					break;
				case IrOpcode::Dot:
					rhs = "dot(" + argExpr( 0u, IrValueKind::Float3 ) + ", " + argExpr( 1u, IrValueKind::Float3 ) +
						  ")";
					break;
				case IrOpcode::Cross:
					rhs = "cross(" + argExpr( 0u, IrValueKind::Float3 ) + ", " +
						  argExpr( 1u, IrValueKind::Float3 ) + ")";
					break;
				case IrOpcode::Normalize:
					rhs = "normalize(" + argExpr( 0u, IrValueKind::Float3 ) + ")";
					break;
				case IrOpcode::Length:
					rhs = "length(" + argExpr( 0u, IrValueKind::Float3 ) + ")";
					break;
				case IrOpcode::Swizzle: {
					const char lanes[4] = { 'x', 'y', 'z', 'w' };
					const char ch = lanes[node.swizzleLane & 3u];
					rhs = "(" + ir_codegen_detail::ssaVarName( node.inputs[0].valueId ) + ")." +
						  std::string( 1u, ch );
					break;
				}
				case IrOpcode::Combine3:
					rhs = "float3(" + argExpr( 0u, IrValueKind::Float1 ) + ", " +
						  argExpr( 1u, IrValueKind::Float1 ) + ", " + argExpr( 2u, IrValueKind::Float1 ) + ")";
					break;
				case IrOpcode::Combine4:
					rhs = "float4(" + argExpr( 0u, IrValueKind::Float1 ) + ", " +
						  argExpr( 1u, IrValueKind::Float1 ) + ", " + argExpr( 2u, IrValueKind::Float1 ) + ", " +
						  argExpr( 3u, IrValueKind::Float1 ) + ")";
					break;
				case IrOpcode::ColorConvert: {
					std::string lin;
					if ( node.convertFromType == PhysicalType::Spectral4Band ) {
						const std::string src4 = argExpr( 0u, IrValueKind::Float4 );
						lin = "float3((" + src4 + ").x, 0.55f * (" + src4 + ").y + 0.45f * (" + src4 +
							  ").z, (" + src4 + ").w)";
					} else {
						const std::string src3 = argExpr( 0u, IrValueKind::Float3 );
						lin = src3;
						if ( node.convertFromType == PhysicalType::sRGB ) {
							lin = "orra_ir_srgb_to_lin709(" + src3 + ")";
						} else if ( node.convertFromType == PhysicalType::ACEScg ) {
							lin = "orra_ir_acescg_to_lin709(" + src3 + ")";
						}
					}
					if ( node.physicalType == PhysicalType::sRGB ) {
						rhs = "orra_ir_lin709_to_srgb(" + lin + ")";
					} else if ( node.physicalType == PhysicalType::ACEScg ) {
						rhs = "orra_ir_lin709_to_acescg(" + lin + ")";
					} else if ( node.physicalType == PhysicalType::Spectral4Band ) {
						rhs = "float4((" + lin + ").x, 0.35f * (" + lin + ").x + 0.65f * (" + lin +
							  ").y, 0.55f * (" + lin + ").y + 0.45f * (" + lin + ").z, (" + lin + ").z)";
					} else {
						rhs = lin;
					}
					break;
				}
				case IrOpcode::SquareRoughness: {
					const std::string r = argExpr( 0u, IrValueKind::Float1 );
					rhs = "max((" + r + ") * (" + r + "), " +
						  ir_codegen_detail::formatFloatLiteral( cfg_.defaultMinAlphaRoughness ) + ")";
					break;
				}
				case IrOpcode::SqrtAlphaToRoughness:
					rhs = "sqrt(clamp(" + argExpr( 0u, IrValueKind::Float1 ) + ", 0.0004f, 1.0f))";
					break;
				case IrOpcode::NormalTangentToWorld:
				case IrOpcode::NormalWorldToTangent:
					rhs = "normalize(" + argExpr( 0u, IrValueKind::Float3 ) + ")";
					break;
				case IrOpcode::UnitScale:
					rhs = "(" + argExpr( 0u, node.valueKind ) + " * " +
						  ir_codegen_detail::formatFloatLiteral( node.immediates[0] ) + ")";
					break;
				case IrOpcode::Dfdx:
					if ( stage == IrTargetStage::Fragment ) {
						rhs = "dfdx(" + argExpr( 0u, node.valueKind ) + ")";
					} else {
						// Analytic screen-space gradient channel supplied via parameter slot 14 for compute kernels
						rhs = ( node.valueKind == IrValueKind::Float3 ) ? "irParams[baseIdx + 14u].xyz"
																		: "irParams[baseIdx + 14u].x";
					}
					break;
				case IrOpcode::Dfdy:
					if ( stage == IrTargetStage::Fragment ) {
						rhs = "dfdy(" + argExpr( 0u, node.valueKind ) + ")";
					} else {
						rhs = ( node.valueKind == IrValueKind::Float3 ) ? "irParams[baseIdx + 15u].xyz"
																		: "irParams[baseIdx + 15u].x";
					}
					break;
				case IrOpcode::ToksvigVariance:
					rhs = "orra_ir_toksvig_alpha(" + argExpr( 0u, IrValueKind::Float1 ) + ", " +
						  argExpr( 1u, IrValueKind::Float3 ) + ", " + argExpr( 2u, IrValueKind::Float3 ) + ", " +
						  ir_codegen_detail::formatFloatLiteral( node.immediates[0] ) + ")";
					break;
				case IrOpcode::ProtocolCall: {
					const std::string kName( protocolKindName( node.protocolKind ) );
					std::ostringstream callArgs;
					for ( size_t ai = 0u; ai < node.inputs.size(); ++ai ) {
						if ( ai > 0u ) {
							callArgs << ", ";
						}
						callArgs << ir_codegen_detail::ssaVarName( node.inputs[ai].valueId );
					}
					if ( loweringMode == ProtocolLoweringMode::FunctionConstant ) {
						rhs = "orraDispatch_" + kName + "(" + callArgs.str() + ")";
					} else if ( loweringMode == ProtocolLoweringMode::DynamicLibrary ) {
						const auto impls = g.protocolImplsFor( node.protocolKind );
						std::string fnName = impls.front()->implName;
						if ( !node.protocolImplName.empty() ) {
							for ( const ProtocolImplSpec* im : impls ) {
								if ( im->implName == node.protocolImplName ) {
									fnName = im->implName;
									break;
								}
							}
						}
						rhs = fnName + "(" + callArgs.str() + ")";
					} else {
						rhs = "protoTable_" + kName + "[protoDispatchSlot](" + callArgs.str() + ")";
					}
					break;
				}
				case IrOpcode::GgxNdf:
					rhs = "orra_ir_ggx_ndf(" + argExpr( 0u, IrValueKind::Float1 ) + ", " +
						  argExpr( 1u, IrValueKind::Float1 ) + ")";
					break;
				case IrOpcode::SmithGgxVis:
					rhs = "orra_ir_smith_vis(" + argExpr( 0u, IrValueKind::Float1 ) + ", " +
						  argExpr( 1u, IrValueKind::Float1 ) + ", " + argExpr( 2u, IrValueKind::Float1 ) + ")";
					break;
				case IrOpcode::FresnelSchlick: {
					const std::string f0e = argExpr( 0u, node.valueKind );
					const std::string ve = argExpr( 1u, IrValueKind::Float1 );
					rhs = "(" + f0e + " + (" + mType + "(1.0f) - " + f0e + ") * pow(1.0f - saturate(" + ve +
						  "), 5.0f))";
					break;
				}
				case IrOpcode::AiryThinFilm: {
					const std::string dExpr =
						( node.inputs.size() > 0u ) ? argExpr( 0u, IrValueKind::Float1 ) : "0.0f";
					const std::string nfLit = ir_codegen_detail::formatFloatLiteral( node.immediates[0] );
					const std::string vhExpr =
						( node.inputs.size() > 1u ) ? argExpr( 1u, IrValueKind::Float1 ) : "1.0f";
					const std::string f0Expr =
						( node.inputs.size() > 2u ) ? argExpr( 2u, IrValueKind::Float1 ) : "0.04f";
					const std::string call =
						"orra_ir_airy_thin_film(" + dExpr + ", " + nfLit + ", " + vhExpr + ", " + f0Expr + ")";
					rhs = ir_codegen_detail::castExprToKind( call, IrValueKind::Float3, node.valueKind, false );
					break;
				}
				case IrOpcode::CharlieSheen: {
					const std::string ndhExpr =
						( node.inputs.size() > 0u ) ? argExpr( 0u, IrValueKind::Float1 ) : "1.0f";
					const std::string rsExpr =
						( node.inputs.size() > 1u ) ? argExpr( 1u, IrValueKind::Float1 ) : "0.5f";
					const std::string call = "orra_ir_charlie_sheen(" + ndhExpr + ", " + rsExpr + ")";
					rhs = ir_codegen_detail::castExprToKind( call, IrValueKind::Float1, node.valueKind, false );
					break;
				}
				case IrOpcode::BrdfCombine:
					rhs = "(" + argExpr( 0u, node.valueKind ) + " + " + argExpr( 1u, node.valueKind ) + ")";
					break;
				case IrOpcode::Output: {
					const std::string val4 = argExpr( 0u, IrValueKind::Float4 );
					if ( stage == IrTargetStage::Compute ) {
						const std::string stmt = "    irOutputs[tid * " +
												 std::to_string( std::max<size_t>( 1u, g.outputNodeIds.size() ) ) +
												 "u + " + std::to_string( outIndex++ ) + "u] = " + val4 + ";";
						lt.writeMappedLine( stmt, node.id.index, node.loc, node.label, cfg_.emitLineDirectives );
					} else {
						const std::string stmt = "    return " + val4 + ";";
						lt.writeMappedLine( stmt, node.id.index, node.loc, node.label, cfg_.emitLineDirectives );
					}
					continue;
				}
			}

			const std::string decl = "    const " + mType + " " + var + " = " + rhs + "; (void)" + var + ";";
			lt.writeMappedLine( decl, node.id.index, node.loc, node.label, cfg_.emitLineDirectives );
		}

		if ( stage == IrTargetStage::Fragment && g.outputNodeIds.empty() ) {
			lt.writeLine( "    return float4(0.0f, 0.0f, 0.0f, 1.0f);" );
		}
		lt.writeLine( "}" );

		out.ok = true;
		out.source = lt.oss.str();
		out.dynamicLibrarySource = dynLt.oss.str();
		out.sourceMap = std::move( lt.map );
		return out;
	}
};

class IrCodegenHlsl {
	OrraShaderIRConfig cfg_{};

public:
	explicit IrCodegenHlsl( const OrraShaderIRConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	[[nodiscard]] IrCodegenOutput emit( const IrGraph& g,
										std::string_view entryPointName = "OrraIrEvaluateHlsl" ) const {
		IrCodegenOutput out{};
		IrValidator validator( cfg_ );
		out.validation = validator.validate( g );
		if ( !out.validation.ok() ) {
			out.ok = false;
			return out;
		}

		ir_codegen_detail::LineTracker lt{};
		lt.writeLine( "// Generated UE5 HLSL (.ush) by OrraShaderIR::IrCodegenHlsl" );
		lt.writeLine( "#pragma once" );
		lt.writeLine( "" );
		lt.writeLine( "float3 OrraIrSrgbToLin709(float3 c) {" );
		lt.writeLine( "    float3 s = saturate(c);" );
		lt.writeLine( "    float3 lo = s / 12.92f;" );
		lt.writeLine( "    float3 hi = pow(max((s + 0.055f) / 1.055f, 1.0e-7f), 2.4f);" );
		lt.writeLine( "    return (s <= 0.04045f) ? lo : hi;" );
		lt.writeLine( "}" );
		lt.writeLine( "float3 OrraIrLin709ToAcesCg(float3 rgb) {" );
		lt.writeLine( "    return float3(" );
		lt.writeLine( "        0.61309740f * rgb.x + 0.33952315f * rgb.y + 0.04737945f * rgb.z," );
		lt.writeLine( "        0.07019372f * rgb.x + 0.91635388f * rgb.y + 0.01345240f * rgb.z," );
		lt.writeLine( "        0.02061559f * rgb.x + 0.10956977f * rgb.y + 0.86981464f * rgb.z);" );
		lt.writeLine( "}" );
		lt.writeLine( "float OrraIrGgxNdf(float ndoth, float alpha) {" );
		lt.writeLine( "    float a2 = alpha * alpha;" );
		lt.writeLine( "    float d = ndoth * ndoth * (a2 - 1.0f) + 1.0f;" );
		lt.writeLine( "    return a2 / max(3.14159265f * d * d, 1.0e-7f);" );
		lt.writeLine( "}" );
		lt.writeLine( "float OrraIrSmithVis(float ndotv, float ndotl, float alpha) {" );
		lt.writeLine( "    float a2 = alpha * alpha;" );
		lt.writeLine( "    float qv = sqrt(ndotv * ndotv * (1.0f - a2) + a2);" );
		lt.writeLine( "    float ql = sqrt(ndotl * ndotl * (1.0f - a2) + a2);" );
		lt.writeLine( "    return 0.5f / max(ndotl * qv + ndotv * ql, 1.0e-7f);" );
		lt.writeLine( "}" );
		lt.writeLine( "float OrraIrToksvigAlpha(float alpha, float3 dNdx, float3 dNdy, float sc) {" );
		lt.writeLine( "    float varSq = max(0.0f, dot(dNdx, dNdx) + dot(dNdy, dNdy));" );
		lt.writeLine( "    return sqrt(clamp(alpha * alpha + sc * varSq, 0.0004f, 1.0f));" );
		lt.writeLine( "}" );
		lt.writeLine( "" );

		// Emit HLSL protocol implementations & dispatchers.
		for ( uint32_t pk = 0u; pk < kIrProtocolKindCount; ++pk ) {
			const ShaderProtocolKind kind = static_cast<ShaderProtocolKind>( pk );
			const auto impls = g.protocolImplsFor( kind );
			if ( impls.empty() ) {
				continue;
			}
			const ProtocolSignatureInfo sig = protocolSignatureInfo( kind );
			for ( const ProtocolImplSpec* impl : impls ) {
				const std::string body = impl->hlslBody.empty() ? impl->metalBody : impl->hlslBody;
				lt.writeLine( std::string( sig.hlslReturnType ) + " " + impl->implName + "(" +
							  std::string( sig.hlslParamList ) + ") {" );
				lt.writeLine( "    " + body );
				lt.writeLine( "}" );
			}
			lt.writeLine( "" );
		}

		lt.writeLine( "float4 " + std::string( entryPointName ) + "(float4 irParams[16], uint protoSelector) {" );
		lt.writeLine( "    float4 finalOut = float4(0.0f, 0.0f, 0.0f, 1.0f);" );

		const std::vector<uint32_t> hlslTopo = computeIrTopologicalOrder( g, g.outputNodeIds );
		for ( const uint32_t nodeIdx : hlslTopo ) {
			const IrNode& node = g.nodes[nodeIdx];
			const std::string var = ir_codegen_detail::ssaVarName( node.id );
			const std::string hType( irValueKindHlslType( node.valueKind ) );
			std::string rhs;

			auto argExpr = [&]( size_t i, IrValueKind wantKind ) -> std::string {
				const IrValueId vid = node.inputs[i].valueId;
				const IrNode* sn = g.findNode( vid );
				return ir_codegen_detail::castExprToKind( ir_codegen_detail::ssaVarName( vid ),
														  sn ? sn->valueKind : IrValueKind::Float1, wantKind, true );
			};

			switch ( node.opcode ) {
				case IrOpcode::ConstScalar:
					rhs = ir_codegen_detail::formatFloatLiteral( node.immediates[0] );
					break;
				case IrOpcode::ConstVec2:
					rhs = "float2(" + ir_codegen_detail::formatFloatLiteral( node.immediates[0] ) + ", " +
						  ir_codegen_detail::formatFloatLiteral( node.immediates[1] ) + ")";
					break;
				case IrOpcode::ConstVec3:
					rhs = "float3(" + ir_codegen_detail::formatFloatLiteral( node.immediates[0] ) + ", " +
						  ir_codegen_detail::formatFloatLiteral( node.immediates[1] ) + ", " +
						  ir_codegen_detail::formatFloatLiteral( node.immediates[2] ) + ")";
					break;
				case IrOpcode::ConstVec4:
					rhs = "float4(" + ir_codegen_detail::formatFloatLiteral( node.immediates[0] ) + ", " +
						  ir_codegen_detail::formatFloatLiteral( node.immediates[1] ) + ", " +
						  ir_codegen_detail::formatFloatLiteral( node.immediates[2] ) + ", " +
						  ir_codegen_detail::formatFloatLiteral( node.immediates[3] ) + ")";
					break;
				case IrOpcode::Param: {
					const std::string pLoad = "irParams[" + std::to_string( node.paramIndex ) + "]";
					if ( node.valueKind == IrValueKind::Float1 )
						rhs = pLoad + ".x";
					else if ( node.valueKind == IrValueKind::Float2 )
						rhs = pLoad + ".xy";
					else if ( node.valueKind == IrValueKind::Float3 )
						rhs = pLoad + ".xyz";
					else
						rhs = pLoad;
					break;
				}
				case IrOpcode::Add:
					rhs = "(" + argExpr( 0u, node.valueKind ) + " + " + argExpr( 1u, node.valueKind ) + ")";
					break;
				case IrOpcode::Sub:
					rhs = "(" + argExpr( 0u, node.valueKind ) + " - " + argExpr( 1u, node.valueKind ) + ")";
					break;
				case IrOpcode::Mul:
					rhs = "(" + argExpr( 0u, node.valueKind ) + " * " + argExpr( 1u, node.valueKind ) + ")";
					break;
				case IrOpcode::Div:
					rhs = "(" + argExpr( 0u, node.valueKind ) + " / max(" + argExpr( 1u, node.valueKind ) +
						  ", 1.0e-7f))";
					break;
				case IrOpcode::Mix:
					rhs = "lerp(" + argExpr( 0u, node.valueKind ) + ", " + argExpr( 1u, node.valueKind ) + ", " +
						  argExpr( 2u, node.valueKind ) + ")";
					break;
				case IrOpcode::Dot:
					rhs = "dot(" + argExpr( 0u, IrValueKind::Float3 ) + ", " + argExpr( 1u, IrValueKind::Float3 ) +
						  ")";
					break;
				case IrOpcode::ColorConvert: {
					std::string lin = argExpr( 0u, IrValueKind::Float3 );
					if ( node.convertFromType == PhysicalType::sRGB ) {
						lin = "OrraIrSrgbToLin709(" + lin + ")";
					}
					rhs = ( node.physicalType == PhysicalType::ACEScg ) ? ( "OrraIrLin709ToAcesCg(" + lin + ")" ) : lin;
					break;
				}
				case IrOpcode::SquareRoughness: {
					const std::string r = argExpr( 0u, IrValueKind::Float1 );
					rhs = "max((" + r + ") * (" + r + "), " +
						  ir_codegen_detail::formatFloatLiteral( cfg_.defaultMinAlphaRoughness ) + ")";
					break;
				}
				case IrOpcode::Dfdx:
					rhs = "ddx(" + argExpr( 0u, node.valueKind ) + ")";
					break;
				case IrOpcode::Dfdy:
					rhs = "ddy(" + argExpr( 0u, node.valueKind ) + ")";
					break;
				case IrOpcode::ToksvigVariance:
					rhs = "OrraIrToksvigAlpha(" + argExpr( 0u, IrValueKind::Float1 ) + ", " +
						  argExpr( 1u, IrValueKind::Float3 ) + ", " + argExpr( 2u, IrValueKind::Float3 ) + ", " +
						  ir_codegen_detail::formatFloatLiteral( node.immediates[0] ) + ")";
					break;
				case IrOpcode::GgxNdf:
					rhs = "OrraIrGgxNdf(" + argExpr( 0u, IrValueKind::Float1 ) + ", " +
						  argExpr( 1u, IrValueKind::Float1 ) + ")";
					break;
				case IrOpcode::SmithGgxVis:
					rhs = "OrraIrSmithVis(" + argExpr( 0u, IrValueKind::Float1 ) + ", " +
						  argExpr( 1u, IrValueKind::Float1 ) + ", " + argExpr( 2u, IrValueKind::Float1 ) + ")";
					break;
				case IrOpcode::ProtocolCall: {
					const auto impls = g.protocolImplsFor( node.protocolKind );
					std::ostringstream callArgs;
					for ( size_t ai = 0u; ai < node.inputs.size(); ++ai ) {
						if ( ai > 0u ) {
							callArgs << ", ";
						}
						callArgs << ir_codegen_detail::ssaVarName( node.inputs[ai].valueId );
					}
					rhs = "(protoSelector == 0u ? " + impls.front()->implName + "(" + callArgs.str() + ") : " +
						  impls.back()->implName + "(" + callArgs.str() + "))";
					break;
				}
				case IrOpcode::BrdfCombine:
					rhs = "(" + argExpr( 0u, node.valueKind ) + " + " + argExpr( 1u, node.valueKind ) + ")";
					break;
				case IrOpcode::Output: {
					const std::string stmt = "    finalOut = " + argExpr( 0u, IrValueKind::Float4 ) + ";";
					lt.writeMappedLine( stmt, node.id.index, node.loc, node.label, cfg_.emitLineDirectives );
					continue;
				}
				default:
					rhs = node.inputs.empty() ? ( hType + "(0.0f)" ) : argExpr( 0u, node.valueKind );
					break;
			}

			const std::string decl = "    const " + hType + " " + var + " = " + rhs + ";";
			lt.writeMappedLine( decl, node.id.index, node.loc, node.label, cfg_.emitLineDirectives );
		}

		lt.writeLine( "    return finalOut;" );
		lt.writeLine( "}" );

		out.ok = true;
		out.source = lt.oss.str();
		out.sourceMap = std::move( lt.map );
		return out;
	}
};

// ============================================================================
// 9. Compiled Zero-Allocation Bytecode Program (CPU <-> Metal Parity)
// ============================================================================

struct CompiledIrProgram {
	std::vector<IrPackedInstruction> instructions{};
	uint32_t outputReg = 0u;
	bool valid = false;

	// Strictly zero-allocation hot-path CPU evaluation.
	[[nodiscard]] ShF4 evaluateCpu( std::span<const ShF4> inputs ) const noexcept {
		if ( !valid || instructions.empty() ) {
			return shMakeFloat4( 0.0f, 0.0f, 0.0f, 0.0f );
		}
		return irExecuteBytecodeStream( instructions.data(), static_cast<uint32_t>( instructions.size() ),
										inputs.data(), static_cast<uint32_t>( inputs.size() ), outputReg );
	}
};

[[nodiscard]] inline CompiledIrProgram compileIrGraphToBytecode( const IrGraph& g,
																 const OrraShaderIRConfig& cfg = {} ) {
	CompiledIrProgram prog{};
	IrValidator validator( cfg );
	if ( !validator.validate( g ).ok() || g.nodes.size() > kIrMaxEvalRegs ) {
		return prog;
	}
	const std::vector<uint32_t> bcTopo = computeIrTopologicalOrder( g, g.outputNodeIds );
	prog.instructions.reserve( bcTopo.size() );
	for ( const uint32_t nodeIdx : bcTopo ) {
		const IrNode& n = g.nodes[nodeIdx];
		IrPackedInstruction ins{};
		ins.opcode = static_cast<uint32_t>( n.opcode );
		ins.dstReg = n.id.index;
		ins.src0 = n.inputs.size() > 0u ? n.inputs[0].valueId.index : kIrInvalidValueId;
		ins.src1 = n.inputs.size() > 1u ? n.inputs[1].valueId.index : kIrInvalidValueId;
		ins.src2 = n.inputs.size() > 2u ? n.inputs[2].valueId.index : kIrInvalidValueId;
		ins.src3 = n.inputs.size() > 3u ? n.inputs[3].valueId.index : kIrInvalidValueId;
		ins.imm0 = n.immediates[0];
		ins.imm1 = n.immediates[1];
		ins.imm2 = n.immediates[2];
		ins.imm3 = n.immediates[3];
		if ( n.opcode == IrOpcode::Param ) {
			ins.aux = n.paramIndex;
		} else if ( n.opcode == IrOpcode::Swizzle ) {
			ins.aux = n.swizzleLane;
		} else if ( n.opcode == IrOpcode::ColorConvert ) {
			ins.aux = static_cast<uint32_t>( n.convertFromType ) |
					  ( static_cast<uint32_t>( n.physicalType ) << 16u );
		}
		prog.instructions.push_back( ins );
	}
	prog.outputReg = g.outputNodeIds.empty() ? static_cast<uint32_t>( g.nodes.size() - 1u )
											 : g.outputNodeIds.back().index;
	prog.valid = true;
	return prog;
}

} // namespace engine::shaders
