#pragma once
#ifndef ORRA_ENGINE_SHADERS_SHADER_EXCHANGE_H_INCLUDED
#define ORRA_ENGINE_SHADERS_SHADER_EXCHANGE_H_INCLUDED

// ============================================================================
// OrraShaderExchange.h — Canonical Multi-DCC Shader Exchange Data Model,
// Provenance Records & 4-Way Cross-DCC Parity ABI (`namespace engine::shaders`)
//
// Self-contained C++20 data structures designed to bridge cleanly into
// OrraShaderIR with zero cross-lane header dependencies and zero game-specific
// references.
//
// Supported DCC & Open Standard Formats:
//   - Native Blender Cycles Metal ShaderNodeTree JSON (Principled v4, Hair,
//     Mix/Add, ValToRGB, Noise/Voronoi/Wave/Gabor, TexImage+UDIM, Bump/Normal/
//     Displacement, recursive ShaderNodeGroup flattening, hard OSL ban)
//   - Autodesk Maya ASCII (.ma) & Hypershade / LookdevX JSON (standardSurface,
//     openPBRSurface, aiStandardSurface, aiStandardHair, aiCarPaint,
//     aiLayerShader, aiMixShader, file+OCIO+UDIM, place2dTexture, bump2d,
//     aiNormalMap, remapValue, ramp, aiNoise, aiThinFilm, nested container /
//     LookdevX compound flattening, hard oslShader / aiOslShader ban)
//   - MaterialX v1.39 (.mtlx XML) bidirectional
//   - OpenUSD UsdShade (.usda) bidirectional (UsdPreviewSurface + OpenPBR/MtlX)
//   - glTF 2.0 PBR JSON (+ 9 KHR_materials_* extensions) bidirectional
//   - Metal 3.1 (.metal + #line SourceMaps) export
//   - Unreal Engine 5 HLSL (.ush + Material Function Parameter Manifest) export
// ============================================================================

#include <array>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::shaders {

enum class ShaderDccFormat : uint32_t {
	BlenderCyclesMetalJson = 0u,
	MayaAsciiMa = 1u,
	MayaHypershadeJson = 2u,
	MayaLookdevXJson = 3u,
	MaterialX139 = 4u,
	OpenUsdShadeUsda = 5u,
	Gltf2PbrJson = 6u,
	OrraMetal31 = 7u,
	UnrealHlslUsh = 8u,
};

[[nodiscard]] constexpr std::string_view shaderDccFormatName( ShaderDccFormat fmt ) noexcept {
	switch ( fmt ) {
		case ShaderDccFormat::BlenderCyclesMetalJson:
			return "blender_cycles_metal_json";
		case ShaderDccFormat::MayaAsciiMa:
			return "maya_ascii_ma";
		case ShaderDccFormat::MayaHypershadeJson:
			return "maya_hypershade_json";
		case ShaderDccFormat::MayaLookdevXJson:
			return "maya_lookdevx_json";
		case ShaderDccFormat::MaterialX139:
			return "materialx_1_39";
		case ShaderDccFormat::OpenUsdShadeUsda:
			return "openusd_usdshade_usda";
		case ShaderDccFormat::Gltf2PbrJson:
			return "gltf_2_0_pbr";
		case ShaderDccFormat::OrraMetal31:
			return "orra_metal_3_1";
		case ShaderDccFormat::UnrealHlslUsh:
			return "unreal_hlsl_ush";
	}
	return "unknown";
}

enum class ColorSpaceId : uint32_t {
	LinearRec709 = 0u,
	Srgb = 1u,
	AcesCg = 2u,
	NonColorRaw = 3u,
	LinearRec2020 = 4u,
	Unknown = 5u,
};

[[nodiscard]] inline std::string toLowerAscii( std::string_view sv ) {
	std::string out;
	out.reserve( sv.size() );
	for ( const char ch : sv ) {
		out.push_back( static_cast<char>( std::tolower( static_cast<unsigned char>( ch ) ) ) );
	}
	return out;
}

[[nodiscard]] inline ColorSpaceId parseColorSpaceId( std::string_view name ) {
	const std::string lower = toLowerAscii( name );
	if ( lower.empty() ) {
		return ColorSpaceId::Unknown;
	}
	if ( lower == "acescg" || lower == "aces - acescg" || lower == "lin_ap1" ||
		 lower.find( "acescg" ) != std::string::npos ) {
		return ColorSpaceId::AcesCg;
	}
	if ( lower == "raw" || lower == "non-color" || lower == "non_color" || lower == "noncolor" ||
		 lower == "data" || lower == "utility - raw" || lower == "linear_raw" ) {
		return ColorSpaceId::NonColorRaw;
	}
	if ( lower == "linear_rec2020" || lower == "rec2020" || lower == "lin_rec2020" ) {
		return ColorSpaceId::LinearRec2020;
	}
	if ( lower == "linear_rec709" || lower == "lin_rec709" || lower == "lin_srgb" ||
		 lower == "linear" || lower == "linear rec.709" || lower == "scene-linear rec.709-srgb" ||
		 lower == "scene_linear" ) {
		return ColorSpaceId::LinearRec709;
	}
	if ( lower == "srgb" || lower == "srgb_texture" || lower == "utility - srgb - texture" ||
		 lower == "srgb - texture" || lower.find( "srgb" ) != std::string::npos ) {
		return ColorSpaceId::Srgb;
	}
	return ColorSpaceId::Unknown;
}

[[nodiscard]] constexpr std::string_view colorSpaceCanonicalName( ColorSpaceId cs ) noexcept {
	switch ( cs ) {
		case ColorSpaceId::LinearRec709:
			return "linear_rec709";
		case ColorSpaceId::Srgb:
			return "srgb";
		case ColorSpaceId::AcesCg:
			return "acescg";
		case ColorSpaceId::NonColorRaw:
			return "raw";
		case ColorSpaceId::LinearRec2020:
			return "linear_rec2020";
		case ColorSpaceId::Unknown:
			return "unknown";
	}
	return "unknown";
}

[[nodiscard]] constexpr std::string_view colorSpaceToBlenderName( ColorSpaceId cs ) noexcept {
	switch ( cs ) {
		case ColorSpaceId::LinearRec709:
			return "Linear Rec.709";
		case ColorSpaceId::Srgb:
			return "sRGB";
		case ColorSpaceId::AcesCg:
			return "ACEScg";
		case ColorSpaceId::NonColorRaw:
			return "Non-Color";
		case ColorSpaceId::LinearRec2020:
			return "Linear Rec.2020";
		case ColorSpaceId::Unknown:
			return "sRGB";
	}
	return "sRGB";
}

[[nodiscard]] constexpr std::string_view colorSpaceToMayaOcioName( ColorSpaceId cs ) noexcept {
	switch ( cs ) {
		case ColorSpaceId::LinearRec709:
			return "scene-linear Rec.709-sRGB";
		case ColorSpaceId::Srgb:
			return "Utility - sRGB - Texture";
		case ColorSpaceId::AcesCg:
			return "ACEScg";
		case ColorSpaceId::NonColorRaw:
			return "Raw";
		case ColorSpaceId::LinearRec2020:
			return "Linear Rec.2020";
		case ColorSpaceId::Unknown:
			return "Raw";
	}
	return "Raw";
}

[[nodiscard]] constexpr std::string_view colorSpaceToMtlxName( ColorSpaceId cs ) noexcept {
	switch ( cs ) {
		case ColorSpaceId::LinearRec709:
			return "lin_rec709";
		case ColorSpaceId::Srgb:
			return "srgb_texture";
		case ColorSpaceId::AcesCg:
			return "acescg";
		case ColorSpaceId::NonColorRaw:
			return "none";
		case ColorSpaceId::LinearRec2020:
			return "lin_rec2020";
		case ColorSpaceId::Unknown:
			return "lin_rec709";
	}
	return "lin_rec709";
}

enum class BindingStatus : uint32_t {
	Mapped = 0u,
	Approximated = 1u,
	Dropped = 2u,
};

[[nodiscard]] constexpr std::string_view bindingStatusName( BindingStatus s ) noexcept {
	switch ( s ) {
		case BindingStatus::Mapped:
			return "mapped";
		case BindingStatus::Approximated:
			return "approximated";
		case BindingStatus::Dropped:
			return "dropped";
	}
	return "unknown";
}

enum class ExchangeNodeKind : uint32_t {
	BsdfPrincipled = 0u,
	BsdfHairPrincipled = 1u,
	CarPaint = 2u,
	MixShader = 3u,
	AddShader = 4u,
	LayerShader = 5u,
	ColorRamp = 6u,
	RemapValue = 7u,
	TexNoise = 8u,
	TexVoronoi = 9u,
	TexWave = 10u,
	TexGabor = 11u,
	TexImage = 12u,
	Place2dTexture = 13u,
	Bump = 14u,
	NormalMap = 15u,
	Displacement = 16u,
	ThinFilm = 17u,
	NodeGroup = 18u,
	OslScriptForbidden = 19u,
	MaterialOutput = 20u,
	Unknown = 21u,
};

struct ExchangeVec3 {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
};

struct ExchangeVec4 {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
	float w = 1.0f;
};

struct TextureBindingDesc {
	std::string nodeName{};
	std::string filePath{};
	ColorSpaceId colorSpace = ColorSpaceId::Srgb;
	std::string rawColorSpaceName{};
	bool isUdim = false;
	std::vector<uint32_t> udimTiles{};
	float repeatU = 1.0f;
	float repeatV = 1.0f;
	float offsetU = 0.0f;
	float offsetV = 0.0f;
	float rotateUvDeg = 0.0f;
	std::string targetSocket{};
	std::string sourceNodePath{};
};

struct ProceduralNodeDesc {
	std::string name{};
	std::string sourcePath{};
	ExchangeNodeKind kind = ExchangeNodeKind::Unknown;
	std::string targetSocket{};
	float scale = 5.0f;
	float detail = 2.0f;
	float roughness = 0.5f;
	float distortion = 0.0f;
	float bumpStrength = 1.0f;
	float bumpDistance = 0.01f;
	float inMin = 0.0f;
	float inMax = 1.0f;
	float outMin = 0.0f;
	float outMax = 1.0f;
	std::vector<std::pair<float, ExchangeVec4>> rampStops{};
};

struct SocketBindingRecord {
	BindingStatus status = BindingStatus::Mapped;
	std::string sourceDcc{};
	std::string sourceNodePath{};
	std::string sourceSocket{};
	std::string targetField{};
	std::string note{};
};

// Superset physical surface parameter block bridging Blender Principled BSDF v4,
// Maya standardSurface / openPBRSurface / Arnold aiStandardSurface / aiStandardHair /
// aiCarPaint, MaterialX v1.39 open_pbr_surface, OpenUSD UsdShade, glTF 2.0 PBR,
// OrraMetal Metal 3.1, and UE5 HLSL.
struct CanonicalPbrMaterialParams {
	// Base diffuse / metallic slab
	ExchangeVec3 baseColor{ 0.8f, 0.8f, 0.8f };
	float baseWeight = 1.0f;
	float baseDiffuseRoughness = 0.0f;
	float metallic = 0.0f;
	float roughness = 0.5f;
	float ior = 1.5f;
	float specularIorLevel = 0.5f;
	ExchangeVec3 specularTint{ 1.0f, 1.0f, 1.0f };
	float anisotropic = 0.0f;
	float anisotropicRotation = 0.0f;

	// Subsurface scattering
	float subsurfaceWeight = 0.0f;
	ExchangeVec3 subsurfaceRadius{ 1.0f, 0.2f, 0.1f };
	float subsurfaceScale = 0.05f;
	float subsurfaceAnisotropy = 0.0f;
	ExchangeVec3 subsurfaceColor{ 0.8f, 0.4f, 0.3f };

	// Clearcoat slab
	float coatWeight = 0.0f;
	float coatRoughness = 0.03f;
	float coatIor = 1.5f;
	ExchangeVec3 coatTint{ 1.0f, 1.0f, 1.0f };
	ExchangeVec3 coatNormal{ 0.0f, 0.0f, 1.0f };
	bool hasCoatNormalOverride = false;

	// Micro-fiber Charlie/Estevez sheen (OpenPBR fuzz)
	float sheenWeight = 0.0f;
	float sheenRoughness = 0.5f;
	ExchangeVec3 sheenTint{ 1.0f, 1.0f, 1.0f };

	// Self-emission
	ExchangeVec3 emissionColor{ 0.0f, 0.0f, 0.0f };
	float emissionStrength = 0.0f;

	// Airy thin-film interference
	float thinFilmThicknessNm = 0.0f;
	float thinFilmIor = 1.33f;

	// Dielectric transmission & Beer-Lambert volume
	float transmissionWeight = 0.0f;
	float transmissionDispersion = 0.0f;
	float transmissionDepth = 0.0f;
	ExchangeVec3 attenuationColor{ 1.0f, 1.0f, 1.0f };
	float attenuationDistance = 1.0f;

	// Geometry / opacity / relief
	float alpha = 1.0f;
	ExchangeVec3 normal{ 0.0f, 0.0f, 1.0f };
	float bumpStrength = 0.0f;
	float bumpDistance = 0.01f;
	float displacementScale = 0.0f;

	// Marschner Hair extension (Blender ShaderNodeBsdfHairPrincipled / Arnold aiStandardHair)
	bool isHairShader = false;
	float hairMelanin = 0.8f;
	float hairMelaninRedness = 0.5f;
	float hairRoughness = 0.25f;
	float hairRadialRoughness = 0.3f;
	float hairCoat = 0.0f;
	float hairIor = 1.55f;
	float hairShiftDeg = 2.0f;

	// CarPaint & Shader Mix/Layer extension
	bool isCarPaint = false;
	ExchangeVec3 flakeColor{ 0.9f, 0.9f, 0.95f };
	float flakeRoughness = 0.2f;
	float flakeDensity = 0.5f;
	float mixFactor = 0.0f;
	bool isAdditiveMix = false;
};

struct CanonicalShaderGraph {
	std::string materialName = "OrraCanonicalMaterial";
	ShaderDccFormat sourceFormat = ShaderDccFormat::OrraMetal31;
	std::string sourceDccVersion{};
	ColorSpaceId workingColorSpace = ColorSpaceId::LinearRec709;
	CanonicalPbrMaterialParams params{};
	std::vector<TextureBindingDesc> textures{};
	std::vector<ProceduralNodeDesc> procedurals{};
	std::vector<std::string> flattenedGroupStack{};
	std::vector<std::string> secondaryLayerNames{};
	uint32_t flattenedNodeCount = 0u;
	uint32_t maxGroupDepthSeen = 0u;
	uint64_t canonicalIrFingerprint = 0u;
};

struct ExchangeDiagnostic {
	bool isError = false;
	std::string code{};
	std::string nodePath{};
	std::string message{};
};

struct ExchangeReport {
	bool ok = false;
	bool oslViolationDetected = false;
	std::string oslViolationPath{};
	uint32_t mappedCount = 0u;
	uint32_t approximatedCount = 0u;
	uint32_t droppedCount = 0u;
	std::vector<SocketBindingRecord> bindings{};
	std::vector<ExchangeDiagnostic> diagnostics{};
	CanonicalShaderGraph graph{};

	void recordBinding( BindingStatus status, std::string dcc, std::string nodePath, std::string socket,
						std::string targetField, std::string note = {} ) {
		if ( status == BindingStatus::Mapped ) {
			++mappedCount;
		} else if ( status == BindingStatus::Approximated ) {
			++approximatedCount;
		} else {
			++droppedCount;
		}
		bindings.push_back( SocketBindingRecord{ status, std::move( dcc ), std::move( nodePath ),
												 std::move( socket ), std::move( targetField ),
												 std::move( note ) } );
	}

	void addError( std::string code, std::string nodePath, std::string message ) {
		diagnostics.push_back(
			ExchangeDiagnostic{ true, std::move( code ), std::move( nodePath ), std::move( message ) } );
	}

	void addWarning( std::string code, std::string nodePath, std::string message ) {
		diagnostics.push_back(
			ExchangeDiagnostic{ false, std::move( code ), std::move( nodePath ), std::move( message ) } );
	}
};

struct ExportArtifact {
	bool ok = false;
	ShaderDccFormat format = ShaderDccFormat::OrraMetal31;
	std::string primaryText{};
	std::string secondaryManifest{};
	uint32_t mappedCount = 0u;
	uint32_t approximatedCount = 0u;
	uint32_t droppedCount = 0u;
	std::vector<SocketBindingRecord> bindings{};
	std::vector<ExchangeDiagnostic> diagnostics{};
};

// ============================================================================
// 4-Way Cross-DCC Parity Harness Data Structures
// ============================================================================

enum class ParityBackendKind : uint32_t {
	BlenderCyclesMetal = 0u,
	MayaOpenPbr = 1u,
	OrraMetal31 = 2u,
	Ue5Hlsl = 3u,
};

[[nodiscard]] constexpr std::string_view parityBackendName( ParityBackendKind b ) noexcept {
	switch ( b ) {
		case ParityBackendKind::BlenderCyclesMetal:
			return "DryBlenderCyclesMetal";
		case ParityBackendKind::MayaOpenPbr:
			return "DryMayaStandardOpenPBR";
		case ParityBackendKind::OrraMetal31:
			return "OrraMetal31";
		case ParityBackendKind::Ue5Hlsl:
			return "UE5_HLSL";
	}
	return "Unknown";
}

enum class ParityLobeKind : uint32_t {
	None = 0u,
	DiffuseAlbedo = 1u,
	GgxSpecular = 2u,
	Sheen = 3u,
	Clearcoat = 4u,
	ThinFilm = 5u,
	Subsurface = 6u,
};

inline constexpr uint32_t kParityLobeCount = 7u;

[[nodiscard]] constexpr std::string_view parityLobeName( ParityLobeKind lobe ) noexcept {
	switch ( lobe ) {
		case ParityLobeKind::None:
			return "None";
		case ParityLobeKind::DiffuseAlbedo:
			return "DiffuseAlbedo";
		case ParityLobeKind::GgxSpecular:
			return "GgxSpecular";
		case ParityLobeKind::Sheen:
			return "Sheen";
		case ParityLobeKind::Clearcoat:
			return "Clearcoat";
		case ParityLobeKind::ThinFilm:
			return "ThinFilm";
		case ParityLobeKind::Subsurface:
			return "Subsurface";
	}
	return "Unknown";
}

struct ParityLobeBreakdown {
	ExchangeVec3 diffuse{};
	ExchangeVec3 specular{};
	ExchangeVec3 sheen{};
	ExchangeVec3 coat{};
	ExchangeVec3 thinFilm{};
	ExchangeVec3 subsurface{};

	[[nodiscard]] ExchangeVec3 total() const noexcept {
		return ExchangeVec3{
			diffuse.x + specular.x + sheen.x + coat.x + thinFilm.x + subsurface.x,
			diffuse.y + specular.y + sheen.y + coat.y + thinFilm.y + subsurface.y,
			diffuse.z + specular.z + sheen.z + coat.z + thinFilm.z + subsurface.z,
		};
	}
};

struct PairwiseParityMetrics {
	ParityBackendKind backendA = ParityBackendKind::BlenderCyclesMetal;
	ParityBackendKind backendB = ParityBackendKind::OrraMetal31;
	float rmsR = 0.0f;
	float rmsG = 0.0f;
	float rmsB = 0.0f;
	float rmsCombined = 0.0f;
	float meanCiede2000 = 0.0f;
	float maxCiede2000 = 0.0f;
	float ssim = 1.0f;
	float highlightCentroidShiftDeg = 0.0f;
	float whiteFurnaceDelta = 0.0f;
	ParityLobeKind dominantMismatchLobe = ParityLobeKind::None;
	float lobeAttributionConfidence = 0.0f;
	std::array<float, kParityLobeCount> lobeResidualRms{};
	bool passedThresholds = false;
};

struct CrossDccParityReport {
	bool allPassed = false;
	std::string materialName{};
	float whiteFurnaceBlender = 0.0f;
	float whiteFurnaceMaya = 0.0f;
	float whiteFurnaceOrraMetal = 0.0f;
	float whiteFurnaceUe5Hlsl = 0.0f;
	std::vector<PairwiseParityMetrics> pairs{};
	ParityLobeKind overallDominantLobe = ParityLobeKind::None;
	std::string summary{};
};

} // namespace engine::shaders

#endif // ORRA_ENGINE_SHADERS_SHADER_EXCHANGE_H_INCLUDED
