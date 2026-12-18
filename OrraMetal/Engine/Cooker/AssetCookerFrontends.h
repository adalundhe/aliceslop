#pragma once

#include "Engine/Cooker/AssetCooker.hpp"
#include "Engine/Cooker/AssetValidator.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::cooker {

// ============================================================================
// OrraMetal Offline Asset Cooker Frontends, Static Resource Compiler &
// 18-Canary Validator — Pure C++20 Contracts & Schema Configuration
//
// Mirrors:
//   OrraMetal/Engine/Config/Cooker/asset_cooker_frontends_config.json
// ============================================================================

// Stable project UUIDv5 namespaces (byte-exact with offline cooker & resource compiler).
inline constexpr Uuid kOrraCookUuidNamespace{
	{ 0x7fu, 0x3bu, 0x92u, 0xe1u, 0x4cu, 0x8du, 0x5au, 0x12u, 0x9eu, 0x6fu, 0x0bu, 0x3cu, 0x1du, 0x2eu, 0x4fu,
	  0x5au }
};
inline constexpr Uuid kStaticResourceFamilyUuid{
	{ 0x9du, 0xa8u, 0xcbu, 0x96u, 0x8du, 0xd6u, 0x4du, 0xd6u, 0xa9u, 0xa4u, 0x8cu, 0x15u, 0x60u, 0x4eu, 0x6au,
	  0x3du }
};

inline constexpr uint32_t kStaticResourceMagic = 0x3152524Fu; // "ORR1" little-endian
inline constexpr uint32_t kStaticResourceVersion = 1u;
inline constexpr size_t kStaticResourceHeaderBytes = 32u;
inline constexpr size_t kOrckCrc32FieldOffset = offsetof( CookBundleHeader, crc32 );
static_assert( kOrckCrc32FieldOffset == 136u );
static_assert( sizeof( CookBundleHeader ) == 144u );

// 32-byte binary header for ORR1 static resource tables (matches "<4sIII16s").
struct StaticResourceHeader {
	uint32_t magic = kStaticResourceMagic;
	uint32_t count = 0u;
	uint32_t stride = 0u;
	uint32_t version = kStaticResourceVersion;
	Uuid schema{};
};
static_assert( sizeof( StaticResourceHeader ) == kStaticResourceHeaderBytes );
static_assert( std::is_trivially_copyable_v<StaticResourceHeader> );

// ============================================================================
// Typed Error Model
// ============================================================================

enum class CookFrontendErrorCode : uint8_t {
	Ok = 0,
	Disabled,
	InvalidArgument,
	IoError,
	ParseError,
	UnsupportedFormat,
	CorruptData,
	ChecksumMismatch,
	CyclicDependency,
	LimitExceeded,
	ValidationFailed,
	CompressionError,
	StaleOutput,
};

[[nodiscard]] constexpr std::string_view cookFrontendErrorName( CookFrontendErrorCode code ) noexcept {
	switch ( code ) {
		case CookFrontendErrorCode::Ok:
			return "Ok";
		case CookFrontendErrorCode::Disabled:
			return "Disabled";
		case CookFrontendErrorCode::InvalidArgument:
			return "InvalidArgument";
		case CookFrontendErrorCode::IoError:
			return "IoError";
		case CookFrontendErrorCode::ParseError:
			return "ParseError";
		case CookFrontendErrorCode::UnsupportedFormat:
			return "UnsupportedFormat";
		case CookFrontendErrorCode::CorruptData:
			return "CorruptData";
		case CookFrontendErrorCode::ChecksumMismatch:
			return "ChecksumMismatch";
		case CookFrontendErrorCode::CyclicDependency:
			return "CyclicDependency";
		case CookFrontendErrorCode::LimitExceeded:
			return "LimitExceeded";
		case CookFrontendErrorCode::ValidationFailed:
			return "ValidationFailed";
		case CookFrontendErrorCode::CompressionError:
			return "CompressionError";
		case CookFrontendErrorCode::StaleOutput:
			return "StaleOutput";
	}
	return "Unknown";
}

struct CookFrontendError {
	CookFrontendErrorCode code = CookFrontendErrorCode::Ok;
	std::string context{};
	std::string message{};

	[[nodiscard]] std::string format() const {
		std::ostringstream oss;
		oss << '[' << cookFrontendErrorName( code ) << ']';
		if ( !context.empty() ) {
			oss << ' ' << context << ':';
		}
		if ( !message.empty() ) {
			oss << ' ' << message;
		}
		return oss.str();
	}
};

template <class T> using CookFrontendResult = engine::fx::Result<T, CookFrontendError>;

template <class T> [[nodiscard]] inline CookFrontendResult<T> cookFrontendOk( T value ) {
	return CookFrontendResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline CookFrontendResult<T> cookFrontendErr( CookFrontendError error ) {
	return CookFrontendResult<T>::failure( std::move( error ) );
}

template <class T>
[[nodiscard]] inline CookFrontendResult<T> cookFrontendErr( CookFrontendErrorCode code, std::string context,
															std::string message ) {
	return CookFrontendResult<T>::failure(
		CookFrontendError{ code, std::move( context ), std::move( message ) } );
}

// ============================================================================
// Strict Mirrored Config Schema
// ============================================================================

struct AssetCookerFrontendsConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;
	uint32_t maxMeshletVertices = kMeshletDefaultMaxVertices;
	uint32_t maxMeshletTriangles = kMeshletDefaultMaxTriangles;
	uint32_t meshletIslandProbeLimit = 64u;
	std::string defaultMipFilter = "kaiser";
	uint32_t kaiserRadius = 3u;
	double kaiserBeta = 4.0;
	uint32_t sectionAlignmentBytes = 16u;
	float defaultRoughness = 0.5f;
	float defaultMetallic = 0.0f;
	uint32_t maxPngDimension = 16384u;
	uint64_t maxPngDecompressedBytes = 268435456ull;
	uint32_t maxStaticResourceFields = 256u;
	uint32_t maxStaticResourceRecords = 65535u;
	uint64_t maxStaticResourceFileBytes = 16777216ull;
	bool enableIncrementalCache = true;
	bool verifyBundleAfterEmit = true;
	bool strictOrphanCheck = true;
	uint32_t maxBoneInfluences = 8u;
	float skinWeightSumTolerance = 0.005f;
	float normalLengthTolerance = 0.02f;
	float minTriangleAreaCm2 = 1e-6f;
	float minBoneLengthCm = 0.05f;
	float meshletBoundsToleranceCm = 0.01f;
	uint32_t orrapakPageAlignmentBytes = 65536u;

	[[nodiscard]] bool operator==( const AssetCookerFrontendsConfig& ) const = default;

	[[nodiscard]] CookMipFilter resolvedMipFilter() const noexcept {
		return ( defaultMipFilter == "box" ) ? CookMipFilter::Box : CookMipFilter::Kaiser;
	}

	[[nodiscard]] AssetCookerConfig toCookerConfig() const noexcept {
		AssetCookerConfig cfg{};
		cfg.maxMeshletVertices = maxMeshletVertices;
		cfg.maxMeshletTriangles = maxMeshletTriangles;
		cfg.sectionAlignmentBytes = sectionAlignmentBytes;
		cfg.defaultRoughness = defaultRoughness;
		cfg.defaultMetallic = defaultMetallic;
		cfg.verifyChecksumOnOpen = true;
		return cfg;
	}

	[[nodiscard]] AssetValidatorConfig toValidatorConfig() const noexcept {
		AssetValidatorConfig cfg{};
		cfg.maxMeshletVertices = maxMeshletVertices;
		cfg.maxMeshletTriangles = maxMeshletTriangles;
		cfg.maxBoneInfluences = maxBoneInfluences;
		cfg.skinWeightSumTolerance = skinWeightSumTolerance;
		cfg.normalLengthTolerance = normalLengthTolerance;
		cfg.minTriangleAreaCm2 = minTriangleAreaCm2;
		cfg.minBoneLengthCm = minBoneLengthCm;
		cfg.meshletBoundsToleranceCm = meshletBoundsToleranceCm;
		cfg.rejectOpenEdgesOnClosedMeshes = true;
		cfg.rejectNonManifoldEdges = true;
		cfg.rejectOrphanBundleAssets = strictOrphanCheck;
		cfg.rejectOslShaderNodes = true;
		return cfg;
	}

	[[nodiscard]] static engine::core::ConfigResult<AssetCookerFrontendsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		AssetCookerFrontendsConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.maxMeshletVertices = r.requireUint( "max_meshlet_vertices", 3u, kMeshletFormatMaxVertices );
		cfg.maxMeshletTriangles = r.requireUint( "max_meshlet_triangles", 1u, 65535u );
		cfg.meshletIslandProbeLimit = r.requireUintAtLeast( "meshlet_island_probe_limit", 1u );
		cfg.defaultMipFilter = r.requireString( "default_mip_filter", false );
		cfg.kaiserRadius = r.requireUint( "kaiser_radius", 1u, 16u );
		cfg.kaiserBeta = r.requireDouble( "kaiser_beta", 0.0, 20.0 );
		cfg.sectionAlignmentBytes = r.requirePowerOfTwoUint( "section_alignment_bytes", 16u, 65536u );
		cfg.defaultRoughness = r.requireFloat( "default_roughness", 0.0f, 1.0f );
		cfg.defaultMetallic = r.requireFloat( "default_metallic", 0.0f, 1.0f );
		cfg.maxPngDimension = r.requireUintAtLeast( "max_png_dimension", 1u );
		cfg.maxPngDecompressedBytes = static_cast<uint64_t>(
			r.requireInt64AtLeast( "max_png_decompressed_bytes", 1024ll ) );
		cfg.maxStaticResourceFields = r.requireUint( "max_static_resource_fields", 1u, 4096u );
		cfg.maxStaticResourceRecords = r.requireUint( "max_static_resource_records", 1u, 65535u );
		cfg.maxStaticResourceFileBytes = static_cast<uint64_t>(
			r.requireInt64AtLeast( "max_static_resource_file_bytes", 1024ll ) );
		cfg.enableIncrementalCache = r.requireBool( "enable_incremental_cache" );
		cfg.verifyBundleAfterEmit = r.requireBool( "verify_bundle_after_emit" );
		cfg.strictOrphanCheck = r.requireBool( "strict_orphan_check" );
		cfg.maxBoneInfluences = r.requireUint( "max_bone_influences", 1u, 65535u );
		cfg.skinWeightSumTolerance = r.requireFloat( "skin_weight_sum_tolerance", 1e-6f, 0.5f );
		cfg.normalLengthTolerance = r.requireFloat( "normal_length_tolerance", 1e-5f, 1.0f );
		cfg.minTriangleAreaCm2 = r.requireFloat( "min_triangle_area_cm2", 0.0f, 100.0f );
		cfg.minBoneLengthCm = r.requireFloat( "min_bone_length_cm", 0.0f, 1000.0f );
		cfg.meshletBoundsToleranceCm = r.requireFloat( "meshlet_bounds_tolerance_cm", 0.0f, 100.0f );
		cfg.orrapakPageAlignmentBytes =
			r.requirePowerOfTwoUint( "orrapak_page_alignment_bytes", 4096u, 1048576u );

		if ( r.ok() && cfg.defaultMipFilter != "kaiser" && cfg.defaultMipFilter != "box" ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_mip_filter",
					"expected one of: kaiser, box" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<AssetCookerFrontendsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<AssetCookerFrontendsConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AssetCookerFrontendsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AssetCookerFrontendsConfig>( "Cooker/AssetCookerFrontends" );
	}
};

// ============================================================================
// SHA-256 Digest & Cooked Intermediate Data Models
// ============================================================================

struct CookSha256Digest {
	std::array<uint8_t, 32> bytes{};

	[[nodiscard]] constexpr bool operator==( const CookSha256Digest& ) const noexcept = default;
	[[nodiscard]] constexpr auto operator<=>( const CookSha256Digest& ) const noexcept = default;

	[[nodiscard]] constexpr bool isZero() const noexcept {
		for ( const uint8_t b : bytes ) {
			if ( b != 0u ) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] std::string toHex() const {
		static constexpr char kHex[] = "0123456789abcdef";
		std::string out( 64u, '0' );
		for ( size_t i = 0u; i < bytes.size(); ++i ) {
			out[i * 2u] = kHex[( bytes[i] >> 4u ) & 0x0Fu];
			out[i * 2u + 1u] = kHex[bytes[i] & 0x0Fu];
		}
		return out;
	}

	[[nodiscard]] static std::optional<CookSha256Digest> fromHex( std::string_view hex ) noexcept {
		if ( hex.size() != 64u ) {
			return std::nullopt;
		}
		auto nib = []( char c ) noexcept -> int {
			if ( c >= '0' && c <= '9' ) {
				return c - '0';
			}
			if ( c >= 'a' && c <= 'f' ) {
				return 10 + ( c - 'a' );
			}
			if ( c >= 'A' && c <= 'F' ) {
				return 10 + ( c - 'A' );
			}
			return -1;
		};
		CookSha256Digest out{};
		for ( size_t i = 0u; i < 32u; ++i ) {
			const int hi = nib( hex[i * 2u] );
			const int lo = nib( hex[i * 2u + 1u] );
			if ( hi < 0 || lo < 0 ) {
				return std::nullopt;
			}
			out.bytes[i] = static_cast<uint8_t>( ( hi << 4 ) | lo );
		}
		return out;
	}
};

struct Vec2f {
	float x = 0.0f;
	float y = 0.0f;
};

struct Vec3f {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
};

struct Vec4f {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
	float w = 1.0f;
};

struct RawMeshInput {
	std::string name{};
	std::vector<Vec3f> positions{};
	std::vector<Vec3f> normals{};
	std::vector<Vec2f> uvs{};
	std::vector<Vec4f> tangents{};
	std::vector<uint32_t> indices{};
	std::optional<uint32_t> materialIndex{};
};

struct RawMaterialInput {
	std::string name{};
	std::array<float, 4> baseColor{ 1.0f, 1.0f, 1.0f, 1.0f };
	float roughness = 1.0f;
	float metallic = 0.0f;
	uint32_t flags = 0u;
	std::optional<std::filesystem::path> albedoPath{};
	std::optional<std::filesystem::path> normalPath{};
};

struct ParsedGltfScene {
	std::vector<RawMeshInput> meshes{};
	std::vector<RawMaterialInput> materials{};
	std::vector<std::filesystem::path> externalDependencies{};
};

struct DecodedImageRgba {
	uint32_t width = 0u;
	uint32_t height = 0u;
	std::vector<uint8_t> rgba{};
};

struct CookedMeshletData {
	std::vector<uint32_t> vertexIndices{};
	std::vector<uint8_t> primitiveIndices{}; // 3 * triangleCount uint8 local indices
	uint32_t triangleCount = 0u;
	std::array<float, 3> boundCenter{ 0.0f, 0.0f, 0.0f };
	float boundRadius = 0.0f;
	std::array<float, 3> coneApex{ 0.0f, 0.0f, 0.0f };
	std::array<float, 3> coneAxis{ 0.0f, 0.0f, 1.0f };
	float coneCutoff = 1.0f;
	uint32_t materialIndex = 0u;
};

struct CookedMeshData {
	std::string name{};
	Uuid assetUuid{};
	CookSha256Digest contentHash{};
	std::vector<CookVertex> vertices{};
	std::vector<CookedMeshletData> meshlets{};
	std::array<float, 3> boundsMin{ 0.0f, 0.0f, 0.0f };
	std::array<float, 3> boundsMax{ 0.0f, 0.0f, 0.0f };
	std::string materialName{};
	uint32_t materialIndex = 0u;
};

struct CookedMipData {
	uint32_t width = 0u;
	uint32_t height = 0u;
	std::vector<uint8_t> rgba{};
};

struct CookedTextureData {
	std::string name{};
	Uuid assetUuid{};
	CookSha256Digest contentHash{};
	uint32_t width = 0u;
	uint32_t height = 0u;
	CookTextureFormat format = CookTextureFormat::Rgba8Srgb;
	CookMipFilter filterKind = CookMipFilter::Kaiser;
	std::vector<CookedMipData> mips{};
};

struct CookedMaterialData {
	std::string name{};
	Uuid assetUuid{};
	CookSha256Digest contentHash{};
	Uuid albedoTexUuid{};
	Uuid normalTexUuid{};
	std::array<float, 4> baseColor{ 1.0f, 1.0f, 1.0f, 1.0f };
	float roughness = 0.5f;
	float metallic = 0.0f;
	uint32_t flags = 0u;
};

struct CookDependencyInput {
	Uuid fromUuid{};
	Uuid toUuid{};
	CookDependencyKind kind = CookDependencyKind::Hard;
};

struct CookBundleSummary {
	Uuid bundleUuid{};
	uint32_t schemaVersion = 0u;
	uint64_t totalBytes = 0u;
	uint32_t crc32 = 0u;
	uint32_t assets = 0u;
	uint32_t dependencies = 0u;
	uint32_t meshes = 0u;
	uint32_t meshlets = 0u;
	uint32_t vertices = 0u;
	uint32_t textures = 0u;
	uint32_t mips = 0u;
	uint32_t materials = 0u;
};

struct CookDirectoryReport {
	std::filesystem::path bundlePath{};
	CookBundleSummary summary{};
	uint32_t cookedCount = 0u;
	uint32_t cacheHits = 0u;
	bool reusedBundle = false;
	double elapsedMs = 0.0;
};

// ============================================================================
// Static Resource Table Compiler Contracts (ORR1 Binary + C++20/Metal Emitter)
// ============================================================================

enum class StaticResourceFieldKind : uint8_t {
	Uint = 0,
	Int = 1,
	Float = 2,
	Bool = 3,
	UuidKind = 4,
	Float3 = 5,
};

[[nodiscard]] constexpr size_t staticResourceFieldByteSize( StaticResourceFieldKind kind ) noexcept {
	switch ( kind ) {
		case StaticResourceFieldKind::Uint:
			return 4u;
		case StaticResourceFieldKind::Int:
			return 4u;
		case StaticResourceFieldKind::Float:
			return 4u;
		case StaticResourceFieldKind::Bool:
			return 1u;
		case StaticResourceFieldKind::UuidKind:
			return 16u;
		case StaticResourceFieldKind::Float3:
			return 12u;
	}
	return 0u;
}

[[nodiscard]] constexpr std::string_view staticResourceFieldKindName( StaticResourceFieldKind kind ) noexcept {
	switch ( kind ) {
		case StaticResourceFieldKind::Uint:
			return "uint";
		case StaticResourceFieldKind::Int:
			return "int";
		case StaticResourceFieldKind::Float:
			return "float";
		case StaticResourceFieldKind::Bool:
			return "bool";
		case StaticResourceFieldKind::UuidKind:
			return "uuid";
		case StaticResourceFieldKind::Float3:
			return "float3";
	}
	return "unknown";
}

[[nodiscard]] constexpr std::string_view staticResourceFieldCppType( StaticResourceFieldKind kind ) noexcept {
	switch ( kind ) {
		case StaticResourceFieldKind::Uint:
			return "uint32_t";
		case StaticResourceFieldKind::Int:
			return "int32_t";
		case StaticResourceFieldKind::Float:
			return "float";
		case StaticResourceFieldKind::Bool:
			return "bool";
		case StaticResourceFieldKind::UuidKind:
			return "Uuid";
		case StaticResourceFieldKind::Float3:
			return "simd_float3";
	}
	return "void";
}

struct StaticResourceFieldDef {
	std::string name{};
	StaticResourceFieldKind kind = StaticResourceFieldKind::Float;
};

struct CompiledStaticResource {
	std::string collectionName{};
	bool portable = false;
	bool metal = false;
	uint32_t recordCount = 0u;
	uint32_t recordStride = 0u;
	Uuid schemaUuid{};
	std::vector<StaticResourceFieldDef> fields{};
	std::vector<std::pair<std::string, Uuid>> records{};
	std::vector<uint8_t> binaryOrr{};
	std::string generatedHeader{};
};

} // namespace engine::cooker
