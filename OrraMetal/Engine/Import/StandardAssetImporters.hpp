#pragma once

#include "Engine/Bridge/DccBridgeEngine.h"
#include "Engine/Cooker/AssetCookerFrontends.h"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Core/SystemScheduler.hpp"

#include <simd/simd.h>
#include <zlib.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine::importers {

// ============================================================================
// OrraMetal Multi-Format Native C++20 Standard Asset Importers
//
// Zero-Python, lockless, bounds-checked native importers for:
//   A. glTF 2.0 (.gltf JSON + base64/URI buffers) & Binary .glb
//   B. OpenUSD Binary Crate (.usdc, LZ4 + integer compression), .usdz (ZIP),
//      and ASCII (.usda)
//   C. Autodesk FBX Binary (v7.1-v7.7, 32/64-bit records + zlib arrays) &
//      ASCII FBX fallback
//   D. Alembic Ogawa Binary Archive (.abc: PolyMesh, Xform, Curves, TimeSampling)
//
// Outputs directly into canonical Engine asset structures (using engine::core
// SIMD vectors/matrices) with zero-loss conversion into engine::core::Mesh and
// engine::bridge::BridgeScenePackage.
// ============================================================================

using engine::core::M4;
using engine::core::V2;
using engine::core::V3;
using engine::core::V4;

// ============================================================================
// Strict Mirrored Config Schema
// Mirrors: OrraMetal/Engine/Config/Import/standard_asset_importers_config.json
// ============================================================================

struct StandardAssetImportersConfig {
	uint32_t schemaVersion = 1u;
	uint64_t maxFileBytes = 536870912ull;		  // 0 = unbounded
	uint64_t maxDecompressedBytes = 536870912ull; // 0 = unbounded
	uint32_t maxVerticesPerMesh = 0u;			  // 0 = unbounded
	uint32_t maxIndicesPerMesh = 0u;			  // 0 = unbounded
	uint32_t maxNodes = 0u;						  // 0 = unbounded
	uint32_t maxMeshes = 0u;					  // 0 = unbounded
	uint32_t maxMaterials = 0u;					  // 0 = unbounded
	uint32_t maxCurves = 0u;					  // 0 = unbounded
	uint32_t maxNestingDepth = 128u;
	bool generateMissingNormals = true;
	bool triangulatePolygons = true;
	bool normalizeSkinWeights = true;
	bool computeSha256Provenance = true;
	bool allowExternalUris = true;
	float defaultMetallic = 0.0f;
	float defaultRoughness = 0.5f;
	float defaultIor = 1.5f;

	[[nodiscard]] constexpr bool operator==( const StandardAssetImportersConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<StandardAssetImportersConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		StandardAssetImportersConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.maxFileBytes = static_cast<uint64_t>( r.requireInt64AtLeast( "max_file_bytes", 0ll ) );
		cfg.maxDecompressedBytes =
			static_cast<uint64_t>( r.requireInt64AtLeast( "max_decompressed_bytes", 0ll ) );
		cfg.maxVerticesPerMesh = r.requireUintAtLeast( "max_vertices_per_mesh", 0u );
		cfg.maxIndicesPerMesh = r.requireUintAtLeast( "max_indices_per_mesh", 0u );
		cfg.maxNodes = r.requireUintAtLeast( "max_nodes", 0u );
		cfg.maxMeshes = r.requireUintAtLeast( "max_meshes", 0u );
		cfg.maxMaterials = r.requireUintAtLeast( "max_materials", 0u );
		cfg.maxCurves = r.requireUintAtLeast( "max_curves", 0u );
		cfg.maxNestingDepth = r.requireUint( "max_nesting_depth", 4u, 4096u );
		cfg.generateMissingNormals = r.requireBool( "generate_missing_normals" );
		cfg.triangulatePolygons = r.requireBool( "triangulate_polygons" );
		cfg.normalizeSkinWeights = r.requireBool( "normalize_skin_weights" );
		cfg.computeSha256Provenance = r.requireBool( "compute_sha256_provenance" );
		cfg.allowExternalUris = r.requireBool( "allow_external_uris" );
		cfg.defaultMetallic = r.requireFloat( "default_metallic", 0.0f, 1.0f );
		cfg.defaultRoughness = r.requireFloat( "default_roughness", 0.0f, 1.0f );
		cfg.defaultIor = r.requireFloat( "default_ior", 1.0f, 4.0f );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<StandardAssetImportersConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<StandardAssetImportersConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const StandardAssetImportersConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<StandardAssetImportersConfig>( "Import/StandardAssetImporters" );
	}
};

// ============================================================================
// Formats & Structured Diagnostics
// ============================================================================

enum class ImportFormat : uint8_t {
	Unknown = 0u,
	GltfJson = 1u,
	GlbBinary = 2u,
	UsdAscii = 3u,
	UsdCrateBinary = 4u,
	UsdzArchive = 5u,
	FbxBinary = 6u,
	FbxAscii = 7u,
	AlembicOgawa = 8u,
};

[[nodiscard]] inline constexpr std::string_view importFormatName( ImportFormat fmt ) noexcept {
	switch ( fmt ) {
		case ImportFormat::Unknown:
			return "unknown";
		case ImportFormat::GltfJson:
			return "gltf_json";
		case ImportFormat::GlbBinary:
			return "glb_binary";
		case ImportFormat::UsdAscii:
			return "usd_ascii";
		case ImportFormat::UsdCrateBinary:
			return "usd_crate_binary";
		case ImportFormat::UsdzArchive:
			return "usdz_archive";
		case ImportFormat::FbxBinary:
			return "fbx_binary";
		case ImportFormat::FbxAscii:
			return "fbx_ascii";
		case ImportFormat::AlembicOgawa:
			return "alembic_ogawa";
	}
	return "unknown";
}

enum class ImportErrorCode : uint8_t {
	None = 0u,
	FileNotFound = 1u,
	IoError = 2u,
	UnsupportedFormat = 3u,
	BadMagic = 4u,
	UnsupportedVersion = 5u,
	TruncatedData = 6u,
	CorruptData = 7u,
	DecompressionError = 8u,
	InvalidReference = 9u,
	LimitExceeded = 10u,
	NestingDepthExceeded = 11u,
	ExternalUriError = 12u,
};

[[nodiscard]] inline constexpr std::string_view importErrorCodeName( ImportErrorCode code ) noexcept {
	switch ( code ) {
		case ImportErrorCode::None:
			return "None";
		case ImportErrorCode::FileNotFound:
			return "FileNotFound";
		case ImportErrorCode::IoError:
			return "IoError";
		case ImportErrorCode::UnsupportedFormat:
			return "UnsupportedFormat";
		case ImportErrorCode::BadMagic:
			return "BadMagic";
		case ImportErrorCode::UnsupportedVersion:
			return "UnsupportedVersion";
		case ImportErrorCode::TruncatedData:
			return "TruncatedData";
		case ImportErrorCode::CorruptData:
			return "CorruptData";
		case ImportErrorCode::DecompressionError:
			return "DecompressionError";
		case ImportErrorCode::InvalidReference:
			return "InvalidReference";
		case ImportErrorCode::LimitExceeded:
			return "LimitExceeded";
		case ImportErrorCode::NestingDepthExceeded:
			return "NestingDepthExceeded";
		case ImportErrorCode::ExternalUriError:
			return "ExternalUriError";
	}
	return "Unknown";
}

struct ImportError {
	ImportErrorCode code = ImportErrorCode::None;
	ImportFormat format = ImportFormat::Unknown;
	size_t byteOffset = 0u;
	std::string context{};
	std::string message{};

	[[nodiscard]] std::string formatError() const {
		std::ostringstream oss;
		oss << '[' << importErrorCodeName( code ) << '/' << importFormatName( format ) << ']';
		if ( byteOffset > 0u ) {
			oss << " @" << byteOffset;
		}
		if ( !context.empty() ) {
			oss << ' ' << context << ':';
		}
		if ( !message.empty() ) {
			oss << ' ' << message;
		}
		return oss.str();
	}
};

template <class T> using ImportResult = engine::fx::Result<T, ImportError>;

template <class T> [[nodiscard]] inline ImportResult<T> importOk( T value ) {
	return ImportResult<T>::success( std::move( value ) );
}

template <class T> [[nodiscard]] inline ImportResult<T> importErr( ImportError error ) {
	return ImportResult<T>::failure( std::move( error ) );
}

template <class T>
[[nodiscard]] inline ImportResult<T> importErr( ImportErrorCode code, ImportFormat format, size_t byteOffset,
												std::string context, std::string message ) {
	return ImportResult<T>::failure(
		ImportError{ code, format, byteOffset, std::move( context ), std::move( message ) } );
}

// ============================================================================
// Canonical Engine ImportedScene Output Structures
// ============================================================================

struct ImportedAabb {
	V3 min{ 0.f, 0.f, 0.f };
	V3 max{ 0.f, 0.f, 0.f };
	bool valid = false;
};

struct ImportedSkinWeight {
	std::array<uint16_t, 4> joints{ 0u, 0u, 0u, 0u };
	std::array<float, 4> weights{ 0.f, 0.f, 0.f, 0.f };
	std::vector<std::pair<uint16_t, float>> extraInfluences{};

	void addInfluence( uint16_t joint, float weight ) {
		if ( !( weight > 0.f ) || !std::isfinite( weight ) ) {
			return;
		}
		for ( size_t i = 0u; i < 4u; ++i ) {
			if ( weights[i] > 0.f && joints[i] == joint ) {
				weights[i] += weight;
				return;
			}
		}
		for ( auto& extra : extraInfluences ) {
			if ( extra.first == joint ) {
				extra.second += weight;
				return;
			}
		}
		for ( size_t i = 0u; i < 4u; ++i ) {
			if ( weights[i] == 0.f ) {
				joints[i] = joint;
				weights[i] = weight;
				return;
			}
		}
		extraInfluences.emplace_back( joint, weight );
	}

	void normalize() noexcept {
		double sum = 0.0;
		for ( float w : weights ) {
			sum += double( w );
		}
		for ( const auto& extra : extraInfluences ) {
			sum += double( extra.second );
		}
		if ( sum > 1e-12 ) {
			const float inv = static_cast<float>( 1.0 / sum );
			for ( float& w : weights ) {
				w *= inv;
			}
			for ( auto& extra : extraInfluences ) {
				extra.second *= inv;
			}
		}
	}
};

struct ImportedMorphTarget {
	std::string name{};
	std::vector<V3> positionDeltas{};
	std::vector<V3> normalDeltas{};
	std::vector<V3> tangentDeltas{};
};

struct ImportedPrimitiveRange {
	uint32_t firstIndex = 0u;
	uint32_t indexCount = 0u;
	uint32_t firstVertex = 0u;
	uint32_t vertexCount = 0u;
	int32_t materialIndex = -1;
	uint32_t topologyMode = 4u; // 4=TRIANGLES, 5=TRIANGLE_STRIP, 6=TRIANGLE_FAN
	std::string name{};
};

struct ImportedMesh {
	std::string name{};
	int32_t materialIndex = -1;
	std::vector<V3> positions{};
	std::vector<V3> normals{};
	std::vector<V4> tangents{};
	std::vector<V2> uv0{};
	std::vector<V2> uv1{};
	std::vector<V4> colors{};
	std::vector<uint32_t> indices{};
	std::vector<ImportedSkinWeight> skinWeights{};
	std::vector<ImportedMorphTarget> morphTargets{};
	std::vector<ImportedPrimitiveRange> primitiveRanges{};
	ImportedAabb bounds{};

	[[nodiscard]] engine::fx::Result<engine::core::Mesh, engine::core::SceneLimitError>
	toEngineMesh( const engine::core::SceneConfig& sceneCfg, float roughness = 0.5f ) const {
		if ( auto lim = sceneCfg.validateMeshCounts( positions.size(), indices.size() ); !lim ) {
			return engine::fx::Result<engine::core::Mesh, engine::core::SceneLimitError>::failure(
				lim.error() );
		}
		engine::core::Mesh out{};
		out.vertices.reserve( positions.size() );
		out.indices = indices;
		const float matId = ( materialIndex >= 0 ) ? static_cast<float>( materialIndex ) : 0.f;
		for ( size_t i = 0u; i < positions.size(); ++i ) {
			const V3& p = positions[i];
			const V3 n = ( i < normals.size() ) ? normals[i] : simd_make_float3( 0.f, 0.f, 1.f );
			const V4 c = ( i < colors.size() ) ? colors[i] : simd_make_float4( 1.f, 1.f, 1.f, 0.f );
			const V2 u0 = ( i < uv0.size() ) ? uv0[i] : simd_make_float2( 0.f, 0.f );
			const V2 u1 = ( i < uv1.size() ) ? uv1[i] : simd_make_float2( 0.f, 0.f );
			engine::core::Vertex v{};
			v.p = simd_make_float4( p.x, p.y, p.z, matId );
			v.n = simd_make_float4( n.x, n.y, n.z, roughness );
			v.c = simd_make_float4( c.x, c.y, c.z, c.w );
			v.uv = simd_make_float4( u0.x, u0.y, u1.x, u1.y );
			out.vertices.push_back( v );
		}
		return engine::fx::Result<engine::core::Mesh, engine::core::SceneLimitError>::success(
			std::move( out ) );
	}

	[[nodiscard]] engine::bridge::BridgeMesh toBridgeMesh() const {
		engine::bridge::BridgeMesh bm{};
		bm.name = name;
		bm.materialSlot = ( materialIndex >= 0 ) ? static_cast<uint32_t>( materialIndex ) : 0u;
		bm.skinned = !skinWeights.empty();
		bm.positions.reserve( positions.size() );
		for ( const V3& p : positions ) {
			bm.positions.push_back( engine::bridge::BridgeVec3{ p.x, p.y, p.z } );
		}
		bm.normals.reserve( normals.size() );
		for ( const V3& n : normals ) {
			bm.normals.push_back( engine::bridge::BridgeVec3{ n.x, n.y, n.z } );
		}
		bm.tangents.reserve( tangents.size() );
		for ( const V4& t : tangents ) {
			bm.tangents.push_back( engine::bridge::BridgeVec4{ t.x, t.y, t.z, t.w } );
		}
		bm.uvs.reserve( uv0.size() );
		for ( const V2& u : uv0 ) {
			bm.uvs.push_back( engine::bridge::BridgeVec2{ u.x, u.y } );
		}
		bm.indices = indices;
		if ( !skinWeights.empty() ) {
			bm.skinWeights.reserve( skinWeights.size() );
			for ( const auto& sw : skinWeights ) {
				engine::bridge::BridgeVertexSkinWeights bw{};
				for ( size_t k = 0u; k < 4u; ++k ) {
					if ( sw.weights[k] > 0.f ) {
						bw.bones.push_back( sw.joints[k] );
						bw.weights.push_back( sw.weights[k] );
					}
				}
				for ( const auto& ex : sw.extraInfluences ) {
					if ( ex.second > 0.f ) {
						bw.bones.push_back( ex.first );
						bw.weights.push_back( ex.second );
					}
				}
				bm.skinWeights.push_back( std::move( bw ) );
			}
		}
		for ( const auto& mt : morphTargets ) {
			engine::bridge::BridgeBlendShape bs{};
			bs.name = mt.name;
			for ( uint32_t vi = 0u; vi < static_cast<uint32_t>( mt.positionDeltas.size() ); ++vi ) {
				const V3& d = mt.positionDeltas[vi];
				if ( d.x != 0.f || d.y != 0.f || d.z != 0.f ) {
					bs.sparseDeltas.push_back(
						engine::bridge::BridgeBlendShapeDelta{ vi, engine::bridge::BridgeVec3{ d.x, d.y, d.z } } );
				}
			}
			bm.blendshapes.push_back( std::move( bs ) );
		}
		return bm;
	}
};

enum class ImageColorSpace : uint8_t {
	Unknown = 0u,
	Srgb = 1u,
	Linear = 2u,
};

[[nodiscard]] inline constexpr std::string_view imageColorSpaceName( ImageColorSpace cs ) noexcept {
	switch ( cs ) {
		case ImageColorSpace::Unknown:
			return "unknown";
		case ImageColorSpace::Srgb:
			return "srgb";
		case ImageColorSpace::Linear:
			return "linear";
	}
	return "unknown";
}

struct ImportedTextureRef {
	int32_t imageIndex = -1;
	int32_t texCoord = 0;
	std::string uri{};
	float scale = 1.0f;
	ImageColorSpace expectedColorSpace = ImageColorSpace::Unknown;
};

struct ImportedMaterial {
	std::string name{};
	V4 baseColorFactor{ 1.f, 1.f, 1.f, 1.f };
	float metallicFactor = 0.0f;
	float roughnessFactor = 0.5f;
	float clearcoatFactor = 0.0f;
	float clearcoatRoughnessFactor = 0.0f;
	V3 sheenColorFactor{ 0.f, 0.f, 0.f };
	float sheenRoughnessFactor = 0.0f;
	float transmissionFactor = 0.0f;
	float ior = 1.5f;
	V3 emissiveFactor{ 0.f, 0.f, 0.f };
	float alphaCutoff = 0.5f;
	bool doubleSided = false;
	std::string alphaMode = "OPAQUE";

	ImportedTextureRef baseColorTexture{};
	ImportedTextureRef metallicRoughnessTexture{};
	ImportedTextureRef normalTexture{};
	ImportedTextureRef occlusionTexture{};
	ImportedTextureRef emissiveTexture{};
	ImportedTextureRef clearcoatTexture{};
	ImportedTextureRef clearcoatRoughnessTexture{};
	ImportedTextureRef sheenColorTexture{};
	ImportedTextureRef sheenRoughnessTexture{};
	ImportedTextureRef transmissionTexture{};
};

struct ImportedNode {
	std::string name{};
	int32_t parentIndex = -1;
	std::vector<int32_t> children{};
	int32_t meshIndex = -1;
	std::vector<int32_t> meshIndices{};
	int32_t sourceMeshGroupIndex = -1;
	int32_t skinIndex = -1;
	V3 translation{ 0.f, 0.f, 0.f };
	V4 rotationQuat{ 0.f, 0.f, 0.f, 1.f }; // (x, y, z, w)
	V3 scale{ 1.f, 1.f, 1.f };
	M4 localMatrix = matrix_identity_float4x4;
	bool hasExplicitMatrix = false;
};

struct ImportedSkeleton {
	std::string name{};
	int32_t rootNodeIndex = -1;
	std::vector<int32_t> jointNodeIndices{};
	std::vector<std::string> jointNames{};
	std::vector<int32_t> jointParents{};
	std::vector<M4> inverseBindMatrices{};
};

enum class AnimationInterpolation : uint8_t {
	Linear = 0u,
	Step = 1u,
	CubicSpline = 2u,
};

enum class AnimationTargetPath : uint8_t {
	Translation = 0u,
	Rotation = 1u,
	Scale = 2u,
	Weights = 3u,
};

struct ImportedAnimationChannel {
	int32_t targetNodeIndex = -1;
	std::string targetNodeName{};
	AnimationTargetPath path = AnimationTargetPath::Translation;
	AnimationInterpolation interpolation = AnimationInterpolation::Linear;
	uint32_t componentsPerKey = 3u;
	std::vector<float> times{};
	std::vector<float> values{};
};

struct ImportedAnimationClip {
	std::string name{};
	float durationSec = 0.0f;
	std::vector<ImportedAnimationChannel> channels{};
};

struct ImportedHairGroomCurves {
	std::string name{};
	std::string basis = "bspline";
	bool periodic = false;
	std::vector<V3> controlPoints{};
	std::vector<uint32_t> curveVertexCounts{};
	std::vector<float> widths{};
	std::vector<float> knots{};
	std::vector<V2> rootUvs{};
};

struct ImportedEmbeddedImage {
	std::string name{};
	std::string uri{};
	std::string mimeType{};
	ImageColorSpace colorSpace = ImageColorSpace::Unknown;
	std::vector<uint8_t> bytes{};
	std::string contentSha256Hex{};
	std::array<uint8_t, 32> contentSha256Bytes{};
};

struct ImportedDependencyDigest {
	std::string pathOrUri{};
	std::string role{};
	uint64_t byteSize = 0u;
	std::string sha256Hex{};
	std::array<uint8_t, 32> sha256Bytes{};
	bool embedded = false;
};

struct ImportedProvenance {
	ImportFormat format = ImportFormat::Unknown;
	std::string formatVersion{};
	std::string sourcePath{};
	std::string generator{};
	std::string sha256Hex{};
	std::array<uint8_t, 32> sha256Bytes{};
	uint64_t sourceByteSize = 0u;
	std::vector<ImportedDependencyDigest> dependencies{};
	std::string combinedDependencySha256Hex{};
	std::array<uint8_t, 32> combinedDependencySha256Bytes{};
};

struct ImportedCookerHandoff {
	engine::cooker::ParsedGltfScene cookerScene{};
	engine::cooker::CookSha256Digest combinedContentDigest{};
	std::string combinedContentSha256Hex{};
	std::vector<ImportedDependencyDigest> dependencyDigests{};
	std::vector<ImportedEmbeddedImage> embeddedImages{};
	std::vector<ImportedNode> nodeHierarchy{};
	std::vector<ImportedSkeleton> skeletons{};
	std::vector<ImportedAnimationClip> animations{};
	std::vector<ImportedHairGroomCurves> hairGrooms{};
	std::vector<ImportedMaterial> fullMaterials{};
	std::vector<ImportedMesh> fullMeshes{};
};

struct ImportedScene {
	ImportedProvenance provenance{};
	std::vector<ImportedMesh> meshes{};
	std::vector<ImportedMaterial> materials{};
	std::vector<ImportedNode> nodes{};
	std::vector<ImportedSkeleton> skeletons{};
	std::vector<ImportedAnimationClip> animations{};
	std::vector<ImportedHairGroomCurves> hairGrooms{};
	std::vector<ImportedEmbeddedImage> images{};

	[[nodiscard]] inline ImportedCookerHandoff
	toCookerHandoff( const std::filesystem::path& baseDir = {} ) const;
	[[nodiscard]] inline engine::bridge::BridgeScenePackage toBridgeScenePackage() const;
};

// ============================================================================
// Low-Level Binary, Crypto, Math, Base64, Zlib, LZ4 & USD Integer Compression
// ============================================================================

namespace detail {

[[nodiscard]] inline uint16_t readU16LE( const uint8_t* p ) noexcept {
	return static_cast<uint16_t>( uint16_t( p[0] ) | ( uint16_t( p[1] ) << 8u ) );
}

[[nodiscard]] inline int16_t readI16LE( const uint8_t* p ) noexcept {
	return static_cast<int16_t>( readU16LE( p ) );
}

[[nodiscard]] inline uint32_t readU32LE( const uint8_t* p ) noexcept {
	return uint32_t( p[0] ) | ( uint32_t( p[1] ) << 8u ) | ( uint32_t( p[2] ) << 16u ) |
		   ( uint32_t( p[3] ) << 24u );
}

[[nodiscard]] inline int32_t readI32LE( const uint8_t* p ) noexcept {
	return static_cast<int32_t>( readU32LE( p ) );
}

[[nodiscard]] inline uint32_t readU32BE( const uint8_t* p ) noexcept {
	return ( uint32_t( p[0] ) << 24u ) | ( uint32_t( p[1] ) << 16u ) | ( uint32_t( p[2] ) << 8u ) |
		   uint32_t( p[3] );
}

[[nodiscard]] inline uint64_t readU64LE( const uint8_t* p ) noexcept {
	return uint64_t( readU32LE( p ) ) | ( uint64_t( readU32LE( p + 4u ) ) << 32u );
}

[[nodiscard]] inline int64_t readI64LE( const uint8_t* p ) noexcept {
	return static_cast<int64_t>( readU64LE( p ) );
}

[[nodiscard]] inline float readF32LE( const uint8_t* p ) noexcept {
	const uint32_t bits = readU32LE( p );
	float out = 0.f;
	std::memcpy( &out, &bits, sizeof( out ) );
	return out;
}

[[nodiscard]] inline double readF64LE( const uint8_t* p ) noexcept {
	const uint64_t bits = readU64LE( p );
	double out = 0.0;
	std::memcpy( &out, &bits, sizeof( out ) );
	return out;
}

[[nodiscard]] inline float halfToFloat( uint16_t h ) noexcept {
	const uint32_t sign = static_cast<uint32_t>( h & 0x8000u ) << 16u;
	const uint32_t exp = ( h >> 10u ) & 0x1Fu;
	const uint32_t mant = h & 0x03FFu;
	uint32_t bits = 0u;
	if ( exp == 0u ) {
		if ( mant == 0u ) {
			bits = sign;
		} else {
			uint32_t m = mant;
			uint32_t e = 127u - 14u;
			while ( ( m & 0x0400u ) == 0u ) {
				m <<= 1u;
				--e;
			}
			m &= 0x03FFu;
			bits = sign | ( e << 23u ) | ( m << 13u );
		}
	} else if ( exp == 31u ) {
		bits = sign | 0x7F800000u | ( mant << 13u );
	} else {
		bits = sign | ( ( exp + ( 127u - 15u ) ) << 23u ) | ( mant << 13u );
	}
	float out = 0.f;
	std::memcpy( &out, &bits, sizeof( out ) );
	return out;
}

[[nodiscard]] inline constexpr uint32_t rotr32( uint32_t x, uint32_t n ) noexcept {
	return ( x >> n ) | ( x << ( 32u - n ) );
}

[[nodiscard]] inline std::array<uint8_t, 32> computeSha256Bytes( std::span<const uint8_t> data ) noexcept {
	static constexpr uint32_t kK[64] = {
		0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
		0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
		0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
		0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
		0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
		0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
		0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
		0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
	};
	uint32_t h[8] = {
		0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au, 0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u,
	};

	auto processBlock = [&]( const uint8_t* block ) noexcept {
		uint32_t w[64]{};
		for ( size_t i = 0u; i < 16u; ++i ) {
			w[i] = readU32BE( block + i * 4u );
		}
		for ( size_t i = 16u; i < 64u; ++i ) {
			const uint32_t s0 = rotr32( w[i - 15u], 7u ) ^ rotr32( w[i - 15u], 18u ) ^ ( w[i - 15u] >> 3u );
			const uint32_t s1 = rotr32( w[i - 2u], 17u ) ^ rotr32( w[i - 2u], 19u ) ^ ( w[i - 2u] >> 10u );
			w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
		}
		uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
		for ( size_t i = 0u; i < 64u; ++i ) {
			const uint32_t s1 = rotr32( e, 6u ) ^ rotr32( e, 11u ) ^ rotr32( e, 25u );
			const uint32_t ch = ( e & f ) ^ ( ( ~e ) & g );
			const uint32_t t1 = hh + s1 + ch + kK[i] + w[i];
			const uint32_t s0 = rotr32( a, 2u ) ^ rotr32( a, 13u ) ^ rotr32( a, 22u );
			const uint32_t maj = ( a & b ) ^ ( a & c ) ^ ( b & c );
			const uint32_t t2 = s0 + maj;
			hh = g;
			g = f;
			f = e;
			e = d + t1;
			d = c;
			c = b;
			b = a;
			a = t1 + t2;
		}
		h[0] += a;
		h[1] += b;
		h[2] += c;
		h[3] += d;
		h[4] += e;
		h[5] += f;
		h[6] += g;
		h[7] += hh;
	};

	const size_t fullBlocks = data.size() / 64u;
	for ( size_t i = 0u; i < fullBlocks; ++i ) {
		processBlock( data.data() + i * 64u );
	}
	uint8_t tail[128]{};
	const size_t rem = data.size() % 64u;
	if ( rem > 0u ) {
		std::memcpy( tail, data.data() + fullBlocks * 64u, rem );
	}
	tail[rem] = 0x80u;
	const size_t finalBlockBytes = ( rem < 56u ) ? 64u : 128u;
	const uint64_t bitLen = static_cast<uint64_t>( data.size() ) * 8ull;
	for ( size_t i = 0u; i < 8u; ++i ) {
		tail[finalBlockBytes - 8u + i] = static_cast<uint8_t>( ( bitLen >> ( ( 7u - i ) * 8u ) ) & 0xFFu );
	}
	processBlock( tail );
	if ( finalBlockBytes == 128u ) {
		processBlock( tail + 64u );
	}

	std::array<uint8_t, 32> digest{};
	for ( size_t i = 0u; i < 8u; ++i ) {
		for ( size_t b = 0u; b < 4u; ++b ) {
			digest[i * 4u + b] = static_cast<uint8_t>( ( h[i] >> ( ( 3u - b ) * 8u ) ) & 0xFFu );
		}
	}
	return digest;
}

[[nodiscard]] inline std::string sha256BytesToHex( const std::array<uint8_t, 32>& digest ) {
	static constexpr char kHex[] = "0123456789abcdef";
	std::string hex( 64u, '0' );
	for ( size_t i = 0u; i < 32u; ++i ) {
		hex[i * 2u] = kHex[( digest[i] >> 4u ) & 0xFu];
		hex[i * 2u + 1u] = kHex[digest[i] & 0xFu];
	}
	return hex;
}

[[nodiscard]] inline std::string computeSha256Hex( std::span<const uint8_t> data ) {
	return sha256BytesToHex( computeSha256Bytes( data ) );
}

[[nodiscard]] inline std::string toLowerAscii( std::string_view s ) {
	std::string out;
	out.reserve( s.size() );
	for ( unsigned char ch : s ) {
		out.push_back( static_cast<char>( std::tolower( ch ) ) );
	}
	return out;
}

[[nodiscard]] inline bool parseDoubleToken( std::string_view sv, double& out ) noexcept {
	if ( sv.empty() ) {
		return false;
	}
	std::array<char, 128> buf{};
	std::string heap;
	const char* cstr = nullptr;
	if ( sv.size() < buf.size() ) {
		std::memcpy( buf.data(), sv.data(), sv.size() );
		buf[sv.size()] = '\0';
		cstr = buf.data();
	} else {
		heap.assign( sv );
		cstr = heap.c_str();
	}
	char* endPtr = nullptr;
	const double val = std::strtod( cstr, &endPtr );
	if ( endPtr != cstr + sv.size() || !std::isfinite( val ) ) {
		return false;
	}
	out = val;
	return true;
}

[[nodiscard]] inline bool parseInt64Token( std::string_view sv, int64_t& out ) noexcept {
	if ( sv.empty() ) {
		return false;
	}
	int64_t v = 0;
	const auto [ptr, ec] = std::from_chars( sv.data(), sv.data() + sv.size(), v );
	if ( ec != std::errc{} || ptr != sv.data() + sv.size() ) {
		return false;
	}
	out = v;
	return true;
}

// Strict RFC 4648 Base64 decoder.
[[nodiscard]] inline bool decodeBase64( std::string_view b64, std::vector<uint8_t>& out,
										uint64_t maxBytes ) {
	static constexpr std::array<int8_t, 256> kTable = []() constexpr {
		std::array<int8_t, 256> t{};
		for ( auto& v : t ) {
			v = -1;
		}
		for ( int i = 'A'; i <= 'Z'; ++i ) {
			t[static_cast<size_t>( i )] = static_cast<int8_t>( i - 'A' );
		}
		for ( int i = 'a'; i <= 'z'; ++i ) {
			t[static_cast<size_t>( i )] = static_cast<int8_t>( i - 'a' + 26 );
		}
		for ( int i = '0'; i <= '9'; ++i ) {
			t[static_cast<size_t>( i )] = static_cast<int8_t>( i - '0' + 52 );
		}
		t[static_cast<size_t>( '+' )] = 62;
		t[static_cast<size_t>( '/' )] = 63;
		t[static_cast<size_t>( '-' )] = 62;
		t[static_cast<size_t>( '_' )] = 63;
		return t;
	}();

	out.clear();
	out.reserve( ( b64.size() / 4u ) * 3u + 3u );
	uint32_t accum = 0u;
	uint32_t bits = 0u;
	bool sawPad = false;
	for ( unsigned char ch : b64 ) {
		if ( ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' ) {
			continue;
		}
		if ( ch == '=' ) {
			sawPad = true;
			continue;
		}
		if ( sawPad ) {
			return false;
		}
		const int8_t val = kTable[ch];
		if ( val < 0 ) {
			return false;
		}
		accum = ( accum << 6u ) | static_cast<uint32_t>( val );
		bits += 6u;
		if ( bits >= 8u ) {
			bits -= 8u;
			if ( maxBytes > 0u && out.size() >= maxBytes ) {
				return false;
			}
			out.push_back( static_cast<uint8_t>( ( accum >> bits ) & 0xFFu ) );
		}
	}
	return bits < 6u;
}

// Bounds-checked zlib / raw-deflate inflation via <zlib.h>.
[[nodiscard]] inline bool inflateBuffer( std::span<const uint8_t> src, std::vector<uint8_t>& out,
										 bool rawDeflate, size_t expectedSize, uint64_t maxDecompressedBytes ) {
	if ( expectedSize > 0u && maxDecompressedBytes > 0u && expectedSize > maxDecompressedBytes ) {
		return false;
	}
	z_stream zs{};
	const int initRc = rawDeflate ? ::inflateInit2( &zs, -MAX_WBITS ) : ::inflateInit( &zs );
	if ( initRc != Z_OK ) {
		return false;
	}

	out.clear();
	if ( expectedSize > 0u ) {
		out.resize( expectedSize );
		zs.next_in = const_cast<Bytef*>( reinterpret_cast<const Bytef*>( src.data() ) );
		zs.avail_in = static_cast<uInt>( src.size() );
		zs.next_out = reinterpret_cast<Bytef*>( out.data() );
		zs.avail_out = static_cast<uInt>( out.size() );
		const int rc = ::inflate( &zs, Z_FINISH );
		const size_t totalOut = zs.total_out;
		::inflateEnd( &zs );
		return ( rc == Z_STREAM_END ) && ( totalOut == expectedSize );
	}

	zs.next_in = const_cast<Bytef*>( reinterpret_cast<const Bytef*>( src.data() ) );
	zs.avail_in = static_cast<uInt>( src.size() );
	std::array<uint8_t, 16384> chunk{};
	int rc = Z_OK;
	while ( rc != Z_STREAM_END ) {
		zs.next_out = reinterpret_cast<Bytef*>( chunk.data() );
		zs.avail_out = static_cast<uInt>( chunk.size() );
		rc = ::inflate( &zs, Z_NO_FLUSH );
		if ( rc != Z_OK && rc != Z_STREAM_END ) {
			::inflateEnd( &zs );
			return false;
		}
		const size_t produced = chunk.size() - static_cast<size_t>( zs.avail_out );
		if ( maxDecompressedBytes > 0u && out.size() + produced > maxDecompressedBytes ) {
			::inflateEnd( &zs );
			return false;
		}
		out.insert( out.end(), chunk.data(), chunk.data() + produced );
		if ( produced == 0u && zs.avail_in == 0u && rc != Z_STREAM_END ) {
			::inflateEnd( &zs );
			return false;
		}
	}
	::inflateEnd( &zs );
	return true;
}

// Pure C++20 bounds-checked raw LZ4 block decompressor (RFC/LZ4 block spec).
[[nodiscard]] inline bool decompressLz4Block( std::span<const uint8_t> src, std::span<uint8_t> dst,
											  size_t& outWritten ) noexcept {
	size_t sp = 0u;
	size_t dp = 0u;
	const size_t sEnd = src.size();
	const size_t dEnd = dst.size();

	while ( sp < sEnd ) {
		const uint8_t token = src[sp++];
		size_t litLen = static_cast<size_t>( token >> 4u );
		if ( litLen == 15u ) {
			uint8_t ext = 255u;
			while ( ext == 255u ) {
				if ( sp >= sEnd ) {
					return false;
				}
				ext = src[sp++];
				litLen += ext;
				if ( litLen > dEnd ) {
					return false;
				}
			}
		}
		if ( litLen > sEnd - sp || litLen > dEnd - dp ) {
			return false;
		}
		if ( litLen > 0u ) {
			std::memcpy( dst.data() + dp, src.data() + sp, litLen );
			sp += litLen;
			dp += litLen;
		}
		if ( sp == sEnd ) {
			break;
		}
		if ( sEnd - sp < 2u ) {
			return false;
		}
		const uint16_t offset = readU16LE( src.data() + sp );
		sp += 2u;
		if ( offset == 0u || offset > dp ) {
			return false;
		}
		size_t matchLen = static_cast<size_t>( token & 0x0Fu ) + 4u;
		if ( ( token & 0x0Fu ) == 15u ) {
			uint8_t ext = 255u;
			while ( ext == 255u ) {
				if ( sp >= sEnd ) {
					return false;
				}
				ext = src[sp++];
				matchLen += ext;
				if ( matchLen > dEnd ) {
					return false;
				}
			}
		}
		if ( matchLen > dEnd - dp ) {
			return false;
		}
		size_t matchSrc = dp - offset;
		for ( size_t k = 0u; k < matchLen; ++k ) {
			dst[dp++] = dst[matchSrc++];
		}
	}
	outWritten = dp;
	return true;
}

// Pixar OpenUSD TfFastCompression framing over raw LZ4 blocks:
//   - Byte 0 == 0: single LZ4 block in [1..src.size())
//   - Byte 0 in [1..127]: N chunks, each prefixed by int32 LE chunkCompressedSize
//   - Otherwise: raw LZ4 block fallback (note: valid LZ4 never starts with 0x00)
[[nodiscard]] inline bool decompressUsdFast( std::span<const uint8_t> src, std::vector<uint8_t>& out,
											 size_t uncompressedSize, uint64_t maxDecompressedBytes ) {
	if ( uncompressedSize == 0u ) {
		out.clear();
		return true;
	}
	if ( maxDecompressedBytes > 0u && uncompressedSize > maxDecompressedBytes ) {
		return false;
	}
	if ( src.empty() ) {
		return false;
	}
	out.assign( uncompressedSize, 0u );

	if ( src[0] == 0u ) {
		size_t written = 0u;
		return decompressLz4Block( src.subspan( 1u ), out, written ) && ( written == uncompressedSize );
	}

	// Attempt multi-chunk OpenUSD TfFastCompression format when byte 0 indicates chunk count [1..127]
	// and the chunk sizes sum cleanly to src.size() - 1.
	const uint8_t nChunks = src[0];
	if ( nChunks >= 1u && nChunks <= 127u ) {
		size_t probePos = 1u;
		bool validChunkFraming = true;
		for ( uint8_t c = 0u; c < nChunks; ++c ) {
			if ( src.size() - probePos < 4u ) {
				validChunkFraming = false;
				break;
			}
			const int32_t csz = readI32LE( src.data() + probePos );
			probePos += 4u;
			if ( csz < 0 || static_cast<size_t>( csz ) > src.size() - probePos ) {
				validChunkFraming = false;
				break;
			}
			probePos += static_cast<size_t>( csz );
		}
		if ( validChunkFraming && probePos == src.size() ) {
			size_t sPos = 1u;
			size_t dPos = 0u;
			for ( uint8_t c = 0u; c < nChunks; ++c ) {
				const size_t csz = static_cast<size_t>( readI32LE( src.data() + sPos ) );
				sPos += 4u;
				size_t written = 0u;
				if ( !decompressLz4Block( src.subspan( sPos, csz ),
										  std::span<uint8_t>( out.data() + dPos, uncompressedSize - dPos ),
										  written ) ) {
					return false;
				}
				sPos += csz;
				dPos += written;
			}
			return dPos == uncompressedSize;
		}
	}

	// Fallback: direct raw LZ4 block
	size_t written = 0u;
	return decompressLz4Block( src, out, written ) && ( written == uncompressedSize );
}

// Pixar OpenUSD Usd_IntegerCompression decoder (delta + 2-bit control codes over TfFastCompression).
// Stream layout at `cursor`:
//   uint64_t compSize (or uint32_t in older sections — caller passes compressed payload slice!)
// Decompressed integer stream layout (for N ints):
//   int32_t commonValue (LE)
//   uint8_t codes[(N + 3) / 4]  (2 bits per element, LSB-first:
//       00 = commonValue, 01 = int8 delta, 10 = int16 delta, 11 = int32 delta)
//   packed variable-width delta bytes
// Cumulative sum: out[0] = delta[0], out[i] = out[i-1] + delta[i].
template <class IntT>
[[nodiscard]] inline bool decodeUsdCompressedInts( std::span<const uint8_t> compressed, size_t count,
												   std::vector<IntT>& out, uint64_t maxDecompressedBytes ) {
	out.clear();
	if ( count == 0u ) {
		return true;
	}
	const size_t codeBytes = ( count + 3u ) / 4u;
	const size_t maxEncoded = 4u + codeBytes + count * sizeof( uint32_t );
	if ( maxDecompressedBytes > 0u && maxEncoded > maxDecompressedBytes ) {
		return false;
	}

	// Note: Usd_IntegerCompression compresses up to `maxEncoded` bytes via TfFastCompression;
	// the exact decompressed size is <= maxEncoded (depends on how many 0/1/2/4 byte deltas exist).
	std::vector<uint8_t> decoded( maxEncoded, 0u );
	size_t decodedLen = 0u;
	if ( compressed.empty() ) {
		return false;
	}
	if ( compressed[0] == 0u ) {
		if ( !decompressLz4Block( compressed.subspan( 1u ), decoded, decodedLen ) ) {
			return false;
		}
	} else {
		if ( !decompressLz4Block( compressed, decoded, decodedLen ) ) {
			return false;
		}
	}
	if ( decodedLen < 4u + codeBytes ) {
		return false;
	}

	const int32_t commonVal = readI32LE( decoded.data() );
	const uint8_t* codes = decoded.data() + 4u;
	size_t valPos = 4u + codeBytes;

	out.resize( count );
	int64_t prev = 0;
	for ( size_t i = 0u; i < count; ++i ) {
		const uint8_t code = static_cast<uint8_t>( ( codes[i >> 2u] >> ( ( i & 3u ) * 2u ) ) & 3u );
		int32_t delta = 0;
		switch ( code ) {
			case 0u:
				delta = commonVal;
				break;
			case 1u:
				if ( valPos + 1u > decodedLen ) {
					return false;
				}
				delta = static_cast<int8_t>( decoded[valPos++] );
				break;
			case 2u:
				if ( valPos + 2u > decodedLen ) {
					return false;
				}
				delta = readI16LE( decoded.data() + valPos );
				valPos += 2u;
				break;
			case 3u:
				if ( valPos + 4u > decodedLen ) {
					return false;
				}
				delta = readI32LE( decoded.data() + valPos );
				valPos += 4u;
				break;
		}
		prev += int64_t( delta );
		out[i] = static_cast<IntT>( prev );
	}
	return true;
}

// ============================================================================
// Geometry & Transform Math Helpers
// ============================================================================

[[nodiscard]] inline ImportedAabb computeMeshAabb( std::span<const V3> positions ) noexcept {
	ImportedAabb box{};
	if ( positions.empty() ) {
		return box;
	}
	V3 lo = positions[0];
	V3 hi = positions[0];
	for ( size_t i = 1u; i < positions.size(); ++i ) {
		lo = simd_min( lo, positions[i] );
		hi = simd_max( hi, positions[i] );
	}
	box.min = lo;
	box.max = hi;
	box.valid = true;
	return box;
}

inline void generateMissingSmoothNormals( ImportedMesh& mesh ) {
	if ( !mesh.normals.empty() || mesh.positions.empty() ) {
		return;
	}
	mesh.normals.assign( mesh.positions.size(), simd_make_float3( 0.f, 0.f, 0.f ) );
	for ( size_t i = 0u; i + 2u < mesh.indices.size(); i += 3u ) {
		const uint32_t i0 = mesh.indices[i + 0u];
		const uint32_t i1 = mesh.indices[i + 1u];
		const uint32_t i2 = mesh.indices[i + 2u];
		if ( i0 >= mesh.positions.size() || i1 >= mesh.positions.size() || i2 >= mesh.positions.size() ) {
			continue;
		}
		const V3 e1 = mesh.positions[i1] - mesh.positions[i0];
		const V3 e2 = mesh.positions[i2] - mesh.positions[i0];
		const V3 fn = simd_cross( e1, e2 );
		mesh.normals[i0] += fn;
		mesh.normals[i1] += fn;
		mesh.normals[i2] += fn;
	}
	for ( V3& n : mesh.normals ) {
		const float len = simd_length( n );
		n = ( len > 1e-8f ) ? ( n / len ) : simd_make_float3( 0.f, 0.f, 1.f );
	}
}

[[nodiscard]] inline V4 eulerXyzDegToQuat( float rxDeg, float ryDeg, float rzDeg ) noexcept {
	constexpr float kHalfDegToRad = 0.00872664625997164788f;
	const float hx = rxDeg * kHalfDegToRad;
	const float hy = ryDeg * kHalfDegToRad;
	const float hz = rzDeg * kHalfDegToRad;
	const float cx = std::cos( hx ), sx = std::sin( hx );
	const float cy = std::cos( hy ), sy = std::sin( hy );
	const float cz = std::cos( hz ), sz = std::sin( hz );
	return simd_make_float4( sx * cy * cz - cx * sy * sz, cx * sy * cz + sx * cy * sz,
							 cx * cy * sz - sx * sy * cz, cx * cy * cz + sx * sy * sz );
}

[[nodiscard]] inline M4 composeTrsMatrix( V3 t, V4 q, V3 s ) noexcept {
	const float len = simd_length( q );
	if ( len > 1e-8f ) {
		q /= len;
	} else {
		q = simd_make_float4( 0.f, 0.f, 0.f, 1.f );
	}
	const float x = q.x, y = q.y, z = q.z, w = q.w;
	const float xx = x * x, yy = y * y, zz = z * z;
	const float xy = x * y, xz = x * z, yz = y * z;
	const float wx = w * x, wy = w * y, wz = w * z;

	M4 m = matrix_identity_float4x4;
	m.columns[0] = simd_make_float4( ( 1.f - 2.f * ( yy + zz ) ) * s.x, ( 2.f * ( xy + wz ) ) * s.x,
									 ( 2.f * ( xz - wy ) ) * s.x, 0.f );
	m.columns[1] = simd_make_float4( ( 2.f * ( xy - wz ) ) * s.y, ( 1.f - 2.f * ( xx + zz ) ) * s.y,
									 ( 2.f * ( yz + wx ) ) * s.y, 0.f );
	m.columns[2] = simd_make_float4( ( 2.f * ( xz + wy ) ) * s.z, ( 2.f * ( yz - wx ) ) * s.z,
									 ( 1.f - 2.f * ( xx + yy ) ) * s.z, 0.f );
	m.columns[3] = simd_make_float4( t.x, t.y, t.z, 1.f );
	return m;
}

inline void decomposeMatrixToTrs( const M4& m, V3& t, V4& q, V3& s ) noexcept {
	t = simd_make_float3( m.columns[3].x, m.columns[3].y, m.columns[3].z );
	const V3 c0 = simd_make_float3( m.columns[0].x, m.columns[0].y, m.columns[0].z );
	const V3 c1 = simd_make_float3( m.columns[1].x, m.columns[1].y, m.columns[1].z );
	const V3 c2 = simd_make_float3( m.columns[2].x, m.columns[2].y, m.columns[2].z );
	float sx = simd_length( c0 );
	const float sy = simd_length( c1 );
	const float sz = simd_length( c2 );
	if ( simd_dot( simd_cross( c0, c1 ), c2 ) < 0.f ) {
		sx = -sx;
	}
	s = simd_make_float3( sx, sy, sz );
	const V3 r0 = ( std::fabs( sx ) > 1e-8f ) ? ( c0 / sx ) : simd_make_float3( 1.f, 0.f, 0.f );
	const V3 r1 = ( std::fabs( sy ) > 1e-8f ) ? ( c1 / sy ) : simd_make_float3( 0.f, 1.f, 0.f );
	const V3 r2 = ( std::fabs( sz ) > 1e-8f ) ? ( c2 / sz ) : simd_make_float3( 0.f, 0.f, 1.f );

	const float trace = r0.x + r1.y + r2.z;
	if ( trace > 0.f ) {
		const float root = std::sqrt( trace + 1.f ) * 2.f;
		q = simd_make_float4( ( r1.z - r2.y ) / root, ( r2.x - r0.z ) / root, ( r0.y - r1.x ) / root,
							  0.25f * root );
	} else if ( r0.x > r1.y && r0.x > r2.z ) {
		const float root = std::sqrt( std::max( 1e-8f, 1.f + r0.x - r1.y - r2.z ) ) * 2.f;
		q = simd_make_float4( 0.25f * root, ( r0.y + r1.x ) / root, ( r2.x + r0.z ) / root,
							  ( r1.z - r2.y ) / root );
	} else if ( r1.y > r2.z ) {
		const float root = std::sqrt( std::max( 1e-8f, 1.f + r1.y - r0.x - r2.z ) ) * 2.f;
		q = simd_make_float4( ( r0.y + r1.x ) / root, 0.25f * root, ( r1.z + r2.y ) / root,
							  ( r2.x - r0.z ) / root );
	} else {
		const float root = std::sqrt( std::max( 1e-8f, 1.f + r2.z - r0.x - r1.y ) ) * 2.f;
		q = simd_make_float4( ( r2.x + r0.z ) / root, ( r1.z + r2.y ) / root, 0.25f * root,
							  ( r0.y - r1.x ) / root );
	}
	const float ql = simd_length( q );
	if ( ql > 1e-8f ) {
		q /= ql;
	}
}

[[nodiscard]] inline ImportResult<engine::fx::Unit>
enforceMeshLimits( const ImportedMesh& mesh, const StandardAssetImportersConfig& cfg, ImportFormat fmt ) {
	if ( cfg.maxVerticesPerMesh > 0u && mesh.positions.size() > cfg.maxVerticesPerMesh ) {
		return importErr<engine::fx::Unit>( ImportErrorCode::LimitExceeded, fmt, 0u, mesh.name,
											"mesh vertex count exceeds max_vertices_per_mesh" );
	}
	if ( cfg.maxIndicesPerMesh > 0u && mesh.indices.size() > cfg.maxIndicesPerMesh ) {
		return importErr<engine::fx::Unit>( ImportErrorCode::LimitExceeded, fmt, 0u, mesh.name,
											"mesh index count exceeds max_indices_per_mesh" );
	}
	return importOk<engine::fx::Unit>( engine::fx::Unit{} );
}

inline void recomputeProvenanceDigests( ImportedScene& scene, const StandardAssetImportersConfig& cfg ) {
	if ( !cfg.computeSha256Provenance ) {
		return;
	}
	for ( auto& img : scene.images ) {
		if ( !img.bytes.empty() && img.contentSha256Hex.empty() ) {
			img.contentSha256Bytes = computeSha256Bytes( img.bytes );
			img.contentSha256Hex = sha256BytesToHex( img.contentSha256Bytes );
		}
	}
	std::vector<uint8_t> transcript;
	transcript.reserve( 128u + scene.provenance.dependencies.size() * 96u + scene.images.size() * 64u );
	auto appendStrField = [&]( std::string_view sv ) {
		const uint32_t len = static_cast<uint32_t>( sv.size() );
		for ( uint32_t b = 0u; b < 4u; ++b ) {
			transcript.push_back( static_cast<uint8_t>( ( len >> ( b * 8u ) ) & 0xFFu ) );
		}
		transcript.insert( transcript.end(), sv.begin(), sv.end() );
	};
	auto appendU64Field = [&]( uint64_t v ) {
		for ( uint32_t b = 0u; b < 8u; ++b ) {
			transcript.push_back( static_cast<uint8_t>( ( v >> ( b * 8u ) ) & 0xFFu ) );
		}
	};

	transcript.insert( transcript.end(), scene.provenance.sha256Bytes.begin(),
					   scene.provenance.sha256Bytes.end() );
	appendU64Field( scene.provenance.sourceByteSize );
	appendU64Field( static_cast<uint64_t>( scene.provenance.format ) );

	std::vector<size_t> depOrder( scene.provenance.dependencies.size() );
	for ( size_t i = 0u; i < depOrder.size(); ++i ) {
		depOrder[i] = i;
	}
	std::sort( depOrder.begin(), depOrder.end(), [&]( size_t a, size_t b ) {
		const auto& da = scene.provenance.dependencies[a];
		const auto& db = scene.provenance.dependencies[b];
		if ( da.role != db.role ) {
			return da.role < db.role;
		}
		return da.pathOrUri < db.pathOrUri;
	} );
	for ( size_t idx : depOrder ) {
		const auto& dep = scene.provenance.dependencies[idx];
		appendStrField( dep.role );
		appendStrField( dep.pathOrUri );
		appendU64Field( dep.byteSize );
		transcript.push_back( dep.embedded ? 1u : 0u );
		transcript.insert( transcript.end(), dep.sha256Bytes.begin(), dep.sha256Bytes.end() );
	}
	for ( const auto& img : scene.images ) {
		appendStrField( img.name );
		appendStrField( img.uri );
		appendStrField( img.mimeType );
		transcript.push_back( static_cast<uint8_t>( img.colorSpace ) );
		appendU64Field( static_cast<uint64_t>( img.bytes.size() ) );
		transcript.insert( transcript.end(), img.contentSha256Bytes.begin(), img.contentSha256Bytes.end() );
	}
	scene.provenance.combinedDependencySha256Bytes = computeSha256Bytes( transcript );
	scene.provenance.combinedDependencySha256Hex =
		sha256BytesToHex( scene.provenance.combinedDependencySha256Bytes );
}

[[nodiscard]] inline ImportResult<engine::fx::Unit>
finalizeImportedScene( ImportedScene& scene, const StandardAssetImportersConfig& cfg, ImportFormat fmt ) {
	if ( cfg.maxMeshes > 0u && scene.meshes.size() > cfg.maxMeshes ) {
		return importErr<engine::fx::Unit>( ImportErrorCode::LimitExceeded, fmt, 0u, "meshes",
											"scene mesh count exceeds max_meshes" );
	}
	if ( cfg.maxMaterials > 0u && scene.materials.size() > cfg.maxMaterials ) {
		return importErr<engine::fx::Unit>( ImportErrorCode::LimitExceeded, fmt, 0u, "materials",
											"scene material count exceeds max_materials" );
	}
	if ( cfg.maxNodes > 0u && scene.nodes.size() > cfg.maxNodes ) {
		return importErr<engine::fx::Unit>( ImportErrorCode::LimitExceeded, fmt, 0u, "nodes",
											"scene node count exceeds max_nodes" );
	}
	if ( cfg.maxCurves > 0u ) {
		size_t totalCurves = 0u;
		for ( const auto& g : scene.hairGrooms ) {
			totalCurves += g.curveVertexCounts.size();
		}
		if ( totalCurves > cfg.maxCurves ) {
			return importErr<engine::fx::Unit>( ImportErrorCode::LimitExceeded, fmt, 0u, "curves",
												"scene hair curve count exceeds max_curves" );
		}
	}
	for ( auto& mesh : scene.meshes ) {
		if ( auto lim = enforceMeshLimits( mesh, cfg, fmt ); !lim ) {
			return lim;
		}
		if ( cfg.generateMissingNormals && mesh.normals.empty() && !mesh.positions.empty() ) {
			generateMissingSmoothNormals( mesh );
		}
		if ( cfg.normalizeSkinWeights ) {
			for ( auto& sw : mesh.skinWeights ) {
				sw.normalize();
			}
		}
		if ( !mesh.bounds.valid && !mesh.positions.empty() ) {
			mesh.bounds = computeMeshAabb( mesh.positions );
		}
		if ( mesh.primitiveRanges.empty() && !mesh.positions.empty() ) {
			mesh.primitiveRanges.push_back( ImportedPrimitiveRange{
				0u, static_cast<uint32_t>( mesh.indices.size() ), 0u,
				static_cast<uint32_t>( mesh.positions.size() ), mesh.materialIndex, 4u, mesh.name } );
		}
	}
	for ( auto& nd : scene.nodes ) {
		if ( nd.meshIndices.empty() && nd.meshIndex >= 0 ) {
			nd.meshIndices.push_back( nd.meshIndex );
		} else if ( !nd.meshIndices.empty() && nd.meshIndex < 0 ) {
			nd.meshIndex = nd.meshIndices.front();
		}
	}
	recomputeProvenanceDigests( scene, cfg );
	return importOk<engine::fx::Unit>( engine::fx::Unit{} );
}

} // namespace detail

// ============================================================================
// Lossless Cooker & DCC Bridge Handoff Conversions
// ============================================================================

inline ImportedCookerHandoff
ImportedScene::toCookerHandoff( const std::filesystem::path& baseDir ) const {
	ImportedCookerHandoff out{};
	out.combinedContentDigest.bytes = provenance.combinedDependencySha256Bytes;
	out.combinedContentSha256Hex = provenance.combinedDependencySha256Hex.empty()
									   ? provenance.sha256Hex
									   : provenance.combinedDependencySha256Hex;
	out.dependencyDigests = provenance.dependencies;
	out.embeddedImages = images;
	out.nodeHierarchy = nodes;
	out.skeletons = skeletons;
	out.animations = animations;
	out.hairGrooms = hairGrooms;
	out.fullMaterials = materials;
	out.fullMeshes = meshes;

	auto buildRawMesh = []( const ImportedMesh& mesh, const std::string& subName, uint32_t firstIdx,
							uint32_t idxCount, int32_t matIdx ) -> engine::cooker::RawMeshInput {
		engine::cooker::RawMeshInput rm{};
		rm.name = subName;
		rm.positions.reserve( mesh.positions.size() );
		for ( const V3& p : mesh.positions ) {
			rm.positions.push_back( engine::cooker::Vec3f{ p.x, p.y, p.z } );
		}
		rm.normals.reserve( mesh.normals.size() );
		for ( const V3& n : mesh.normals ) {
			rm.normals.push_back( engine::cooker::Vec3f{ n.x, n.y, n.z } );
		}
		rm.uvs.reserve( mesh.uv0.size() );
		for ( const V2& u : mesh.uv0 ) {
			rm.uvs.push_back( engine::cooker::Vec2f{ u.x, u.y } );
		}
		rm.tangents.reserve( mesh.tangents.size() );
		for ( const V4& t : mesh.tangents ) {
			rm.tangents.push_back( engine::cooker::Vec4f{ t.x, t.y, t.z, t.w } );
		}
		const size_t beginIdx = std::min<size_t>( firstIdx, mesh.indices.size() );
		const size_t endIdx = std::min<size_t>( beginIdx + idxCount, mesh.indices.size() );
		rm.indices.assign( mesh.indices.begin() + static_cast<ptrdiff_t>( beginIdx ),
						   mesh.indices.begin() + static_cast<ptrdiff_t>( endIdx ) );
		if ( matIdx >= 0 ) {
			rm.materialIndex = static_cast<uint32_t>( matIdx );
		}
		return rm;
	};

	for ( const auto& mesh : meshes ) {
		if ( mesh.primitiveRanges.size() > 1u ) {
			for ( size_t ri = 0u; ri < mesh.primitiveRanges.size(); ++ri ) {
				const auto& r = mesh.primitiveRanges[ri];
				const std::string subName =
					r.name.empty() ? ( mesh.name + "_sub" + std::to_string( ri ) ) : r.name;
				out.cookerScene.meshes.push_back(
					buildRawMesh( mesh, subName, r.firstIndex, r.indexCount,
								  ( r.materialIndex >= 0 ) ? r.materialIndex : mesh.materialIndex ) );
			}
		} else {
			out.cookerScene.meshes.push_back( buildRawMesh( mesh, mesh.name, 0u,
															static_cast<uint32_t>( mesh.indices.size() ),
															mesh.materialIndex ) );
		}
	}

	auto resolveExternalTexPath = [&]( const ImportedTextureRef& ref ) -> std::optional<std::filesystem::path> {
		if ( ref.uri.empty() || ref.uri.rfind( "data:", 0u ) == 0u ) {
			return std::nullopt;
		}
		const std::filesystem::path p( ref.uri );
		if ( p.is_absolute() || baseDir.empty() ) {
			return p;
		}
		return baseDir / p;
	};

	out.cookerScene.materials.reserve( materials.size() );
	for ( const auto& mat : materials ) {
		engine::cooker::RawMaterialInput rm{};
		rm.name = mat.name;
		rm.baseColor = { mat.baseColorFactor.x, mat.baseColorFactor.y, mat.baseColorFactor.z,
						 mat.baseColorFactor.w };
		rm.roughness = mat.roughnessFactor;
		rm.metallic = mat.metallicFactor;
		uint32_t flags = 0u;
		if ( mat.doubleSided ) {
			flags |= ( 1u << 0u );
		}
		if ( mat.alphaMode == "MASK" ) {
			flags |= ( 1u << 1u );
		} else if ( mat.alphaMode == "BLEND" ) {
			flags |= ( 1u << 2u );
		}
		if ( mat.clearcoatFactor > 0.f ) {
			flags |= ( 1u << 3u );
		}
		if ( mat.sheenColorFactor.x > 0.f || mat.sheenColorFactor.y > 0.f || mat.sheenColorFactor.z > 0.f ||
			 mat.sheenRoughnessFactor > 0.f ) {
			flags |= ( 1u << 4u );
		}
		if ( mat.transmissionFactor > 0.f ) {
			flags |= ( 1u << 5u );
		}
		rm.flags = flags;
		rm.albedoPath = resolveExternalTexPath( mat.baseColorTexture );
		rm.normalPath = resolveExternalTexPath( mat.normalTexture );
		out.cookerScene.materials.push_back( std::move( rm ) );
	}

	for ( const auto& dep : provenance.dependencies ) {
		if ( !dep.embedded && !dep.pathOrUri.empty() ) {
			const std::filesystem::path p( dep.pathOrUri );
			out.cookerScene.externalDependencies.push_back(
				( p.is_absolute() || baseDir.empty() ) ? p : ( baseDir / p ) );
		}
	}
	return out;
}

inline engine::bridge::BridgeScenePackage ImportedScene::toBridgeScenePackage() const {
	engine::bridge::BridgeScenePackage pkg{};
	pkg.assetName = provenance.sourcePath.empty()
						? "imported_scene"
						: std::filesystem::path( provenance.sourcePath ).stem().string();
	pkg.sourceDcc = std::string( importFormatName( provenance.format ) );
	pkg.sourceFile = provenance.sourcePath;
	pkg.contentSha256 = provenance.combinedDependencySha256Hex.empty()
							? provenance.sha256Hex
							: provenance.combinedDependencySha256Hex;

	// Record provenance, dependencies, embedded images (with color space & SHA-256), node parents & anim digests.
	if ( !provenance.sha256Hex.empty() ) {
		pkg.channelHashes.emplace_back( "source_sha256", provenance.sha256Hex );
	}
	if ( !pkg.contentSha256.empty() ) {
		pkg.channelHashes.emplace_back( "combined_dependency_sha256", pkg.contentSha256 );
	}
	for ( size_t di = 0u; di < provenance.dependencies.size(); ++di ) {
		const auto& dep = provenance.dependencies[di];
		pkg.channelHashes.emplace_back( "dependency:" + std::to_string( di ) + ":" + dep.role + ":" +
											dep.pathOrUri,
										dep.sha256Hex );
	}
	for ( size_t ii = 0u; ii < images.size(); ++ii ) {
		const auto& img = images[ii];
		pkg.channelHashes.emplace_back(
			"image:" + std::to_string( ii ) + ":" + img.name + ":" +
				std::string( imageColorSpaceName( img.colorSpace ) ) + ":" + img.mimeType + ":" +
				std::to_string( img.bytes.size() ),
			img.contentSha256Hex );
	}

	// Preserve ALL PBR/Substrate material properties and ALL 10 texture slots via BridgeMaterialNode graph.
	auto addTextureNode = [&]( engine::bridge::BridgeShaderGraph& sg, std::string_view slotName,
							   const ImportedTextureRef& ref ) {
		if ( ref.imageIndex < 0 && ref.uri.empty() ) {
			return;
		}
		engine::bridge::BridgeMaterialNode tn{};
		tn.name = std::string( slotName ) + "_tex";
		tn.type = "ImageTexture";
		tn.stringParams.emplace_back( "slot", std::string( slotName ) );
		tn.stringParams.emplace_back( "uri", ref.uri );
		tn.stringParams.emplace_back( "image_index", std::to_string( ref.imageIndex ) );
		tn.stringParams.emplace_back( "tex_coord", std::to_string( ref.texCoord ) );
		tn.stringParams.emplace_back( "scale", std::to_string( ref.scale ) );
		ImageColorSpace cs = ref.expectedColorSpace;
		if ( ref.imageIndex >= 0 && static_cast<size_t>( ref.imageIndex ) < images.size() ) {
			const auto& img = images[static_cast<size_t>( ref.imageIndex )];
			if ( cs == ImageColorSpace::Unknown ) {
				cs = img.colorSpace;
			}
			tn.stringParams.emplace_back( "mime_type", img.mimeType );
			tn.stringParams.emplace_back( "byte_size", std::to_string( img.bytes.size() ) );
			tn.stringParams.emplace_back( "sha256", img.contentSha256Hex );
		}
		tn.stringParams.emplace_back( "color_space", std::string( imageColorSpaceName( cs ) ) );
		sg.links.push_back(
			engine::bridge::BridgeMaterialLink{ tn.name, "Color", "SurfaceBSDF", std::string( slotName ) } );
		sg.nodes.push_back( std::move( tn ) );
	};

	for ( const auto& mat : materials ) {
		engine::bridge::BridgeShaderGraph sg{};
		sg.name = mat.name;
		sg.baseColor = { mat.baseColorFactor.x, mat.baseColorFactor.y, mat.baseColorFactor.z,
						 mat.baseColorFactor.w };
		sg.roughness = mat.roughnessFactor;
		sg.metallic = mat.metallicFactor;
		sg.albedoTexture = mat.baseColorTexture.uri;
		sg.normalTexture = mat.normalTexture.uri;

		engine::bridge::BridgeMaterialNode bsdf{};
		bsdf.name = "SurfaceBSDF";
		bsdf.type = "StandardPbrSubstrate";
		bsdf.stringParams.emplace_back( "alpha_mode", mat.alphaMode );
		bsdf.stringParams.emplace_back( "alpha_cutoff", std::to_string( mat.alphaCutoff ) );
		bsdf.stringParams.emplace_back( "double_sided", mat.doubleSided ? "true" : "false" );
		bsdf.stringParams.emplace_back( "ior", std::to_string( mat.ior ) );
		bsdf.stringParams.emplace_back( "clearcoat_factor", std::to_string( mat.clearcoatFactor ) );
		bsdf.stringParams.emplace_back( "clearcoat_roughness", std::to_string( mat.clearcoatRoughnessFactor ) );
		bsdf.stringParams.emplace_back( "sheen_color",
										std::to_string( mat.sheenColorFactor.x ) + "," +
											std::to_string( mat.sheenColorFactor.y ) + "," +
											std::to_string( mat.sheenColorFactor.z ) );
		bsdf.stringParams.emplace_back( "sheen_roughness", std::to_string( mat.sheenRoughnessFactor ) );
		bsdf.stringParams.emplace_back( "transmission_factor", std::to_string( mat.transmissionFactor ) );
		bsdf.stringParams.emplace_back( "emissive_factor",
										std::to_string( mat.emissiveFactor.x ) + "," +
											std::to_string( mat.emissiveFactor.y ) + "," +
											std::to_string( mat.emissiveFactor.z ) );
		sg.nodes.push_back( std::move( bsdf ) );

		addTextureNode( sg, "baseColor", mat.baseColorTexture );
		addTextureNode( sg, "metallicRoughness", mat.metallicRoughnessTexture );
		addTextureNode( sg, "normal", mat.normalTexture );
		addTextureNode( sg, "occlusion", mat.occlusionTexture );
		addTextureNode( sg, "emissive", mat.emissiveTexture );
		addTextureNode( sg, "clearcoat", mat.clearcoatTexture );
		addTextureNode( sg, "clearcoatRoughness", mat.clearcoatRoughnessTexture );
		addTextureNode( sg, "sheenColor", mat.sheenColorTexture );
		addTextureNode( sg, "sheenRoughness", mat.sheenRoughnessTexture );
		addTextureNode( sg, "transmission", mat.transmissionTexture );
		pkg.materials.push_back( std::move( sg ) );
	}

	// Preserve ALL meshes & multi-material submesh primitive ranges.
	for ( size_t mi = 0u; mi < meshes.size(); ++mi ) {
		const auto& mesh = meshes[mi];
		if ( mesh.primitiveRanges.size() > 1u ) {
			for ( size_t ri = 0u; ri < mesh.primitiveRanges.size(); ++ri ) {
				const auto& r = mesh.primitiveRanges[ri];
				engine::bridge::BridgeMesh bm = mesh.toBridgeMesh();
				bm.name = r.name.empty() ? ( mesh.name + "_sub" + std::to_string( ri ) ) : r.name;
				bm.materialSlot = ( r.materialIndex >= 0 ) ? static_cast<uint32_t>( r.materialIndex )
														   : bm.materialSlot;
				const size_t bIdx = std::min<size_t>( r.firstIndex, mesh.indices.size() );
				const size_t eIdx = std::min<size_t>( bIdx + r.indexCount, mesh.indices.size() );
				bm.indices.assign( mesh.indices.begin() + static_cast<ptrdiff_t>( bIdx ),
								   mesh.indices.begin() + static_cast<ptrdiff_t>( eIdx ) );
				pkg.meshes.push_back( std::move( bm ) );
			}
		} else {
			pkg.meshes.push_back( mesh.toBridgeMesh() );
		}
	}

	// Preserve ALL skeletons (merging multi-skeleton forests with exact parent index offsets + IBM hashes).
	if ( !skeletons.empty() ) {
		pkg.hasSkeleton = true;
		pkg.skeleton.name = ( skeletons.size() == 1u )
								? skeletons.front().name
								: ( skeletons.front().name + "+merged_" + std::to_string( skeletons.size() ) );
		for ( size_t si = 0u; si < skeletons.size(); ++si ) {
			const auto& skel = skeletons[si];
			const int32_t baseJointOffset = static_cast<int32_t>( pkg.skeleton.joints.size() );
			for ( size_t i = 0u; i < skel.jointNames.size(); ++i ) {
				engine::bridge::BridgeJoint j{};
				j.name = skel.jointNames[i];
				const int32_t localParent = ( i < skel.jointParents.size() ) ? skel.jointParents[i] : -1;
				j.parent = ( localParent >= 0 ) ? ( baseJointOffset + localParent ) : -1;
				if ( i < skel.jointNodeIndices.size() ) {
					const int32_t ni = skel.jointNodeIndices[i];
					if ( ni >= 0 && static_cast<size_t>( ni ) < nodes.size() ) {
						const auto& nd = nodes[static_cast<size_t>( ni )];
						j.bindPos = engine::bridge::BridgeVec3{ nd.translation.x, nd.translation.y,
																nd.translation.z };
						j.bindRot = engine::bridge::BridgeQuat{ nd.rotationQuat.x, nd.rotationQuat.y,
																nd.rotationQuat.z, nd.rotationQuat.w };
						j.bindScale = engine::bridge::BridgeVec3{ nd.scale.x, nd.scale.y, nd.scale.z };
					}
				}
				pkg.skeleton.joints.push_back( std::move( j ) );
			}
			std::vector<uint8_t> ibmRaw;
			ibmRaw.resize( skel.inverseBindMatrices.size() * sizeof( M4 ) );
			if ( !ibmRaw.empty() ) {
				std::memcpy( ibmRaw.data(), skel.inverseBindMatrices.data(), ibmRaw.size() );
			}
			pkg.channelHashes.emplace_back(
				"skeleton:" + std::to_string( si ) + ":" + skel.name + ":" +
					std::to_string( skel.jointNames.size() ),
				detail::computeSha256Hex( ibmRaw ) );
		}
	}

	// Preserve ALL hair grooms (every strand from every groom set!).
	if ( !hairGrooms.empty() ) {
		uint32_t totalStrands = 0u;
		for ( size_t gi = 0u; gi < hairGrooms.size(); ++gi ) {
			const auto& groom = hairGrooms[gi];
			totalStrands += static_cast<uint32_t>( groom.curveVertexCounts.size() );
			size_t cursor = 0u;
			for ( uint32_t count : groom.curveVertexCounts ) {
				engine::bridge::BridgeGroomStrand strand{};
				strand.points.reserve( count );
				for ( uint32_t k = 0u; k < count && cursor < groom.controlPoints.size(); ++k, ++cursor ) {
					const V3& pt = groom.controlPoints[cursor];
					strand.points.push_back( engine::bridge::BridgeVec3{ pt.x, pt.y, pt.z } );
					if ( cursor < groom.widths.size() ) {
						strand.widths.push_back( groom.widths[cursor] );
					}
				}
				pkg.groom.strands.push_back( std::move( strand ) );
			}
			pkg.channelHashes.emplace_back(
				"groom:" + std::to_string( gi ) + ":" + groom.name,
				std::to_string( groom.curveVertexCounts.size() ) + "strands/" +
					std::to_string( groom.controlPoints.size() ) + "pts" );
		}
		pkg.groom.expectedStrandCount = totalStrands;
	}

	// Preserve ALL animations via deterministic digest & channel summary entries.
	for ( size_t ai = 0u; ai < animations.size(); ++ai ) {
		const auto& clip = animations[ai];
		std::vector<uint8_t> raw;
		for ( const auto& ch : clip.channels ) {
			const size_t tBytes = ch.times.size() * sizeof( float );
			const size_t vBytes = ch.values.size() * sizeof( float );
			const size_t off = raw.size();
			raw.resize( off + tBytes + vBytes + 8u );
			const int32_t tn = ch.targetNodeIndex;
			const uint32_t pathTag = static_cast<uint32_t>( ch.path );
			std::memcpy( raw.data() + off, &tn, 4u );
			std::memcpy( raw.data() + off + 4u, &pathTag, 4u );
			if ( tBytes > 0u ) {
				std::memcpy( raw.data() + off + 8u, ch.times.data(), tBytes );
			}
			if ( vBytes > 0u ) {
				std::memcpy( raw.data() + off + 8u + tBytes, ch.values.data(), vBytes );
			}
		}
		pkg.channelHashes.emplace_back(
			"animation:" + std::to_string( ai ) + ":" + clip.name + ":" +
				std::to_string( clip.channels.size() ) + ":" + std::to_string( clip.durationSec ),
			detail::computeSha256Hex( raw ) );
	}

	// Preserve full node parent hierarchy AND every primitive attached to multi-primitive nodes.
	for ( size_t ni = 0u; ni < nodes.size(); ++ni ) {
		const auto& nd = nodes[ni];
		pkg.channelHashes.emplace_back( "node_parent:" + std::to_string( ni ) + ":" + nd.name,
										std::to_string( nd.parentIndex ) );
		if ( !nd.meshIndices.empty() ) {
			for ( size_t pi = 0u; pi < nd.meshIndices.size(); ++pi ) {
				const int32_t mi = nd.meshIndices[pi];
				engine::bridge::BridgeSceneObject obj{};
				obj.name = ( nd.meshIndices.size() > 1u && pi > 0u )
							   ? ( nd.name + "#prim" + std::to_string( pi ) )
							   : nd.name;
				obj.kind = "MESH";
				obj.location = engine::bridge::BridgeVec3{ nd.translation.x, nd.translation.y, nd.translation.z };
				obj.rotation = engine::bridge::BridgeQuat{ nd.rotationQuat.x, nd.rotationQuat.y, nd.rotationQuat.z,
														   nd.rotationQuat.w };
				obj.scale = engine::bridge::BridgeVec3{ nd.scale.x, nd.scale.y, nd.scale.z };
				if ( mi >= 0 && static_cast<size_t>( mi ) < meshes.size() ) {
					obj.dataName = meshes[static_cast<size_t>( mi )].name;
				}
				pkg.objects.push_back( std::move( obj ) );
			}
		} else {
			engine::bridge::BridgeSceneObject obj{};
			obj.name = nd.name;
			obj.kind = ( nd.meshIndex >= 0 ) ? "MESH" : "EMPTY";
			obj.location = engine::bridge::BridgeVec3{ nd.translation.x, nd.translation.y, nd.translation.z };
			obj.rotation = engine::bridge::BridgeQuat{ nd.rotationQuat.x, nd.rotationQuat.y, nd.rotationQuat.z,
													   nd.rotationQuat.w };
			obj.scale = engine::bridge::BridgeVec3{ nd.scale.x, nd.scale.y, nd.scale.z };
			if ( nd.meshIndex >= 0 && static_cast<size_t>( nd.meshIndex ) < meshes.size() ) {
				obj.dataName = meshes[static_cast<size_t>( nd.meshIndex )].name;
			}
			pkg.objects.push_back( std::move( obj ) );
		}
	}
	return pkg;
}

// ============================================================================
// Importer A: Complete glTF 2.0 (.gltf) & Binary .glb Importer
// ============================================================================

namespace detail::gltf {

using engine::core::ConfigArray;
using engine::core::ConfigObject;
using engine::core::ConfigValue;

[[nodiscard]] inline const ConfigObject* getObj( const ConfigObject& obj, std::string_view key ) noexcept {
	const ConfigValue* v = obj.find( key );
	return ( v && v->isObject() ) ? &v->asObject() : nullptr;
}

[[nodiscard]] inline const ConfigArray* getArr( const ConfigObject& obj, std::string_view key ) noexcept {
	const ConfigValue* v = obj.find( key );
	return ( v && v->isArray() ) ? &v->asArray() : nullptr;
}

[[nodiscard]] inline std::optional<int64_t> getInt( const ConfigObject& obj, std::string_view key ) noexcept {
	const ConfigValue* v = obj.find( key );
	if ( !v ) {
		return std::nullopt;
	}
	if ( v->isInt() ) {
		return v->asInt();
	}
	if ( v->isNumber() ) {
		const double d = v->asNumber();
		if ( std::isfinite( d ) && d == std::trunc( d ) ) {
			return static_cast<int64_t>( d );
		}
	}
	return std::nullopt;
}

[[nodiscard]] inline std::optional<double> getNum( const ConfigObject& obj, std::string_view key ) noexcept {
	const ConfigValue* v = obj.find( key );
	if ( !v || !v->isNumber() ) {
		return std::nullopt;
	}
	return v->asNumber();
}

[[nodiscard]] inline std::optional<bool> getBool( const ConfigObject& obj, std::string_view key ) noexcept {
	const ConfigValue* v = obj.find( key );
	if ( !v || !v->isBool() ) {
		return std::nullopt;
	}
	return v->asBool();
}

[[nodiscard]] inline std::string getStr( const ConfigObject& obj, std::string_view key,
										 std::string fallback = {} ) {
	const ConfigValue* v = obj.find( key );
	if ( !v || !v->isString() ) {
		return fallback;
	}
	return v->asString();
}

[[nodiscard]] inline float arrayFloat( const ConfigArray& arr, size_t idx, float fallback = 0.0f ) noexcept {
	if ( idx >= arr.size() || !arr[idx].isNumber() ) {
		return fallback;
	}
	return static_cast<float>( arr[idx].asNumber() );
}

[[nodiscard]] inline std::optional<int64_t> arrayInt( const ConfigArray& arr, size_t idx ) noexcept {
	if ( idx >= arr.size() ) {
		return std::nullopt;
	}
	if ( arr[idx].isInt() ) {
		return arr[idx].asInt();
	}
	if ( arr[idx].isNumber() ) {
		const double d = arr[idx].asNumber();
		if ( std::isfinite( d ) && d == std::trunc( d ) ) {
			return static_cast<int64_t>( d );
		}
	}
	return std::nullopt;
}

[[nodiscard]] inline uint32_t componentByteSize( int64_t compType ) noexcept {
	switch ( compType ) {
		case 5120: // BYTE
		case 5121: // UNSIGNED_BYTE
			return 1u;
		case 5122: // SHORT
		case 5123: // UNSIGNED_SHORT
			return 2u;
		case 5125: // UNSIGNED_INT
		case 5126: // FLOAT
			return 4u;
		default:
			return 0u;
	}
}

[[nodiscard]] inline uint32_t typeComponentCount( std::string_view typeStr ) noexcept {
	if ( typeStr == "SCALAR" ) {
		return 1u;
	}
	if ( typeStr == "VEC2" ) {
		return 2u;
	}
	if ( typeStr == "VEC3" ) {
		return 3u;
	}
	if ( typeStr == "VEC4" || typeStr == "MAT2" ) {
		return 4u;
	}
	if ( typeStr == "MAT3" ) {
		return 9u;
	}
	if ( typeStr == "MAT4" ) {
		return 16u;
	}
	return 0u;
}

[[nodiscard]] inline float decodeComponentFloat( const uint8_t* ptr, int64_t compType,
												 bool normalized ) noexcept {
	switch ( compType ) {
		case 5120: {
			const int8_t v = static_cast<int8_t>( ptr[0] );
			return normalized ? std::max( static_cast<float>( v ) / 127.0f, -1.0f ) : static_cast<float>( v );
		}
		case 5121: {
			const uint8_t v = ptr[0];
			return normalized ? ( static_cast<float>( v ) / 255.0f ) : static_cast<float>( v );
		}
		case 5122: {
			const int16_t v = readI16LE( ptr );
			return normalized ? std::max( static_cast<float>( v ) / 32767.0f, -1.0f )
							  : static_cast<float>( v );
		}
		case 5123: {
			const uint16_t v = readU16LE( ptr );
			return normalized ? ( static_cast<float>( v ) / 65535.0f ) : static_cast<float>( v );
		}
		case 5125:
			return static_cast<float>( readU32LE( ptr ) );
		case 5126:
			return readF32LE( ptr );
		default:
			return 0.0f;
	}
}

[[nodiscard]] inline uint32_t decodeComponentUint( const uint8_t* ptr, int64_t compType ) noexcept {
	switch ( compType ) {
		case 5120:
			return static_cast<uint32_t>( std::max<int8_t>( 0, static_cast<int8_t>( ptr[0] ) ) );
		case 5121:
			return static_cast<uint32_t>( ptr[0] );
		case 5122:
			return static_cast<uint32_t>( std::max<int16_t>( 0, readI16LE( ptr ) ) );
		case 5123:
			return static_cast<uint32_t>( readU16LE( ptr ) );
		case 5125:
			return readU32LE( ptr );
		case 5126:
			return static_cast<uint32_t>( std::max( 0.0f, readF32LE( ptr ) ) );
		default:
			return 0u;
	}
}

struct BufferViewInfo {
	size_t bufferIdx = 0u;
	size_t byteOffset = 0u;
	size_t byteLength = 0u;
	size_t byteStride = 0u;
};

struct DecodedAccessor {
	uint32_t count = 0u;
	uint32_t numComponents = 0u;
	int64_t componentType = 0;
	bool normalized = false;
	std::vector<float> floats{};
	std::vector<uint32_t> uints{};
};

inline void readElementComponents( const uint8_t* elemBase, std::string_view typeStr, int64_t compType,
								   uint32_t compSize, uint32_t numComps, bool normalized, float* dstF,
								   uint32_t* dstU ) noexcept {
	if ( ( typeStr == "MAT2" || typeStr == "MAT3" ) && compSize < 4u ) {
		const uint32_t dim = ( typeStr == "MAT2" ) ? 2u : 3u;
		const uint32_t colBytes = ( dim * compSize + 3u ) & ~3u;
		for ( uint32_t col = 0u; col < dim; ++col ) {
			for ( uint32_t row = 0u; row < dim; ++row ) {
				const uint8_t* p = elemBase + size_t( col ) * colBytes + size_t( row ) * compSize;
				const uint32_t idx = col * dim + row;
				if ( dstF ) {
					dstF[idx] = decodeComponentFloat( p, compType, normalized );
				}
				if ( dstU ) {
					dstU[idx] = decodeComponentUint( p, compType );
				}
			}
		}
		return;
	}
	for ( uint32_t c = 0u; c < numComps; ++c ) {
		const uint8_t* p = elemBase + size_t( c ) * compSize;
		if ( dstF ) {
			dstF[c] = decodeComponentFloat( p, compType, normalized );
		}
		if ( dstU ) {
			dstU[c] = decodeComponentUint( p, compType );
		}
	}
}

[[nodiscard]] inline size_t packedElementByteSize( std::string_view typeStr, uint32_t compSize,
												   uint32_t numComps ) noexcept {
	if ( ( typeStr == "MAT2" || typeStr == "MAT3" ) && compSize < 4u ) {
		const uint32_t dim = ( typeStr == "MAT2" ) ? 2u : 3u;
		const uint32_t colBytes = ( dim * compSize + 3u ) & ~3u;
		return size_t( dim ) * colBytes;
	}
	return size_t( numComps ) * compSize;
}

[[nodiscard]] inline ImportResult<DecodedAccessor>
decodeAccessor( const ConfigArray& accessors, size_t accessorIdx,
				const std::vector<BufferViewInfo>& bufferViews,
				const std::vector<std::vector<uint8_t>>& buffers, bool wantUints, ImportFormat fmt ) {
	if ( accessorIdx >= accessors.size() || !accessors[accessorIdx].isObject() ) {
		return importErr<DecodedAccessor>( ImportErrorCode::InvalidReference, fmt, 0u, "accessor",
										   "accessor index out of bounds" );
	}
	const ConfigObject& acc = accessors[accessorIdx].asObject();
	const auto compOpt = getInt( acc, "componentType" );
	const auto countOpt = getInt( acc, "count" );
	const std::string typeStr = getStr( acc, "type" );
	if ( !compOpt || !countOpt || *countOpt < 0 ) {
		return importErr<DecodedAccessor>( ImportErrorCode::CorruptData, fmt, 0u, "accessor",
										   "accessor missing componentType or valid count" );
	}
	const uint32_t compSize = componentByteSize( *compOpt );
	const uint32_t numComps = typeComponentCount( typeStr );
	if ( compSize == 0u || numComps == 0u ) {
		return importErr<DecodedAccessor>( ImportErrorCode::CorruptData, fmt, 0u, "accessor",
										   "unsupported accessor componentType or type" );
	}

	DecodedAccessor out{};
	out.count = static_cast<uint32_t>( *countOpt );
	out.numComponents = numComps;
	out.componentType = *compOpt;
	out.normalized = getBool( acc, "normalized" ).value_or( false );
	const size_t totalScalars = size_t( out.count ) * size_t( numComps );
	if ( wantUints ) {
		out.uints.assign( totalScalars, 0u );
	} else {
		out.floats.assign( totalScalars, 0.0f );
	}

	const size_t elemBytes = packedElementByteSize( typeStr, compSize, numComps );

	if ( const auto bvOpt = getInt( acc, "bufferView" ) ) {
		if ( *bvOpt < 0 || static_cast<size_t>( *bvOpt ) >= bufferViews.size() ) {
			return importErr<DecodedAccessor>( ImportErrorCode::InvalidReference, fmt, 0u, "accessor",
											   "accessor bufferView out of range" );
		}
		const BufferViewInfo& bv = bufferViews[static_cast<size_t>( *bvOpt )];
		const auto& buf = buffers[bv.bufferIdx];
		const int64_t accOff = getInt( acc, "byteOffset" ).value_or( 0 );
		if ( accOff < 0 ) {
			return importErr<DecodedAccessor>( ImportErrorCode::CorruptData, fmt, 0u, "accessor",
											   "negative accessor byteOffset" );
		}
		const size_t stride = ( bv.byteStride > 0u ) ? bv.byteStride : elemBytes;
		if ( stride < elemBytes ) {
			return importErr<DecodedAccessor>( ImportErrorCode::CorruptData, fmt, 0u, "accessor",
											   "bufferView byteStride smaller than element size" );
		}
		if ( out.count > 0u ) {
			const size_t start = bv.byteOffset + static_cast<size_t>( accOff );
			const size_t lastSpan = size_t( out.count - 1u ) * stride + elemBytes;
			if ( static_cast<size_t>( accOff ) > bv.byteLength ||
				 lastSpan > bv.byteLength - static_cast<size_t>( accOff ) || start > buf.size() ||
				 lastSpan > buf.size() - start ) {
				return importErr<DecodedAccessor>( ImportErrorCode::TruncatedData, fmt, start, "accessor",
												   "accessor extends beyond bufferView/buffer" );
			}
			for ( uint32_t i = 0u; i < out.count; ++i ) {
				const uint8_t* ep = buf.data() + start + size_t( i ) * stride;
				readElementComponents( ep, typeStr, *compOpt, compSize, numComps, out.normalized,
									   wantUints ? nullptr : ( out.floats.data() + size_t( i ) * numComps ),
									   wantUints ? ( out.uints.data() + size_t( i ) * numComps ) : nullptr );
			}
		}
	}

	// Sparse accessor overlay (glTF 2.0 section 3.6.2.3).
	if ( const ConfigObject* sparse = getObj( acc, "sparse" ) ) {
		const auto sCountOpt = getInt( *sparse, "count" );
		const ConfigObject* sIdx = getObj( *sparse, "indices" );
		const ConfigObject* sVal = getObj( *sparse, "values" );
		if ( !sCountOpt || *sCountOpt < 0 || !sIdx || !sVal ) {
			return importErr<DecodedAccessor>( ImportErrorCode::CorruptData, fmt, 0u, "accessor.sparse",
											   "malformed sparse accessor descriptor" );
		}
		const uint32_t sCount = static_cast<uint32_t>( *sCountOpt );
		const auto idxBvOpt = getInt( *sIdx, "bufferView" );
		const auto idxCompOpt = getInt( *sIdx, "componentType" );
		const int64_t idxOff = getInt( *sIdx, "byteOffset" ).value_or( 0 );
		const auto valBvOpt = getInt( *sVal, "bufferView" );
		const int64_t valOff = getInt( *sVal, "byteOffset" ).value_or( 0 );
		if ( !idxBvOpt || !idxCompOpt || !valBvOpt || idxOff < 0 || valOff < 0 ||
			 *idxBvOpt < 0 || static_cast<size_t>( *idxBvOpt ) >= bufferViews.size() ||
			 *valBvOpt < 0 || static_cast<size_t>( *valBvOpt ) >= bufferViews.size() ) {
			return importErr<DecodedAccessor>( ImportErrorCode::InvalidReference, fmt, 0u, "accessor.sparse",
											   "invalid sparse bufferView reference" );
		}
		if ( *idxCompOpt != 5121 && *idxCompOpt != 5123 && *idxCompOpt != 5125 ) {
			return importErr<DecodedAccessor>( ImportErrorCode::CorruptData, fmt, 0u, "accessor.sparse",
											   "sparse indices componentType must be UNSIGNED_BYTE/SHORT/INT" );
		}
		const uint32_t idxCompSize = componentByteSize( *idxCompOpt );
		const BufferViewInfo& idxBv = bufferViews[static_cast<size_t>( *idxBvOpt )];
		const BufferViewInfo& valBv = bufferViews[static_cast<size_t>( *valBvOpt )];
		const auto& idxBuf = buffers[idxBv.bufferIdx];
		const auto& valBuf = buffers[valBv.bufferIdx];
		const size_t idxStart = idxBv.byteOffset + static_cast<size_t>( idxOff );
		const size_t valStart = valBv.byteOffset + static_cast<size_t>( valOff );
		const size_t idxBytes = size_t( sCount ) * idxCompSize;
		const size_t valBytes = size_t( sCount ) * elemBytes;
		if ( idxStart > idxBuf.size() || idxBytes > idxBuf.size() - idxStart ||
			 valStart > valBuf.size() || valBytes > valBuf.size() - valStart ) {
			return importErr<DecodedAccessor>( ImportErrorCode::TruncatedData, fmt, idxStart,
											   "accessor.sparse", "sparse accessor payload out of bounds" );
		}
		for ( uint32_t k = 0u; k < sCount; ++k ) {
			const uint32_t dstIdx = decodeComponentUint( idxBuf.data() + idxStart + size_t( k ) * idxCompSize,
														 *idxCompOpt );
			if ( dstIdx >= out.count ) {
				return importErr<DecodedAccessor>( ImportErrorCode::InvalidReference, fmt, idxStart,
												   "accessor.sparse", "sparse index exceeds accessor count" );
			}
			const uint8_t* vp = valBuf.data() + valStart + size_t( k ) * elemBytes;
			readElementComponents( vp, typeStr, *compOpt, compSize, numComps, out.normalized,
								   wantUints ? nullptr : ( out.floats.data() + size_t( dstIdx ) * numComps ),
								   wantUints ? ( out.uints.data() + size_t( dstIdx ) * numComps ) : nullptr );
		}
	}

	return importOk<DecodedAccessor>( std::move( out ) );
}

[[nodiscard]] inline ImportResult<std::vector<uint8_t>>
resolveUriBytes( std::string_view uri, const std::filesystem::path& baseDir,
				 const StandardAssetImportersConfig& cfg, ImportFormat fmt, std::string* outMime = nullptr ) {
	if ( uri.rfind( "data:", 0u ) == 0u ) {
		const size_t comma = uri.find( ',' );
		if ( comma == std::string_view::npos ) {
			return importErr<std::vector<uint8_t>>( ImportErrorCode::CorruptData, fmt, 0u, "data_uri",
													"data URI missing comma separator" );
		}
		const std::string_view meta = uri.substr( 5u, comma - 5u );
		const bool isBase64 = meta.find( ";base64" ) != std::string_view::npos;
		if ( outMime ) {
			const size_t semi = meta.find( ';' );
			*outMime = std::string( ( semi == std::string_view::npos ) ? meta : meta.substr( 0u, semi ) );
		}
		const std::string_view payload = uri.substr( comma + 1u );
		std::vector<uint8_t> decoded;
		if ( isBase64 ) {
			if ( !decodeBase64( payload, decoded, cfg.maxDecompressedBytes ) ) {
				return importErr<std::vector<uint8_t>>( ImportErrorCode::CorruptData, fmt, 0u, "data_uri",
														"invalid base64 payload in data URI" );
			}
		} else {
			decoded.assign( payload.begin(), payload.end() );
		}
		return importOk<std::vector<uint8_t>>( std::move( decoded ) );
	}

	if ( !cfg.allowExternalUris ) {
		return importErr<std::vector<uint8_t>>( ImportErrorCode::ExternalUriError, fmt, 0u, "uri",
												"external URIs disabled by config" );
	}
	if ( uri.find( ".." ) != std::string_view::npos || uri.empty() || uri[0] == '/' ) {
		return importErr<std::vector<uint8_t>>( ImportErrorCode::ExternalUriError, fmt, 0u, "uri",
												"unsafe external URI path" );
	}
	if ( baseDir.empty() ) {
		return importErr<std::vector<uint8_t>>( ImportErrorCode::ExternalUriError, fmt, 0u, "uri",
												"cannot resolve relative external URI without base directory" );
	}
	const std::filesystem::path full = baseDir / std::filesystem::path( uri );
	std::ifstream ifs( full, std::ios::binary );
	if ( !ifs ) {
		return importErr<std::vector<uint8_t>>( ImportErrorCode::ExternalUriError, fmt, 0u, full.string(),
												"failed to open external URI file" );
	}
	std::vector<uint8_t> bytes( ( std::istreambuf_iterator<char>( ifs ) ), std::istreambuf_iterator<char>() );
	if ( cfg.maxFileBytes > 0u && bytes.size() > cfg.maxFileBytes ) {
		return importErr<std::vector<uint8_t>>( ImportErrorCode::LimitExceeded, fmt, 0u, full.string(),
												"external URI exceeds max_file_bytes" );
	}
	return importOk<std::vector<uint8_t>>( std::move( bytes ) );
}

[[nodiscard]] inline ImportedTextureRef parseTexInfo( const ConfigObject* texInfoObj,
													  const ConfigArray* texturesArr,
													  std::vector<ImportedEmbeddedImage>& images,
													  ImageColorSpace expectedColorSpace ) {
	ImportedTextureRef ref{};
	ref.expectedColorSpace = expectedColorSpace;
	if ( !texInfoObj ) {
		return ref;
	}
	const auto texIdxOpt = getInt( *texInfoObj, "index" );
	ref.texCoord = static_cast<int32_t>( getInt( *texInfoObj, "texCoord" ).value_or( 0 ) );
	if ( const auto sc = getNum( *texInfoObj, "scale" ) ) {
		ref.scale = static_cast<float>( *sc );
	} else if ( const auto str = getNum( *texInfoObj, "strength" ) ) {
		ref.scale = static_cast<float>( *str );
	}
	if ( texIdxOpt && texturesArr && *texIdxOpt >= 0 &&
		 static_cast<size_t>( *texIdxOpt ) < texturesArr->size() ) {
		const ConfigValue& tv = ( *texturesArr )[static_cast<size_t>( *texIdxOpt )];
		if ( tv.isObject() ) {
			if ( const auto srcOpt = getInt( tv.asObject(), "source" ) ) {
				ref.imageIndex = static_cast<int32_t>( *srcOpt );
				if ( *srcOpt >= 0 && static_cast<size_t>( *srcOpt ) < images.size() ) {
					auto& img = images[static_cast<size_t>( *srcOpt )];
					ref.uri = img.uri;
					if ( img.colorSpace == ImageColorSpace::Unknown &&
						 expectedColorSpace != ImageColorSpace::Unknown ) {
						img.colorSpace = expectedColorSpace;
					}
				}
			}
		}
	}
	return ref;
}

[[nodiscard]] inline bool isSupportedGltfExtension( std::string_view ext ) noexcept {
	return ext == "KHR_materials_clearcoat" || ext == "KHR_materials_sheen" ||
		   ext == "KHR_materials_transmission" || ext == "KHR_materials_ior";
}

[[nodiscard]] inline ImportResult<ImportedScene>
parseGltfJsonDocument( std::string_view jsonText, std::span<const uint8_t> glbBinChunk,
					   const std::filesystem::path& baseDir, const StandardAssetImportersConfig& cfg,
					   ImportFormat fmt ) {
	auto docRes = engine::core::parseConfigJson( jsonText, "<gltf>" );
	if ( !docRes || !docRes.value().isObject() ) {
		return importErr<ImportedScene>(
			ImportErrorCode::CorruptData, fmt, 0u, "json",
			docRes ? "glTF root must be a JSON object" : docRes.error().format() );
	}
	const ConfigObject& root = docRes.value().asObject();

	if ( const ConfigArray* reqExts = getArr( root, "extensionsRequired" ) ) {
		for ( size_t ei = 0u; ei < reqExts->size(); ++ei ) {
			if ( ( *reqExts )[ei].isString() ) {
				const std::string& extName = ( *reqExts )[ei].asString();
				if ( !isSupportedGltfExtension( extName ) ) {
					return importErr<ImportedScene>( ImportErrorCode::UnsupportedFormat, fmt, 0u,
													 "extensionsRequired",
													 "unsupported required glTF extension: " + extName );
				}
			}
		}
	}

	ImportedScene scene{};
	scene.provenance.format = fmt;
	if ( const ConfigObject* assetObj = getObj( root, "asset" ) ) {
		scene.provenance.formatVersion = getStr( *assetObj, "version", "2.0" );
		scene.provenance.generator = getStr( *assetObj, "generator" );
	} else {
		return importErr<ImportedScene>( ImportErrorCode::CorruptData, fmt, 0u, "asset",
										 "glTF missing required 'asset' object" );
	}

	// 1. Resolve buffers.
	std::vector<std::vector<uint8_t>> buffers;
	if ( const ConfigArray* bufArr = getArr( root, "buffers" ) ) {
		buffers.reserve( bufArr->size() );
		for ( size_t i = 0u; i < bufArr->size(); ++i ) {
			if ( !( *bufArr )[i].isObject() ) {
				return importErr<ImportedScene>( ImportErrorCode::CorruptData, fmt, 0u, "buffers",
												 "buffer entry must be an object" );
			}
			const ConfigObject& bObj = ( *bufArr )[i].asObject();
			const auto byteLenOpt = getInt( bObj, "byteLength" );
			if ( !byteLenOpt || *byteLenOpt < 0 ) {
				return importErr<ImportedScene>( ImportErrorCode::CorruptData, fmt, 0u, "buffers",
												 "buffer missing valid byteLength" );
			}
			const size_t reqLen = static_cast<size_t>( *byteLenOpt );
			const std::string uri = getStr( bObj, "uri" );
			std::vector<uint8_t> data;
			if ( uri.empty() ) {
				if ( i == 0u && !glbBinChunk.empty() ) {
					if ( reqLen > glbBinChunk.size() ) {
						return importErr<ImportedScene>( ImportErrorCode::TruncatedData, fmt, 0u, "buffers[0]",
														 "GLB BIN chunk smaller than declared byteLength" );
					}
					data.assign( glbBinChunk.begin(), glbBinChunk.begin() + static_cast<ptrdiff_t>( reqLen ) );
				} else if ( reqLen > 0u ) {
					return importErr<ImportedScene>( ImportErrorCode::CorruptData, fmt, 0u, "buffers",
													 "non-empty buffer missing URI and GLB BIN chunk" );
				}
			} else {
				auto uriRes = resolveUriBytes( uri, baseDir, cfg, fmt );
				if ( !uriRes ) {
					return importErr<ImportedScene>( std::move( uriRes ).error() );
				}
				data = std::move( uriRes ).value();
				if ( data.size() < reqLen ) {
					return importErr<ImportedScene>( ImportErrorCode::TruncatedData, fmt, 0u, "buffers",
													 "decoded buffer URI shorter than byteLength" );
				}
				if ( cfg.computeSha256Provenance ) {
					const bool isDataUri = ( uri.rfind( "data:", 0u ) == 0u );
					ImportedDependencyDigest dep{};
					dep.pathOrUri = isDataUri ? ( "buffer_" + std::to_string( i ) + "#data_uri" ) : uri;
					dep.role = "buffer";
					dep.byteSize = static_cast<uint64_t>( data.size() );
					dep.sha256Bytes = computeSha256Bytes( data );
					dep.sha256Hex = sha256BytesToHex( dep.sha256Bytes );
					dep.embedded = isDataUri;
					scene.provenance.dependencies.push_back( std::move( dep ) );
				}
			}
			buffers.push_back( std::move( data ) );
		}
	}

	// 2. Parse bufferViews.
	std::vector<BufferViewInfo> bufferViews;
	if ( const ConfigArray* bvArr = getArr( root, "bufferViews" ) ) {
		bufferViews.reserve( bvArr->size() );
		for ( size_t i = 0u; i < bvArr->size(); ++i ) {
			if ( !( *bvArr )[i].isObject() ) {
				return importErr<ImportedScene>( ImportErrorCode::CorruptData, fmt, 0u, "bufferViews",
												 "bufferView entry must be an object" );
			}
			const ConfigObject& bvObj = ( *bvArr )[i].asObject();
			const auto bIdx = getInt( bvObj, "buffer" );
			const auto bLen = getInt( bvObj, "byteLength" );
			const int64_t bOff = getInt( bvObj, "byteOffset" ).value_or( 0 );
			const int64_t bStride = getInt( bvObj, "byteStride" ).value_or( 0 );
			if ( !bIdx || !bLen || *bIdx < 0 || static_cast<size_t>( *bIdx ) >= buffers.size() || *bLen < 0 ||
				 bOff < 0 || bStride < 0 ) {
				return importErr<ImportedScene>( ImportErrorCode::InvalidReference, fmt, 0u, "bufferViews",
												 "invalid bufferView range or buffer index" );
			}
			const size_t bufSz = buffers[static_cast<size_t>( *bIdx )].size();
			if ( static_cast<size_t>( bOff ) > bufSz ||
				 static_cast<size_t>( *bLen ) > bufSz - static_cast<size_t>( bOff ) ) {
				return importErr<ImportedScene>( ImportErrorCode::TruncatedData, fmt,
												 static_cast<size_t>( bOff ), "bufferViews",
												 "bufferView out of bounds of buffer" );
			}
			bufferViews.push_back( BufferViewInfo{ static_cast<size_t>( *bIdx ), static_cast<size_t>( bOff ),
												   static_cast<size_t>( *bLen ),
												   static_cast<size_t>( bStride ) } );
		}
	}

	// 3. Embedded & external images.
	if ( const ConfigArray* imgArr = getArr( root, "images" ) ) {
		scene.images.reserve( imgArr->size() );
		for ( size_t i = 0u; i < imgArr->size(); ++i ) {
			if ( !( *imgArr )[i].isObject() ) {
				continue;
			}
			const ConfigObject& imgObj = ( *imgArr )[i].asObject();
			ImportedEmbeddedImage img{};
			img.name = getStr( imgObj, "name", "image_" + std::to_string( i ) );
			img.mimeType = getStr( imgObj, "mimeType" );
			img.uri = getStr( imgObj, "uri" );
			bool isEmbeddedImg = false;
			if ( const auto bvOpt = getInt( imgObj, "bufferView" ) ) {
				if ( *bvOpt < 0 || static_cast<size_t>( *bvOpt ) >= bufferViews.size() ) {
					return importErr<ImportedScene>( ImportErrorCode::InvalidReference, fmt, 0u, "images",
													 "image bufferView out of range" );
				}
				const auto& bv = bufferViews[static_cast<size_t>( *bvOpt )];
				const auto& buf = buffers[bv.bufferIdx];
				img.bytes.assign( buf.begin() + static_cast<ptrdiff_t>( bv.byteOffset ),
								  buf.begin() + static_cast<ptrdiff_t>( bv.byteOffset + bv.byteLength ) );
				isEmbeddedImg = true;
			} else if ( img.uri.rfind( "data:", 0u ) == 0u ) {
				std::string mime;
				auto uriRes = resolveUriBytes( img.uri, baseDir, cfg, fmt, &mime );
				if ( !uriRes ) {
					return importErr<ImportedScene>( std::move( uriRes ).error() );
				}
				img.bytes = std::move( uriRes ).value();
				if ( img.mimeType.empty() ) {
					img.mimeType = mime;
				}
				isEmbeddedImg = true;
			} else if ( !img.uri.empty() && cfg.allowExternalUris && !baseDir.empty() &&
						img.uri.find( ".." ) == std::string::npos && img.uri[0] != '/' ) {
				std::error_code ec;
				const std::filesystem::path full = baseDir / std::filesystem::path( img.uri );
				if ( std::filesystem::exists( full, ec ) && !ec ) {
					auto uriRes = resolveUriBytes( img.uri, baseDir, cfg, fmt );
					if ( !uriRes ) {
						return importErr<ImportedScene>( std::move( uriRes ).error() );
					}
					img.bytes = std::move( uriRes ).value();
					if ( img.mimeType.empty() ) {
						const std::string low = toLowerAscii( img.uri );
						if ( low.ends_with( ".png" ) ) {
							img.mimeType = "image/png";
						} else if ( low.ends_with( ".jpg" ) || low.ends_with( ".jpeg" ) ) {
							img.mimeType = "image/jpeg";
						} else if ( low.ends_with( ".ktx2" ) ) {
							img.mimeType = "image/ktx2";
						} else if ( low.ends_with( ".webp" ) ) {
							img.mimeType = "image/webp";
						}
					}
				}
			}
			if ( cfg.computeSha256Provenance && !img.bytes.empty() ) {
				img.contentSha256Bytes = computeSha256Bytes( img.bytes );
				img.contentSha256Hex = sha256BytesToHex( img.contentSha256Bytes );
				ImportedDependencyDigest dep{};
				dep.pathOrUri =
					( !img.uri.empty() && img.uri.rfind( "data:", 0u ) != 0u ) ? img.uri : img.name;
				dep.role = isEmbeddedImg ? "embedded_image" : "external_image";
				dep.byteSize = static_cast<uint64_t>( img.bytes.size() );
				dep.sha256Bytes = img.contentSha256Bytes;
				dep.sha256Hex = img.contentSha256Hex;
				dep.embedded = isEmbeddedImg;
				scene.provenance.dependencies.push_back( std::move( dep ) );
			}
			scene.images.push_back( std::move( img ) );
		}
	}

	// 4. PBR + KHR extensions materials.
	const ConfigArray* texturesArr = getArr( root, "textures" );
	if ( const ConfigArray* matArr = getArr( root, "materials" ) ) {
		scene.materials.reserve( matArr->size() );
		for ( size_t i = 0u; i < matArr->size(); ++i ) {
			if ( !( *matArr )[i].isObject() ) {
				continue;
			}
			const ConfigObject& mObj = ( *matArr )[i].asObject();
			ImportedMaterial mat{};
			mat.name = getStr( mObj, "name", "material_" + std::to_string( i ) );
			mat.metallicFactor = cfg.defaultMetallic;
			mat.roughnessFactor = cfg.defaultRoughness;
			mat.ior = cfg.defaultIor;
			mat.doubleSided = getBool( mObj, "doubleSided" ).value_or( false );
			mat.alphaMode = getStr( mObj, "alphaMode", "OPAQUE" );
			mat.alphaCutoff = static_cast<float>( getNum( mObj, "alphaCutoff" ).value_or( 0.5 ) );

			if ( const ConfigArray* em = getArr( mObj, "emissiveFactor" ); em && em->size() >= 3u ) {
				mat.emissiveFactor =
					simd_make_float3( arrayFloat( *em, 0u ), arrayFloat( *em, 1u ), arrayFloat( *em, 2u ) );
			}
			if ( const ConfigObject* pbr = getObj( mObj, "pbrMetallicRoughness" ) ) {
				if ( const ConfigArray* bc = getArr( *pbr, "baseColorFactor" ); bc && bc->size() >= 4u ) {
					mat.baseColorFactor =
						simd_make_float4( arrayFloat( *bc, 0u, 1.f ), arrayFloat( *bc, 1u, 1.f ),
										  arrayFloat( *bc, 2u, 1.f ), arrayFloat( *bc, 3u, 1.f ) );
				}
				if ( const auto mf = getNum( *pbr, "metallicFactor" ) ) {
					mat.metallicFactor = static_cast<float>( *mf );
				} else {
					mat.metallicFactor = 1.0f; // glTF 2.0 default when omitted inside pbrMetallicRoughness
				}
				if ( const auto rf = getNum( *pbr, "roughnessFactor" ) ) {
					mat.roughnessFactor = static_cast<float>( *rf );
				} else {
					mat.roughnessFactor = 1.0f;
				}
				mat.baseColorTexture = parseTexInfo( getObj( *pbr, "baseColorTexture" ), texturesArr,
													 scene.images, ImageColorSpace::Srgb );
				mat.metallicRoughnessTexture =
					parseTexInfo( getObj( *pbr, "metallicRoughnessTexture" ), texturesArr, scene.images,
								  ImageColorSpace::Linear );
			}
			mat.normalTexture = parseTexInfo( getObj( mObj, "normalTexture" ), texturesArr, scene.images,
											  ImageColorSpace::Linear );
			mat.occlusionTexture = parseTexInfo( getObj( mObj, "occlusionTexture" ), texturesArr, scene.images,
												 ImageColorSpace::Linear );
			mat.emissiveTexture = parseTexInfo( getObj( mObj, "emissiveTexture" ), texturesArr, scene.images,
												ImageColorSpace::Srgb );

			if ( const ConfigObject* exts = getObj( mObj, "extensions" ) ) {
				if ( const ConfigObject* cc = getObj( *exts, "KHR_materials_clearcoat" ) ) {
					mat.clearcoatFactor = static_cast<float>( getNum( *cc, "clearcoatFactor" ).value_or( 0.0 ) );
					mat.clearcoatRoughnessFactor =
						static_cast<float>( getNum( *cc, "clearcoatRoughnessFactor" ).value_or( 0.0 ) );
					mat.clearcoatTexture = parseTexInfo( getObj( *cc, "clearcoatTexture" ), texturesArr,
														 scene.images, ImageColorSpace::Linear );
					mat.clearcoatRoughnessTexture =
						parseTexInfo( getObj( *cc, "clearcoatRoughnessTexture" ), texturesArr, scene.images,
									  ImageColorSpace::Linear );
				}
				if ( const ConfigObject* sh = getObj( *exts, "KHR_materials_sheen" ) ) {
					if ( const ConfigArray* sc = getArr( *sh, "sheenColorFactor" ); sc && sc->size() >= 3u ) {
						mat.sheenColorFactor = simd_make_float3( arrayFloat( *sc, 0u ), arrayFloat( *sc, 1u ),
																 arrayFloat( *sc, 2u ) );
					}
					mat.sheenRoughnessFactor =
						static_cast<float>( getNum( *sh, "sheenRoughnessFactor" ).value_or( 0.0 ) );
					mat.sheenColorTexture = parseTexInfo( getObj( *sh, "sheenColorTexture" ), texturesArr,
														  scene.images, ImageColorSpace::Srgb );
					mat.sheenRoughnessTexture =
						parseTexInfo( getObj( *sh, "sheenRoughnessTexture" ), texturesArr, scene.images,
									  ImageColorSpace::Linear );
				}
				if ( const ConfigObject* tr = getObj( *exts, "KHR_materials_transmission" ) ) {
					mat.transmissionFactor =
						static_cast<float>( getNum( *tr, "transmissionFactor" ).value_or( 0.0 ) );
					mat.transmissionTexture = parseTexInfo( getObj( *tr, "transmissionTexture" ), texturesArr,
															scene.images, ImageColorSpace::Linear );
				}
				if ( const ConfigObject* iorExt = getObj( *exts, "KHR_materials_ior" ) ) {
					mat.ior = static_cast<float>( getNum( *iorExt, "ior" ).value_or( cfg.defaultIor ) );
				}
			}
			scene.materials.push_back( std::move( mat ) );
		}
	}

	// 5. Meshes & Primitives (ALL primitives preserved per mesh/node, modes 4/5/6, skin weights, morph targets).
	const ConfigArray* accessorsArr = getArr( root, "accessors" );
	std::vector<std::vector<int32_t>> gltfMeshToImportedMeshes;
	if ( const ConfigArray* meshArr = getArr( root, "meshes" ) ) {
		gltfMeshToImportedMeshes.resize( meshArr->size() );
		for ( size_t mi = 0u; mi < meshArr->size(); ++mi ) {
			if ( !( *meshArr )[mi].isObject() ) {
				continue;
			}
			const ConfigObject& mObj = ( *meshArr )[mi].asObject();
			const std::string baseName = getStr( mObj, "name", "mesh_" + std::to_string( mi ) );
			std::vector<std::string> targetNames;
			if ( const ConfigObject* extras = getObj( mObj, "extras" ) ) {
				if ( const ConfigArray* tn = getArr( *extras, "targetNames" ) ) {
					for ( size_t ti = 0u; ti < tn->size(); ++ti ) {
						if ( ( *tn )[ti].isString() ) {
							targetNames.push_back( ( *tn )[ti].asString() );
						}
					}
				}
			}
			const ConfigArray* prims = getArr( mObj, "primitives" );
			if ( !prims || !accessorsArr ) {
				continue;
			}
			for ( size_t pi = 0u; pi < prims->size(); ++pi ) {
				if ( !( *prims )[pi].isObject() ) {
					continue;
				}
				const ConfigObject& prim = ( *prims )[pi].asObject();
				const ConfigObject* attrs = getObj( prim, "attributes" );
				if ( !attrs ) {
					continue;
				}
				const auto posAccIdx = getInt( *attrs, "POSITION" );
				if ( !posAccIdx || *posAccIdx < 0 ) {
					continue;
				}
				auto posRes = decodeAccessor( *accessorsArr, static_cast<size_t>( *posAccIdx ), bufferViews,
											  buffers, false, fmt );
				if ( !posRes ) {
					return importErr<ImportedScene>( std::move( posRes ).error() );
				}
				if ( posRes.value().numComponents != 3u ) {
					return importErr<ImportedScene>( ImportErrorCode::CorruptData, fmt, 0u, "POSITION",
													 "POSITION accessor must be VEC3" );
				}

				ImportedMesh mesh{};
				mesh.name = ( prims->size() > 1u ) ? ( baseName + "_prim" + std::to_string( pi ) ) : baseName;
				mesh.materialIndex = static_cast<int32_t>( getInt( prim, "material" ).value_or( -1 ) );
				const uint32_t vCount = posRes.value().count;
				if ( cfg.maxVerticesPerMesh > 0u && vCount > cfg.maxVerticesPerMesh ) {
					return importErr<ImportedScene>( ImportErrorCode::LimitExceeded, fmt, 0u, mesh.name,
													 "glTF mesh vertex count exceeds max_vertices_per_mesh" );
				}
				mesh.positions.resize( vCount );
				for ( uint32_t v = 0u; v < vCount; ++v ) {
					mesh.positions[v] = simd_make_float3( posRes.value().floats[v * 3u + 0u],
														  posRes.value().floats[v * 3u + 1u],
														  posRes.value().floats[v * 3u + 2u] );
				}

				// NORMAL
				if ( const auto nIdx = getInt( *attrs, "NORMAL" ); nIdx && *nIdx >= 0 ) {
					auto nRes = decodeAccessor( *accessorsArr, static_cast<size_t>( *nIdx ), bufferViews,
												buffers, false, fmt );
					if ( !nRes ) {
						return importErr<ImportedScene>( std::move( nRes ).error() );
					}
					if ( nRes.value().numComponents == 3u && nRes.value().count == vCount ) {
						mesh.normals.resize( vCount );
						for ( uint32_t v = 0u; v < vCount; ++v ) {
							mesh.normals[v] = simd_make_float3( nRes.value().floats[v * 3u + 0u],
																nRes.value().floats[v * 3u + 1u],
																nRes.value().floats[v * 3u + 2u] );
						}
					}
				}

				// TANGENT
				if ( const auto tIdx = getInt( *attrs, "TANGENT" ); tIdx && *tIdx >= 0 ) {
					auto tRes = decodeAccessor( *accessorsArr, static_cast<size_t>( *tIdx ), bufferViews,
												buffers, false, fmt );
					if ( !tRes ) {
						return importErr<ImportedScene>( std::move( tRes ).error() );
					}
					if ( tRes.value().numComponents == 4u && tRes.value().count == vCount ) {
						mesh.tangents.resize( vCount );
						for ( uint32_t v = 0u; v < vCount; ++v ) {
							mesh.tangents[v] = simd_make_float4(
								tRes.value().floats[v * 4u + 0u], tRes.value().floats[v * 4u + 1u],
								tRes.value().floats[v * 4u + 2u], tRes.value().floats[v * 4u + 3u] );
						}
					}
				}

				// TEXCOORD_0 / TEXCOORD_1
				auto decodeUv = [&]( std::string_view key, std::vector<V2>& dst ) -> ImportResult<engine::fx::Unit> {
					if ( const auto uIdx = getInt( *attrs, key ); uIdx && *uIdx >= 0 ) {
						auto uRes = decodeAccessor( *accessorsArr, static_cast<size_t>( *uIdx ), bufferViews,
													buffers, false, fmt );
						if ( !uRes ) {
							return importErr<engine::fx::Unit>( std::move( uRes ).error() );
						}
						if ( uRes.value().numComponents == 2u && uRes.value().count == vCount ) {
							dst.resize( vCount );
							for ( uint32_t v = 0u; v < vCount; ++v ) {
								dst[v] = simd_make_float2( uRes.value().floats[v * 2u + 0u],
														   uRes.value().floats[v * 2u + 1u] );
							}
						}
					}
					return importOk<engine::fx::Unit>( engine::fx::Unit{} );
				};
				if ( auto r0 = decodeUv( "TEXCOORD_0", mesh.uv0 ); !r0 ) {
					return importErr<ImportedScene>( std::move( r0 ).error() );
				}
				if ( auto r1 = decodeUv( "TEXCOORD_1", mesh.uv1 ); !r1 ) {
					return importErr<ImportedScene>( std::move( r1 ).error() );
				}

				// COLOR_0
				if ( const auto cIdx = getInt( *attrs, "COLOR_0" ); cIdx && *cIdx >= 0 ) {
					auto cRes = decodeAccessor( *accessorsArr, static_cast<size_t>( *cIdx ), bufferViews,
												buffers, false, fmt );
					if ( !cRes ) {
						return importErr<ImportedScene>( std::move( cRes ).error() );
					}
					if ( ( cRes.value().numComponents == 3u || cRes.value().numComponents == 4u ) &&
						 cRes.value().count == vCount ) {
						const uint32_t nc = cRes.value().numComponents;
						mesh.colors.resize( vCount );
						for ( uint32_t v = 0u; v < vCount; ++v ) {
							mesh.colors[v] = simd_make_float4(
								cRes.value().floats[v * nc + 0u], cRes.value().floats[v * nc + 1u],
								cRes.value().floats[v * nc + 2u],
								( nc == 4u ) ? cRes.value().floats[v * nc + 3u] : 1.0f );
						}
					}
				}

				// JOINTS_0/WEIGHTS_0 and JOINTS_1/WEIGHTS_1
				auto decodeSkinSet = [&]( std::string_view jKey,
										  std::string_view wKey ) -> ImportResult<engine::fx::Unit> {
					const auto jIdx = getInt( *attrs, jKey );
					const auto wIdx = getInt( *attrs, wKey );
					if ( !jIdx || !wIdx || *jIdx < 0 || *wIdx < 0 ) {
						return importOk<engine::fx::Unit>( engine::fx::Unit{} );
					}
					auto jRes = decodeAccessor( *accessorsArr, static_cast<size_t>( *jIdx ), bufferViews,
												buffers, true, fmt );
					if ( !jRes ) {
						return importErr<engine::fx::Unit>( std::move( jRes ).error() );
					}
					auto wRes = decodeAccessor( *accessorsArr, static_cast<size_t>( *wIdx ), bufferViews,
												buffers, false, fmt );
					if ( !wRes ) {
						return importErr<engine::fx::Unit>( std::move( wRes ).error() );
					}
					if ( jRes.value().numComponents == 4u && wRes.value().numComponents == 4u &&
						 jRes.value().count == vCount && wRes.value().count == vCount ) {
						if ( mesh.skinWeights.empty() ) {
							mesh.skinWeights.resize( vCount );
						}
						for ( uint32_t v = 0u; v < vCount; ++v ) {
							for ( uint32_t k = 0u; k < 4u; ++k ) {
								mesh.skinWeights[v].addInfluence(
									static_cast<uint16_t>( jRes.value().uints[v * 4u + k] ),
									wRes.value().floats[v * 4u + k] );
							}
						}
					}
					return importOk<engine::fx::Unit>( engine::fx::Unit{} );
				};
				if ( auto s0 = decodeSkinSet( "JOINTS_0", "WEIGHTS_0" ); !s0 ) {
					return importErr<ImportedScene>( std::move( s0 ).error() );
				}
				if ( auto s1 = decodeSkinSet( "JOINTS_1", "WEIGHTS_1" ); !s1 ) {
					return importErr<ImportedScene>( std::move( s1 ).error() );
				}

				// Indices & primitive topology mode (4=TRIANGLES, 5=TRIANGLE_STRIP, 6=TRIANGLE_FAN).
				std::vector<uint32_t> rawIndices;
				if ( const auto iIdx = getInt( prim, "indices" ); iIdx && *iIdx >= 0 ) {
					auto iRes = decodeAccessor( *accessorsArr, static_cast<size_t>( *iIdx ), bufferViews,
												buffers, true, fmt );
					if ( !iRes ) {
						return importErr<ImportedScene>( std::move( iRes ).error() );
					}
					if ( iRes.value().numComponents != 1u ) {
						return importErr<ImportedScene>( ImportErrorCode::CorruptData, fmt, 0u, "indices",
														 "indices accessor must be SCALAR" );
					}
					rawIndices = std::move( iRes.value().uints );
					for ( uint32_t idx : rawIndices ) {
						if ( idx >= vCount ) {
							return importErr<ImportedScene>( ImportErrorCode::InvalidReference, fmt, 0u,
															 "indices", "vertex index out of bounds" );
						}
					}
				} else {
					rawIndices.resize( vCount );
					for ( uint32_t v = 0u; v < vCount; ++v ) {
						rawIndices[v] = v;
					}
				}

				const int64_t mode = getInt( prim, "mode" ).value_or( 4 );
				if ( mode == 4 ) {
					mesh.indices = std::move( rawIndices );
				} else if ( mode == 5 ) {
					if ( rawIndices.size() >= 3u ) {
						mesh.indices.reserve( ( rawIndices.size() - 2u ) * 3u );
						for ( size_t k = 0u; k + 2u < rawIndices.size(); ++k ) {
							const uint32_t a = rawIndices[k];
							const uint32_t b = rawIndices[k + 1u];
							const uint32_t c = rawIndices[k + 2u];
							if ( ( k & 1u ) == 0u ) {
								mesh.indices.push_back( a );
								mesh.indices.push_back( b );
								mesh.indices.push_back( c );
							} else {
								mesh.indices.push_back( a );
								mesh.indices.push_back( c );
								mesh.indices.push_back( b );
							}
						}
					}
				} else if ( mode == 6 ) {
					if ( rawIndices.size() >= 3u ) {
						mesh.indices.reserve( ( rawIndices.size() - 2u ) * 3u );
						for ( size_t k = 1u; k + 1u < rawIndices.size(); ++k ) {
							mesh.indices.push_back( rawIndices[0] );
							mesh.indices.push_back( rawIndices[k] );
							mesh.indices.push_back( rawIndices[k + 1u] );
						}
					}
				} else {
					return importErr<ImportedScene>(
						ImportErrorCode::UnsupportedFormat, fmt, 0u, mesh.name,
						"unsupported glTF primitive topology mode " + std::to_string( mode ) +
							" (supported: 4=TRIANGLES, 5=TRIANGLE_STRIP, 6=TRIANGLE_FAN)" );
				}

				mesh.primitiveRanges.push_back( ImportedPrimitiveRange{
					0u, static_cast<uint32_t>( mesh.indices.size() ), 0u, vCount, mesh.materialIndex,
					static_cast<uint32_t>( mode ), mesh.name } );

				// Morph targets.
				if ( const ConfigArray* targets = getArr( prim, "targets" ) ) {
					mesh.morphTargets.reserve( targets->size() );
					for ( size_t ti = 0u; ti < targets->size(); ++ti ) {
						if ( !( *targets )[ti].isObject() ) {
							continue;
						}
						const ConfigObject& tObj = ( *targets )[ti].asObject();
						ImportedMorphTarget mt{};
						mt.name = ( ti < targetNames.size() ) ? targetNames[ti]
															  : ( "morph_" + std::to_string( ti ) );
						auto decodeDelta = [&]( std::string_view attrKey,
												std::vector<V3>& dst ) -> ImportResult<engine::fx::Unit> {
							if ( const auto aIdx = getInt( tObj, attrKey ); aIdx && *aIdx >= 0 ) {
								auto dRes = decodeAccessor( *accessorsArr, static_cast<size_t>( *aIdx ),
															bufferViews, buffers, false, fmt );
								if ( !dRes ) {
									return importErr<engine::fx::Unit>( std::move( dRes ).error() );
								}
								if ( dRes.value().numComponents == 3u && dRes.value().count == vCount ) {
									dst.resize( vCount );
									for ( uint32_t v = 0u; v < vCount; ++v ) {
										dst[v] = simd_make_float3( dRes.value().floats[v * 3u + 0u],
																   dRes.value().floats[v * 3u + 1u],
																   dRes.value().floats[v * 3u + 2u] );
									}
								}
							}
							return importOk<engine::fx::Unit>( engine::fx::Unit{} );
						};
						if ( auto r = decodeDelta( "POSITION", mt.positionDeltas ); !r ) {
							return importErr<ImportedScene>( std::move( r ).error() );
						}
						if ( auto r = decodeDelta( "NORMAL", mt.normalDeltas ); !r ) {
							return importErr<ImportedScene>( std::move( r ).error() );
						}
						if ( auto r = decodeDelta( "TANGENT", mt.tangentDeltas ); !r ) {
							return importErr<ImportedScene>( std::move( r ).error() );
						}
						mesh.morphTargets.push_back( std::move( mt ) );
					}
				}

				gltfMeshToImportedMeshes[mi].push_back( static_cast<int32_t>( scene.meshes.size() ) );
				scene.meshes.push_back( std::move( mesh ) );
			}
		}
	}

	// 6. Nodes & scene hierarchy (preserving ALL primitive meshes on multi-primitive nodes!).
	if ( const ConfigArray* nodeArr = getArr( root, "nodes" ) ) {
		scene.nodes.resize( nodeArr->size() );
		for ( size_t ni = 0u; ni < nodeArr->size(); ++ni ) {
			if ( !( *nodeArr )[ni].isObject() ) {
				continue;
			}
			const ConfigObject& nObj = ( *nodeArr )[ni].asObject();
			ImportedNode& nd = scene.nodes[ni];
			nd.name = getStr( nObj, "name", "node_" + std::to_string( ni ) );
			if ( const auto mOpt = getInt( nObj, "mesh" );
				 mOpt && *mOpt >= 0 && static_cast<size_t>( *mOpt ) < gltfMeshToImportedMeshes.size() ) {
				nd.sourceMeshGroupIndex = static_cast<int32_t>( *mOpt );
				nd.meshIndices = gltfMeshToImportedMeshes[static_cast<size_t>( *mOpt )];
				if ( !nd.meshIndices.empty() ) {
					nd.meshIndex = nd.meshIndices.front();
				}
			}
			if ( const auto sOpt = getInt( nObj, "skin" ); sOpt && *sOpt >= 0 ) {
				nd.skinIndex = static_cast<int32_t>( *sOpt );
			}
			if ( const ConfigArray* matA = getArr( nObj, "matrix" ); matA && matA->size() == 16u ) {
				M4 m = matrix_identity_float4x4;
				for ( size_t c = 0u; c < 4u; ++c ) {
					m.columns[c] = simd_make_float4( arrayFloat( *matA, c * 4u + 0u ),
													 arrayFloat( *matA, c * 4u + 1u ),
													 arrayFloat( *matA, c * 4u + 2u ),
													 arrayFloat( *matA, c * 4u + 3u ) );
				}
				nd.localMatrix = m;
				nd.hasExplicitMatrix = true;
				decomposeMatrixToTrs( m, nd.translation, nd.rotationQuat, nd.scale );
			} else {
				if ( const ConfigArray* t = getArr( nObj, "translation" ); t && t->size() >= 3u ) {
					nd.translation =
						simd_make_float3( arrayFloat( *t, 0u ), arrayFloat( *t, 1u ), arrayFloat( *t, 2u ) );
				}
				if ( const ConfigArray* r = getArr( nObj, "rotation" ); r && r->size() >= 4u ) {
					nd.rotationQuat = simd_make_float4( arrayFloat( *r, 0u ), arrayFloat( *r, 1u ),
														arrayFloat( *r, 2u ), arrayFloat( *r, 3u, 1.f ) );
				}
				if ( const ConfigArray* s = getArr( nObj, "scale" ); s && s->size() >= 3u ) {
					nd.scale = simd_make_float3( arrayFloat( *s, 0u, 1.f ), arrayFloat( *s, 1u, 1.f ),
												 arrayFloat( *s, 2u, 1.f ) );
				}
				nd.localMatrix = composeTrsMatrix( nd.translation, nd.rotationQuat, nd.scale );
			}
			if ( const ConfigArray* ch = getArr( nObj, "children" ) ) {
				for ( size_t ci = 0u; ci < ch->size(); ++ci ) {
					if ( !( *ch )[ci].isInt() ) {
						continue;
					}
					const int64_t childIdx = ( *ch )[ci].asInt();
					if ( childIdx < 0 || static_cast<size_t>( childIdx ) >= scene.nodes.size() ||
						 static_cast<size_t>( childIdx ) == ni ) {
						return importErr<ImportedScene>( ImportErrorCode::InvalidReference, fmt, 0u, "nodes",
														 "invalid node child index" );
					}
					nd.children.push_back( static_cast<int32_t>( childIdx ) );
				}
			}
		}
		for ( size_t ni = 0u; ni < scene.nodes.size(); ++ni ) {
			for ( int32_t childIdx : scene.nodes[ni].children ) {
				scene.nodes[static_cast<size_t>( childIdx )].parentIndex = static_cast<int32_t>( ni );
			}
		}
	}

	// 7. Skins & Inverse Bind Matrices.
	if ( const ConfigArray* skinArr = getArr( root, "skins" ) ) {
		scene.skeletons.reserve( skinArr->size() );
		for ( size_t si = 0u; si < skinArr->size(); ++si ) {
			if ( !( *skinArr )[si].isObject() ) {
				continue;
			}
			const ConfigObject& sObj = ( *skinArr )[si].asObject();
			ImportedSkeleton skel{};
			skel.name = getStr( sObj, "name", "skin_" + std::to_string( si ) );
			skel.rootNodeIndex = static_cast<int32_t>( getInt( sObj, "skeleton" ).value_or( -1 ) );
			std::unordered_map<int32_t, int32_t> nodeToJointIdx;
			if ( const ConfigArray* joints = getArr( sObj, "joints" ) ) {
				skel.jointNodeIndices.reserve( joints->size() );
				skel.jointNames.reserve( joints->size() );
				for ( size_t ji = 0u; ji < joints->size(); ++ji ) {
					const auto jNodeOpt = arrayInt( *joints, ji );
					if ( !jNodeOpt || *jNodeOpt < 0 || static_cast<size_t>( *jNodeOpt ) >= scene.nodes.size() ) {
						return importErr<ImportedScene>( ImportErrorCode::InvalidReference, fmt, 0u, "skins",
														 "skin joint references invalid node" );
					}
					const int32_t nodeIdx = static_cast<int32_t>( *jNodeOpt );
					nodeToJointIdx[nodeIdx] = static_cast<int32_t>( ji );
					skel.jointNodeIndices.push_back( nodeIdx );
					skel.jointNames.push_back( scene.nodes[static_cast<size_t>( nodeIdx )].name );
				}
				skel.jointParents.resize( skel.jointNodeIndices.size(), -1 );
				for ( size_t ji = 0u; ji < skel.jointNodeIndices.size(); ++ji ) {
					const int32_t parentNode =
						scene.nodes[static_cast<size_t>( skel.jointNodeIndices[ji] )].parentIndex;
					if ( auto it = nodeToJointIdx.find( parentNode ); it != nodeToJointIdx.end() ) {
						skel.jointParents[ji] = it->second;
					}
				}
			}
			if ( const auto ibmIdx = getInt( sObj, "inverseBindMatrices" ); ibmIdx && *ibmIdx >= 0 && accessorsArr ) {
				auto ibmRes = decodeAccessor( *accessorsArr, static_cast<size_t>( *ibmIdx ), bufferViews,
											  buffers, false, fmt );
				if ( !ibmRes ) {
					return importErr<ImportedScene>( std::move( ibmRes ).error() );
				}
				if ( ibmRes.value().numComponents == 16u ) {
					skel.inverseBindMatrices.resize( ibmRes.value().count );
					for ( uint32_t j = 0u; j < ibmRes.value().count; ++j ) {
						M4 m = matrix_identity_float4x4;
						for ( uint32_t c = 0u; c < 4u; ++c ) {
							m.columns[c] =
								simd_make_float4( ibmRes.value().floats[j * 16u + c * 4u + 0u],
												  ibmRes.value().floats[j * 16u + c * 4u + 1u],
												  ibmRes.value().floats[j * 16u + c * 4u + 2u],
												  ibmRes.value().floats[j * 16u + c * 4u + 3u] );
						}
						skel.inverseBindMatrices[j] = m;
					}
				}
			} else {
				skel.inverseBindMatrices.assign( skel.jointNodeIndices.size(), matrix_identity_float4x4 );
			}
			scene.skeletons.push_back( std::move( skel ) );
		}
	}

	// 8. Animations (channels & samplers: LINEAR, STEP, CUBICSPLINE).
	if ( const ConfigArray* animArr = getArr( root, "animations" ); animArr && accessorsArr ) {
		scene.animations.reserve( animArr->size() );
		for ( size_t ai = 0u; ai < animArr->size(); ++ai ) {
			if ( !( *animArr )[ai].isObject() ) {
				continue;
			}
			const ConfigObject& aObj = ( *animArr )[ai].asObject();
			ImportedAnimationClip clip{};
			clip.name = getStr( aObj, "name", "anim_" + std::to_string( ai ) );
			const ConfigArray* channels = getArr( aObj, "channels" );
			const ConfigArray* samplers = getArr( aObj, "samplers" );
			if ( !channels || !samplers ) {
				scene.animations.push_back( std::move( clip ) );
				continue;
			}
			for ( size_t ci = 0u; ci < channels->size(); ++ci ) {
				if ( !( *channels )[ci].isObject() ) {
					continue;
				}
				const ConfigObject& chObj = ( *channels )[ci].asObject();
				const auto sampIdxOpt = getInt( chObj, "sampler" );
				const ConfigObject* targetObj = getObj( chObj, "target" );
				if ( !sampIdxOpt || !targetObj || *sampIdxOpt < 0 ||
					 static_cast<size_t>( *sampIdxOpt ) >= samplers->size() ) {
					continue;
				}
				const auto nodeOpt = getInt( *targetObj, "node" );
				const std::string pathStr = getStr( *targetObj, "path" );
				if ( !nodeOpt || *nodeOpt < 0 || static_cast<size_t>( *nodeOpt ) >= scene.nodes.size() ) {
					continue;
				}
				const ConfigObject& sObj = ( *samplers )[static_cast<size_t>( *sampIdxOpt )].asObject();
				const auto inAcc = getInt( sObj, "input" );
				const auto outAcc = getInt( sObj, "output" );
				if ( !inAcc || !outAcc || *inAcc < 0 || *outAcc < 0 ) {
					continue;
				}
				auto tRes = decodeAccessor( *accessorsArr, static_cast<size_t>( *inAcc ), bufferViews, buffers,
											false, fmt );
				if ( !tRes ) {
					return importErr<ImportedScene>( std::move( tRes ).error() );
				}
				auto vRes = decodeAccessor( *accessorsArr, static_cast<size_t>( *outAcc ), bufferViews, buffers,
											false, fmt );
				if ( !vRes ) {
					return importErr<ImportedScene>( std::move( vRes ).error() );
				}

				ImportedAnimationChannel ch{};
				ch.targetNodeIndex = static_cast<int32_t>( *nodeOpt );
				ch.targetNodeName = scene.nodes[static_cast<size_t>( *nodeOpt )].name;
				if ( pathStr == "translation" ) {
					ch.path = AnimationTargetPath::Translation;
					ch.componentsPerKey = 3u;
				} else if ( pathStr == "rotation" ) {
					ch.path = AnimationTargetPath::Rotation;
					ch.componentsPerKey = 4u;
				} else if ( pathStr == "scale" ) {
					ch.path = AnimationTargetPath::Scale;
					ch.componentsPerKey = 3u;
				} else if ( pathStr == "weights" ) {
					ch.path = AnimationTargetPath::Weights;
					ch.componentsPerKey =
						( !tRes.value().floats.empty() )
							? static_cast<uint32_t>( vRes.value().floats.size() / tRes.value().floats.size() )
							: 1u;
				} else {
					continue;
				}

				const std::string interpStr = getStr( sObj, "interpolation", "LINEAR" );
				if ( interpStr == "STEP" ) {
					ch.interpolation = AnimationInterpolation::Step;
				} else if ( interpStr == "CUBICSPLINE" ) {
					ch.interpolation = AnimationInterpolation::CubicSpline;
					if ( ch.path == AnimationTargetPath::Weights && ch.componentsPerKey >= 3u ) {
						ch.componentsPerKey /= 3u;
					}
				} else {
					ch.interpolation = AnimationInterpolation::Linear;
				}

				ch.times = std::move( tRes.value().floats );
				ch.values = std::move( vRes.value().floats );
				if ( !ch.times.empty() ) {
					clip.durationSec = std::max( clip.durationSec, ch.times.back() );
				}
				clip.channels.push_back( std::move( ch ) );
			}
			scene.animations.push_back( std::move( clip ) );
		}
	}

	if ( auto fin = finalizeImportedScene( scene, cfg, fmt ); !fin ) {
		return importErr<ImportedScene>( std::move( fin ).error() );
	}
	return importOk<ImportedScene>( std::move( scene ) );
}

[[nodiscard]] inline ImportResult<ImportedScene>
importGlb( std::span<const uint8_t> bytes, const std::filesystem::path& baseDir,
		   const StandardAssetImportersConfig& cfg ) {
	constexpr ImportFormat kFmt = ImportFormat::GlbBinary;
	if ( bytes.size() < 20u ) {
		return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, 0u, "header",
										 "GLB file smaller than 20-byte minimum header + chunk header" );
	}
	const uint32_t magic = readU32LE( bytes.data() );
	const uint32_t version = readU32LE( bytes.data() + 4u );
	const uint32_t declaredLength = readU32LE( bytes.data() + 8u );
	if ( magic != 0x46546C67u ) {
		return importErr<ImportedScene>( ImportErrorCode::BadMagic, kFmt, 0u, "header",
										 "invalid GLB magic (expected 'glTF')" );
	}
	if ( version != 2u ) {
		return importErr<ImportedScene>( ImportErrorCode::UnsupportedVersion, kFmt, 4u, "header",
										 "unsupported GLB version (only v2 supported)" );
	}
	if ( declaredLength < 20u || declaredLength > bytes.size() ) {
		return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, 8u, "header",
										 "GLB declared length exceeds available bytes" );
	}

	size_t offset = 12u;
	std::string_view jsonChunk{};
	std::span<const uint8_t> binChunk{};
	bool foundJson = false;
	while ( offset + 8u <= declaredLength ) {
		const uint32_t chunkLen = readU32LE( bytes.data() + offset );
		const uint32_t chunkType = readU32LE( bytes.data() + offset + 4u );
		offset += 8u;
		if ( chunkLen > declaredLength - offset ) {
			return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, offset - 8u, "chunk",
											 "GLB chunk extends past declared file length" );
		}
		if ( !foundJson ) {
			if ( chunkType != 0x4E4F534Au ) {
				return importErr<ImportedScene>( ImportErrorCode::CorruptData, kFmt, offset - 4u, "chunk[0]",
												 "first GLB chunk must be JSON (0x4E4F534A)" );
			}
			size_t trimmedLen = chunkLen;
			while ( trimmedLen > 0u &&
					( bytes[offset + trimmedLen - 1u] == 0x20u || bytes[offset + trimmedLen - 1u] == 0x00u ) ) {
				--trimmedLen;
			}
			jsonChunk = std::string_view( reinterpret_cast<const char*>( bytes.data() + offset ), trimmedLen );
			foundJson = true;
		} else if ( chunkType == 0x004E4942u && binChunk.empty() ) {
			binChunk = bytes.subspan( offset, chunkLen );
		}
		offset += chunkLen;
	}
	if ( !foundJson ) {
		return importErr<ImportedScene>( ImportErrorCode::CorruptData, kFmt, 12u, "chunk",
										 "GLB contains no JSON chunk" );
	}
	return parseGltfJsonDocument( jsonChunk, binChunk, baseDir, cfg, kFmt );
}

[[nodiscard]] inline ImportResult<ImportedScene>
importGltf( std::span<const uint8_t> bytes, const std::filesystem::path& baseDir,
			const StandardAssetImportersConfig& cfg ) {
	size_t start = 0u;
	if ( bytes.size() >= 3u && bytes[0] == 0xEFu && bytes[1] == 0xBBu && bytes[2] == 0xBFu ) {
		start = 3u;
	}
	const std::string_view text( reinterpret_cast<const char*>( bytes.data() + start ), bytes.size() - start );
	return parseGltfJsonDocument( text, {}, baseDir, cfg, ImportFormat::GltfJson );
}

} // namespace detail::gltf

// ============================================================================
// Importer B: OpenUSD Binary Crate (.usdc) + .usdz (ZIP) + ASCII (.usda)
// ============================================================================

namespace detail::usd {

struct UsdPrimStaging {
	std::string path{};
	std::string name{};
	std::string parentPath{};
	std::string typeName{};

	// Xform properties
	V3 translate{ 0.f, 0.f, 0.f };
	V4 orient{ 0.f, 0.f, 0.f, 1.f };
	V3 scale{ 1.f, 1.f, 1.f };
	M4 explicitMatrix = matrix_identity_float4x4;
	bool hasTranslate = false;
	bool hasOrient = false;
	bool hasScale = false;
	bool hasExplicitMatrix = false;

	// Mesh properties
	std::vector<V3> points{};
	std::vector<int32_t> faceVertexCounts{};
	std::vector<int32_t> faceVertexIndices{};
	std::vector<V3> normals{};
	std::vector<V2> uvs{};
	std::vector<int32_t> uvIndices{};
	std::vector<V3> extent{};
	std::string materialBindingPath{};

	// BasisCurves properties (hair / groom)
	std::vector<int32_t> curveVertexCounts{};
	std::vector<float> widths{};
	std::vector<float> knots{};
	std::string basis = "bspline";
	bool periodic = false;

	// Material / UsdPreviewSurface / UsdUVTexture properties
	std::string shaderId{};
	bool hasDiffuseColor = false;
	V3 diffuseColor{ 0.8f, 0.8f, 0.8f };
	bool hasMetallic = false;
	float metallic = 0.0f;
	bool hasRoughness = false;
	float roughness = 0.5f;
	bool hasClearcoat = false;
	float clearcoat = 0.0f;
	float clearcoatRoughness = 0.01f;
	bool hasIor = false;
	float ior = 1.5f;
	bool hasEmissive = false;
	V3 emissive{ 0.f, 0.f, 0.f };
	float opacity = 1.0f;
	std::string textureFile{};
};

[[nodiscard]] inline std::string parentSdfPath( std::string_view p ) {
	if ( p.empty() || p == "/" ) {
		return "";
	}
	const size_t slash = p.find_last_of( '/' );
	if ( slash == std::string_view::npos || slash == 0u ) {
		return "/";
	}
	return std::string( p.substr( 0u, slash ) );
}

[[nodiscard]] inline std::string leafSdfName( std::string_view p ) {
	const size_t slash = p.find_last_of( '/' );
	if ( slash == std::string_view::npos ) {
		return std::string( p );
	}
	return std::string( p.substr( slash + 1u ) );
}

[[nodiscard]] inline ImportResult<ImportedScene>
buildSceneFromUsdPrims( const std::vector<UsdPrimStaging>& prims, const StandardAssetImportersConfig& cfg,
						ImportFormat fmt, std::string formatVersion ) {
	ImportedScene scene{};
	scene.provenance.format = fmt;
	scene.provenance.formatVersion = std::move( formatVersion );

	// Map material prim paths -> material index by scanning Material & nested UsdPreviewSurface Shader prims.
	std::unordered_map<std::string, int32_t> matPathToIndex;
	for ( const auto& p : prims ) {
		if ( p.typeName == "Material" ) {
			ImportedMaterial mat{};
			mat.name = p.name.empty() ? leafSdfName( p.path ) : p.name;
			mat.metallicFactor = cfg.defaultMetallic;
			mat.roughnessFactor = cfg.defaultRoughness;
			mat.ior = cfg.defaultIor;

			const std::string prefix = p.path + "/";
			for ( const auto& child : prims ) {
				if ( child.path.rfind( prefix, 0u ) != 0u ) {
					continue;
				}
				if ( child.typeName == "Shader" &&
					 ( child.shaderId == "UsdPreviewSurface" || child.hasDiffuseColor || child.hasRoughness ||
					   child.hasMetallic || child.hasClearcoat || child.hasIor ) ) {
					if ( child.hasDiffuseColor ) {
						mat.baseColorFactor = simd_make_float4( child.diffuseColor.x, child.diffuseColor.y,
																child.diffuseColor.z, child.opacity );
					}
					if ( child.hasMetallic ) {
						mat.metallicFactor = child.metallic;
					}
					if ( child.hasRoughness ) {
						mat.roughnessFactor = child.roughness;
					}
					if ( child.hasClearcoat ) {
						mat.clearcoatFactor = child.clearcoat;
						mat.clearcoatRoughnessFactor = child.clearcoatRoughness;
					}
					if ( child.hasIor ) {
						mat.ior = child.ior;
					}
					if ( child.hasEmissive ) {
						mat.emissiveFactor = child.emissive;
					}
				}
				if ( !child.textureFile.empty() && mat.baseColorTexture.uri.empty() ) {
					mat.baseColorTexture.uri = child.textureFile;
				}
			}
			matPathToIndex[p.path] = static_cast<int32_t>( scene.materials.size() );
			scene.materials.push_back( std::move( mat ) );
		}
	}

	// Build nodes, meshes, and hair/groom curves.
	std::unordered_map<std::string, int32_t> pathToNodeIdx;
	for ( const auto& p : prims ) {
		if ( p.path.empty() || p.path == "/" || p.typeName == "Material" || p.typeName == "Shader" ) {
			continue;
		}
		ImportedNode node{};
		node.name = p.name.empty() ? leafSdfName( p.path ) : p.name;
		if ( p.hasExplicitMatrix ) {
			node.localMatrix = p.explicitMatrix;
			node.hasExplicitMatrix = true;
			decomposeMatrixToTrs( node.localMatrix, node.translation, node.rotationQuat, node.scale );
		} else {
			node.translation = p.translate;
			node.rotationQuat = p.orient;
			node.scale = p.scale;
			node.localMatrix = composeTrsMatrix( node.translation, node.rotationQuat, node.scale );
		}

		if ( p.typeName == "Mesh" && !p.points.empty() ) {
			ImportedMesh mesh{};
			mesh.name = node.name;
			if ( !p.materialBindingPath.empty() ) {
				if ( auto it = matPathToIndex.find( p.materialBindingPath ); it != matPathToIndex.end() ) {
					mesh.materialIndex = it->second;
				}
			}

			const bool faceVaryingNormals =
				( !p.normals.empty() && p.normals.size() == p.faceVertexIndices.size() &&
				  p.normals.size() != p.points.size() );
			const bool faceVaryingUvs =
				( !p.uvs.empty() &&
				  ( ( p.uvIndices.size() == p.faceVertexIndices.size() ) ||
					( p.uvs.size() == p.faceVertexIndices.size() && p.uvs.size() != p.points.size() ) ) );

			if ( faceVaryingNormals || faceVaryingUvs ) {
				// Expand per-face-vertex attributes cleanly and fan-triangulate polygons.
				size_t cornerCursor = 0u;
				for ( int32_t fvc : p.faceVertexCounts ) {
					if ( fvc < 3 || cornerCursor + static_cast<size_t>( fvc ) > p.faceVertexIndices.size() ) {
						if ( fvc > 0 ) {
							cornerCursor += static_cast<size_t>( fvc );
						}
						continue;
					}
					const uint32_t baseOut = static_cast<uint32_t>( mesh.positions.size() );
					for ( int32_t k = 0; k < fvc; ++k ) {
						const size_t cIdx = cornerCursor + static_cast<size_t>( k );
						const int32_t vIdx = p.faceVertexIndices[cIdx];
						if ( vIdx < 0 || static_cast<size_t>( vIdx ) >= p.points.size() ) {
							return importErr<ImportedScene>( ImportErrorCode::InvalidReference, fmt, 0u,
															 mesh.name, "USD faceVertexIndex out of bounds" );
						}
						mesh.positions.push_back( p.points[static_cast<size_t>( vIdx )] );
						if ( !p.normals.empty() ) {
							if ( faceVaryingNormals ) {
								mesh.normals.push_back( p.normals[cIdx] );
							} else if ( static_cast<size_t>( vIdx ) < p.normals.size() ) {
								mesh.normals.push_back( p.normals[static_cast<size_t>( vIdx )] );
							}
						}
						if ( !p.uvs.empty() ) {
							if ( !p.uvIndices.empty() && cIdx < p.uvIndices.size() ) {
								const int32_t ui = p.uvIndices[cIdx];
								mesh.uv0.push_back(
									( ui >= 0 && static_cast<size_t>( ui ) < p.uvs.size() )
										? p.uvs[static_cast<size_t>( ui )]
										: simd_make_float2( 0.f, 0.f ) );
							} else if ( faceVaryingUvs ) {
								mesh.uv0.push_back( p.uvs[cIdx] );
							} else if ( static_cast<size_t>( vIdx ) < p.uvs.size() ) {
								mesh.uv0.push_back( p.uvs[static_cast<size_t>( vIdx )] );
							}
						}
					}
					for ( int32_t k = 1; k + 1 < fvc; ++k ) {
						mesh.indices.push_back( baseOut );
						mesh.indices.push_back( baseOut + static_cast<uint32_t>( k ) );
						mesh.indices.push_back( baseOut + static_cast<uint32_t>( k + 1 ) );
					}
					cornerCursor += static_cast<size_t>( fvc );
				}
			} else {
				mesh.positions = p.points;
				if ( p.normals.size() == p.points.size() ) {
					mesh.normals = p.normals;
				}
				if ( p.uvs.size() == p.points.size() ) {
					mesh.uv0 = p.uvs;
				}
				size_t cornerCursor = 0u;
				for ( int32_t fvc : p.faceVertexCounts ) {
					if ( fvc < 3 || cornerCursor + static_cast<size_t>( fvc ) > p.faceVertexIndices.size() ) {
						if ( fvc > 0 ) {
							cornerCursor += static_cast<size_t>( fvc );
						}
						continue;
					}
					const int32_t i0 = p.faceVertexIndices[cornerCursor];
					if ( i0 < 0 || static_cast<size_t>( i0 ) >= mesh.positions.size() ) {
						return importErr<ImportedScene>( ImportErrorCode::InvalidReference, fmt, 0u, mesh.name,
														 "USD faceVertexIndex out of bounds" );
					}
					for ( int32_t k = 1; k + 1 < fvc; ++k ) {
						const int32_t i1 = p.faceVertexIndices[cornerCursor + static_cast<size_t>( k )];
						const int32_t i2 = p.faceVertexIndices[cornerCursor + static_cast<size_t>( k + 1 )];
						if ( i1 < 0 || static_cast<size_t>( i1 ) >= mesh.positions.size() || i2 < 0 ||
							 static_cast<size_t>( i2 ) >= mesh.positions.size() ) {
							return importErr<ImportedScene>( ImportErrorCode::InvalidReference, fmt, 0u,
															 mesh.name, "USD faceVertexIndex out of bounds" );
						}
						mesh.indices.push_back( static_cast<uint32_t>( i0 ) );
						mesh.indices.push_back( static_cast<uint32_t>( i1 ) );
						mesh.indices.push_back( static_cast<uint32_t>( i2 ) );
					}
					cornerCursor += static_cast<size_t>( fvc );
				}
			}

			if ( p.extent.size() >= 2u ) {
				mesh.bounds.min = p.extent[0];
				mesh.bounds.max = p.extent[1];
				mesh.bounds.valid = true;
			}
			node.meshIndex = static_cast<int32_t>( scene.meshes.size() );
			node.meshIndices.push_back( node.meshIndex );
			scene.meshes.push_back( std::move( mesh ) );
		} else if ( p.typeName == "BasisCurves" && !p.points.empty() ) {
			ImportedHairGroomCurves groom{};
			groom.name = node.name;
			groom.basis = p.basis;
			groom.periodic = p.periodic;
			groom.controlPoints = p.points;
			groom.curveVertexCounts.reserve( p.curveVertexCounts.size() );
			for ( int32_t cnt : p.curveVertexCounts ) {
				if ( cnt > 0 ) {
					groom.curveVertexCounts.push_back( static_cast<uint32_t>( cnt ) );
				}
			}
			groom.widths = p.widths;
			groom.knots = p.knots;
			scene.hairGrooms.push_back( std::move( groom ) );
		}

		const int32_t nodeIdx = static_cast<int32_t>( scene.nodes.size() );
		pathToNodeIdx[p.path] = nodeIdx;
		scene.nodes.push_back( std::move( node ) );
	}

	// Link node parents & children from SdfPath hierarchy.
	for ( const auto& p : prims ) {
		auto itSelf = pathToNodeIdx.find( p.path );
		if ( itSelf == pathToNodeIdx.end() ) {
			continue;
		}
		auto itParent = pathToNodeIdx.find( p.parentPath );
		if ( itParent != pathToNodeIdx.end() && itParent->second != itSelf->second ) {
			scene.nodes[static_cast<size_t>( itSelf->second )].parentIndex = itParent->second;
			scene.nodes[static_cast<size_t>( itParent->second )].children.push_back( itSelf->second );
		}
	}

	if ( auto fin = finalizeImportedScene( scene, cfg, fmt ); !fin ) {
		return importErr<ImportedScene>( std::move( fin ).error() );
	}
	return importOk<ImportedScene>( std::move( scene ) );
}

// ----------------------------------------------------------------------------
// B1: .usda ASCII Parser
// ----------------------------------------------------------------------------

class UsdaParser {
	std::string_view src_;
	size_t pos_ = 0u;
	uint32_t maxDepth_ = 128u;

	[[nodiscard]] bool eof() const noexcept { return pos_ >= src_.size(); }
	[[nodiscard]] char peek() const noexcept { return eof() ? '\0' : src_[pos_]; }

	void skipWsAndComments() noexcept {
		while ( !eof() ) {
			const char c = src_[pos_];
			if ( c == ' ' || c == '\t' || c == '\r' || c == '\n' ) {
				++pos_;
			} else if ( c == '#' ) {
				while ( !eof() && src_[pos_] != '\n' ) {
					++pos_;
				}
			} else {
				break;
			}
		}
	}

	[[nodiscard]] std::string readQuotedString() {
		skipWsAndComments();
		if ( eof() || src_[pos_] != '"' ) {
			return {};
		}
		// Handle triple-quoted strings """..."""
		if ( pos_ + 2u < src_.size() && src_[pos_ + 1u] == '"' && src_[pos_ + 2u] == '"' ) {
			pos_ += 3u;
			const size_t start = pos_;
			while ( pos_ + 2u < src_.size() &&
					!( src_[pos_] == '"' && src_[pos_ + 1u] == '"' && src_[pos_ + 2u] == '"' ) ) {
				++pos_;
			}
			std::string out( src_.substr( start, pos_ - start ) );
			if ( pos_ + 2u < src_.size() ) {
				pos_ += 3u;
			}
			return out;
		}
		++pos_;
		std::string out;
		while ( !eof() ) {
			const char c = src_[pos_++];
			if ( c == '"' ) {
				break;
			}
			if ( c == '\\' && !eof() ) {
				out.push_back( src_[pos_++] );
			} else {
				out.push_back( c );
			}
		}
		return out;
	}

	[[nodiscard]] std::string readAnglePath() {
		skipWsAndComments();
		if ( eof() || src_[pos_] != '<' ) {
			return {};
		}
		++pos_;
		const size_t start = pos_;
		while ( !eof() && src_[pos_] != '>' ) {
			++pos_;
		}
		std::string out( src_.substr( start, pos_ - start ) );
		if ( !eof() && src_[pos_] == '>' ) {
			++pos_;
		}
		return out;
	}

	[[nodiscard]] std::string readAssetPath() {
		skipWsAndComments();
		if ( eof() || src_[pos_] != '@' ) {
			return {};
		}
		++pos_;
		const size_t start = pos_;
		while ( !eof() && src_[pos_] != '@' ) {
			++pos_;
		}
		std::string out( src_.substr( start, pos_ - start ) );
		if ( !eof() && src_[pos_] == '@' ) {
			++pos_;
		}
		return out;
	}

	[[nodiscard]] std::string readIdentifier() {
		skipWsAndComments();
		const size_t start = pos_;
		while ( !eof() ) {
			const unsigned char c = static_cast<unsigned char>( src_[pos_] );
			if ( std::isalnum( c ) || c == '_' || c == ':' || c == '.' || c == '-' ) {
				++pos_;
			} else {
				break;
			}
		}
		return std::string( src_.substr( start, pos_ - start ) );
	}

	[[nodiscard]] bool readNumber( double& out ) {
		skipWsAndComments();
		const size_t start = pos_;
		while ( !eof() ) {
			const char c = src_[pos_];
			if ( ( c >= '0' && c <= '9' ) || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E' ) {
				++pos_;
			} else {
				break;
			}
		}
		if ( pos_ == start ) {
			return false;
		}
		return parseDoubleToken( src_.substr( start, pos_ - start ), out );
	}

	void skipBalanced( char openCh, char closeCh ) {
		skipWsAndComments();
		if ( eof() || src_[pos_] != openCh ) {
			return;
		}
		int depth = 0;
		while ( !eof() ) {
			const char c = src_[pos_++];
			if ( c == '"' ) {
				while ( !eof() ) {
					const char sc = src_[pos_++];
					if ( sc == '\\' && !eof() ) {
						++pos_;
					} else if ( sc == '"' ) {
						break;
					}
				}
			} else if ( c == openCh ) {
				++depth;
			} else if ( c == closeCh ) {
				--depth;
				if ( depth <= 0 ) {
					break;
				}
			}
		}
	}

	[[nodiscard]] bool readTuple( std::vector<double>& vals ) {
		vals.clear();
		skipWsAndComments();
		if ( eof() || src_[pos_] != '(' ) {
			return false;
		}
		++pos_;
		while ( !eof() ) {
			skipWsAndComments();
			if ( !eof() && src_[pos_] == ')' ) {
				++pos_;
				return true;
			}
			double v = 0.0;
			if ( !readNumber( v ) ) {
				return false;
			}
			vals.push_back( v );
			skipWsAndComments();
			if ( !eof() && src_[pos_] == ',' ) {
				++pos_;
			}
		}
		return false;
	}

	[[nodiscard]] bool readVec3Array( std::vector<V3>& out ) {
		out.clear();
		skipWsAndComments();
		if ( eof() || src_[pos_] != '[' ) {
			return false;
		}
		++pos_;
		std::vector<double> tup;
		while ( !eof() ) {
			skipWsAndComments();
			if ( !eof() && src_[pos_] == ']' ) {
				++pos_;
				return true;
			}
			if ( !readTuple( tup ) || tup.size() < 3u ) {
				return false;
			}
			out.push_back( simd_make_float3( static_cast<float>( tup[0] ), static_cast<float>( tup[1] ),
											 static_cast<float>( tup[2] ) ) );
			skipWsAndComments();
			if ( !eof() && src_[pos_] == ',' ) {
				++pos_;
			}
		}
		return false;
	}

	[[nodiscard]] bool readVec2Array( std::vector<V2>& out ) {
		out.clear();
		skipWsAndComments();
		if ( eof() || src_[pos_] != '[' ) {
			return false;
		}
		++pos_;
		std::vector<double> tup;
		while ( !eof() ) {
			skipWsAndComments();
			if ( !eof() && src_[pos_] == ']' ) {
				++pos_;
				return true;
			}
			if ( !readTuple( tup ) || tup.size() < 2u ) {
				return false;
			}
			out.push_back( simd_make_float2( static_cast<float>( tup[0] ), static_cast<float>( tup[1] ) ) );
			skipWsAndComments();
			if ( !eof() && src_[pos_] == ',' ) {
				++pos_;
			}
		}
		return false;
	}

	[[nodiscard]] bool readIntArray( std::vector<int32_t>& out ) {
		out.clear();
		skipWsAndComments();
		if ( eof() || src_[pos_] != '[' ) {
			return false;
		}
		++pos_;
		while ( !eof() ) {
			skipWsAndComments();
			if ( !eof() && src_[pos_] == ']' ) {
				++pos_;
				return true;
			}
			double d = 0.0;
			if ( !readNumber( d ) ) {
				return false;
			}
			out.push_back( static_cast<int32_t>( std::llround( d ) ) );
			skipWsAndComments();
			if ( !eof() && src_[pos_] == ',' ) {
				++pos_;
			}
		}
		return false;
	}

	[[nodiscard]] bool readFloatArray( std::vector<float>& out ) {
		out.clear();
		skipWsAndComments();
		if ( eof() || src_[pos_] != '[' ) {
			return false;
		}
		++pos_;
		while ( !eof() ) {
			skipWsAndComments();
			if ( !eof() && src_[pos_] == ']' ) {
				++pos_;
				return true;
			}
			double d = 0.0;
			if ( !readNumber( d ) ) {
				return false;
			}
			out.push_back( static_cast<float>( d ) );
			skipWsAndComments();
			if ( !eof() && src_[pos_] == ',' ) {
				++pos_;
			}
		}
		return false;
	}

	[[nodiscard]] bool readMatrix4d( M4& out ) {
		skipWsAndComments();
		if ( eof() || src_[pos_] != '(' ) {
			return false;
		}
		++pos_;
		std::array<std::array<float, 4>, 4> rows{};
		std::vector<double> row;
		for ( size_t r = 0u; r < 4u; ++r ) {
			skipWsAndComments();
			if ( !readTuple( row ) || row.size() != 4u ) {
				return false;
			}
			for ( size_t c = 0u; c < 4u; ++c ) {
				rows[r][c] = static_cast<float>( row[c] );
			}
			skipWsAndComments();
			if ( !eof() && src_[pos_] == ',' ) {
				++pos_;
			}
		}
		skipWsAndComments();
		if ( !eof() && src_[pos_] == ')' ) {
			++pos_;
		}
		// USD matrices are row-vector (v * M): translation is in row 3 -> transpose into column-vector M4!
		for ( size_t c = 0u; c < 4u; ++c ) {
			out.columns[c] = simd_make_float4( rows[c][0], rows[c][1], rows[c][2], rows[c][3] );
		}
		return true;
	}

	void skipValueUntilNewlineOrDelimiter() {
		skipWsAndComments();
		if ( eof() ) {
			return;
		}
		const char c = peek();
		if ( c == '[' ) {
			skipBalanced( '[', ']' );
		} else if ( c == '(' ) {
			skipBalanced( '(', ')' );
		} else if ( c == '{' ) {
			skipBalanced( '{', '}' );
		} else if ( c == '"' ) {
			(void)readQuotedString();
		} else if ( c == '<' ) {
			(void)readAnglePath();
		} else if ( c == '@' ) {
			(void)readAssetPath();
		} else {
			while ( !eof() && src_[pos_] != '\n' && src_[pos_] != '}' && src_[pos_] != ';' ) {
				++pos_;
			}
		}
		skipWsAndComments();
		if ( !eof() && peek() == '(' ) {
			skipBalanced( '(', ')' );
		}
	}

	[[nodiscard]] ImportResult<engine::fx::Unit> parsePrimBody( size_t primIdx,
																std::vector<UsdPrimStaging>& prims,
																uint32_t depth ) {
		if ( depth > maxDepth_ ) {
			return importErr<engine::fx::Unit>( ImportErrorCode::NestingDepthExceeded, ImportFormat::UsdAscii,
												pos_, prims[primIdx].path, "USDA nesting depth exceeded" );
		}
		while ( !eof() ) {
			skipWsAndComments();
			if ( eof() ) {
				return importErr<engine::fx::Unit>( ImportErrorCode::TruncatedData, ImportFormat::UsdAscii, pos_,
													prims[primIdx].path, "unterminated USDA prim block" );
			}
			if ( peek() == '}' ) {
				++pos_;
				return importOk<engine::fx::Unit>( engine::fx::Unit{} );
			}
			const std::string tok = readIdentifier();
			if ( tok.empty() ) {
				++pos_;
				continue;
			}
			if ( tok == "def" || tok == "over" || tok == "class" ) {
				skipWsAndComments();
				std::string childType;
				if ( !eof() && peek() != '"' ) {
					childType = readIdentifier();
				}
				const std::string childName = readQuotedString();
				skipWsAndComments();
				if ( !eof() && peek() == '(' ) {
					skipBalanced( '(', ')' );
				}
				skipWsAndComments();
				if ( eof() || peek() != '{' ) {
					return importErr<engine::fx::Unit>( ImportErrorCode::CorruptData, ImportFormat::UsdAscii,
														pos_, childName, "expected '{' to open USDA prim" );
				}
				++pos_;
				UsdPrimStaging child{};
				child.name = childName;
				child.typeName = childType;
				child.parentPath = prims[primIdx].path;
				child.path = ( child.parentPath == "/" ) ? ( "/" + childName ) : ( child.parentPath + "/" + childName );
				const size_t childIdx = prims.size();
				prims.push_back( std::move( child ) );
				if ( auto r = parsePrimBody( childIdx, prims, depth + 1u ); !r ) {
					return r;
				}
				continue;
			}

			// Optional qualifiers: uniform, custom, varying, prepend, append, delete, add
			std::string typeTok = tok;
			while ( typeTok == "uniform" || typeTok == "custom" || typeTok == "varying" ||
					typeTok == "prepend" || typeTok == "append" || typeTok == "add" || typeTok == "delete" ) {
				typeTok = readIdentifier();
			}
			if ( typeTok == "rel" ) {
				const std::string relName = readIdentifier();
				skipWsAndComments();
				if ( !eof() && peek() == '=' ) {
					++pos_;
					skipWsAndComments();
					std::string target;
					if ( !eof() && peek() == '[' ) {
						++pos_;
						target = readAnglePath();
						while ( !eof() && peek() != ']' ) {
							++pos_;
						}
						if ( !eof() ) {
							++pos_;
						}
					} else if ( !eof() && peek() == '<' ) {
						target = readAnglePath();
					} else {
						skipValueUntilNewlineOrDelimiter();
					}
					if ( relName == "material:binding" && !target.empty() ) {
						prims[primIdx].materialBindingPath = target;
					}
				}
				continue;
			}

			// Handle type array suffix `[]` (e.g. `point3f[]`)
			skipWsAndComments();
			if ( !eof() && peek() == '[' ) {
				++pos_;
				if ( !eof() && peek() == ']' ) {
					++pos_;
					typeTok += "[]";
				}
			}
			const std::string attrName = readIdentifier();
			skipWsAndComments();
			// Skip optional attribute metadata `(interpolation = "vertex")` before `=` or newline
			if ( !eof() && peek() == '(' ) {
				skipBalanced( '(', ')' );
				skipWsAndComments();
			}
			if ( eof() || peek() != '=' ) {
				continue;
			}
			++pos_;
			skipWsAndComments();

			// If `.timeSamples = { t0: val, ... }`, step into first sample value!
			const bool isTimeSamples =
				( attrName.size() > 12u && attrName.substr( attrName.size() - 12u ) == ".timeSamples" );
			std::string cleanAttr = isTimeSamples ? attrName.substr( 0u, attrName.size() - 12u ) : attrName;
			bool enteredTimeSamples = false;
			if ( isTimeSamples && !eof() && peek() == '{' ) {
				++pos_;
				skipWsAndComments();
				double sampleTime = 0.0;
				(void)readNumber( sampleTime );
				skipWsAndComments();
				if ( !eof() && peek() == ':' ) {
					++pos_;
				}
				skipWsAndComments();
				enteredTimeSamples = true;
			}

			UsdPrimStaging& cur = prims[primIdx];
			if ( cleanAttr == "points" ) {
				(void)readVec3Array( cur.points );
			} else if ( cleanAttr == "normals" ) {
				(void)readVec3Array( cur.normals );
			} else if ( cleanAttr == "extent" ) {
				(void)readVec3Array( cur.extent );
			} else if ( cleanAttr == "faceVertexCounts" ) {
				(void)readIntArray( cur.faceVertexCounts );
			} else if ( cleanAttr == "faceVertexIndices" ) {
				(void)readIntArray( cur.faceVertexIndices );
			} else if ( cleanAttr == "curveVertexCounts" ) {
				(void)readIntArray( cur.curveVertexCounts );
			} else if ( cleanAttr == "widths" ) {
				(void)readFloatArray( cur.widths );
			} else if ( cleanAttr == "knots" ) {
				(void)readFloatArray( cur.knots );
			} else if ( cleanAttr == "primvars:st" || cleanAttr == "primvars:uv" ) {
				(void)readVec2Array( cur.uvs );
			} else if ( cleanAttr == "primvars:st:indices" || cleanAttr == "primvars:uv:indices" ) {
				(void)readIntArray( cur.uvIndices );
			} else if ( cleanAttr == "basis" ) {
				cur.basis = readQuotedString();
			} else if ( cleanAttr == "wrap" ) {
				cur.periodic = ( readQuotedString() == "periodic" );
			} else if ( cleanAttr == "info:id" ) {
				cur.shaderId = readQuotedString();
			} else if ( cleanAttr == "inputs:file" ) {
				cur.textureFile = readAssetPath();
			} else if ( cleanAttr == "inputs:diffuseColor" ) {
				std::vector<double> t;
				if ( readTuple( t ) && t.size() >= 3u ) {
					cur.diffuseColor = simd_make_float3( static_cast<float>( t[0] ), static_cast<float>( t[1] ),
														 static_cast<float>( t[2] ) );
					cur.hasDiffuseColor = true;
				}
			} else if ( cleanAttr == "inputs:emissiveColor" ) {
				std::vector<double> t;
				if ( readTuple( t ) && t.size() >= 3u ) {
					cur.emissive = simd_make_float3( static_cast<float>( t[0] ), static_cast<float>( t[1] ),
													 static_cast<float>( t[2] ) );
					cur.hasEmissive = true;
				}
			} else if ( cleanAttr == "inputs:metallic" ) {
				double v = 0.0;
				if ( readNumber( v ) ) {
					cur.metallic = static_cast<float>( v );
					cur.hasMetallic = true;
				}
			} else if ( cleanAttr == "inputs:roughness" ) {
				double v = 0.0;
				if ( readNumber( v ) ) {
					cur.roughness = static_cast<float>( v );
					cur.hasRoughness = true;
				}
			} else if ( cleanAttr == "inputs:clearcoat" ) {
				double v = 0.0;
				if ( readNumber( v ) ) {
					cur.clearcoat = static_cast<float>( v );
					cur.hasClearcoat = true;
				}
			} else if ( cleanAttr == "inputs:clearcoatRoughness" ) {
				double v = 0.0;
				if ( readNumber( v ) ) {
					cur.clearcoatRoughness = static_cast<float>( v );
				}
			} else if ( cleanAttr == "inputs:ior" ) {
				double v = 0.0;
				if ( readNumber( v ) ) {
					cur.ior = static_cast<float>( v );
					cur.hasIor = true;
				}
			} else if ( cleanAttr == "inputs:opacity" ) {
				double v = 0.0;
				if ( readNumber( v ) ) {
					cur.opacity = static_cast<float>( v );
				}
			} else if ( cleanAttr == "xformOp:translate" ) {
				std::vector<double> t;
				if ( readTuple( t ) && t.size() >= 3u ) {
					cur.translate = simd_make_float3( static_cast<float>( t[0] ), static_cast<float>( t[1] ),
													  static_cast<float>( t[2] ) );
					cur.hasTranslate = true;
				}
			} else if ( cleanAttr == "xformOp:scale" ) {
				std::vector<double> t;
				if ( readTuple( t ) && t.size() >= 3u ) {
					cur.scale = simd_make_float3( static_cast<float>( t[0] ), static_cast<float>( t[1] ),
												  static_cast<float>( t[2] ) );
					cur.hasScale = true;
				}
			} else if ( cleanAttr == "xformOp:rotateXYZ" ) {
				std::vector<double> t;
				if ( readTuple( t ) && t.size() >= 3u ) {
					cur.orient = eulerXyzDegToQuat( static_cast<float>( t[0] ), static_cast<float>( t[1] ),
													static_cast<float>( t[2] ) );
					cur.hasOrient = true;
				}
			} else if ( cleanAttr == "xformOp:orient" ) {
				std::vector<double> t;
				if ( readTuple( t ) && t.size() >= 4u ) {
					// USD quaternion order is (w, x, y, z)!
					cur.orient = simd_make_float4( static_cast<float>( t[1] ), static_cast<float>( t[2] ),
												   static_cast<float>( t[3] ), static_cast<float>( t[0] ) );
					cur.hasOrient = true;
				}
			} else if ( cleanAttr == "xformOp:transform" ) {
				if ( readMatrix4d( cur.explicitMatrix ) ) {
					cur.hasExplicitMatrix = true;
				}
			} else {
				skipValueUntilNewlineOrDelimiter();
			}

			if ( enteredTimeSamples ) {
				int depthBrace = 1;
				while ( !eof() && depthBrace > 0 ) {
					const char ch = src_[pos_++];
					if ( ch == '{' ) {
						++depthBrace;
					} else if ( ch == '}' ) {
						--depthBrace;
					}
				}
			} else {
				skipWsAndComments();
				if ( !eof() && peek() == '(' ) {
					skipBalanced( '(', ')' );
				}
			}
		}
		return importOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

public:
	UsdaParser( std::string_view src, uint32_t maxDepth ) noexcept : src_( src ), maxDepth_( maxDepth ) {}

	[[nodiscard]] ImportResult<ImportedScene> parse( const StandardAssetImportersConfig& cfg ) {
		if ( src_.size() < 5u || src_.substr( 0u, 5u ) != "#usda" ) {
			return importErr<ImportedScene>( ImportErrorCode::BadMagic, ImportFormat::UsdAscii, 0u, "header",
											 "USDA file missing '#usda' header" );
		}
		// Extract version string on first line.
		const size_t eol = src_.find( '\n' );
		std::string version = "1.0";
		if ( eol != std::string_view::npos && eol > 6u ) {
			version = std::string( src_.substr( 6u, eol - 6u ) );
			while ( !version.empty() && ( version.back() == '\r' || version.back() == ' ' ) ) {
				version.pop_back();
			}
		}
		pos_ = ( eol == std::string_view::npos ) ? src_.size() : ( eol + 1u );

		skipWsAndComments();
		if ( !eof() && peek() == '(' ) {
			skipBalanced( '(', ')' );
		}

		std::vector<UsdPrimStaging> prims;
		UsdPrimStaging root{};
		root.path = "/";
		root.name = "/";
		prims.push_back( std::move( root ) );

		while ( !eof() ) {
			skipWsAndComments();
			if ( eof() ) {
				break;
			}
			const std::string kw = readIdentifier();
			if ( kw == "def" || kw == "over" || kw == "class" ) {
				skipWsAndComments();
				std::string primType;
				if ( !eof() && peek() != '"' ) {
					primType = readIdentifier();
				}
				const std::string primName = readQuotedString();
				skipWsAndComments();
				if ( !eof() && peek() == '(' ) {
					skipBalanced( '(', ')' );
				}
				skipWsAndComments();
				if ( eof() || peek() != '{' ) {
					return importErr<ImportedScene>( ImportErrorCode::CorruptData, ImportFormat::UsdAscii,
														pos_, primName, "expected '{' after USDA prim declaration" );
				}
				++pos_;
				UsdPrimStaging p{};
				p.name = primName;
				p.typeName = primType;
				p.parentPath = "/";
				p.path = "/" + primName;
				const size_t idx = prims.size();
				prims.push_back( std::move( p ) );
				if ( auto r = parsePrimBody( idx, prims, 1u ); !r ) {
					return importErr<ImportedScene>( std::move( r ).error() );
				}
			} else if ( kw.empty() ) {
				++pos_;
			} else {
				skipValueUntilNewlineOrDelimiter();
			}
		}
		return buildSceneFromUsdPrims( prims, cfg, ImportFormat::UsdAscii, version );
	}
};

// ----------------------------------------------------------------------------
// B2: Binary USD Crate (.usdc) Container Parser (OpenUSD v0.4 - v0.10)
// ----------------------------------------------------------------------------

namespace crate {

inline constexpr uint64_t kRepIsArrayBit = 1ull << 63u;
inline constexpr uint64_t kRepIsInlinedBit = 1ull << 62u;
inline constexpr uint64_t kRepIsCompressedBit = 1ull << 61u;
inline constexpr uint64_t kRepPayloadMask = 0x0000FFFFFFFFFFFFull;

enum class CrateTypeEnum : uint8_t {
	Bool = 1u,
	UChar = 2u,
	Int = 3u,
	UInt = 4u,
	Int64 = 5u,
	UInt64 = 6u,
	Half = 7u,
	Float = 8u,
	Double = 9u,
	String = 10u,
	Token = 11u,
	AssetPath = 12u,
	Matrix2d = 13u,
	Matrix3d = 14u,
	Matrix4d = 15u,
	Quatd = 16u,
	Quatf = 17u,
	Quath = 18u,
	Vec2d = 19u,
	Vec2f = 20u,
	Vec2h = 21u,
	Vec2i = 22u,
	Vec3d = 23u,
	Vec3f = 24u,
	Vec3h = 25u,
	Vec3i = 26u,
	Vec4d = 27u,
	Vec4f = 28u,
	Vec4h = 29u,
	Vec4i = 30u,
	TokenVector = 36u,
	PathListOp = 37u,
	StringListOp = 38u,
	TokenListOp = 39u,
};

struct CrateSection {
	std::string name{};
	uint64_t start = 0u;
	uint64_t size = 0u;
};

struct CrateField {
	uint32_t tokenIndex = 0u;
	uint64_t valueRep = 0u;
};

struct CrateSpec {
	uint32_t pathIndex = 0u;
	uint32_t fieldSetIndex = 0u;
	uint32_t specType = 0u; // 1=Attribute, 6=Prim, 7=Relationship, 8=PseudoRoot
};

[[nodiscard]] inline bool readCrateCount( std::span<const uint8_t> bytes, size_t& cursor, bool v07Plus,
										  uint64_t& outCount ) noexcept {
	if ( v07Plus ) {
		if ( cursor + 8u > bytes.size() ) {
			return false;
		}
		outCount = readU64LE( bytes.data() + cursor );
		cursor += 8u;
		return true;
	}
	if ( cursor + 4u > bytes.size() ) {
		return false;
	}
	outCount = readU32LE( bytes.data() + cursor );
	cursor += 4u;
	return true;
}

template <class IntT>
[[nodiscard]] inline bool readCompressedIntBlock( std::span<const uint8_t> bytes, size_t& cursor, size_t endPos,
												  size_t count, std::vector<IntT>& out,
												  uint64_t maxDecompressedBytes ) {
	if ( cursor + 8u > endPos ) {
		return false;
	}
	const uint64_t compSize = readU64LE( bytes.data() + cursor );
	cursor += 8u;
	if ( compSize > endPos - cursor ) {
		return false;
	}
	const bool ok = decodeUsdCompressedInts<IntT>( bytes.subspan( cursor, static_cast<size_t>( compSize ) ),
												   count, out, maxDecompressedBytes );
	cursor += static_cast<size_t>( compSize );
	return ok;
}

[[nodiscard]] inline bool decodeCrateFloatScalar( uint64_t rep, std::span<const uint8_t> bytes,
												  float& out ) noexcept {
	const uint8_t ty = static_cast<uint8_t>( ( rep >> 48u ) & 0xFFu );
	const bool isArray = ( rep & kRepIsArrayBit ) != 0u;
	const bool isInlined = ( rep & kRepIsInlinedBit ) != 0u;
	const uint64_t payload = rep & kRepPayloadMask;
	if ( isArray ) {
		return false;
	}
	if ( ty == static_cast<uint8_t>( CrateTypeEnum::Float ) ) {
		if ( isInlined ) {
			const uint32_t bits = static_cast<uint32_t>( payload & 0xFFFFFFFFu );
			std::memcpy( &out, &bits, sizeof( out ) );
			return true;
		}
		if ( payload + 4u <= bytes.size() ) {
			out = readF32LE( bytes.data() + payload );
			return true;
		}
	} else if ( ty == static_cast<uint8_t>( CrateTypeEnum::Double ) ) {
		if ( isInlined ) {
			const uint32_t bits = static_cast<uint32_t>( payload & 0xFFFFFFFFu );
			float f = 0.f;
			std::memcpy( &f, &bits, sizeof( f ) );
			out = f;
			return true;
		}
		if ( payload + 8u <= bytes.size() ) {
			out = static_cast<float>( readF64LE( bytes.data() + payload ) );
			return true;
		}
	} else if ( ty == static_cast<uint8_t>( CrateTypeEnum::Half ) && isInlined ) {
		out = halfToFloat( static_cast<uint16_t>( payload & 0xFFFFu ) );
		return true;
	}
	return false;
}

[[nodiscard]] inline bool decodeCrateVec3Scalar( uint64_t rep, std::span<const uint8_t> bytes,
												 V3& out ) noexcept {
	const uint8_t ty = static_cast<uint8_t>( ( rep >> 48u ) & 0xFFu );
	const bool isArray = ( rep & kRepIsArrayBit ) != 0u;
	const bool isInlined = ( rep & kRepIsInlinedBit ) != 0u;
	const uint64_t payload = rep & kRepPayloadMask;
	if ( isArray ) {
		return false;
	}
	if ( ty == static_cast<uint8_t>( CrateTypeEnum::Vec3f ) ) {
		if ( isInlined ) {
			const int8_t x = static_cast<int8_t>( payload & 0xFFu );
			const int8_t y = static_cast<int8_t>( ( payload >> 8u ) & 0xFFu );
			const int8_t z = static_cast<int8_t>( ( payload >> 16u ) & 0xFFu );
			out = simd_make_float3( float( x ), float( y ), float( z ) );
			return true;
		}
		if ( payload + 12u <= bytes.size() ) {
			out = simd_make_float3( readF32LE( bytes.data() + payload ),
									readF32LE( bytes.data() + payload + 4u ),
									readF32LE( bytes.data() + payload + 8u ) );
			return true;
		}
	} else if ( ty == static_cast<uint8_t>( CrateTypeEnum::Vec3d ) ) {
		if ( isInlined ) {
			const int8_t x = static_cast<int8_t>( payload & 0xFFu );
			const int8_t y = static_cast<int8_t>( ( payload >> 8u ) & 0xFFu );
			const int8_t z = static_cast<int8_t>( ( payload >> 16u ) & 0xFFu );
			out = simd_make_float3( float( x ), float( y ), float( z ) );
			return true;
		}
		if ( payload + 24u <= bytes.size() ) {
			out = simd_make_float3( static_cast<float>( readF64LE( bytes.data() + payload ) ),
									static_cast<float>( readF64LE( bytes.data() + payload + 8u ) ),
									static_cast<float>( readF64LE( bytes.data() + payload + 16u ) ) );
			return true;
		}
	}
	return false;
}

[[nodiscard]] inline bool decodeCrateTokenOrString( uint64_t rep, const std::vector<std::string>& tokens,
													const std::vector<uint32_t>& strings,
													std::string& out ) {
	const uint8_t ty = static_cast<uint8_t>( ( rep >> 48u ) & 0xFFu );
	const bool isInlined = ( rep & kRepIsInlinedBit ) != 0u;
	const uint64_t payload = rep & kRepPayloadMask;
	if ( !isInlined ) {
		return false;
	}
	if ( ty == static_cast<uint8_t>( CrateTypeEnum::Token ) ||
		 ty == static_cast<uint8_t>( CrateTypeEnum::AssetPath ) ) {
		if ( payload < tokens.size() ) {
			out = tokens[static_cast<size_t>( payload )];
			return true;
		}
	} else if ( ty == static_cast<uint8_t>( CrateTypeEnum::String ) ) {
		if ( payload < strings.size() && strings[static_cast<size_t>( payload )] < tokens.size() ) {
			out = tokens[strings[static_cast<size_t>( payload )]];
			return true;
		}
	}
	return false;
}

[[nodiscard]] inline bool decodeCrateVec3Array( uint64_t rep, std::span<const uint8_t> bytes, bool v07Plus,
												uint64_t maxDecompressedBytes, std::vector<V3>& out ) {
	out.clear();
	const uint8_t ty = static_cast<uint8_t>( ( rep >> 48u ) & 0xFFu );
	const bool isArray = ( rep & kRepIsArrayBit ) != 0u;
	const bool isInlined = ( rep & kRepIsInlinedBit ) != 0u;
	const bool isCompressed = ( rep & kRepIsCompressedBit ) != 0u;
	const uint64_t offset = rep & kRepPayloadMask;
	if ( !isArray || isInlined || offset >= bytes.size() ) {
		return false;
	}
	size_t cur = static_cast<size_t>( offset );
	uint64_t count = 0u;
	if ( !readCrateCount( bytes, cur, v07Plus, count ) ) {
		return false;
	}
	if ( count == 0u ) {
		return true;
	}
	const bool isDouble = ( ty == static_cast<uint8_t>( CrateTypeEnum::Vec3d ) );
	if ( ty != static_cast<uint8_t>( CrateTypeEnum::Vec3f ) && !isDouble ) {
		return false;
	}
	const size_t elemBytes = isDouble ? 24u : 12u;
	if ( count > bytes.size() && !isCompressed ) {
		return false;
	}
	const size_t rawBytes = static_cast<size_t>( count ) * elemBytes;
	if ( maxDecompressedBytes > 0u && rawBytes > maxDecompressedBytes ) {
		return false;
	}

	std::vector<uint8_t> decompBuf;
	const uint8_t* ptr = nullptr;
	if ( isCompressed ) {
		if ( cur + 8u > bytes.size() ) {
			return false;
		}
		const uint64_t compSz = readU64LE( bytes.data() + cur );
		cur += 8u;
		if ( compSz > bytes.size() - cur ) {
			return false;
		}
		if ( !decompressUsdFast( bytes.subspan( cur, static_cast<size_t>( compSz ) ), decompBuf, rawBytes,
								 maxDecompressedBytes ) ) {
			return false;
		}
		ptr = decompBuf.data();
	} else {
		if ( rawBytes > bytes.size() - cur ) {
			return false;
		}
		ptr = bytes.data() + cur;
	}
	out.resize( static_cast<size_t>( count ) );
	for ( size_t i = 0u; i < static_cast<size_t>( count ); ++i ) {
		const uint8_t* ep = ptr + i * elemBytes;
		if ( isDouble ) {
			out[i] = simd_make_float3( static_cast<float>( readF64LE( ep ) ),
									   static_cast<float>( readF64LE( ep + 8u ) ),
									   static_cast<float>( readF64LE( ep + 16u ) ) );
		} else {
			out[i] = simd_make_float3( readF32LE( ep ), readF32LE( ep + 4u ), readF32LE( ep + 8u ) );
		}
	}
	return true;
}

[[nodiscard]] inline bool decodeCrateVec2Array( uint64_t rep, std::span<const uint8_t> bytes, bool v07Plus,
												uint64_t maxDecompressedBytes, std::vector<V2>& out ) {
	out.clear();
	const uint8_t ty = static_cast<uint8_t>( ( rep >> 48u ) & 0xFFu );
	const bool isArray = ( rep & kRepIsArrayBit ) != 0u;
	const bool isInlined = ( rep & kRepIsInlinedBit ) != 0u;
	const bool isCompressed = ( rep & kRepIsCompressedBit ) != 0u;
	const uint64_t offset = rep & kRepPayloadMask;
	if ( !isArray || isInlined || offset >= bytes.size() || ty != static_cast<uint8_t>( CrateTypeEnum::Vec2f ) ) {
		return false;
	}
	size_t cur = static_cast<size_t>( offset );
	uint64_t count = 0u;
	if ( !readCrateCount( bytes, cur, v07Plus, count ) ) {
		return false;
	}
	const size_t rawBytes = static_cast<size_t>( count ) * 8u;
	if ( maxDecompressedBytes > 0u && rawBytes > maxDecompressedBytes ) {
		return false;
	}
	std::vector<uint8_t> decompBuf;
	const uint8_t* ptr = nullptr;
	if ( isCompressed ) {
		if ( cur + 8u > bytes.size() ) {
			return false;
		}
		const uint64_t compSz = readU64LE( bytes.data() + cur );
		cur += 8u;
		if ( compSz > bytes.size() - cur ||
			 !decompressUsdFast( bytes.subspan( cur, static_cast<size_t>( compSz ) ), decompBuf, rawBytes,
								 maxDecompressedBytes ) ) {
			return false;
		}
		ptr = decompBuf.data();
	} else {
		if ( rawBytes > bytes.size() - cur ) {
			return false;
		}
		ptr = bytes.data() + cur;
	}
	out.resize( static_cast<size_t>( count ) );
	for ( size_t i = 0u; i < static_cast<size_t>( count ); ++i ) {
		out[i] = simd_make_float2( readF32LE( ptr + i * 8u ), readF32LE( ptr + i * 8u + 4u ) );
	}
	return true;
}

[[nodiscard]] inline bool decodeCrateIntArray( uint64_t rep, std::span<const uint8_t> bytes, bool v07Plus,
											   uint64_t maxDecompressedBytes, std::vector<int32_t>& out ) {
	out.clear();
	const uint8_t ty = static_cast<uint8_t>( ( rep >> 48u ) & 0xFFu );
	const bool isArray = ( rep & kRepIsArrayBit ) != 0u;
	const bool isInlined = ( rep & kRepIsInlinedBit ) != 0u;
	const bool isCompressed = ( rep & kRepIsCompressedBit ) != 0u;
	const uint64_t offset = rep & kRepPayloadMask;
	if ( !isArray || isInlined || offset >= bytes.size() ) {
		return false;
	}
	if ( ty != static_cast<uint8_t>( CrateTypeEnum::Int ) &&
		 ty != static_cast<uint8_t>( CrateTypeEnum::UInt ) ) {
		return false;
	}
	size_t cur = static_cast<size_t>( offset );
	uint64_t count = 0u;
	if ( !readCrateCount( bytes, cur, v07Plus, count ) ) {
		return false;
	}
	if ( count == 0u ) {
		return true;
	}
	if ( isCompressed ) {
		return readCompressedIntBlock<int32_t>( bytes, cur, bytes.size(), static_cast<size_t>( count ), out,
												maxDecompressedBytes );
	}
	const size_t rawBytes = static_cast<size_t>( count ) * 4u;
	if ( rawBytes > bytes.size() - cur ) {
		return false;
	}
	out.resize( static_cast<size_t>( count ) );
	for ( size_t i = 0u; i < static_cast<size_t>( count ); ++i ) {
		out[i] = readI32LE( bytes.data() + cur + i * 4u );
	}
	return true;
}

[[nodiscard]] inline bool decodeCrateFloatArray( uint64_t rep, std::span<const uint8_t> bytes, bool v07Plus,
												 uint64_t maxDecompressedBytes, std::vector<float>& out ) {
	out.clear();
	const uint8_t ty = static_cast<uint8_t>( ( rep >> 48u ) & 0xFFu );
	const bool isArray = ( rep & kRepIsArrayBit ) != 0u;
	const bool isInlined = ( rep & kRepIsInlinedBit ) != 0u;
	const bool isCompressed = ( rep & kRepIsCompressedBit ) != 0u;
	const uint64_t offset = rep & kRepPayloadMask;
	if ( !isArray || isInlined || offset >= bytes.size() ||
		 ( ty != static_cast<uint8_t>( CrateTypeEnum::Float ) &&
		   ty != static_cast<uint8_t>( CrateTypeEnum::Double ) ) ) {
		return false;
	}
	size_t cur = static_cast<size_t>( offset );
	uint64_t count = 0u;
	if ( !readCrateCount( bytes, cur, v07Plus, count ) ) {
		return false;
	}
	if ( count == 0u ) {
		return true;
	}
	const bool isDouble = ( ty == static_cast<uint8_t>( CrateTypeEnum::Double ) );
	if ( isCompressed ) {
		if ( cur >= bytes.size() ) {
			return false;
		}
		const char mode = static_cast<char>( bytes[cur++] );
		if ( mode == 'i' ) {
			std::vector<int32_t> ints;
			if ( !readCompressedIntBlock<int32_t>( bytes, cur, bytes.size(), static_cast<size_t>( count ), ints,
												   maxDecompressedBytes ) ) {
				return false;
			}
			out.resize( ints.size() );
			for ( size_t i = 0u; i < ints.size(); ++i ) {
				out[i] = static_cast<float>( ints[i] );
			}
			return true;
		}
		if ( mode == 't' ) {
			if ( cur + 4u > bytes.size() ) {
				return false;
			}
			const uint32_t lutSize = readU32LE( bytes.data() + cur );
			cur += 4u;
			const size_t lutElemSz = isDouble ? 8u : 4u;
			if ( size_t( lutSize ) * lutElemSz > bytes.size() - cur ) {
				return false;
			}
			std::vector<float> lut( lutSize, 0.f );
			for ( uint32_t i = 0u; i < lutSize; ++i ) {
				lut[i] = isDouble ? static_cast<float>( readF64LE( bytes.data() + cur + size_t( i ) * 8u ) )
								  : readF32LE( bytes.data() + cur + size_t( i ) * 4u );
			}
			cur += size_t( lutSize ) * lutElemSz;
			std::vector<uint32_t> idxs;
			if ( !readCompressedIntBlock<uint32_t>( bytes, cur, bytes.size(), static_cast<size_t>( count ), idxs,
													maxDecompressedBytes ) ) {
				return false;
			}
			out.resize( idxs.size() );
			for ( size_t i = 0u; i < idxs.size(); ++i ) {
				if ( idxs[i] >= lut.size() ) {
					return false;
				}
				out[i] = lut[idxs[i]];
			}
			return true;
		}
		return false;
	}
	const size_t elemSz = isDouble ? 8u : 4u;
	const size_t rawBytes = static_cast<size_t>( count ) * elemSz;
	if ( rawBytes > bytes.size() - cur ) {
		return false;
	}
	out.resize( static_cast<size_t>( count ) );
	for ( size_t i = 0u; i < static_cast<size_t>( count ); ++i ) {
		out[i] = isDouble ? static_cast<float>( readF64LE( bytes.data() + cur + i * 8u ) )
						  : readF32LE( bytes.data() + cur + i * 4u );
	}
	return true;
}

[[nodiscard]] inline bool decodeCratePathListOpFirstTarget( uint64_t rep, std::span<const uint8_t> bytes,
															const std::vector<std::string>& paths,
															std::string& outTarget ) {
	const uint8_t ty = static_cast<uint8_t>( ( rep >> 48u ) & 0xFFu );
	const bool isInlined = ( rep & kRepIsInlinedBit ) != 0u;
	const uint64_t offset = rep & kRepPayloadMask;
	if ( ty != static_cast<uint8_t>( CrateTypeEnum::PathListOp ) || isInlined || offset >= bytes.size() ) {
		return false;
	}
	size_t cur = static_cast<size_t>( offset );
	const uint8_t flags = bytes[cur++];
	// OpenUSD ListOp bitflags:
	//   bit 0: isExplicit, bit 1: hasExplicitItems, bit 2: hasAddedItems,
	//   bit 3: hasDeletedItems, bit 4: hasOrderedItems, bit 5: hasPrependedItems, bit 6: hasAppendedItems
	for ( uint32_t bit = 1u; bit <= 6u; ++bit ) {
		if ( ( flags & ( 1u << bit ) ) != 0u ) {
			if ( cur + 8u > bytes.size() ) {
				return false;
			}
			const uint64_t n = readU64LE( bytes.data() + cur );
			cur += 8u;
			if ( n > ( bytes.size() - cur ) / 4u ) {
				return false;
			}
			for ( uint64_t i = 0u; i < n; ++i ) {
				const uint32_t pIdx = readU32LE( bytes.data() + cur + static_cast<size_t>( i ) * 4u );
				if ( outTarget.empty() && pIdx < paths.size() ) {
					outTarget = paths[pIdx];
				}
			}
			cur += static_cast<size_t>( n ) * 4u;
		}
	}
	return !outTarget.empty();
}

[[nodiscard]] inline ImportResult<ImportedScene>
importCrate( std::span<const uint8_t> bytes, const StandardAssetImportersConfig& cfg ) {
	constexpr ImportFormat kFmt = ImportFormat::UsdCrateBinary;
	if ( bytes.size() < 88u ) {
		return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, 0u, "bootstrap",
										 "USDC file smaller than 88-byte bootstrap header" );
	}
	if ( std::memcmp( bytes.data(), "PXR-USDC", 8u ) != 0 ) {
		return importErr<ImportedScene>( ImportErrorCode::BadMagic, kFmt, 0u, "bootstrap",
										 "invalid USDC magic (expected 'PXR-USDC')" );
	}
	const uint8_t verMajor = bytes[8];
	const uint8_t verMinor = bytes[9];
	const uint8_t verPatch = bytes[10];
	const std::string versionStr =
		std::to_string( verMajor ) + "." + std::to_string( verMinor ) + "." + std::to_string( verPatch );
	const bool v04Plus = ( verMajor > 0u || verMinor >= 4u );
	const bool v07Plus = ( verMajor > 0u || verMinor >= 7u );
	const int64_t tocOffsetSigned = readI64LE( bytes.data() + 16u );
	if ( tocOffsetSigned < 88 || static_cast<uint64_t>( tocOffsetSigned ) + 8u > bytes.size() ) {
		return importErr<ImportedScene>( ImportErrorCode::CorruptData, kFmt, 16u, "toc",
										 "USDC TOC offset out of bounds" );
	}

	size_t tocCur = static_cast<size_t>( tocOffsetSigned );
	const uint64_t numSections = readU64LE( bytes.data() + tocCur );
	tocCur += 8u;
	if ( numSections > 64u || numSections * 32u > bytes.size() - tocCur ) {
		return importErr<ImportedScene>( ImportErrorCode::CorruptData, kFmt, tocCur, "toc",
										 "USDC TOC section table out of bounds" );
	}

	std::unordered_map<std::string, CrateSection> sections;
	for ( uint64_t s = 0u; s < numSections; ++s ) {
		char nameBuf[17]{};
		std::memcpy( nameBuf, bytes.data() + tocCur, 16u );
		const int64_t secStart = readI64LE( bytes.data() + tocCur + 16u );
		const int64_t secSize = readI64LE( bytes.data() + tocCur + 24u );
		tocCur += 32u;
		if ( secStart < 0 || secSize < 0 || static_cast<uint64_t>( secStart ) > bytes.size() ||
			 static_cast<uint64_t>( secSize ) > bytes.size() - static_cast<uint64_t>( secStart ) ) {
			return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, tocCur - 32u, nameBuf,
											 "USDC section out of file bounds" );
		}
		sections[std::string( nameBuf )] =
			CrateSection{ std::string( nameBuf ), static_cast<uint64_t>( secStart ),
						  static_cast<uint64_t>( secSize ) };
	}

	// 1. TOKENS section
	std::vector<std::string> tokens;
	if ( auto it = sections.find( "TOKENS" ); it != sections.end() ) {
		size_t cur = static_cast<size_t>( it->second.start );
		const size_t end = cur + static_cast<size_t>( it->second.size );
		if ( cur + 8u > end ) {
			return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, cur, "TOKENS",
											 "truncated TOKENS count" );
		}
		const uint64_t numTokens = readU64LE( bytes.data() + cur );
		cur += 8u;
		std::vector<uint8_t> rawTokens;
		if ( v04Plus ) {
			if ( cur + 16u > end ) {
				return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, cur, "TOKENS",
												 "truncated compressed TOKENS header" );
			}
			const uint64_t uncompSz = readU64LE( bytes.data() + cur );
			const uint64_t compSz = readU64LE( bytes.data() + cur + 8u );
			cur += 16u;
			if ( compSz > end - cur ) {
				return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, cur, "TOKENS",
												 "TOKENS compressed payload exceeds section" );
			}
			if ( !decompressUsdFast( bytes.subspan( cur, static_cast<size_t>( compSz ) ), rawTokens,
									 static_cast<size_t>( uncompSz ), cfg.maxDecompressedBytes ) ) {
				return importErr<ImportedScene>( ImportErrorCode::DecompressionError, kFmt, cur, "TOKENS",
												 "LZ4 decompression failed for TOKENS section" );
			}
		} else {
			if ( cur + 8u > end ) {
				return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, cur, "TOKENS",
												 "truncated TOKENS size" );
			}
			const uint64_t uncompSz = readU64LE( bytes.data() + cur );
			cur += 8u;
			if ( uncompSz > end - cur ) {
				return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, cur, "TOKENS",
												 "TOKENS payload exceeds section" );
			}
			rawTokens.assign( bytes.begin() + static_cast<ptrdiff_t>( cur ),
							  bytes.begin() + static_cast<ptrdiff_t>( cur + uncompSz ) );
		}
		tokens.reserve( static_cast<size_t>( numTokens ) );
		size_t tPos = 0u;
		for ( uint64_t i = 0u; i < numTokens; ++i ) {
			const size_t start = tPos;
			while ( tPos < rawTokens.size() && rawTokens[tPos] != 0u ) {
				++tPos;
			}
			tokens.emplace_back( reinterpret_cast<const char*>( rawTokens.data() + start ), tPos - start );
			if ( tPos < rawTokens.size() ) {
				++tPos;
			}
		}
	}

	// 2. STRINGS section
	std::vector<uint32_t> strings;
	if ( auto it = sections.find( "STRINGS" ); it != sections.end() ) {
		size_t cur = static_cast<size_t>( it->second.start );
		const size_t end = cur + static_cast<size_t>( it->second.size );
		if ( cur + 8u <= end ) {
			const uint64_t numStrings = readU64LE( bytes.data() + cur );
			cur += 8u;
			if ( numStrings > ( end - cur ) / 4u ) {
				return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, cur, "STRINGS",
												 "STRINGS exceeds section bounds" );
			}
			strings.resize( static_cast<size_t>( numStrings ) );
			for ( uint64_t i = 0u; i < numStrings; ++i ) {
				strings[static_cast<size_t>( i )] = readU32LE( bytes.data() + cur + static_cast<size_t>( i ) * 4u );
			}
		}
	}

	// 3. FIELDS section
	std::vector<CrateField> fields;
	if ( auto it = sections.find( "FIELDS" ); it != sections.end() ) {
		size_t cur = static_cast<size_t>( it->second.start );
		const size_t end = cur + static_cast<size_t>( it->second.size );
		if ( cur + 8u > end ) {
			return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, cur, "FIELDS",
											 "truncated FIELDS count" );
		}
		const uint64_t numFields = readU64LE( bytes.data() + cur );
		cur += 8u;
		if ( numFields > 0u ) {
			std::vector<uint32_t> tokenIdxs;
			if ( !readCompressedIntBlock<uint32_t>( bytes, cur, end, static_cast<size_t>( numFields ), tokenIdxs,
													cfg.maxDecompressedBytes ) ) {
				return importErr<ImportedScene>( ImportErrorCode::DecompressionError, kFmt, cur, "FIELDS",
												 "failed to decode compressed FIELDS token indices" );
			}
			if ( cur + 8u > end ) {
				return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, cur, "FIELDS",
												 "truncated FIELDS reps size" );
			}
			const uint64_t repsCompSz = readU64LE( bytes.data() + cur );
			cur += 8u;
			if ( repsCompSz > end - cur ) {
				return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, cur, "FIELDS",
												 "FIELDS ValueRep payload exceeds section" );
			}
			std::vector<uint8_t> repsRaw;
			if ( !decompressUsdFast( bytes.subspan( cur, static_cast<size_t>( repsCompSz ) ), repsRaw,
									 static_cast<size_t>( numFields ) * 8u, cfg.maxDecompressedBytes ) ) {
				return importErr<ImportedScene>( ImportErrorCode::DecompressionError, kFmt, cur, "FIELDS",
												 "LZ4 decompression failed for FIELDS ValueReps" );
			}
			fields.resize( static_cast<size_t>( numFields ) );
			for ( size_t i = 0u; i < static_cast<size_t>( numFields ); ++i ) {
				fields[i].tokenIndex = tokenIdxs[i];
				fields[i].valueRep = readU64LE( repsRaw.data() + i * 8u );
			}
		}
	}

	// 4. FIELDSETS section
	std::vector<uint32_t> fieldSetIndices;
	if ( auto it = sections.find( "FIELDSETS" ); it != sections.end() ) {
		size_t cur = static_cast<size_t>( it->second.start );
		const size_t end = cur + static_cast<size_t>( it->second.size );
		if ( cur + 8u > end ) {
			return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, cur, "FIELDSETS",
											 "truncated FIELDSETS count" );
		}
		const uint64_t numFs = readU64LE( bytes.data() + cur );
		cur += 8u;
		if ( numFs > 0u ) {
			if ( !readCompressedIntBlock<uint32_t>( bytes, cur, end, static_cast<size_t>( numFs ),
													fieldSetIndices, cfg.maxDecompressedBytes ) ) {
				return importErr<ImportedScene>( ImportErrorCode::DecompressionError, kFmt, cur, "FIELDSETS",
												 "failed to decode compressed FIELDSETS" );
			}
		}
	}

	// 5. PATHS section (compressed path tree with jumps: -2=leaf, -1=child only, 0=sibling only, >0=both)
	std::vector<std::string> paths;
	if ( auto it = sections.find( "PATHS" ); it != sections.end() ) {
		size_t cur = static_cast<size_t>( it->second.start );
		const size_t end = cur + static_cast<size_t>( it->second.size );
		if ( cur + 8u > end ) {
			return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, cur, "PATHS",
											 "truncated PATHS count" );
		}
		const uint64_t numPaths = readU64LE( bytes.data() + cur );
		cur += 8u;
		if ( numPaths > 0u ) {
			// OpenUSD Crate stores `numPaths` (total) followed by `numEncodedPaths` (tree nodes; typically == numPaths).
			uint64_t numEncoded = numPaths;
			if ( cur + 8u <= end ) {
				const uint64_t maybeEncoded = readU64LE( bytes.data() + cur );
				if ( maybeEncoded == numPaths || ( maybeEncoded > 0u && maybeEncoded <= numPaths ) ) {
					numEncoded = maybeEncoded;
					cur += 8u;
				}
			}
			std::vector<uint32_t> pathIndexes;
			std::vector<int32_t> elemTokenIndexes;
			std::vector<int32_t> jumps;
			if ( !readCompressedIntBlock<uint32_t>( bytes, cur, end, static_cast<size_t>( numEncoded ),
													pathIndexes, cfg.maxDecompressedBytes ) ||
				 !readCompressedIntBlock<int32_t>( bytes, cur, end, static_cast<size_t>( numEncoded ),
												   elemTokenIndexes, cfg.maxDecompressedBytes ) ||
				 !readCompressedIntBlock<int32_t>( bytes, cur, end, static_cast<size_t>( numEncoded ), jumps,
												   cfg.maxDecompressedBytes ) ) {
				return importErr<ImportedScene>( ImportErrorCode::DecompressionError, kFmt, cur, "PATHS",
												 "failed to decode compressed PATHS tree" );
			}
			paths.resize( static_cast<size_t>( numPaths ) );

			struct PathFrame {
				size_t nodeIdx;
				std::string parentPath;
				uint32_t depth;
			};
			std::vector<PathFrame> stack;
			stack.push_back( PathFrame{ 0u, "", 0u } );
			while ( !stack.empty() ) {
				const PathFrame fr = std::move( stack.back() );
				stack.pop_back();
				if ( fr.depth > cfg.maxNestingDepth ) {
					return importErr<ImportedScene>( ImportErrorCode::NestingDepthExceeded, kFmt, 0u, "PATHS",
													 "USDC path tree nesting exceeds max_nesting_depth" );
				}
				size_t idx = fr.nodeIdx;
				while ( idx < static_cast<size_t>( numEncoded ) ) {
					const uint32_t pIdx = pathIndexes[idx];
					const int32_t rawTok = elemTokenIndexes[idx];
					const bool isProp = ( rawTok < 0 );
					const uint32_t tokIdx =
						isProp ? static_cast<uint32_t>( -int64_t( rawTok ) ) : static_cast<uint32_t>( rawTok );
					const std::string elem = ( tokIdx < tokens.size() ) ? tokens[tokIdx] : "";

					std::string fullPath;
					if ( fr.parentPath.empty() ) {
						fullPath = elem.empty() ? "/" : ( "/" + elem );
					} else if ( isProp ) {
						fullPath = ( fr.parentPath == "/" ) ? ( "/." + elem ) : ( fr.parentPath + "." + elem );
					} else {
						fullPath = ( fr.parentPath == "/" ) ? ( "/" + elem ) : ( fr.parentPath + "/" + elem );
					}
					if ( pIdx < paths.size() ) {
						paths[pIdx] = fullPath;
					}

					const int32_t jump = jumps[idx];
					const bool hasChild = ( jump > 0 || jump == -1 );
					const bool hasSibling = ( jump >= 0 );
					if ( hasChild ) {
						stack.push_back( PathFrame{ idx + 1u, fullPath, fr.depth + 1u } );
					}
					if ( !hasSibling ) {
						break;
					}
					const size_t nextSibling = hasChild ? ( idx + static_cast<size_t>( jump ) ) : ( idx + 1u );
					if ( nextSibling <= idx ) {
						return importErr<ImportedScene>( ImportErrorCode::CorruptData, kFmt, 0u, "PATHS",
														 "non-advancing USDC path jump" );
					}
					idx = nextSibling;
				}
			}
		}
	}

	// 6. SPECS section
	std::vector<CrateSpec> specs;
	if ( auto it = sections.find( "SPECS" ); it != sections.end() ) {
		size_t cur = static_cast<size_t>( it->second.start );
		const size_t end = cur + static_cast<size_t>( it->second.size );
		if ( cur + 8u > end ) {
			return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, cur, "SPECS",
											 "truncated SPECS count" );
		}
		const uint64_t numSpecs = readU64LE( bytes.data() + cur );
		cur += 8u;
		if ( numSpecs > 0u ) {
			std::vector<uint32_t> pathIdxs;
			std::vector<uint32_t> fsIdxs;
			std::vector<uint32_t> specTypes;
			if ( !readCompressedIntBlock<uint32_t>( bytes, cur, end, static_cast<size_t>( numSpecs ), pathIdxs,
													cfg.maxDecompressedBytes ) ||
				 !readCompressedIntBlock<uint32_t>( bytes, cur, end, static_cast<size_t>( numSpecs ), fsIdxs,
													cfg.maxDecompressedBytes ) ||
				 !readCompressedIntBlock<uint32_t>( bytes, cur, end, static_cast<size_t>( numSpecs ), specTypes,
													cfg.maxDecompressedBytes ) ) {
				return importErr<ImportedScene>( ImportErrorCode::DecompressionError, kFmt, cur, "SPECS",
												 "failed to decode compressed SPECS" );
			}
			specs.resize( static_cast<size_t>( numSpecs ) );
			for ( size_t i = 0u; i < static_cast<size_t>( numSpecs ); ++i ) {
				specs[i] = CrateSpec{ pathIdxs[i], fsIdxs[i], specTypes[i] };
			}
		}
	}

	// Assemble UsdPrimStaging from Prim, Attribute, and Relationship specs!
	std::vector<UsdPrimStaging> prims;
	std::unordered_map<std::string, size_t> primPathToIdx;
	auto getOrCreatePrim = [&]( const std::string& pPath ) -> UsdPrimStaging& {
		if ( auto it = primPathToIdx.find( pPath ); it != primPathToIdx.end() ) {
			return prims[it->second];
		}
		UsdPrimStaging p{};
		p.path = pPath;
		p.name = leafSdfName( pPath );
		p.parentPath = parentSdfPath( pPath );
		const size_t idx = prims.size();
		primPathToIdx[pPath] = idx;
		prims.push_back( std::move( p ) );
		return prims[idx];
	};

	auto forEachFieldInSet = [&]( uint32_t fsStart, auto&& fn ) {
		for ( size_t i = fsStart; i < fieldSetIndices.size(); ++i ) {
			const uint32_t fIdx = fieldSetIndices[i];
			if ( fIdx == 0xFFFFFFFFu ) {
				break;
			}
			if ( fIdx < fields.size() ) {
				const CrateField& cf = fields[fIdx];
				const std::string_view fname =
					( cf.tokenIndex < tokens.size() ) ? std::string_view( tokens[cf.tokenIndex] ) : "";
				fn( fname, cf.valueRep );
			}
		}
	};

	// Pass 1: Prim specs
	for ( const auto& sp : specs ) {
		if ( sp.specType != 6u || sp.pathIndex >= paths.size() ) {
			continue;
		}
		UsdPrimStaging& prim = getOrCreatePrim( paths[sp.pathIndex] );
		forEachFieldInSet( sp.fieldSetIndex, [&]( std::string_view fname, uint64_t rep ) {
			if ( fname == "typeName" ) {
				(void)decodeCrateTokenOrString( rep, tokens, strings, prim.typeName );
			}
		} );
	}

	// Pass 2: Attribute & Relationship specs
	for ( const auto& sp : specs ) {
		if ( ( sp.specType != 1u && sp.specType != 7u ) || sp.pathIndex >= paths.size() ) {
			continue;
		}
		const std::string& fullPath = paths[sp.pathIndex];
		const size_t dot = fullPath.find( '.' );
		if ( dot == std::string::npos ) {
			continue;
		}
		const std::string ownerPath = fullPath.substr( 0u, dot );
		const std::string_view propName = std::string_view( fullPath ).substr( dot + 1u );
		UsdPrimStaging& prim = getOrCreatePrim( ownerPath );

		forEachFieldInSet( sp.fieldSetIndex, [&]( std::string_view fname, uint64_t rep ) {
			if ( sp.specType == 7u && propName == "material:binding" && fname == "targetPaths" ) {
				(void)decodeCratePathListOpFirstTarget( rep, bytes, paths, prim.materialBindingPath );
				return;
			}
			if ( fname != "default" ) {
				return;
			}
			if ( propName == "points" ) {
				(void)decodeCrateVec3Array( rep, bytes, v07Plus, cfg.maxDecompressedBytes, prim.points );
			} else if ( propName == "normals" ) {
				(void)decodeCrateVec3Array( rep, bytes, v07Plus, cfg.maxDecompressedBytes, prim.normals );
			} else if ( propName == "extent" ) {
				(void)decodeCrateVec3Array( rep, bytes, v07Plus, cfg.maxDecompressedBytes, prim.extent );
			} else if ( propName == "faceVertexCounts" ) {
				(void)decodeCrateIntArray( rep, bytes, v07Plus, cfg.maxDecompressedBytes, prim.faceVertexCounts );
			} else if ( propName == "faceVertexIndices" ) {
				(void)decodeCrateIntArray( rep, bytes, v07Plus, cfg.maxDecompressedBytes,
										   prim.faceVertexIndices );
			} else if ( propName == "curveVertexCounts" ) {
				(void)decodeCrateIntArray( rep, bytes, v07Plus, cfg.maxDecompressedBytes,
										   prim.curveVertexCounts );
			} else if ( propName == "widths" ) {
				(void)decodeCrateFloatArray( rep, bytes, v07Plus, cfg.maxDecompressedBytes, prim.widths );
			} else if ( propName == "knots" ) {
				(void)decodeCrateFloatArray( rep, bytes, v07Plus, cfg.maxDecompressedBytes, prim.knots );
			} else if ( propName == "primvars:st" || propName == "primvars:uv" ) {
				(void)decodeCrateVec2Array( rep, bytes, v07Plus, cfg.maxDecompressedBytes, prim.uvs );
			} else if ( propName == "primvars:st:indices" || propName == "primvars:uv:indices" ) {
				(void)decodeCrateIntArray( rep, bytes, v07Plus, cfg.maxDecompressedBytes, prim.uvIndices );
			} else if ( propName == "basis" ) {
				(void)decodeCrateTokenOrString( rep, tokens, strings, prim.basis );
			} else if ( propName == "wrap" ) {
				std::string w;
				if ( decodeCrateTokenOrString( rep, tokens, strings, w ) ) {
					prim.periodic = ( w == "periodic" );
				}
			} else if ( propName == "info:id" ) {
				(void)decodeCrateTokenOrString( rep, tokens, strings, prim.shaderId );
			} else if ( propName == "inputs:file" ) {
				(void)decodeCrateTokenOrString( rep, tokens, strings, prim.textureFile );
			} else if ( propName == "inputs:diffuseColor" ) {
				if ( decodeCrateVec3Scalar( rep, bytes, prim.diffuseColor ) ) {
					prim.hasDiffuseColor = true;
				}
			} else if ( propName == "inputs:emissiveColor" ) {
				if ( decodeCrateVec3Scalar( rep, bytes, prim.emissive ) ) {
					prim.hasEmissive = true;
				}
			} else if ( propName == "inputs:metallic" ) {
				if ( decodeCrateFloatScalar( rep, bytes, prim.metallic ) ) {
					prim.hasMetallic = true;
				}
			} else if ( propName == "inputs:roughness" ) {
				if ( decodeCrateFloatScalar( rep, bytes, prim.roughness ) ) {
					prim.hasRoughness = true;
				}
			} else if ( propName == "inputs:clearcoat" ) {
				if ( decodeCrateFloatScalar( rep, bytes, prim.clearcoat ) ) {
					prim.hasClearcoat = true;
				}
			} else if ( propName == "inputs:clearcoatRoughness" ) {
				(void)decodeCrateFloatScalar( rep, bytes, prim.clearcoatRoughness );
			} else if ( propName == "inputs:ior" ) {
				if ( decodeCrateFloatScalar( rep, bytes, prim.ior ) ) {
					prim.hasIor = true;
				}
			} else if ( propName == "xformOp:translate" ) {
				if ( decodeCrateVec3Scalar( rep, bytes, prim.translate ) ) {
					prim.hasTranslate = true;
				}
			} else if ( propName == "xformOp:scale" ) {
				if ( decodeCrateVec3Scalar( rep, bytes, prim.scale ) ) {
					prim.hasScale = true;
				}
			}
		} );
	}

	return buildSceneFromUsdPrims( prims, cfg, kFmt, versionStr );
}

} // namespace crate

// ----------------------------------------------------------------------------
// B3: .usdz ZIP Archive Reader (Store Method 0 + Deflate Method 8)
// ----------------------------------------------------------------------------

[[nodiscard]] inline ImportResult<ImportedScene>
importUsdz( std::span<const uint8_t> bytes, const StandardAssetImportersConfig& cfg ) {
	constexpr ImportFormat kFmt = ImportFormat::UsdzArchive;
	if ( bytes.size() < 22u ) {
		return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, 0u, "zip",
										 "USDZ archive smaller than ZIP minimum size" );
	}

	struct ZipEntry {
		std::string name{};
		uint16_t method = 0u;
		uint32_t compSize = 0u;
		uint32_t uncompSize = 0u;
		size_t dataOffset = 0u;
	};
	std::vector<ZipEntry> entries;

	// Locate End of Central Directory (EOCD: 0x06054b50) scanning backwards up to 65557 bytes.
	const size_t minEocdPos = ( bytes.size() > 65557u ) ? ( bytes.size() - 65557u ) : 0u;
	std::optional<size_t> eocdPos;
	for ( size_t p = bytes.size() - 22u;; --p ) {
		if ( readU32LE( bytes.data() + p ) == 0x06054B50u ) {
			eocdPos = p;
			break;
		}
		if ( p == minEocdPos ) {
			break;
		}
	}

	if ( eocdPos.has_value() ) {
		const size_t ep = *eocdPos;
		const uint16_t cdCount = readU16LE( bytes.data() + ep + 10u );
		const uint32_t cdSize = readU32LE( bytes.data() + ep + 12u );
		const uint32_t cdOff = readU32LE( bytes.data() + ep + 16u );
		if ( size_t( cdOff ) > bytes.size() || size_t( cdSize ) > bytes.size() - size_t( cdOff ) ) {
			return importErr<ImportedScene>( ImportErrorCode::CorruptData, kFmt, ep, "zip.eocd",
											 "USDZ ZIP central directory out of bounds" );
		}
		size_t cur = cdOff;
		const size_t cdEnd = size_t( cdOff ) + size_t( cdSize );
		for ( uint16_t i = 0u; i < cdCount && cur + 46u <= cdEnd; ++i ) {
			if ( readU32LE( bytes.data() + cur ) != 0x02014B50u ) {
				return importErr<ImportedScene>( ImportErrorCode::CorruptData, kFmt, cur, "zip.cd",
												 "invalid ZIP central directory entry magic" );
			}
			const uint16_t method = readU16LE( bytes.data() + cur + 10u );
			const uint32_t compSize = readU32LE( bytes.data() + cur + 20u );
			const uint32_t uncompSize = readU32LE( bytes.data() + cur + 24u );
			const uint16_t nameLen = readU16LE( bytes.data() + cur + 28u );
			const uint16_t extraLen = readU16LE( bytes.data() + cur + 30u );
			const uint16_t commentLen = readU16LE( bytes.data() + cur + 32u );
			const uint32_t lfhOff = readU32LE( bytes.data() + cur + 42u );
			cur += 46u;
			if ( size_t( nameLen ) + extraLen + commentLen > cdEnd - cur ) {
				return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, cur, "zip.cd",
												 "truncated ZIP central directory record" );
			}
			std::string name( reinterpret_cast<const char*>( bytes.data() + cur ), nameLen );
			cur += size_t( nameLen ) + extraLen + commentLen;

			if ( size_t( lfhOff ) + 30u > bytes.size() ||
				 readU32LE( bytes.data() + lfhOff ) != 0x04034B50u ) {
				return importErr<ImportedScene>( ImportErrorCode::CorruptData, kFmt, lfhOff, name,
												 "invalid ZIP local file header" );
			}
			const uint16_t lNameLen = readU16LE( bytes.data() + lfhOff + 26u );
			const uint16_t lExtraLen = readU16LE( bytes.data() + lfhOff + 28u );
			const size_t dataOff = size_t( lfhOff ) + 30u + lNameLen + lExtraLen;
			if ( dataOff > bytes.size() || compSize > bytes.size() - dataOff ) {
				return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, dataOff, name,
												 "ZIP entry payload out of bounds" );
			}
			entries.push_back( ZipEntry{ std::move( name ), method, compSize, uncompSize, dataOff } );
		}
	} else {
		return importErr<ImportedScene>( ImportErrorCode::BadMagic, kFmt, 0u, "zip",
										 "USDZ archive missing ZIP End of Central Directory" );
	}

	auto extractEntry = [&]( const ZipEntry& e, std::vector<uint8_t>& out ) -> ImportResult<engine::fx::Unit> {
		if ( cfg.maxDecompressedBytes > 0u && e.uncompSize > cfg.maxDecompressedBytes ) {
			return importErr<engine::fx::Unit>( ImportErrorCode::LimitExceeded, kFmt, e.dataOffset, e.name,
												"USDZ entry exceeds max_decompressed_bytes" );
		}
		const auto slice = bytes.subspan( e.dataOffset, e.compSize );
		if ( e.method == 0u ) {
			out.assign( slice.begin(), slice.end() );
			return importOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
		if ( e.method == 8u ) {
			if ( !inflateBuffer( slice, out, true, e.uncompSize, cfg.maxDecompressedBytes ) ) {
				return importErr<engine::fx::Unit>( ImportErrorCode::DecompressionError, kFmt, e.dataOffset,
													e.name, "ZIP deflate decompression failed" );
			}
			return importOk<engine::fx::Unit>( engine::fx::Unit{} );
		}
		return importErr<engine::fx::Unit>( ImportErrorCode::UnsupportedFormat, kFmt, e.dataOffset, e.name,
											"unsupported ZIP compression method in USDZ" );
	};

	const ZipEntry* rootUsdEntry = nullptr;
	for ( const auto& e : entries ) {
		const std::string low = toLowerAscii( e.name );
		if ( ( low.size() > 5u && low.substr( low.size() - 5u ) == ".usdc" ) ||
			 ( low.size() > 5u && low.substr( low.size() - 5u ) == ".usda" ) ||
			 ( low.size() > 4u && low.substr( low.size() - 4u ) == ".usd" ) ) {
			rootUsdEntry = &e;
			break;
		}
	}
	if ( !rootUsdEntry ) {
		return importErr<ImportedScene>( ImportErrorCode::CorruptData, kFmt, 0u, "usdz",
										 "USDZ archive contains no .usdc/.usda/.usd root layer" );
	}

	std::vector<uint8_t> layerBytes;
	if ( auto r = extractEntry( *rootUsdEntry, layerBytes ); !r ) {
		return importErr<ImportedScene>( std::move( r ).error() );
	}

	ImportResult<ImportedScene> sceneRes =
		( layerBytes.size() >= 8u && std::memcmp( layerBytes.data(), "PXR-USDC", 8u ) == 0 )
			? crate::importCrate( layerBytes, cfg )
			: UsdaParser( std::string_view( reinterpret_cast<const char*>( layerBytes.data() ),
											layerBytes.size() ),
						  cfg.maxNestingDepth )
				  .parse( cfg );
	if ( !sceneRes ) {
		return sceneRes;
	}
	ImportedScene scene = std::move( sceneRes ).value();
	scene.provenance.format = kFmt;
	if ( cfg.computeSha256Provenance ) {
		ImportedDependencyDigest rootDep{};
		rootDep.pathOrUri = rootUsdEntry->name;
		rootDep.role = "usdz_root_layer";
		rootDep.byteSize = static_cast<uint64_t>( layerBytes.size() );
		rootDep.sha256Bytes = computeSha256Bytes( layerBytes );
		rootDep.sha256Hex = sha256BytesToHex( rootDep.sha256Bytes );
		rootDep.embedded = true;
		scene.provenance.dependencies.push_back( std::move( rootDep ) );
	}

	// Extract embedded textures from the USDZ archive into scene.images with color space & SHA-256.
	for ( const auto& e : entries ) {
		if ( &e == rootUsdEntry ) {
			continue;
		}
		const std::string low = toLowerAscii( e.name );
		std::string mime;
		if ( low.ends_with( ".png" ) ) {
			mime = "image/png";
		} else if ( low.ends_with( ".jpg" ) || low.ends_with( ".jpeg" ) ) {
			mime = "image/jpeg";
		} else if ( low.ends_with( ".exr" ) ) {
			mime = "image/x-exr";
		} else if ( low.ends_with( ".ktx2" ) ) {
			mime = "image/ktx2";
		} else if ( low.ends_with( ".webp" ) ) {
			mime = "image/webp";
		} else {
			continue;
		}
		std::vector<uint8_t> imgBytes;
		if ( auto r = extractEntry( e, imgBytes ); !r ) {
			return importErr<ImportedScene>( std::move( r ).error() );
		}
		ImportedEmbeddedImage img{};
		img.name = std::filesystem::path( e.name ).filename().string();
		img.uri = e.name;
		img.mimeType = std::move( mime );
		img.colorSpace = low.ends_with( ".exr" ) ? ImageColorSpace::Linear : ImageColorSpace::Unknown;
		img.bytes = std::move( imgBytes );
		if ( cfg.computeSha256Provenance ) {
			img.contentSha256Bytes = computeSha256Bytes( img.bytes );
			img.contentSha256Hex = sha256BytesToHex( img.contentSha256Bytes );
			ImportedDependencyDigest dep{};
			dep.pathOrUri = e.name;
			dep.role = "usdz_embedded_image";
			dep.byteSize = static_cast<uint64_t>( img.bytes.size() );
			dep.sha256Bytes = img.contentSha256Bytes;
			dep.sha256Hex = img.contentSha256Hex;
			dep.embedded = true;
			scene.provenance.dependencies.push_back( std::move( dep ) );
		}
		const int32_t imgIdx = static_cast<int32_t>( scene.images.size() );
		scene.images.push_back( std::move( img ) );
		for ( auto& mat : scene.materials ) {
			if ( mat.baseColorTexture.imageIndex < 0 && !mat.baseColorTexture.uri.empty() &&
				 ( mat.baseColorTexture.uri == e.name ||
				   std::filesystem::path( mat.baseColorTexture.uri ).filename() ==
					   std::filesystem::path( e.name ).filename() ) ) {
				mat.baseColorTexture.imageIndex = imgIdx;
				mat.baseColorTexture.expectedColorSpace = ImageColorSpace::Srgb;
				if ( scene.images[static_cast<size_t>( imgIdx )].colorSpace == ImageColorSpace::Unknown ) {
					scene.images[static_cast<size_t>( imgIdx )].colorSpace = ImageColorSpace::Srgb;
				}
			}
		}
	}
	recomputeProvenanceDigests( scene, cfg );
	return importOk<ImportedScene>( std::move( scene ) );
}

[[nodiscard]] inline ImportResult<ImportedScene>
importUsda( std::span<const uint8_t> bytes, const StandardAssetImportersConfig& cfg ) {
	UsdaParser parser( std::string_view( reinterpret_cast<const char*>( bytes.data() ), bytes.size() ),
					   cfg.maxNestingDepth );
	return parser.parse( cfg );
}

} // namespace detail::usd

// ============================================================================
// Importer C: Binary (v7.1-v7.7, 32/64-bit + zlib) & ASCII FBX Importer
// ============================================================================

namespace detail::fbx {

enum class FbxPropKind : uint8_t {
	Int = 0u,
	Double = 1u,
	String = 2u,
	IntArray = 3u,
	DoubleArray = 4u,
};

struct FbxProperty {
	FbxPropKind kind = FbxPropKind::Int;
	int64_t intVal = 0;
	double doubleVal = 0.0;
	std::string strVal{};
	std::vector<int64_t> intArr{};
	std::vector<double> doubleArr{};

	[[nodiscard]] double asDouble( double fallback = 0.0 ) const noexcept {
		if ( kind == FbxPropKind::Double ) {
			return doubleVal;
		}
		if ( kind == FbxPropKind::Int ) {
			return static_cast<double>( intVal );
		}
		return fallback;
	}

	[[nodiscard]] int64_t asInt( int64_t fallback = 0 ) const noexcept {
		if ( kind == FbxPropKind::Int ) {
			return intVal;
		}
		if ( kind == FbxPropKind::Double ) {
			return static_cast<int64_t>( std::llround( doubleVal ) );
		}
		return fallback;
	}
};

struct FbxNode {
	std::string name{};
	std::vector<FbxProperty> props{};
	std::vector<FbxNode> children{};

	[[nodiscard]] const FbxNode* findChild( std::string_view childName ) const noexcept {
		for ( const auto& ch : children ) {
			if ( ch.name == childName ) {
				return &ch;
			}
		}
		return nullptr;
	}
};

[[nodiscard]] inline std::string cleanFbxObjectName( std::string_view raw ) {
	// Binary FBX separates object name & class with "\x00\x01"; ASCII FBX uses "Class::Name".
	const size_t nul = raw.find( '\0' );
	if ( nul != std::string_view::npos ) {
		return std::string( raw.substr( 0u, nul ) );
	}
	const size_t sep = raw.find( "::" );
	if ( sep != std::string_view::npos ) {
		return std::string( raw.substr( sep + 2u ) );
	}
	return std::string( raw );
}

[[nodiscard]] inline ImportResult<FbxProperty>
readBinaryFbxProperty( std::span<const uint8_t> bytes, size_t& cursor, size_t limit,
					   const StandardAssetImportersConfig& cfg ) {
	constexpr ImportFormat kFmt = ImportFormat::FbxBinary;
	if ( cursor >= limit ) {
		return importErr<FbxProperty>( ImportErrorCode::TruncatedData, kFmt, cursor, "property",
									   "truncated FBX property type code" );
	}
	const char tc = static_cast<char>( bytes[cursor++] );
	FbxProperty prop{};

	auto need = [&]( size_t n ) noexcept -> bool { return n <= limit - cursor; };

	switch ( tc ) {
		case 'Y':
			if ( !need( 2u ) ) {
				return importErr<FbxProperty>( ImportErrorCode::TruncatedData, kFmt, cursor, "Y", "truncated int16" );
			}
			prop.kind = FbxPropKind::Int;
			prop.intVal = readI16LE( bytes.data() + cursor );
			cursor += 2u;
			return importOk<FbxProperty>( std::move( prop ) );
		case 'C':
			if ( !need( 1u ) ) {
				return importErr<FbxProperty>( ImportErrorCode::TruncatedData, kFmt, cursor, "C", "truncated bool" );
			}
			prop.kind = FbxPropKind::Int;
			prop.intVal = bytes[cursor++];
			return importOk<FbxProperty>( std::move( prop ) );
		case 'I':
			if ( !need( 4u ) ) {
				return importErr<FbxProperty>( ImportErrorCode::TruncatedData, kFmt, cursor, "I", "truncated int32" );
			}
			prop.kind = FbxPropKind::Int;
			prop.intVal = readI32LE( bytes.data() + cursor );
			cursor += 4u;
			return importOk<FbxProperty>( std::move( prop ) );
		case 'L':
			if ( !need( 8u ) ) {
				return importErr<FbxProperty>( ImportErrorCode::TruncatedData, kFmt, cursor, "L", "truncated int64" );
			}
			prop.kind = FbxPropKind::Int;
			prop.intVal = readI64LE( bytes.data() + cursor );
			cursor += 8u;
			return importOk<FbxProperty>( std::move( prop ) );
		case 'F':
			if ( !need( 4u ) ) {
				return importErr<FbxProperty>( ImportErrorCode::TruncatedData, kFmt, cursor, "F", "truncated float" );
			}
			prop.kind = FbxPropKind::Double;
			prop.doubleVal = static_cast<double>( readF32LE( bytes.data() + cursor ) );
			cursor += 4u;
			return importOk<FbxProperty>( std::move( prop ) );
		case 'D':
			if ( !need( 8u ) ) {
				return importErr<FbxProperty>( ImportErrorCode::TruncatedData, kFmt, cursor, "D",
											   "truncated double" );
			}
			prop.kind = FbxPropKind::Double;
			prop.doubleVal = readF64LE( bytes.data() + cursor );
			cursor += 8u;
			return importOk<FbxProperty>( std::move( prop ) );
		case 'S':
		case 'R': {
			if ( !need( 4u ) ) {
				return importErr<FbxProperty>( ImportErrorCode::TruncatedData, kFmt, cursor, "S/R",
											   "truncated string length" );
			}
			const uint32_t len = readU32LE( bytes.data() + cursor );
			cursor += 4u;
			if ( !need( len ) ) {
				return importErr<FbxProperty>( ImportErrorCode::TruncatedData, kFmt, cursor, "S/R",
											   "truncated string bytes" );
			}
			prop.kind = FbxPropKind::String;
			prop.strVal.assign( reinterpret_cast<const char*>( bytes.data() + cursor ), len );
			cursor += len;
			return importOk<FbxProperty>( std::move( prop ) );
		}
		case 'f':
		case 'd':
		case 'l':
		case 'i':
		case 'b':
		case 'c': {
			if ( !need( 12u ) ) {
				return importErr<FbxProperty>( ImportErrorCode::TruncatedData, kFmt, cursor, "array",
											   "truncated FBX array header" );
			}
			const uint32_t arrLen = readU32LE( bytes.data() + cursor );
			const uint32_t encoding = readU32LE( bytes.data() + cursor + 4u );
			const uint32_t compLen = readU32LE( bytes.data() + cursor + 8u );
			cursor += 12u;
			if ( !need( compLen ) ) {
				return importErr<FbxProperty>( ImportErrorCode::TruncatedData, kFmt, cursor, "array",
											   "FBX array payload extends past node end" );
			}
			const size_t elemSz = ( tc == 'd' || tc == 'l' ) ? 8u : ( ( tc == 'f' || tc == 'i' ) ? 4u : 1u );
			if ( uint64_t( arrLen ) > std::numeric_limits<size_t>::max() / elemSz ) {
				return importErr<FbxProperty>( ImportErrorCode::LimitExceeded, kFmt, cursor, "array",
											   "FBX array byte size overflow" );
			}
			const size_t rawBytes = size_t( arrLen ) * elemSz;
			if ( cfg.maxDecompressedBytes > 0u && rawBytes > cfg.maxDecompressedBytes ) {
				return importErr<FbxProperty>( ImportErrorCode::LimitExceeded, kFmt, cursor, "array",
											   "FBX array exceeds max_decompressed_bytes" );
			}
			const auto payload = bytes.subspan( cursor, compLen );
			cursor += compLen;

			std::vector<uint8_t> inflated;
			const uint8_t* rawPtr = nullptr;
			if ( encoding == 0u ) {
				if ( compLen < rawBytes ) {
					return importErr<FbxProperty>( ImportErrorCode::TruncatedData, kFmt, cursor, "array",
												   "uncompressed FBX array shorter than expected" );
				}
				rawPtr = payload.data();
			} else if ( encoding == 1u ) {
				if ( !inflateBuffer( payload, inflated, false, rawBytes, cfg.maxDecompressedBytes ) ) {
					return importErr<FbxProperty>( ImportErrorCode::DecompressionError, kFmt, cursor, "array",
												   "zlib decompression failed for FBX array property" );
				}
				rawPtr = inflated.data();
			} else {
				return importErr<FbxProperty>( ImportErrorCode::CorruptData, kFmt, cursor, "array",
											   "unsupported FBX array encoding" );
			}

			if ( tc == 'd' || tc == 'f' ) {
				prop.kind = FbxPropKind::DoubleArray;
				prop.doubleArr.resize( arrLen );
				for ( uint32_t i = 0u; i < arrLen; ++i ) {
					prop.doubleArr[i] = ( tc == 'd' )
											? readF64LE( rawPtr + size_t( i ) * 8u )
											: static_cast<double>( readF32LE( rawPtr + size_t( i ) * 4u ) );
				}
			} else {
				prop.kind = FbxPropKind::IntArray;
				prop.intArr.resize( arrLen );
				for ( uint32_t i = 0u; i < arrLen; ++i ) {
					if ( tc == 'i' ) {
						prop.intArr[i] = readI32LE( rawPtr + size_t( i ) * 4u );
					} else if ( tc == 'l' ) {
						prop.intArr[i] = readI64LE( rawPtr + size_t( i ) * 8u );
					} else {
						prop.intArr[i] = rawPtr[i];
					}
				}
			}
			return importOk<FbxProperty>( std::move( prop ) );
		}
		default:
			return importErr<FbxProperty>( ImportErrorCode::CorruptData, kFmt, cursor - 1u, "property",
										   "unknown FBX binary property type code" );
	}
}

[[nodiscard]] inline ImportResult<std::optional<FbxNode>>
readBinaryFbxNode( std::span<const uint8_t> bytes, size_t& cursor, size_t parentEnd, bool is64Bit,
				   const StandardAssetImportersConfig& cfg, uint32_t depth ) {
	constexpr ImportFormat kFmt = ImportFormat::FbxBinary;
	if ( depth > cfg.maxNestingDepth ) {
		return importErr<std::optional<FbxNode>>( ImportErrorCode::NestingDepthExceeded, kFmt, cursor, "node",
												  "FBX node nesting depth exceeded" );
	}
	const size_t sentinelSize = is64Bit ? 25u : 13u;
	if ( cursor + sentinelSize > parentEnd ) {
		return importErr<std::optional<FbxNode>>( ImportErrorCode::TruncatedData, kFmt, cursor, "node",
												  "truncated FBX node header" );
	}
	uint64_t endOffset = 0u;
	uint64_t numProps = 0u;
	uint64_t propListLen = 0u;
	if ( is64Bit ) {
		endOffset = readU64LE( bytes.data() + cursor );
		numProps = readU64LE( bytes.data() + cursor + 8u );
		propListLen = readU64LE( bytes.data() + cursor + 16u );
		cursor += 24u;
	} else {
		endOffset = readU32LE( bytes.data() + cursor );
		numProps = readU32LE( bytes.data() + cursor + 4u );
		propListLen = readU32LE( bytes.data() + cursor + 8u );
		cursor += 12u;
	}
	const uint8_t nameLen = bytes[cursor++];
	if ( endOffset == 0u && numProps == 0u && propListLen == 0u && nameLen == 0u ) {
		return importOk<std::optional<FbxNode>>( std::nullopt );
	}
	if ( endOffset < cursor + nameLen || endOffset > parentEnd || endOffset > bytes.size() ) {
		return importErr<std::optional<FbxNode>>( ImportErrorCode::TruncatedData, kFmt, cursor, "node",
												  "FBX node endOffset out of bounds" );
	}
	FbxNode node{};
	node.name.assign( reinterpret_cast<const char*>( bytes.data() + cursor ), nameLen );
	cursor += nameLen;

	if ( propListLen > endOffset - cursor ) {
		return importErr<std::optional<FbxNode>>( ImportErrorCode::TruncatedData, kFmt, cursor, node.name,
												  "FBX propertyListLen exceeds node endOffset" );
	}
	const size_t propsEnd = cursor + static_cast<size_t>( propListLen );
	node.props.reserve( static_cast<size_t>( std::min<uint64_t>( numProps, 1024u ) ) );
	for ( uint64_t p = 0u; p < numProps; ++p ) {
		auto pRes = readBinaryFbxProperty( bytes, cursor, propsEnd, cfg );
		if ( !pRes ) {
			return importErr<std::optional<FbxNode>>( std::move( pRes ).error() );
		}
		node.props.push_back( std::move( pRes ).value() );
	}
	cursor = propsEnd;

	// Parse nested children until reaching endOffset (last record before endOffset is a null sentinel).
	while ( cursor < endOffset ) {
		if ( endOffset - cursor < sentinelSize ) {
			return importErr<std::optional<FbxNode>>( ImportErrorCode::TruncatedData, kFmt, cursor, node.name,
													  "FBX nested node section truncated before null sentinel" );
		}
		auto chRes = readBinaryFbxNode( bytes, cursor, static_cast<size_t>( endOffset ), is64Bit, cfg,
										depth + 1u );
		if ( !chRes ) {
			return importErr<std::optional<FbxNode>>( std::move( chRes ).error() );
		}
		if ( !chRes.value().has_value() ) {
			break;
		}
		node.children.push_back( std::move( *chRes.value() ) );
	}
	cursor = static_cast<size_t>( endOffset );
	return importOk<std::optional<FbxNode>>( std::move( node ) );
}

// Clean ASCII FBX Parser producing the exact same FbxNode tree.
class AsciiFbxParser {
	std::string_view src_;
	size_t pos_ = 0u;
	uint32_t maxDepth_ = 128u;

	[[nodiscard]] bool eof() const noexcept { return pos_ >= src_.size(); }
	[[nodiscard]] char peek() const noexcept { return eof() ? '\0' : src_[pos_]; }

	void skipWsAndComments() noexcept {
		while ( !eof() ) {
			const char c = src_[pos_];
			if ( c == ' ' || c == '\t' || c == '\r' || c == '\n' ) {
				++pos_;
			} else if ( c == ';' ) {
				while ( !eof() && src_[pos_] != '\n' ) {
					++pos_;
				}
			} else {
				break;
			}
		}
	}

	[[nodiscard]] std::string readIdent() {
		skipWsAndComments();
		const size_t start = pos_;
		while ( !eof() ) {
			const unsigned char c = static_cast<unsigned char>( src_[pos_] );
			if ( std::isalnum( c ) || c == '_' || c == '-' ) {
				++pos_;
			} else {
				break;
			}
		}
		return std::string( src_.substr( start, pos_ - start ) );
	}

	[[nodiscard]] std::string readQuoted() {
		skipWsAndComments();
		if ( eof() || src_[pos_] != '"' ) {
			return {};
		}
		++pos_;
		std::string out;
		while ( !eof() ) {
			const char c = src_[pos_++];
			if ( c == '"' ) {
				break;
			}
			out.push_back( c );
		}
		return out;
	}

	[[nodiscard]] ImportResult<FbxNode> parseNode( uint32_t depth ) {
		constexpr ImportFormat kFmt = ImportFormat::FbxAscii;
		if ( depth > maxDepth_ ) {
			return importErr<FbxNode>( ImportErrorCode::NestingDepthExceeded, kFmt, pos_, "ascii_fbx",
									   "ASCII FBX nesting depth exceeded" );
		}
		FbxNode node{};
		node.name = readIdent();
		skipWsAndComments();
		if ( eof() || peek() != ':' ) {
			return importErr<FbxNode>( ImportErrorCode::CorruptData, kFmt, pos_, node.name,
									   "expected ':' after ASCII FBX node name" );
		}
		++pos_;

		// Special case: `a: v0,v1,v2,...` array body inside `*N { a: ... }`
		if ( node.name == "a" ) {
			FbxProperty arrProp{};
			bool anyFloat = false;
			std::vector<double> dvals;
			std::vector<int64_t> ivals;
			while ( !eof() ) {
				skipWsAndComments();
				if ( eof() || peek() == '}' ) {
					break;
				}
				const size_t start = pos_;
				while ( !eof() ) {
					const char c = src_[pos_];
					if ( ( c >= '0' && c <= '9' ) || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E' ) {
						++pos_;
					} else {
						break;
					}
				}
				if ( pos_ > start ) {
					const std::string_view tok = src_.substr( start, pos_ - start );
					double d = 0.0;
					int64_t iv = 0;
					if ( tok.find_first_of( ".eE" ) == std::string_view::npos && parseInt64Token( tok, iv ) ) {
						ivals.push_back( iv );
						dvals.push_back( static_cast<double>( iv ) );
					} else if ( parseDoubleToken( tok, d ) ) {
						anyFloat = true;
						dvals.push_back( d );
						ivals.push_back( static_cast<int64_t>( std::llround( d ) ) );
					}
				} else {
					++pos_;
				}
				skipWsAndComments();
				if ( !eof() && peek() == ',' ) {
					++pos_;
				}
			}
			if ( anyFloat ) {
				arrProp.kind = FbxPropKind::DoubleArray;
				arrProp.doubleArr = std::move( dvals );
			} else {
				arrProp.kind = FbxPropKind::IntArray;
				arrProp.intArr = std::move( ivals );
			}
			node.props.push_back( std::move( arrProp ) );
			return importOk<FbxNode>( std::move( node ) );
		}

		// Read properties on same line until '{', '}', or newline without trailing ','
		while ( !eof() ) {
			while ( !eof() && ( src_[pos_] == ' ' || src_[pos_] == '\t' ) ) {
				++pos_;
			}
			if ( eof() || src_[pos_] == '\n' || src_[pos_] == '\r' || src_[pos_] == '{' || src_[pos_] == '}' ||
				 src_[pos_] == ';' ) {
				break;
			}
			if ( peek() == '"' ) {
				FbxProperty p{};
				p.kind = FbxPropKind::String;
				p.strVal = readQuoted();
				node.props.push_back( std::move( p ) );
			} else if ( peek() == '*' ) {
				++pos_;
				const size_t start = pos_;
				while ( !eof() && std::isdigit( static_cast<unsigned char>( src_[pos_] ) ) ) {
					++pos_;
				}
				int64_t cnt = 0;
				(void)parseInt64Token( src_.substr( start, pos_ - start ), cnt );
				FbxProperty p{};
				p.kind = FbxPropKind::Int;
				p.intVal = cnt;
				node.props.push_back( std::move( p ) );
			} else {
				const size_t start = pos_;
				while ( !eof() ) {
					const char c = src_[pos_];
					if ( c == ',' || c == '{' || c == '}' || c == '\n' || c == '\r' || c == ' ' || c == '\t' ||
						 c == ';' ) {
						break;
					}
					++pos_;
				}
				const std::string_view tok = src_.substr( start, pos_ - start );
				if ( !tok.empty() ) {
					FbxProperty p{};
					int64_t iv = 0;
					double dv = 0.0;
					if ( tok.find_first_of( ".eE" ) == std::string_view::npos && parseInt64Token( tok, iv ) ) {
						p.kind = FbxPropKind::Int;
						p.intVal = iv;
					} else if ( parseDoubleToken( tok, dv ) ) {
						p.kind = FbxPropKind::Double;
						p.doubleVal = dv;
					} else {
						p.kind = FbxPropKind::String;
						p.strVal = std::string( tok );
					}
					node.props.push_back( std::move( p ) );
				}
			}
			while ( !eof() && ( src_[pos_] == ' ' || src_[pos_] == '\t' ) ) {
				++pos_;
			}
			if ( !eof() && peek() == ',' ) {
				++pos_;
				skipWsAndComments();
			} else {
				break;
			}
		}

		skipWsAndComments();
		if ( !eof() && peek() == '{' ) {
			++pos_;
			while ( !eof() ) {
				skipWsAndComments();
				if ( eof() ) {
					return importErr<FbxNode>( ImportErrorCode::TruncatedData, kFmt, pos_, node.name,
											   "unterminated ASCII FBX '{' block" );
				}
				if ( peek() == '}' ) {
					++pos_;
					break;
				}
				auto ch = parseNode( depth + 1u );
				if ( !ch ) {
					return ch;
				}
				// Flatten `*N { a: ... }` array node directly into parent's properties (matches binary FBX!)
				if ( ch.value().name == "a" && !ch.value().props.empty() ) {
					node.props.clear();
					node.props.push_back( std::move( ch.value().props.front() ) );
				} else {
					node.children.push_back( std::move( ch.value() ) );
				}
			}
		}
		return importOk<FbxNode>( std::move( node ) );
	}

public:
	AsciiFbxParser( std::string_view src, uint32_t maxDepth ) noexcept : src_( src ), maxDepth_( maxDepth ) {}

	[[nodiscard]] ImportResult<std::vector<FbxNode>> parseTopLevel() {
		std::vector<FbxNode> roots;
		while ( !eof() ) {
			skipWsAndComments();
			if ( eof() ) {
				break;
			}
			auto nRes = parseNode( 0u );
			if ( !nRes ) {
				return importErr<std::vector<FbxNode>>( std::move( nRes ).error() );
			}
			roots.push_back( std::move( nRes ).value() );
		}
		return importOk<std::vector<FbxNode>>( std::move( roots ) );
	}
};

[[nodiscard]] inline std::vector<double> extractDoubleArrayProp( const FbxNode* n ) {
	if ( !n || n->props.empty() ) {
		return {};
	}
	const FbxProperty& p = n->props[0];
	if ( p.kind == FbxPropKind::DoubleArray ) {
		return p.doubleArr;
	}
	if ( p.kind == FbxPropKind::IntArray ) {
		std::vector<double> out( p.intArr.size() );
		for ( size_t i = 0u; i < p.intArr.size(); ++i ) {
			out[i] = static_cast<double>( p.intArr[i] );
		}
		return out;
	}
	return {};
}

[[nodiscard]] inline std::vector<int64_t> extractIntArrayProp( const FbxNode* n ) {
	if ( !n || n->props.empty() ) {
		return {};
	}
	const FbxProperty& p = n->props[0];
	if ( p.kind == FbxPropKind::IntArray ) {
		return p.intArr;
	}
	if ( p.kind == FbxPropKind::DoubleArray ) {
		std::vector<int64_t> out( p.doubleArr.size() );
		for ( size_t i = 0u; i < p.doubleArr.size(); ++i ) {
			out[i] = static_cast<int64_t>( std::llround( p.doubleArr[i] ) );
		}
		return out;
	}
	return {};
}

[[nodiscard]] inline std::string extractStringProp( const FbxNode* n ) {
	if ( !n || n->props.empty() || n->props[0].kind != FbxPropKind::String ) {
		return {};
	}
	return n->props[0].strVal;
}

[[nodiscard]] inline float evalFbxCurveAtTime( const std::vector<float>& times,
											   const std::vector<float>& values, float t,
											   float fallback ) noexcept {
	if ( times.empty() || values.empty() ) {
		return fallback;
	}
	const size_t n = std::min( times.size(), values.size() );
	if ( n == 1u || t <= times[0] ) {
		return values[0];
	}
	if ( t >= times[n - 1u] ) {
		return values[n - 1u];
	}
	const auto it = std::upper_bound( times.begin(), times.begin() + static_cast<ptrdiff_t>( n ), t );
	const size_t hi = static_cast<size_t>( it - times.begin() );
	const size_t lo = ( hi > 0u ) ? ( hi - 1u ) : 0u;
	const float dt = times[hi] - times[lo];
	if ( !( dt > 1e-9f ) ) {
		return values[lo];
	}
	const float alpha = std::clamp( ( t - times[lo] ) / dt, 0.0f, 1.0f );
	return values[lo] + ( values[hi] - values[lo] ) * alpha;
}

[[nodiscard]] inline char parseFbxAxisProp( std::string_view propName ) noexcept {
	std::string_view tail = propName;
	if ( const size_t bar = tail.find_last_of( '|' ); bar != std::string_view::npos ) {
		tail = tail.substr( bar + 1u );
	}
	if ( tail.size() == 1u ) {
		const char c = tail[0];
		if ( c == 'X' || c == 'x' ) {
			return 'X';
		}
		if ( c == 'Y' || c == 'y' ) {
			return 'Y';
		}
		if ( c == 'Z' || c == 'z' ) {
			return 'Z';
		}
	}
	return '\0';
}

[[nodiscard]] inline ImportResult<ImportedScene>
buildSceneFromFbxTree( const std::vector<FbxNode>& topNodes, const StandardAssetImportersConfig& cfg,
					   ImportFormat fmt, std::string versionStr ) {
	ImportedScene scene{};
	scene.provenance.format = fmt;
	scene.provenance.formatVersion = std::move( versionStr );

	struct FbxGeomRecord {
		int64_t id = 0;
		size_t meshIdx = 0u;
		std::vector<uint32_t> controlPointPerVert{};
		std::vector<int32_t> triLocalMatSlots{};
	};
	struct FbxClusterRecord {
		int64_t id = 0;
		std::string name{};
		std::vector<int64_t> indexes{};
		std::vector<double> weights{};
		M4 transformLink = matrix_identity_float4x4;
	};
	struct FbxAnimCurveRecord {
		int64_t id = 0;
		std::vector<float> times{};
		std::vector<float> values{};
	};
	struct FbxAnimCurveNodeRecord {
		int64_t id = 0;
		std::string name{};
		int64_t curveX = 0;
		int64_t curveY = 0;
		int64_t curveZ = 0;
		float defaultX = 0.0f;
		float defaultY = 0.0f;
		float defaultZ = 0.0f;
		bool hasDefaultX = false;
		bool hasDefaultY = false;
		bool hasDefaultZ = false;
	};

	std::unordered_map<int64_t, FbxGeomRecord> geoms;
	std::unordered_map<int64_t, size_t> modelIdToNodeIdx;
	std::unordered_map<size_t, V3> nodeBindEulerDeg;
	std::unordered_map<int64_t, size_t> matIdToMatIdx;
	std::unordered_map<int64_t, FbxClusterRecord> clusters;
	std::vector<int64_t> clusterOrder;
	std::unordered_map<int64_t, int64_t> skinToGeom;
	std::unordered_map<int64_t, int64_t> clusterToSkin;
	std::unordered_map<int64_t, int64_t> clusterToLimbModel;
	std::unordered_map<int64_t, FbxAnimCurveRecord> animCurves;
	std::unordered_map<int64_t, FbxAnimCurveNodeRecord> animCurveNodes;
	std::vector<std::tuple<int64_t, int64_t, std::string>> curveNodeToModelConns;

	const FbxNode* objectsNode = nullptr;
	const FbxNode* connsNode = nullptr;
	for ( const auto& n : topNodes ) {
		if ( n.name == "Objects" ) {
			objectsNode = &n;
		} else if ( n.name == "Connections" ) {
			connsNode = &n;
		}
	}

	if ( objectsNode ) {
		for ( const auto& obj : objectsNode->children ) {
			const int64_t objId = ( !obj.props.empty() ) ? obj.props[0].asInt() : 0;
			const std::string objName =
				( obj.props.size() >= 2u && obj.props[1].kind == FbxPropKind::String )
					? cleanFbxObjectName( obj.props[1].strVal )
					: obj.name;
			const std::string objSubType =
				( obj.props.size() >= 3u && obj.props[2].kind == FbxPropKind::String ) ? obj.props[2].strVal : "";

			if ( obj.name == "Geometry" && ( objSubType == "Mesh" || objSubType.empty() ) ) {
				const auto vertsRaw = extractDoubleArrayProp( obj.findChild( "Vertices" ) );
				const auto polyIdxRaw = extractIntArrayProp( obj.findChild( "PolygonVertexIndex" ) );
				if ( vertsRaw.size() < 3u ) {
					continue;
				}
				const size_t cpCount = vertsRaw.size() / 3u;
				std::vector<V3> controlPoints( cpCount );
				for ( size_t i = 0u; i < cpCount; ++i ) {
					controlPoints[i] = simd_make_float3( static_cast<float>( vertsRaw[i * 3u + 0u] ),
														 static_cast<float>( vertsRaw[i * 3u + 1u] ),
														 static_cast<float>( vertsRaw[i * 3u + 2u] ) );
				}

				// Normals layer
				std::vector<double> normRaw;
				std::vector<int64_t> normIdxRaw;
				std::string normMapping = "ByPolygonVertex";
				std::string normRef = "Direct";
				if ( const FbxNode* len = obj.findChild( "LayerElementNormal" ) ) {
					normRaw = extractDoubleArrayProp( len->findChild( "Normals" ) );
					normIdxRaw = extractIntArrayProp( len->findChild( "NormalsIndex" ) );
					if ( const auto m = extractStringProp( len->findChild( "MappingInformationType" ) ); !m.empty() ) {
						normMapping = m;
					}
					if ( const auto r = extractStringProp( len->findChild( "ReferenceInformationType" ) ); !r.empty() ) {
						normRef = r;
					}
				}

				// UV layer
				std::vector<double> uvRaw;
				std::vector<int64_t> uvIdxRaw;
				std::string uvMapping = "ByPolygonVertex";
				std::string uvRef = "Direct";
				if ( const FbxNode* leu = obj.findChild( "LayerElementUV" ) ) {
					uvRaw = extractDoubleArrayProp( leu->findChild( "UV" ) );
					uvIdxRaw = extractIntArrayProp( leu->findChild( "UVIndex" ) );
					if ( const auto m = extractStringProp( leu->findChild( "MappingInformationType" ) ); !m.empty() ) {
						uvMapping = m;
					}
					if ( const auto r = extractStringProp( leu->findChild( "ReferenceInformationType" ) ); !r.empty() ) {
						uvRef = r;
					}
				}

				// Material layer (AllSame or ByPolygon)
				std::vector<int64_t> matSlotRaw;
				std::string matMapping = "AllSame";
				if ( const FbxNode* lem = obj.findChild( "LayerElementMaterial" ) ) {
					matSlotRaw = extractIntArrayProp( lem->findChild( "Materials" ) );
					if ( const auto m = extractStringProp( lem->findChild( "MappingInformationType" ) ); !m.empty() ) {
						matMapping = m;
					}
				}
				auto polygonMatSlot = [&]( size_t polyIndex ) noexcept -> int32_t {
					if ( matSlotRaw.empty() ) {
						return 0;
					}
					if ( matMapping == "ByPolygon" ) {
						return ( polyIndex < matSlotRaw.size() )
								   ? static_cast<int32_t>( matSlotRaw[polyIndex] )
								   : 0;
					}
					return static_cast<int32_t>( matSlotRaw[0] );
				};

				const bool hasNormals = ( normRaw.size() >= 3u );
				const bool hasUvs = ( uvRaw.size() >= 2u );
				const bool splitPerCorner =
					( hasNormals && normMapping == "ByPolygonVertex" ) ||
					( hasUvs && uvMapping == "ByPolygonVertex" );

				ImportedMesh mesh{};
				mesh.name = objName.empty() ? "fbx_mesh" : objName;
				FbxGeomRecord rec{};
				rec.id = objId;

				auto sampleNormal = [&]( size_t cornerIdx, uint32_t cpIdx ) noexcept -> V3 {
					const size_t lookup = ( normMapping == "ByVertice" ) ? size_t( cpIdx ) : cornerIdx;
					size_t directIdx = lookup;
					if ( normRef == "IndexToDirect" && lookup < normIdxRaw.size() && normIdxRaw[lookup] >= 0 ) {
						directIdx = static_cast<size_t>( normIdxRaw[lookup] );
					}
					if ( directIdx * 3u + 2u < normRaw.size() ) {
						return simd_make_float3( static_cast<float>( normRaw[directIdx * 3u + 0u] ),
												 static_cast<float>( normRaw[directIdx * 3u + 1u] ),
												 static_cast<float>( normRaw[directIdx * 3u + 2u] ) );
					}
					return simd_make_float3( 0.f, 0.f, 1.f );
				};

				auto sampleUv = [&]( size_t cornerIdx, uint32_t cpIdx ) noexcept -> V2 {
					const size_t lookup = ( uvMapping == "ByVertice" ) ? size_t( cpIdx ) : cornerIdx;
					size_t directIdx = lookup;
					if ( uvRef == "IndexToDirect" && lookup < uvIdxRaw.size() && uvIdxRaw[lookup] >= 0 ) {
						directIdx = static_cast<size_t>( uvIdxRaw[lookup] );
					}
					if ( directIdx * 2u + 1u < uvRaw.size() ) {
						return simd_make_float2( static_cast<float>( uvRaw[directIdx * 2u + 0u] ),
												 static_cast<float>( uvRaw[directIdx * 2u + 1u] ) );
					}
					return simd_make_float2( 0.f, 0.f );
				};

				if ( !splitPerCorner ) {
					mesh.positions = controlPoints;
					rec.controlPointPerVert.resize( cpCount );
					for ( uint32_t i = 0u; i < static_cast<uint32_t>( cpCount ); ++i ) {
						rec.controlPointPerVert[i] = i;
					}
					if ( hasNormals ) {
						mesh.normals.resize( cpCount );
						for ( uint32_t i = 0u; i < static_cast<uint32_t>( cpCount ); ++i ) {
							mesh.normals[i] = sampleNormal( i, i );
						}
					}
					if ( hasUvs ) {
						mesh.uv0.resize( cpCount );
						for ( uint32_t i = 0u; i < static_cast<uint32_t>( cpCount ); ++i ) {
							mesh.uv0[i] = sampleUv( i, i );
						}
					}
					std::vector<uint32_t> poly;
					size_t polyCounter = 0u;
					for ( size_t ci = 0u; ci < polyIdxRaw.size(); ++ci ) {
						const int64_t rawV = polyIdxRaw[ci];
						const bool endOfPoly = ( rawV < 0 );
						const int64_t v = endOfPoly ? ( ~rawV ) : rawV;
						if ( v < 0 || static_cast<size_t>( v ) >= cpCount ) {
							return importErr<ImportedScene>( ImportErrorCode::InvalidReference, fmt, 0u,
															 mesh.name, "FBX PolygonVertexIndex out of bounds" );
						}
						poly.push_back( static_cast<uint32_t>( v ) );
						if ( endOfPoly ) {
							const int32_t slot = polygonMatSlot( polyCounter++ );
							for ( size_t k = 1u; k + 1u < poly.size(); ++k ) {
								mesh.indices.push_back( poly[0] );
								mesh.indices.push_back( poly[k] );
								mesh.indices.push_back( poly[k + 1u] );
								rec.triLocalMatSlots.push_back( slot );
							}
							poly.clear();
						}
					}
				} else {
					std::vector<uint32_t> polyOutVerts;
					size_t polyCounter = 0u;
					for ( size_t ci = 0u; ci < polyIdxRaw.size(); ++ci ) {
						const int64_t rawV = polyIdxRaw[ci];
						const bool endOfPoly = ( rawV < 0 );
						const int64_t v = endOfPoly ? ( ~rawV ) : rawV;
						if ( v < 0 || static_cast<size_t>( v ) >= cpCount ) {
							return importErr<ImportedScene>( ImportErrorCode::InvalidReference, fmt, 0u,
															 mesh.name, "FBX PolygonVertexIndex out of bounds" );
						}
						const uint32_t cpIdx = static_cast<uint32_t>( v );
						const uint32_t outIdx = static_cast<uint32_t>( mesh.positions.size() );
						mesh.positions.push_back( controlPoints[cpIdx] );
						rec.controlPointPerVert.push_back( cpIdx );
						if ( hasNormals ) {
							mesh.normals.push_back( sampleNormal( ci, cpIdx ) );
						}
						if ( hasUvs ) {
							mesh.uv0.push_back( sampleUv( ci, cpIdx ) );
						}
						polyOutVerts.push_back( outIdx );
						if ( endOfPoly ) {
							const int32_t slot = polygonMatSlot( polyCounter++ );
							for ( size_t k = 1u; k + 1u < polyOutVerts.size(); ++k ) {
								mesh.indices.push_back( polyOutVerts[0] );
								mesh.indices.push_back( polyOutVerts[k] );
								mesh.indices.push_back( polyOutVerts[k + 1u] );
								rec.triLocalMatSlots.push_back( slot );
							}
							polyOutVerts.clear();
						}
					}
				}

				rec.meshIdx = scene.meshes.size();
				geoms[objId] = std::move( rec );
				scene.meshes.push_back( std::move( mesh ) );
			} else if ( obj.name == "Model" ) {
				ImportedNode node{};
				node.name = objName.empty() ? "fbx_model" : objName;
				V3 bindEulerDeg{ 0.f, 0.f, 0.f };
				if ( const FbxNode* p70 = obj.findChild( "Properties70" ) ) {
					for ( const auto& p : p70->children ) {
						if ( p.name != "P" || p.props.empty() || p.props[0].kind != FbxPropKind::String ) {
							continue;
						}
						const std::string& pName = p.props[0].strVal;
						if ( pName == "Lcl Translation" && p.props.size() >= 7u ) {
							node.translation = simd_make_float3( static_cast<float>( p.props[4].asDouble() ),
																 static_cast<float>( p.props[5].asDouble() ),
																 static_cast<float>( p.props[6].asDouble() ) );
						} else if ( pName == "Lcl Rotation" && p.props.size() >= 7u ) {
							bindEulerDeg = simd_make_float3( static_cast<float>( p.props[4].asDouble() ),
															 static_cast<float>( p.props[5].asDouble() ),
															 static_cast<float>( p.props[6].asDouble() ) );
							node.rotationQuat =
								eulerXyzDegToQuat( bindEulerDeg.x, bindEulerDeg.y, bindEulerDeg.z );
						} else if ( pName == "Lcl Scaling" && p.props.size() >= 7u ) {
							node.scale = simd_make_float3( static_cast<float>( p.props[4].asDouble( 1.0 ) ),
														   static_cast<float>( p.props[5].asDouble( 1.0 ) ),
														   static_cast<float>( p.props[6].asDouble( 1.0 ) ) );
						}
					}
				}
				node.localMatrix = composeTrsMatrix( node.translation, node.rotationQuat, node.scale );
				const size_t ni = scene.nodes.size();
				modelIdToNodeIdx[objId] = ni;
				nodeBindEulerDeg[ni] = bindEulerDeg;
				scene.nodes.push_back( std::move( node ) );
			} else if ( obj.name == "Material" ) {
				ImportedMaterial mat{};
				mat.name = objName.empty() ? "fbx_material" : objName;
				mat.metallicFactor = cfg.defaultMetallic;
				mat.roughnessFactor = cfg.defaultRoughness;
				mat.ior = cfg.defaultIor;
				bool hasExplicitRoughness = false;
				if ( const FbxNode* p70 = obj.findChild( "Properties70" ) ) {
					for ( const auto& p : p70->children ) {
						if ( p.name != "P" || p.props.empty() || p.props[0].kind != FbxPropKind::String ) {
							continue;
						}
						const std::string& pName = p.props[0].strVal;
						if ( ( pName == "DiffuseColor" || pName == "BaseColor" ) && p.props.size() >= 7u ) {
							mat.baseColorFactor.x = static_cast<float>( p.props[4].asDouble() );
							mat.baseColorFactor.y = static_cast<float>( p.props[5].asDouble() );
							mat.baseColorFactor.z = static_cast<float>( p.props[6].asDouble() );
						} else if ( pName == "EmissiveColor" && p.props.size() >= 7u ) {
							mat.emissiveFactor = simd_make_float3( static_cast<float>( p.props[4].asDouble() ),
																   static_cast<float>( p.props[5].asDouble() ),
																   static_cast<float>( p.props[6].asDouble() ) );
						} else if ( ( pName == "Roughness" || pName == "RoughnessFactor" ) && p.props.size() >= 5u ) {
							mat.roughnessFactor = static_cast<float>( p.props[4].asDouble() );
							hasExplicitRoughness = true;
						} else if ( !hasExplicitRoughness &&
									( pName == "Shininess" || pName == "ShininessExponent" ) &&
									p.props.size() >= 5u ) {
							const double sh = std::max( 0.0, p.props[4].asDouble() );
							mat.roughnessFactor = static_cast<float>( std::clamp( std::sqrt( 2.0 / ( sh + 2.0 ) ),
																				  0.0, 1.0 ) );
						} else if ( ( pName == "Metallic" || pName == "Metalness" ) && p.props.size() >= 5u ) {
							mat.metallicFactor = static_cast<float>( p.props[4].asDouble() );
						} else if ( pName == "Opacity" && p.props.size() >= 5u ) {
							mat.baseColorFactor.w = static_cast<float>( p.props[4].asDouble( 1.0 ) );
						} else if ( ( pName == "CoatWeight" || pName == "Clearcoat" ) && p.props.size() >= 5u ) {
							mat.clearcoatFactor = static_cast<float>( p.props[4].asDouble() );
						} else if ( ( pName == "IndexOfRefraction" || pName == "IOR" ) && p.props.size() >= 5u ) {
							mat.ior = static_cast<float>( p.props[4].asDouble( cfg.defaultIor ) );
						}
					}
				}
				matIdToMatIdx[objId] = scene.materials.size();
				scene.materials.push_back( std::move( mat ) );
			} else if ( obj.name == "Deformer" && objSubType == "Cluster" ) {
				FbxClusterRecord cl{};
				cl.id = objId;
				cl.name = objName;
				cl.indexes = extractIntArrayProp( obj.findChild( "Indexes" ) );
				cl.weights = extractDoubleArrayProp( obj.findChild( "Weights" ) );
				const auto tl = extractDoubleArrayProp( obj.findChild( "TransformLink" ) );
				if ( tl.size() == 16u ) {
					for ( size_t c = 0u; c < 4u; ++c ) {
						cl.transformLink.columns[c] = simd_make_float4(
							static_cast<float>( tl[c * 4u + 0u] ), static_cast<float>( tl[c * 4u + 1u] ),
							static_cast<float>( tl[c * 4u + 2u] ), static_cast<float>( tl[c * 4u + 3u] ) );
					}
				}
				if ( !clusters.contains( objId ) ) {
					clusterOrder.push_back( objId );
				}
				clusters[objId] = std::move( cl );
			} else if ( obj.name == "AnimationCurve" ) {
				FbxAnimCurveRecord ac{};
				ac.id = objId;
				const auto kTimes = extractIntArrayProp( obj.findChild( "KeyTime" ) );
				const auto kVals = extractDoubleArrayProp( obj.findChild( "KeyValueFloat" ) );
				const size_t n = std::min( kTimes.size(), kVals.size() );
				ac.times.resize( n );
				ac.values.resize( n );
				constexpr double kFbxTicksPerSecond = 46186158000.0;
				for ( size_t i = 0u; i < n; ++i ) {
					ac.times[i] = static_cast<float>( static_cast<double>( kTimes[i] ) / kFbxTicksPerSecond );
					ac.values[i] = static_cast<float>( kVals[i] );
				}
				animCurves[objId] = std::move( ac );
			} else if ( obj.name == "AnimationCurveNode" ) {
				FbxAnimCurveNodeRecord acn{};
				acn.id = objId;
				acn.name = objName;
				if ( const FbxNode* p70 = obj.findChild( "Properties70" ) ) {
					for ( const auto& p : p70->children ) {
						if ( p.name != "P" || p.props.size() < 5u || p.props[0].kind != FbxPropKind::String ) {
							continue;
						}
						const char axis = parseFbxAxisProp( p.props[0].strVal );
						const float val = static_cast<float>( p.props[4].asDouble() );
						if ( axis == 'X' ) {
							acn.defaultX = val;
							acn.hasDefaultX = true;
						} else if ( axis == 'Y' ) {
							acn.defaultY = val;
							acn.hasDefaultY = true;
						} else if ( axis == 'Z' ) {
							acn.defaultZ = val;
							acn.hasDefaultZ = true;
						}
					}
				}
				animCurveNodes[objId] = std::move( acn );
			}
		}
	}

	// Wire Connections ("OO" / "OP") — exact bone hierarchy, multi-material slots, multi-axis curves!
	std::unordered_map<size_t, std::vector<int32_t>> modelNodeToMatIndices;
	std::unordered_map<size_t, int64_t> meshIdxToGeomId;
	for ( const auto& [gid, rec] : geoms ) {
		meshIdxToGeomId[rec.meshIdx] = gid;
	}
	if ( connsNode ) {
		for ( const auto& c : connsNode->children ) {
			if ( c.name != "C" || c.props.size() < 3u ) {
				continue;
			}
			const std::string cType = ( c.props[0].kind == FbxPropKind::String ) ? c.props[0].strVal : "";
			const int64_t childId = c.props[1].asInt();
			const int64_t parentId = c.props[2].asInt();
			const std::string propName =
				( c.props.size() >= 4u && c.props[3].kind == FbxPropKind::String ) ? c.props[3].strVal : "";

			// Geometry -> Model (supports multiple geometries per Model!)
			if ( auto gIt = geoms.find( childId ); gIt != geoms.end() ) {
				if ( auto mIt = modelIdToNodeIdx.find( parentId ); mIt != modelIdToNodeIdx.end() ) {
					const int32_t mi = static_cast<int32_t>( gIt->second.meshIdx );
					auto& nd = scene.nodes[mIt->second];
					if ( nd.meshIndex < 0 ) {
						nd.meshIndex = mi;
					}
					if ( std::find( nd.meshIndices.begin(), nd.meshIndices.end(), mi ) ==
						 nd.meshIndices.end() ) {
						nd.meshIndices.push_back( mi );
					}
				}
			}
			// Material -> Model (preserves ordered multi-material slot array per Model!)
			if ( auto matIt = matIdToMatIdx.find( childId ); matIt != matIdToMatIdx.end() ) {
				if ( auto mIt = modelIdToNodeIdx.find( parentId ); mIt != modelIdToNodeIdx.end() ) {
					modelNodeToMatIndices[mIt->second].push_back( static_cast<int32_t>( matIt->second ) );
				}
			}
			// Model -> parent Model (OO hierarchy for both scene graph AND skeleton bone parents!)
			if ( cType == "OO" ) {
				auto childM = modelIdToNodeIdx.find( childId );
				auto parentM = modelIdToNodeIdx.find( parentId );
				if ( childM != modelIdToNodeIdx.end() && parentM != modelIdToNodeIdx.end() &&
					 childM->second != parentM->second ) {
					scene.nodes[childM->second].parentIndex = static_cast<int32_t>( parentM->second );
					scene.nodes[parentM->second].children.push_back( static_cast<int32_t>( childM->second ) );
				}
			}
			// Skin -> Geometry, Cluster -> Skin, LimbModel -> Cluster
			if ( geoms.contains( parentId ) && !geoms.contains( childId ) && !clusters.contains( childId ) &&
				 !modelIdToNodeIdx.contains( childId ) ) {
				skinToGeom[childId] = parentId;
			}
			if ( clusters.contains( childId ) ) {
				clusterToSkin[childId] = parentId;
			}
			if ( clusters.contains( parentId ) && modelIdToNodeIdx.contains( childId ) ) {
				clusterToLimbModel[parentId] = childId;
			}
			// AnimationCurve -> AnimationCurveNode (OP connection bound strictly by axis channel d|X/d|Y/d|Z)
			if ( animCurves.contains( childId ) ) {
				if ( auto acnIt = animCurveNodes.find( parentId ); acnIt != animCurveNodes.end() ) {
					const char axis = parseFbxAxisProp( propName );
					if ( axis == 'X' ) {
						acnIt->second.curveX = childId;
					} else if ( axis == 'Y' ) {
						acnIt->second.curveY = childId;
					} else if ( axis == 'Z' ) {
						acnIt->second.curveZ = childId;
					}
				}
			}
			// AnimationCurveNode -> Model (OP connection bound to Lcl Translation / Lcl Rotation / Lcl Scaling)
			if ( animCurveNodes.contains( childId ) && modelIdToNodeIdx.contains( parentId ) ) {
				if ( cType == "OP" || !propName.empty() || cType == "OO" ) {
					curveNodeToModelConns.emplace_back( childId, parentId, propName );
				}
			}
		}
	}

	// Bind materials (and multi-material ByPolygon primitiveRanges!) attached to Model nodes onto their meshes.
	for ( const auto& [nodeIdx, matSlots] : modelNodeToMatIndices ) {
		if ( matSlots.empty() ) {
			continue;
		}
		const auto& nd = scene.nodes[nodeIdx];
		for ( int32_t meshIdx : nd.meshIndices ) {
			if ( meshIdx < 0 || static_cast<size_t>( meshIdx ) >= scene.meshes.size() ) {
				continue;
			}
			ImportedMesh& mesh = scene.meshes[static_cast<size_t>( meshIdx )];
			mesh.materialIndex = matSlots[0];
			auto gIdIt = meshIdxToGeomId.find( static_cast<size_t>( meshIdx ) );
			if ( gIdIt == meshIdxToGeomId.end() ) {
				continue;
			}
			const auto& rec = geoms[gIdIt->second];
			const size_t triCount = mesh.indices.size() / 3u;
			if ( matSlots.size() > 1u && rec.triLocalMatSlots.size() == triCount ) {
				std::vector<int32_t> uniqueLocalSlots;
				for ( int32_t ls : rec.triLocalMatSlots ) {
					if ( std::find( uniqueLocalSlots.begin(), uniqueLocalSlots.end(), ls ) ==
						 uniqueLocalSlots.end() ) {
						uniqueLocalSlots.push_back( ls );
					}
				}
				if ( uniqueLocalSlots.size() > 1u ) {
					std::vector<uint32_t> regrouped;
					regrouped.reserve( mesh.indices.size() );
					mesh.primitiveRanges.clear();
					for ( size_t u = 0u; u < uniqueLocalSlots.size(); ++u ) {
						const int32_t ls = uniqueLocalSlots[u];
						const uint32_t firstIdx = static_cast<uint32_t>( regrouped.size() );
						for ( size_t t = 0u; t < triCount; ++t ) {
							if ( rec.triLocalMatSlots[t] == ls ) {
								regrouped.push_back( mesh.indices[t * 3u + 0u] );
								regrouped.push_back( mesh.indices[t * 3u + 1u] );
								regrouped.push_back( mesh.indices[t * 3u + 2u] );
							}
						}
						const uint32_t idxCount = static_cast<uint32_t>( regrouped.size() ) - firstIdx;
						const int32_t resolvedMat =
							( ls >= 0 && static_cast<size_t>( ls ) < matSlots.size() )
								? matSlots[static_cast<size_t>( ls )]
								: matSlots[0];
						mesh.primitiveRanges.push_back( ImportedPrimitiveRange{
							firstIdx, idxCount, 0u, static_cast<uint32_t>( mesh.positions.size() ),
							resolvedMat, 4u, mesh.name + "_mat" + std::to_string( u ) } );
					}
					mesh.indices = std::move( regrouped );
				}
			}
		}
	}

	// Assemble skeletons (with real reconstructed bone parent hierarchy!) & skin weights from Clusters.
	if ( !clusterOrder.empty() ) {
		ImportedSkeleton skel{};
		skel.name = "fbx_skin";
		std::unordered_map<int32_t, int32_t> nodeIdxToJointIdx;
		std::unordered_map<size_t, bool> skinnedMeshIndices;

		for ( int64_t cid : clusterOrder ) {
			const auto& cl = clusters[cid];
			const uint16_t jointIdx = static_cast<uint16_t>( skel.jointNames.size() );
			int32_t limbNodeIdx = -1;
			std::string jName = cl.name;
			if ( auto lm = clusterToLimbModel.find( cid ); lm != clusterToLimbModel.end() ) {
				if ( auto ni = modelIdToNodeIdx.find( lm->second ); ni != modelIdToNodeIdx.end() ) {
					limbNodeIdx = static_cast<int32_t>( ni->second );
					jName = scene.nodes[ni->second].name;
					nodeIdxToJointIdx[limbNodeIdx] = static_cast<int32_t>( jointIdx );
				}
			}
			skel.jointNodeIndices.push_back( limbNodeIdx );
			skel.jointNames.push_back( std::move( jName ) );
			skel.jointParents.push_back( -1 );
			skel.inverseBindMatrices.push_back( simd_inverse( cl.transformLink ) );

			// Find target geometry via Cluster -> Skin -> Geometry (or directly Cluster -> Geometry).
			int64_t targetGeomId = 0;
			if ( auto csIt = clusterToSkin.find( cid ); csIt != clusterToSkin.end() ) {
				if ( geoms.contains( csIt->second ) ) {
					targetGeomId = csIt->second;
				} else if ( auto sgIt = skinToGeom.find( csIt->second ); sgIt != skinToGeom.end() ) {
					targetGeomId = sgIt->second;
				}
			}
			if ( auto gIt = geoms.find( targetGeomId ); gIt != geoms.end() ) {
				ImportedMesh& mesh = scene.meshes[gIt->second.meshIdx];
				skinnedMeshIndices[gIt->second.meshIdx] = true;
				if ( mesh.skinWeights.empty() ) {
					mesh.skinWeights.resize( mesh.positions.size() );
				}
				std::unordered_map<uint32_t, float> cpWeight;
				const size_t wn = std::min( cl.indexes.size(), cl.weights.size() );
				for ( size_t k = 0u; k < wn; ++k ) {
					if ( cl.indexes[k] >= 0 ) {
						cpWeight[static_cast<uint32_t>( cl.indexes[k] )] = static_cast<float>( cl.weights[k] );
					}
				}
				for ( size_t vi = 0u; vi < gIt->second.controlPointPerVert.size(); ++vi ) {
					if ( auto wIt = cpWeight.find( gIt->second.controlPointPerVert[vi] ); wIt != cpWeight.end() ) {
						mesh.skinWeights[vi].addInfluence( jointIdx, wIt->second );
					}
				}
			}
		}

		// Reconstruct true bone parent indices by walking the FBX Model OO parent chain!
		for ( size_t ji = 0u; ji < skel.jointNodeIndices.size(); ++ji ) {
			const int32_t selfNode = skel.jointNodeIndices[ji];
			if ( selfNode < 0 || static_cast<size_t>( selfNode ) >= scene.nodes.size() ) {
				continue;
			}
			int32_t curParent = scene.nodes[static_cast<size_t>( selfNode )].parentIndex;
			size_t hops = 0u;
			while ( curParent >= 0 && static_cast<size_t>( curParent ) < scene.nodes.size() &&
					hops < scene.nodes.size() ) {
				if ( auto pit = nodeIdxToJointIdx.find( curParent ); pit != nodeIdxToJointIdx.end() ) {
					if ( pit->second != static_cast<int32_t>( ji ) ) {
						skel.jointParents[ji] = pit->second;
					}
					break;
				}
				curParent = scene.nodes[static_cast<size_t>( curParent )].parentIndex;
				++hops;
			}
			if ( skel.rootNodeIndex < 0 && skel.jointParents[ji] < 0 ) {
				skel.rootNodeIndex = selfNode;
			}
		}

		const int32_t skelIndex = static_cast<int32_t>( scene.skeletons.size() );
		scene.skeletons.push_back( std::move( skel ) );
		for ( auto& nd : scene.nodes ) {
			for ( int32_t mi : nd.meshIndices ) {
				if ( mi >= 0 && skinnedMeshIndices.contains( static_cast<size_t>( mi ) ) ) {
					nd.skinIndex = skelIndex;
				}
			}
		}
	}

	// Assemble AnimationClip from AnimationCurveNodes using true OP transform target + time-union interpolation!
	if ( !curveNodeToModelConns.empty() ) {
		ImportedAnimationClip clip{};
		clip.name = "fbx_take_001";
		for ( const auto& [cnId, modelId, propName] : curveNodeToModelConns ) {
			const auto& cn = animCurveNodes[cnId];
			const size_t nodeIdx = modelIdToNodeIdx[modelId];
			const FbxAnimCurveRecord* cx = ( cn.curveX != 0 ) ? &animCurves[cn.curveX] : nullptr;
			const FbxAnimCurveRecord* cy = ( cn.curveY != 0 ) ? &animCurves[cn.curveY] : nullptr;
			const FbxAnimCurveRecord* cz = ( cn.curveZ != 0 ) ? &animCurves[cn.curveZ] : nullptr;

			// Build sorted unique union of keyframe timestamps across X, Y, Z curves.
			std::vector<float> unionTimes;
			auto appendTimes = [&]( const FbxAnimCurveRecord* c ) {
				if ( c ) {
					unionTimes.insert( unionTimes.end(), c->times.begin(), c->times.end() );
				}
			};
			appendTimes( cx );
			appendTimes( cy );
			appendTimes( cz );
			if ( unionTimes.empty() ) {
				continue;
			}
			std::sort( unionTimes.begin(), unionTimes.end() );
			std::vector<float> uniqueTimes;
			uniqueTimes.reserve( unionTimes.size() );
			for ( float t : unionTimes ) {
				if ( uniqueTimes.empty() || std::fabs( t - uniqueTimes.back() ) > 1e-6f ) {
					uniqueTimes.push_back( t );
				}
			}

			// Determine real target transform property from OP connection propName (fallback to CurveNode name).
			AnimationTargetPath targetPath = AnimationTargetPath::Translation;
			bool validTransformProp = false;
			if ( propName == "Lcl Translation" ) {
				targetPath = AnimationTargetPath::Translation;
				validTransformProp = true;
			} else if ( propName == "Lcl Rotation" ) {
				targetPath = AnimationTargetPath::Rotation;
				validTransformProp = true;
			} else if ( propName == "Lcl Scaling" ) {
				targetPath = AnimationTargetPath::Scale;
				validTransformProp = true;
			} else if ( propName.empty() ) {
				if ( cn.name == "T" || cn.name == "Lcl Translation" ) {
					targetPath = AnimationTargetPath::Translation;
					validTransformProp = true;
				} else if ( cn.name == "R" || cn.name == "Lcl Rotation" ) {
					targetPath = AnimationTargetPath::Rotation;
					validTransformProp = true;
				} else if ( cn.name == "S" || cn.name == "Lcl Scaling" ) {
					targetPath = AnimationTargetPath::Scale;
					validTransformProp = true;
				}
			}
			if ( !validTransformProp ) {
				continue;
			}

			ImportedAnimationChannel ch{};
			ch.targetNodeIndex = static_cast<int32_t>( nodeIdx );
			ch.targetNodeName = scene.nodes[nodeIdx].name;
			ch.path = targetPath;
			ch.interpolation = AnimationInterpolation::Linear;
			ch.times = std::move( uniqueTimes );

			const auto& nd = scene.nodes[nodeIdx];
			const V3 bindEuler =
				nodeBindEulerDeg.contains( nodeIdx ) ? nodeBindEulerDeg[nodeIdx] : V3{ 0.f, 0.f, 0.f };
			auto sampleAxisAt = [&]( const FbxAnimCurveRecord* c, float t, bool hasCnDef, float cnDef,
									 float bindVal ) noexcept -> float {
				const float fb = hasCnDef ? cnDef : bindVal;
				if ( !c || c->times.empty() || c->values.empty() ) {
					return fb;
				}
				return evalFbxCurveAtTime( c->times, c->values, t, fb );
			};

			if ( targetPath == AnimationTargetPath::Rotation ) {
				ch.componentsPerKey = 4u;
				ch.values.reserve( ch.times.size() * 4u );
				for ( float t : ch.times ) {
					const float rx = sampleAxisAt( cx, t, cn.hasDefaultX, cn.defaultX, bindEuler.x );
					const float ry = sampleAxisAt( cy, t, cn.hasDefaultY, cn.defaultY, bindEuler.y );
					const float rz = sampleAxisAt( cz, t, cn.hasDefaultZ, cn.defaultZ, bindEuler.z );
					const V4 q = eulerXyzDegToQuat( rx, ry, rz );
					ch.values.push_back( q.x );
					ch.values.push_back( q.y );
					ch.values.push_back( q.z );
					ch.values.push_back( q.w );
				}
			} else if ( targetPath == AnimationTargetPath::Scale ) {
				ch.componentsPerKey = 3u;
				ch.values.reserve( ch.times.size() * 3u );
				for ( float t : ch.times ) {
					ch.values.push_back( sampleAxisAt( cx, t, cn.hasDefaultX, cn.defaultX, nd.scale.x ) );
					ch.values.push_back( sampleAxisAt( cy, t, cn.hasDefaultY, cn.defaultY, nd.scale.y ) );
					ch.values.push_back( sampleAxisAt( cz, t, cn.hasDefaultZ, cn.defaultZ, nd.scale.z ) );
				}
			} else {
				ch.componentsPerKey = 3u;
				ch.values.reserve( ch.times.size() * 3u );
				for ( float t : ch.times ) {
					ch.values.push_back(
						sampleAxisAt( cx, t, cn.hasDefaultX, cn.defaultX, nd.translation.x ) );
					ch.values.push_back(
						sampleAxisAt( cy, t, cn.hasDefaultY, cn.defaultY, nd.translation.y ) );
					ch.values.push_back(
						sampleAxisAt( cz, t, cn.hasDefaultZ, cn.defaultZ, nd.translation.z ) );
				}
			}
			clip.durationSec = std::max( clip.durationSec, ch.times.back() );
			clip.channels.push_back( std::move( ch ) );
		}
		if ( !clip.channels.empty() ) {
			scene.animations.push_back( std::move( clip ) );
		}
	}

	if ( auto fin = finalizeImportedScene( scene, cfg, fmt ); !fin ) {
		return importErr<ImportedScene>( std::move( fin ).error() );
	}
	return importOk<ImportedScene>( std::move( scene ) );
}

[[nodiscard]] inline ImportResult<ImportedScene>
importFbxBinary( std::span<const uint8_t> bytes, const StandardAssetImportersConfig& cfg ) {
	constexpr ImportFormat kFmt = ImportFormat::FbxBinary;
	static constexpr uint8_t kMagic[23] = { 'K', 'a', 'y', 'd', 'a', 'r', 'a', ' ', 'F', 'B', 'X', ' ',
											'B', 'i', 'n', 'a', 'r', 'y', ' ', ' ', 0x00, 0x1A, 0x00 };
	if ( bytes.size() < 27u ) {
		return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, 0u, "header",
										 "FBX binary file smaller than 27-byte header" );
	}
	if ( std::memcmp( bytes.data(), kMagic, sizeof( kMagic ) ) != 0 ) {
		return importErr<ImportedScene>( ImportErrorCode::BadMagic, kFmt, 0u, "header",
										 "invalid FBX binary magic" );
	}
	const uint32_t version = readU32LE( bytes.data() + 23u );
	if ( version < 7100u || version > 7799u ) {
		return importErr<ImportedScene>( ImportErrorCode::UnsupportedVersion, kFmt, 23u, "header",
										 "unsupported FBX binary version (supported: 7100..7799)" );
	}
	const bool is64Bit = ( version >= 7500u );
	const size_t sentinelSize = is64Bit ? 25u : 13u;

	size_t cursor = 27u;
	std::vector<FbxNode> topNodes;
	while ( cursor + sentinelSize <= bytes.size() ) {
		auto nRes = readBinaryFbxNode( bytes, cursor, bytes.size(), is64Bit, cfg, 0u );
		if ( !nRes ) {
			return importErr<ImportedScene>( std::move( nRes ).error() );
		}
		if ( !nRes.value().has_value() ) {
			break;
		}
		topNodes.push_back( std::move( *nRes.value() ) );
	}
	return buildSceneFromFbxTree( topNodes, cfg, kFmt, std::to_string( version ) );
}

[[nodiscard]] inline ImportResult<ImportedScene>
importFbxAscii( std::span<const uint8_t> bytes, const StandardAssetImportersConfig& cfg ) {
	const std::string_view text( reinterpret_cast<const char*>( bytes.data() ), bytes.size() );
	AsciiFbxParser parser( text, cfg.maxNestingDepth );
	auto treeRes = parser.parseTopLevel();
	if ( !treeRes ) {
		return importErr<ImportedScene>( std::move( treeRes ).error() );
	}
	return buildSceneFromFbxTree( treeRes.value(), cfg, ImportFormat::FbxAscii, "ascii" );
}

} // namespace detail::fbx

// ============================================================================
// Importer D: Alembic (.abc) Ogawa Binary Archive Importer
// ============================================================================

namespace detail::alembic {

inline constexpr uint64_t kOgawaDataFlag = 0x8000000000000000ull;

struct AbcTimeSampling {
	uint32_t maxSample = 0u;
	double timePerCycle = 0.0;
	std::vector<double> storedTimes{};

	[[nodiscard]] double sampleTime( uint32_t idx ) const noexcept {
		if ( storedTimes.empty() ) {
			return 0.0;
		}
		if ( storedTimes.size() == 1u && timePerCycle > 0.0 ) {
			return storedTimes[0] + static_cast<double>( idx ) * timePerCycle;
		}
		const size_t n = storedTimes.size();
		const uint32_t cycle = idx / static_cast<uint32_t>( n );
		const size_t rem = idx % n;
		return storedTimes[rem] + static_cast<double>( cycle ) * timePerCycle;
	}
};

struct AbcPropHeader {
	uint8_t propType = 0u; // 0=Compound, 1=Scalar, 2=Array
	uint8_t pod = 0u;	   // 5=u32, 6=i32, 10=f32, 11=f64, etc.
	uint8_t extent = 1u;
	uint32_t nextSampleIndex = 0u;
	uint32_t timeSamplingIndex = 0u;
	std::string name{};
	std::string metaData{};
};

[[nodiscard]] inline ImportResult<std::vector<uint64_t>>
readOgawaGroup( std::span<const uint8_t> bytes, uint64_t entry, const StandardAssetImportersConfig& cfg ) {
	constexpr ImportFormat kFmt = ImportFormat::AlembicOgawa;
	if ( ( entry & kOgawaDataFlag ) != 0u ) {
		return importErr<std::vector<uint64_t>>( ImportErrorCode::CorruptData, kFmt, 0u, "ogawa.group",
												 "expected Ogawa group entry, got data entry" );
	}
	if ( entry == 0u ) {
		return importOk<std::vector<uint64_t>>( {} );
	}
	if ( entry + 8u > bytes.size() ) {
		return importErr<std::vector<uint64_t>>( ImportErrorCode::TruncatedData, kFmt,
												 static_cast<size_t>( entry ), "ogawa.group",
												 "Ogawa group offset out of bounds" );
	}
	const uint64_t count = readU64LE( bytes.data() + entry );
	const size_t availEntries = ( bytes.size() - static_cast<size_t>( entry ) - 8u ) / 8u;
	if ( count > availEntries || ( cfg.maxNodes > 0u && count > uint64_t( cfg.maxNodes ) * 16ull + 1024ull ) ) {
		return importErr<std::vector<uint64_t>>( ImportErrorCode::TruncatedData, kFmt,
												 static_cast<size_t>( entry ), "ogawa.group",
												 "Ogawa group child count exceeds file size" );
	}
	std::vector<uint64_t> out( static_cast<size_t>( count ) );
	for ( size_t i = 0u; i < static_cast<size_t>( count ); ++i ) {
		out[i] = readU64LE( bytes.data() + entry + 8u + i * 8u );
	}
	return importOk<std::vector<uint64_t>>( std::move( out ) );
}

[[nodiscard]] inline ImportResult<std::span<const uint8_t>> readOgawaData( std::span<const uint8_t> bytes,
																		   uint64_t entry ) {
	constexpr ImportFormat kFmt = ImportFormat::AlembicOgawa;
	if ( ( entry & kOgawaDataFlag ) == 0u ) {
		return importErr<std::span<const uint8_t>>( ImportErrorCode::CorruptData, kFmt, 0u, "ogawa.data",
													"expected Ogawa data entry, got group entry" );
	}
	const uint64_t off = entry & ~kOgawaDataFlag;
	if ( off == 0u ) {
		return importOk<std::span<const uint8_t>>( {} );
	}
	if ( off + 8u > bytes.size() ) {
		return importErr<std::span<const uint8_t>>( ImportErrorCode::TruncatedData, kFmt,
													static_cast<size_t>( off ), "ogawa.data",
													"Ogawa data offset out of bounds" );
	}
	const uint64_t sz = readU64LE( bytes.data() + off );
	if ( sz > bytes.size() - off - 8u ) {
		return importErr<std::span<const uint8_t>>( ImportErrorCode::TruncatedData, kFmt,
													static_cast<size_t>( off ), "ogawa.data",
													"Ogawa data payload exceeds file size" );
	}
	return importOk<std::span<const uint8_t>>(
		bytes.subspan( static_cast<size_t>( off ) + 8u, static_cast<size_t>( sz ) ) );
}

[[nodiscard]] inline bool readSizeHintU32( std::span<const uint8_t> buf, size_t& cur, uint8_t hint,
										   uint32_t& out ) noexcept {
	if ( hint == 0u ) {
		if ( cur + 1u > buf.size() ) {
			return false;
		}
		out = buf[cur++];
		return true;
	}
	if ( hint == 1u ) {
		if ( cur + 2u > buf.size() ) {
			return false;
		}
		out = readU16LE( buf.data() + cur );
		cur += 2u;
		return true;
	}
	if ( cur + 4u > buf.size() ) {
		return false;
	}
	out = readU32LE( buf.data() + cur );
	cur += 4u;
	return true;
}

[[nodiscard]] inline ImportResult<std::vector<AbcPropHeader>>
parsePropertyHeaders( std::span<const uint8_t> hdrBytes, size_t expectedProps,
					  const std::vector<std::string>& indexedMeta ) {
	constexpr ImportFormat kFmt = ImportFormat::AlembicOgawa;
	std::vector<AbcPropHeader> headers;
	headers.reserve( expectedProps );
	size_t cur = 0u;
	for ( size_t i = 0u; i < expectedProps; ++i ) {
		if ( cur + 4u > hdrBytes.size() ) {
			return importErr<std::vector<AbcPropHeader>>( ImportErrorCode::TruncatedData, kFmt, cur,
														  "abc.prop_headers", "truncated property header info" );
		}
		const uint32_t info = readU32LE( hdrBytes.data() + cur );
		cur += 4u;
		AbcPropHeader ph{};
		ph.propType = static_cast<uint8_t>( info & 0x3u );
		const uint8_t sizeHint = static_cast<uint8_t>( ( info >> 2u ) & 0x3u );
		ph.pod = static_cast<uint8_t>( ( info >> 4u ) & 0xFu );
		const bool hasTs = ( ( info & 0x100u ) != 0u );
		const uint8_t flc = static_cast<uint8_t>( ( info >> 9u ) & 0x3u );
		ph.extent = static_cast<uint8_t>( ( info >> 12u ) & 0xFFu );
		const uint8_t mdIdx = static_cast<uint8_t>( ( info >> 20u ) & 0xFFu );

		if ( ph.propType != 0u ) {
			if ( !readSizeHintU32( hdrBytes, cur, sizeHint, ph.nextSampleIndex ) ) {
				return importErr<std::vector<AbcPropHeader>>( ImportErrorCode::TruncatedData, kFmt, cur,
															  "abc.prop_headers", "truncated nextSampleIndex" );
			}
			if ( flc == 3u ) {
				uint32_t fc = 0u, lc = 0u;
				if ( !readSizeHintU32( hdrBytes, cur, sizeHint, fc ) ||
					 !readSizeHintU32( hdrBytes, cur, sizeHint, lc ) ) {
					return importErr<std::vector<AbcPropHeader>>( ImportErrorCode::TruncatedData, kFmt, cur,
																  "abc.prop_headers",
																  "truncated first/lastChanged" );
				}
			}
			if ( hasTs ) {
				if ( !readSizeHintU32( hdrBytes, cur, sizeHint, ph.timeSamplingIndex ) ) {
					return importErr<std::vector<AbcPropHeader>>( ImportErrorCode::TruncatedData, kFmt, cur,
																  "abc.prop_headers",
																  "truncated timeSamplingIndex" );
				}
			}
		}

		uint32_t nameLen = 0u;
		if ( !readSizeHintU32( hdrBytes, cur, sizeHint, nameLen ) || nameLen > hdrBytes.size() - cur ) {
			return importErr<std::vector<AbcPropHeader>>( ImportErrorCode::TruncatedData, kFmt, cur,
														  "abc.prop_headers", "truncated property name" );
		}
		ph.name.assign( reinterpret_cast<const char*>( hdrBytes.data() + cur ), nameLen );
		cur += nameLen;

		if ( mdIdx == 0xFFu ) {
			uint32_t mdLen = 0u;
			if ( !readSizeHintU32( hdrBytes, cur, sizeHint, mdLen ) || mdLen > hdrBytes.size() - cur ) {
				return importErr<std::vector<AbcPropHeader>>( ImportErrorCode::TruncatedData, kFmt, cur,
															  "abc.prop_headers", "truncated inline metadata" );
			}
			ph.metaData.assign( reinterpret_cast<const char*>( hdrBytes.data() + cur ), mdLen );
			cur += mdLen;
		} else if ( mdIdx < indexedMeta.size() ) {
			ph.metaData = indexedMeta[mdIdx];
		}
		headers.push_back( std::move( ph ) );
	}
	return importOk<std::vector<AbcPropHeader>>( std::move( headers ) );
}

// Reads sample `sampleIdx` raw payload (stripping Alembic Ogawa's leading 16-byte sample digest key).
[[nodiscard]] inline ImportResult<std::span<const uint8_t>>
readAbcSamplePayload( std::span<const uint8_t> bytes, uint64_t propGroupEntry, bool isArray, uint32_t sampleIdx,
					  const StandardAssetImportersConfig& cfg ) {
	auto grpRes = readOgawaGroup( bytes, propGroupEntry, cfg );
	if ( !grpRes ) {
		return importErr<std::span<const uint8_t>>( std::move( grpRes ).error() );
	}
	const auto& ch = grpRes.value();
	const size_t dataChildIdx = isArray ? ( size_t( sampleIdx ) * 2u ) : size_t( sampleIdx );
	if ( dataChildIdx >= ch.size() ) {
		return importOk<std::span<const uint8_t>>( {} );
	}
	auto dRes = readOgawaData( bytes, ch[dataChildIdx] );
	if ( !dRes ) {
		return dRes;
	}
	const auto raw = dRes.value();
	if ( raw.size() <= 16u ) {
		return importOk<std::span<const uint8_t>>( {} );
	}
	return importOk<std::span<const uint8_t>>( raw.subspan( 16u ) );
}

[[nodiscard]] inline std::vector<V3> decodeVec3Payload( std::span<const uint8_t> payload, uint8_t pod ) {
	std::vector<V3> out;
	if ( pod == 10u ) {
		const size_t n = payload.size() / 12u;
		out.resize( n );
		for ( size_t i = 0u; i < n; ++i ) {
			out[i] = simd_make_float3( readF32LE( payload.data() + i * 12u ),
									   readF32LE( payload.data() + i * 12u + 4u ),
									   readF32LE( payload.data() + i * 12u + 8u ) );
		}
	} else if ( pod == 11u ) {
		const size_t n = payload.size() / 24u;
		out.resize( n );
		for ( size_t i = 0u; i < n; ++i ) {
			out[i] = simd_make_float3( static_cast<float>( readF64LE( payload.data() + i * 24u ) ),
									   static_cast<float>( readF64LE( payload.data() + i * 24u + 8u ) ),
									   static_cast<float>( readF64LE( payload.data() + i * 24u + 16u ) ) );
		}
	}
	return out;
}

[[nodiscard]] inline std::vector<V2> decodeVec2Payload( std::span<const uint8_t> payload, uint8_t pod ) {
	std::vector<V2> out;
	if ( pod == 10u ) {
		const size_t n = payload.size() / 8u;
		out.resize( n );
		for ( size_t i = 0u; i < n; ++i ) {
			out[i] =
				simd_make_float2( readF32LE( payload.data() + i * 8u ), readF32LE( payload.data() + i * 8u + 4u ) );
		}
	} else if ( pod == 11u ) {
		const size_t n = payload.size() / 16u;
		out.resize( n );
		for ( size_t i = 0u; i < n; ++i ) {
			out[i] = simd_make_float2( static_cast<float>( readF64LE( payload.data() + i * 16u ) ),
									   static_cast<float>( readF64LE( payload.data() + i * 16u + 8u ) ) );
		}
	}
	return out;
}

[[nodiscard]] inline std::vector<int32_t> decodeInt32Payload( std::span<const uint8_t> payload ) {
	const size_t n = payload.size() / 4u;
	std::vector<int32_t> out( n );
	for ( size_t i = 0u; i < n; ++i ) {
		out[i] = readI32LE( payload.data() + i * 4u );
	}
	return out;
}

[[nodiscard]] inline std::vector<float> decodeFloatPayload( std::span<const uint8_t> payload, uint8_t pod ) {
	std::vector<float> out;
	if ( pod == 10u ) {
		const size_t n = payload.size() / 4u;
		out.resize( n );
		for ( size_t i = 0u; i < n; ++i ) {
			out[i] = readF32LE( payload.data() + i * 4u );
		}
	} else if ( pod == 11u ) {
		const size_t n = payload.size() / 8u;
		out.resize( n );
		for ( size_t i = 0u; i < n; ++i ) {
			out[i] = static_cast<float>( readF64LE( payload.data() + i * 8u ) );
		}
	}
	return out;
}

struct CompoundSubProp {
	AbcPropHeader header{};
	uint64_t groupEntry = 0u;
};

[[nodiscard]] inline ImportResult<std::vector<CompoundSubProp>>
readCompoundProps( std::span<const uint8_t> bytes, uint64_t compGroupEntry,
				   const std::vector<std::string>& indexedMeta, const StandardAssetImportersConfig& cfg ) {
	auto grpRes = readOgawaGroup( bytes, compGroupEntry, cfg );
	if ( !grpRes ) {
		return importErr<std::vector<CompoundSubProp>>( std::move( grpRes ).error() );
	}
	const auto& children = grpRes.value();
	if ( children.empty() ) {
		return importOk<std::vector<CompoundSubProp>>( {} );
	}
	auto hdrDataRes = readOgawaData( bytes, children.back() );
	if ( !hdrDataRes ) {
		return importErr<std::vector<CompoundSubProp>>( std::move( hdrDataRes ).error() );
	}
	const size_t propCount = children.size() - 1u;
	auto hdrsRes = parsePropertyHeaders( hdrDataRes.value(), propCount, indexedMeta );
	if ( !hdrsRes ) {
		return importErr<std::vector<CompoundSubProp>>( std::move( hdrsRes ).error() );
	}
	std::vector<CompoundSubProp> out;
	out.reserve( propCount );
	for ( size_t i = 0u; i < propCount; ++i ) {
		out.push_back( CompoundSubProp{ std::move( hdrsRes.value()[i] ), children[i] } );
	}
	return importOk<std::vector<CompoundSubProp>>( std::move( out ) );
}

[[nodiscard]] inline ImportResult<engine::fx::Unit>
decodeAbcObjectRecursive( std::span<const uint8_t> bytes, uint64_t objGroupEntry, const std::string& objName,
						  const std::string& objMeta, int32_t parentNodeIdx,
						  const std::vector<AbcTimeSampling>& timeSamplings,
						  const std::vector<std::string>& indexedMeta, const StandardAssetImportersConfig& cfg,
						  ImportedScene& scene, ImportedAnimationClip& animClip, uint32_t depth ) {
	constexpr ImportFormat kFmt = ImportFormat::AlembicOgawa;
	if ( depth > cfg.maxNestingDepth ) {
		return importErr<engine::fx::Unit>( ImportErrorCode::NestingDepthExceeded, kFmt, 0u, objName,
											"Alembic Ogawa object nesting exceeds max_nesting_depth" );
	}
	auto grpRes = readOgawaGroup( bytes, objGroupEntry, cfg );
	if ( !grpRes ) {
		return importErr<engine::fx::Unit>( std::move( grpRes ).error() );
	}
	const auto& children = grpRes.value();
	if ( children.size() < 2u ) {
		return importOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	int32_t myNodeIdx = parentNodeIdx;
	if ( depth > 0u ) {
		ImportedNode node{};
		node.name = objName;
		node.parentIndex = parentNodeIdx;
		myNodeIdx = static_cast<int32_t>( scene.nodes.size() );
		if ( parentNodeIdx >= 0 && static_cast<size_t>( parentNodeIdx ) < scene.nodes.size() ) {
			scene.nodes[static_cast<size_t>( parentNodeIdx )].children.push_back( myNodeIdx );
		}
		scene.nodes.push_back( std::move( node ) );
	}

	// Child 0 is the root Compound Property Group (`.prop`).
	auto rootPropsRes = readCompoundProps( bytes, children[0], indexedMeta, cfg );
	if ( !rootPropsRes ) {
		return importErr<engine::fx::Unit>( std::move( rootPropsRes ).error() );
	}

	const bool isCurvesSchema = ( objMeta.find( "AbcGeom_Curves" ) != std::string::npos );
	const bool isPolyMeshSchema = ( objMeta.find( "AbcGeom_PolyMesh" ) != std::string::npos );
	const bool isXformSchema = ( objMeta.find( "AbcGeom_Xform" ) != std::string::npos );

	for ( const auto& rp : rootPropsRes.value() ) {
		if ( rp.header.propType != 0u ) {
			continue;
		}
		if ( rp.header.name == ".geom" ) {
			auto geomPropsRes = readCompoundProps( bytes, rp.groupEntry, indexedMeta, cfg );
			if ( !geomPropsRes ) {
				return importErr<engine::fx::Unit>( std::move( geomPropsRes ).error() );
			}
			const auto& gProps = geomPropsRes.value();

			bool hasNVertices = false;
			bool hasFaceIndices = false;
			for ( const auto& gp : gProps ) {
				if ( gp.header.name == "nVertices" ) {
					hasNVertices = true;
				}
				if ( gp.header.name == ".faceIndices" ) {
					hasFaceIndices = true;
				}
			}

			if ( isCurvesSchema || ( hasNVertices && !hasFaceIndices ) ) {
				ImportedHairGroomCurves groom{};
				groom.name = objName;
				for ( const auto& gp : gProps ) {
					if ( gp.header.name == "P" && gp.header.propType == 2u ) {
						auto pl = readAbcSamplePayload( bytes, gp.groupEntry, true, 0u, cfg );
						if ( !pl ) {
							return importErr<engine::fx::Unit>( std::move( pl ).error() );
						}
						groom.controlPoints = decodeVec3Payload( pl.value(), gp.header.pod );
					} else if ( gp.header.name == "nVertices" && gp.header.propType == 2u ) {
						auto pl = readAbcSamplePayload( bytes, gp.groupEntry, true, 0u, cfg );
						if ( !pl ) {
							return importErr<engine::fx::Unit>( std::move( pl ).error() );
						}
						for ( int32_t c : decodeInt32Payload( pl.value() ) ) {
							if ( c > 0 ) {
								groom.curveVertexCounts.push_back( static_cast<uint32_t>( c ) );
							}
						}
					} else if ( ( gp.header.name == "width" || gp.header.name == "widths" ) ) {
						if ( gp.header.propType == 2u ) {
							auto pl = readAbcSamplePayload( bytes, gp.groupEntry, true, 0u, cfg );
							if ( pl ) {
								groom.widths = decodeFloatPayload( pl.value(), gp.header.pod );
							}
						} else if ( gp.header.propType == 0u ) {
							auto sub = readCompoundProps( bytes, gp.groupEntry, indexedMeta, cfg );
							if ( sub ) {
								for ( const auto& sp : sub.value() ) {
									if ( sp.header.name == ".vals" ) {
										auto pl = readAbcSamplePayload( bytes, sp.groupEntry, true, 0u, cfg );
										if ( pl ) {
											groom.widths = decodeFloatPayload( pl.value(), sp.header.pod );
										}
									}
								}
							}
						}
					} else if ( gp.header.name == ".knots" && gp.header.propType == 2u ) {
						auto pl = readAbcSamplePayload( bytes, gp.groupEntry, true, 0u, cfg );
						if ( pl ) {
							groom.knots = decodeFloatPayload( pl.value(), gp.header.pod );
						}
					}
				}
				if ( !groom.controlPoints.empty() ) {
					scene.hairGrooms.push_back( std::move( groom ) );
				}
			} else if ( isPolyMeshSchema || hasFaceIndices ) {
				ImportedMesh mesh{};
				mesh.name = objName;
				std::vector<int32_t> faceIndices;
				std::vector<int32_t> faceCounts;
				std::vector<V3> rawNormals;
				std::vector<V2> rawUvs;
				std::vector<int32_t> uvIndices;

				for ( const auto& gp : gProps ) {
					if ( gp.header.name == "P" && gp.header.propType == 2u ) {
						auto pl = readAbcSamplePayload( bytes, gp.groupEntry, true, 0u, cfg );
						if ( !pl ) {
							return importErr<engine::fx::Unit>( std::move( pl ).error() );
						}
						mesh.positions = decodeVec3Payload( pl.value(), gp.header.pod );
					} else if ( gp.header.name == ".faceIndices" && gp.header.propType == 2u ) {
						auto pl = readAbcSamplePayload( bytes, gp.groupEntry, true, 0u, cfg );
						if ( !pl ) {
							return importErr<engine::fx::Unit>( std::move( pl ).error() );
						}
						faceIndices = decodeInt32Payload( pl.value() );
					} else if ( gp.header.name == ".faceCounts" && gp.header.propType == 2u ) {
						auto pl = readAbcSamplePayload( bytes, gp.groupEntry, true, 0u, cfg );
						if ( !pl ) {
							return importErr<engine::fx::Unit>( std::move( pl ).error() );
						}
						faceCounts = decodeInt32Payload( pl.value() );
					} else if ( gp.header.name == "N" ) {
						if ( gp.header.propType == 2u ) {
							auto pl = readAbcSamplePayload( bytes, gp.groupEntry, true, 0u, cfg );
							if ( pl ) {
								rawNormals = decodeVec3Payload( pl.value(), gp.header.pod );
							}
						} else if ( gp.header.propType == 0u ) {
							auto sub = readCompoundProps( bytes, gp.groupEntry, indexedMeta, cfg );
							if ( sub ) {
								for ( const auto& sp : sub.value() ) {
									if ( sp.header.name == ".vals" ) {
										auto pl = readAbcSamplePayload( bytes, sp.groupEntry, true, 0u, cfg );
										if ( pl ) {
											rawNormals = decodeVec3Payload( pl.value(), sp.header.pod );
										}
									}
								}
							}
						}
					} else if ( gp.header.name == "uv" ) {
						if ( gp.header.propType == 2u ) {
							auto pl = readAbcSamplePayload( bytes, gp.groupEntry, true, 0u, cfg );
							if ( pl ) {
								rawUvs = decodeVec2Payload( pl.value(), gp.header.pod );
							}
						} else if ( gp.header.propType == 0u ) {
							auto sub = readCompoundProps( bytes, gp.groupEntry, indexedMeta, cfg );
							if ( sub ) {
								for ( const auto& sp : sub.value() ) {
									if ( sp.header.name == ".vals" ) {
										auto pl = readAbcSamplePayload( bytes, sp.groupEntry, true, 0u, cfg );
										if ( pl ) {
											rawUvs = decodeVec2Payload( pl.value(), sp.header.pod );
										}
									} else if ( sp.header.name == ".indices" ) {
										auto pl = readAbcSamplePayload( bytes, sp.groupEntry, true, 0u, cfg );
										if ( pl ) {
											uvIndices = decodeInt32Payload( pl.value() );
										}
									}
								}
							}
						}
					} else if ( gp.header.name == ".selfBnds" && gp.header.propType == 1u ) {
						auto pl = readAbcSamplePayload( bytes, gp.groupEntry, false, 0u, cfg );
						if ( pl && pl.value().size() >= 48u ) {
							mesh.bounds.min = simd_make_float3(
								static_cast<float>( readF64LE( pl.value().data() + 0u ) ),
								static_cast<float>( readF64LE( pl.value().data() + 8u ) ),
								static_cast<float>( readF64LE( pl.value().data() + 16u ) ) );
							mesh.bounds.max = simd_make_float3(
								static_cast<float>( readF64LE( pl.value().data() + 24u ) ),
								static_cast<float>( readF64LE( pl.value().data() + 32u ) ),
								static_cast<float>( readF64LE( pl.value().data() + 40u ) ) );
							mesh.bounds.valid = true;
						}
					}
				}

				if ( rawNormals.size() == mesh.positions.size() ) {
					mesh.normals = std::move( rawNormals );
				}
				if ( rawUvs.size() == mesh.positions.size() && uvIndices.empty() ) {
					mesh.uv0 = std::move( rawUvs );
				}
				size_t corner = 0u;
				for ( int32_t fc : faceCounts ) {
					if ( fc < 3 || corner + static_cast<size_t>( fc ) > faceIndices.size() ) {
						if ( fc > 0 ) {
							corner += static_cast<size_t>( fc );
						}
						continue;
					}
					const int32_t i0 = faceIndices[corner];
					if ( i0 < 0 || static_cast<size_t>( i0 ) >= mesh.positions.size() ) {
						return importErr<engine::fx::Unit>( ImportErrorCode::InvalidReference, kFmt, 0u,
															mesh.name, "Alembic .faceIndices out of bounds" );
					}
					for ( int32_t k = 1; k + 1 < fc; ++k ) {
						const int32_t i1 = faceIndices[corner + static_cast<size_t>( k )];
						const int32_t i2 = faceIndices[corner + static_cast<size_t>( k + 1 )];
						if ( i1 < 0 || static_cast<size_t>( i1 ) >= mesh.positions.size() || i2 < 0 ||
							 static_cast<size_t>( i2 ) >= mesh.positions.size() ) {
							return importErr<engine::fx::Unit>( ImportErrorCode::InvalidReference, kFmt, 0u,
																mesh.name,
																"Alembic .faceIndices out of bounds" );
						}
						mesh.indices.push_back( static_cast<uint32_t>( i0 ) );
						mesh.indices.push_back( static_cast<uint32_t>( i1 ) );
						mesh.indices.push_back( static_cast<uint32_t>( i2 ) );
					}
					corner += static_cast<size_t>( fc );
				}
				if ( !mesh.positions.empty() ) {
					if ( myNodeIdx >= 0 && static_cast<size_t>( myNodeIdx ) < scene.nodes.size() ) {
						const int32_t mi = static_cast<int32_t>( scene.meshes.size() );
						auto& nd = scene.nodes[static_cast<size_t>( myNodeIdx )];
						if ( nd.meshIndex < 0 ) {
							nd.meshIndex = mi;
						}
						nd.meshIndices.push_back( mi );
					}
					scene.meshes.push_back( std::move( mesh ) );
				}
			}
		} else if ( rp.header.name == ".xform" && ( isXformSchema || myNodeIdx >= 0 ) ) {
			auto xfPropsRes = readCompoundProps( bytes, rp.groupEntry, indexedMeta, cfg );
			if ( !xfPropsRes ) {
				return importErr<engine::fx::Unit>( std::move( xfPropsRes ).error() );
			}
			const CompoundSubProp* valsProp = nullptr;
			const CompoundSubProp* opsProp = nullptr;
			for ( const auto& xp : xfPropsRes.value() ) {
				if ( xp.header.name == ".vals" ) {
					valsProp = &xp;
				} else if ( xp.header.name == ".ops" ) {
					opsProp = &xp;
				}
			}
			if ( valsProp && myNodeIdx >= 0 && static_cast<size_t>( myNodeIdx ) < scene.nodes.size() ) {
				std::vector<uint8_t> ops;
				if ( opsProp ) {
					auto opsPl = readAbcSamplePayload( bytes, opsProp->groupEntry, opsProp->header.propType == 2u,
													   0u, cfg );
					if ( opsPl ) {
						ops.assign( opsPl.value().begin(), opsPl.value().end() );
					}
				}
				const uint32_t numSamples = std::max<uint32_t>( 1u, valsProp->header.nextSampleIndex );
				ImportedAnimationChannel tChan{};
				tChan.targetNodeIndex = myNodeIdx;
				tChan.targetNodeName = objName;
				tChan.path = AnimationTargetPath::Translation;
				tChan.componentsPerKey = 3u;

				for ( uint32_t s = 0u; s < numSamples; ++s ) {
					auto vPl = readAbcSamplePayload( bytes, valsProp->groupEntry,
													 valsProp->header.propType == 2u, s, cfg );
					if ( !vPl || vPl.value().size() < 8u ) {
						continue;
					}
					const size_t nD = vPl.value().size() / 8u;
					std::vector<double> vals( nD );
					for ( size_t k = 0u; k < nD; ++k ) {
						vals[k] = readF64LE( vPl.value().data() + k * 8u );
					}
					V3 tr{ 0.f, 0.f, 0.f };
					V4 rot{ 0.f, 0.f, 0.f, 1.f };
					V3 sc{ 1.f, 1.f, 1.f };
					M4 mat = matrix_identity_float4x4;
					bool usedMat = false;
					if ( ops.empty() && nD >= 16u ) {
						for ( size_t c = 0u; c < 4u; ++c ) {
							mat.columns[c] = simd_make_float4( static_cast<float>( vals[c * 4u + 0u] ),
															   static_cast<float>( vals[c * 4u + 1u] ),
															   static_cast<float>( vals[c * 4u + 2u] ),
															   static_cast<float>( vals[c * 4u + 3u] ) );
						}
						decomposeMatrixToTrs( mat, tr, rot, sc );
						usedMat = true;
					} else {
						size_t vc = 0u;
						for ( uint8_t opByte : ops ) {
							const uint8_t opType = static_cast<uint8_t>( opByte >> 4u );
							if ( opType == 0u && vc + 3u <= nD ) {
								sc = simd_make_float3( static_cast<float>( vals[vc] ),
													   static_cast<float>( vals[vc + 1u] ),
													   static_cast<float>( vals[vc + 2u] ) );
								vc += 3u;
							} else if ( opType == 1u && vc + 3u <= nD ) {
								tr = simd_make_float3( static_cast<float>( vals[vc] ),
													   static_cast<float>( vals[vc + 1u] ),
													   static_cast<float>( vals[vc + 2u] ) );
								vc += 3u;
							} else if ( opType == 3u && vc + 16u <= nD ) {
								for ( size_t c = 0u; c < 4u; ++c ) {
									mat.columns[c] =
										simd_make_float4( static_cast<float>( vals[vc + c * 4u + 0u] ),
														  static_cast<float>( vals[vc + c * 4u + 1u] ),
														  static_cast<float>( vals[vc + c * 4u + 2u] ),
														  static_cast<float>( vals[vc + c * 4u + 3u] ) );
								}
								decomposeMatrixToTrs( mat, tr, rot, sc );
								usedMat = true;
								vc += 16u;
							} else if ( opType == 4u && vc + 1u <= nD ) {
								rot = eulerXyzDegToQuat( static_cast<float>( vals[vc++] ), 0.f, 0.f );
							} else if ( opType == 5u && vc + 1u <= nD ) {
								rot = eulerXyzDegToQuat( 0.f, static_cast<float>( vals[vc++] ), 0.f );
							} else if ( opType == 6u && vc + 1u <= nD ) {
								rot = eulerXyzDegToQuat( 0.f, 0.f, static_cast<float>( vals[vc++] ) );
							}
						}
					}
					if ( s == 0u ) {
						ImportedNode& nd = scene.nodes[static_cast<size_t>( myNodeIdx )];
						nd.translation = tr;
						nd.rotationQuat = rot;
						nd.scale = sc;
						nd.localMatrix = usedMat ? mat : composeTrsMatrix( tr, rot, sc );
						nd.hasExplicitMatrix = usedMat;
					}
					if ( numSamples > 1u ) {
						const double sampleSec =
							( valsProp->header.timeSamplingIndex < timeSamplings.size() )
								? timeSamplings[valsProp->header.timeSamplingIndex].sampleTime( s )
								: static_cast<double>( s ) / 24.0;
						tChan.times.push_back( static_cast<float>( sampleSec ) );
						tChan.values.push_back( tr.x );
						tChan.values.push_back( tr.y );
						tChan.values.push_back( tr.z );
					}
				}
				if ( tChan.times.size() > 1u ) {
					animClip.durationSec = std::max( animClip.durationSec, tChan.times.back() );
					animClip.channels.push_back( std::move( tChan ) );
				}
			}
		}
	}

	// Recurse into child objects (children[1 .. N-2]) using Object Headers Data in children[N-1].
	const size_t numChildObjs = children.size() - 2u;
	if ( numChildObjs > 0u ) {
		auto objHdrRes = readOgawaData( bytes, children.back() );
		if ( !objHdrRes ) {
			return importErr<engine::fx::Unit>( std::move( objHdrRes ).error() );
		}
		const auto hdrBuf = objHdrRes.value();
		size_t cur = 0u;
		for ( size_t c = 0u; c < numChildObjs; ++c ) {
			if ( cur + 4u > hdrBuf.size() ) {
				return importErr<engine::fx::Unit>( ImportErrorCode::TruncatedData, kFmt, cur,
													"abc.obj_headers", "truncated child object name length" );
			}
			const uint32_t nameLen = readU32LE( hdrBuf.data() + cur );
			cur += 4u;
			if ( nameLen > hdrBuf.size() - cur ) {
				return importErr<engine::fx::Unit>( ImportErrorCode::TruncatedData, kFmt, cur,
													"abc.obj_headers", "truncated child object name" );
			}
			std::string childName( reinterpret_cast<const char*>( hdrBuf.data() + cur ), nameLen );
			cur += nameLen;
			if ( cur >= hdrBuf.size() ) {
				return importErr<engine::fx::Unit>( ImportErrorCode::TruncatedData, kFmt, cur,
													"abc.obj_headers", "truncated child object metadata index" );
			}
			const uint8_t mdIdx = hdrBuf[cur++];
			std::string childMeta;
			if ( mdIdx == 0xFFu ) {
				if ( cur + 4u > hdrBuf.size() ) {
					return importErr<engine::fx::Unit>( ImportErrorCode::TruncatedData, kFmt, cur,
														"abc.obj_headers", "truncated inline object metadata" );
				}
				const uint32_t mdLen = readU32LE( hdrBuf.data() + cur );
				cur += 4u;
				if ( mdLen > hdrBuf.size() - cur ) {
					return importErr<engine::fx::Unit>( ImportErrorCode::TruncatedData, kFmt, cur,
														"abc.obj_headers", "truncated inline object metadata bytes" );
				}
				childMeta.assign( reinterpret_cast<const char*>( hdrBuf.data() + cur ), mdLen );
				cur += mdLen;
			} else if ( mdIdx < indexedMeta.size() ) {
				childMeta = indexedMeta[mdIdx];
			}

			if ( auto r = decodeAbcObjectRecursive( bytes, children[1u + c], childName, childMeta, myNodeIdx,
													timeSamplings, indexedMeta, cfg, scene, animClip,
													depth + 1u );
				 !r ) {
				return r;
			}
		}
	}
	return importOk<engine::fx::Unit>( engine::fx::Unit{} );
}

[[nodiscard]] inline ImportResult<ImportedScene>
importAlembicOgawa( std::span<const uint8_t> bytes, const StandardAssetImportersConfig& cfg ) {
	constexpr ImportFormat kFmt = ImportFormat::AlembicOgawa;
	if ( bytes.size() < 16u ) {
		return importErr<ImportedScene>( ImportErrorCode::TruncatedData, kFmt, 0u, "header",
										 "Alembic Ogawa file smaller than 16-byte header" );
	}
	if ( std::memcmp( bytes.data(), "Ogawa", 5u ) != 0 ) {
		return importErr<ImportedScene>( ImportErrorCode::BadMagic, kFmt, 0u, "header",
										 "invalid Alembic Ogawa magic (expected 'Ogawa')" );
	}
	const uint8_t frozen = bytes[5];
	if ( frozen != 0xFFu ) {
		return importErr<ImportedScene>( ImportErrorCode::CorruptData, kFmt, 5u, "header",
										 "Alembic Ogawa archive is not frozen (incomplete write)" );
	}
	const uint8_t verMajor = bytes[6];
	const uint8_t verMinor = bytes[7];
	const uint64_t rootGroupOff = readU64LE( bytes.data() + 8u );
	if ( rootGroupOff == 0u || rootGroupOff >= bytes.size() ) {
		return importErr<ImportedScene>( ImportErrorCode::CorruptData, kFmt, 8u, "header",
										 "Alembic Ogawa root group offset out of bounds" );
	}

	auto rootGrpRes = readOgawaGroup( bytes, rootGroupOff, cfg );
	if ( !rootGrpRes ) {
		return importErr<ImportedScene>( std::move( rootGrpRes ).error() );
	}
	const auto& rootCh = rootGrpRes.value();
	if ( rootCh.size() < 5u ) {
		return importErr<ImportedScene>( ImportErrorCode::CorruptData, kFmt,
										 static_cast<size_t>( rootGroupOff ), "root",
										 "Alembic Ogawa root group must contain >= 5 children" );
	}

	// Child 1: Alembic file version
	std::string versionStr = std::to_string( verMajor ) + "." + std::to_string( verMinor );
	if ( auto fvRes = readOgawaData( bytes, rootCh[1] ); fvRes && fvRes.value().size() >= 4u ) {
		versionStr += "/abc" + std::to_string( readI32LE( fvRes.value().data() ) );
	}

	// Child 3: TimeSamplings
	std::vector<AbcTimeSampling> timeSamplings;
	if ( auto tsRes = readOgawaData( bytes, rootCh[3] ); tsRes ) {
		const auto buf = tsRes.value();
		size_t cur = 0u;
		while ( cur + 16u <= buf.size() ) {
			AbcTimeSampling ts{};
			ts.maxSample = readU32LE( buf.data() + cur );
			ts.timePerCycle = readF64LE( buf.data() + cur + 4u );
			const uint32_t nSamples = readU32LE( buf.data() + cur + 12u );
			cur += 16u;
			if ( size_t( nSamples ) > ( buf.size() - cur ) / 8u ) {
				break;
			}
			ts.storedTimes.resize( nSamples );
			for ( uint32_t k = 0u; k < nSamples; ++k ) {
				ts.storedTimes[k] = readF64LE( buf.data() + cur + size_t( k ) * 8u );
			}
			cur += size_t( nSamples ) * 8u;
			timeSamplings.push_back( std::move( ts ) );
		}
	}

	// Child 4: Indexed MetaData (index 0 is always empty string "")
	std::vector<std::string> indexedMeta;
	indexedMeta.emplace_back( "" );
	if ( auto mdRes = readOgawaData( bytes, rootCh[4] ); mdRes ) {
		const auto buf = mdRes.value();
		size_t cur = 0u;
		while ( cur + 4u <= buf.size() ) {
			const uint32_t len = readU32LE( buf.data() + cur );
			cur += 4u;
			if ( len > buf.size() - cur ) {
				break;
			}
			indexedMeta.emplace_back( reinterpret_cast<const char*>( buf.data() + cur ), len );
			cur += len;
		}
	}

	ImportedScene scene{};
	scene.provenance.format = kFmt;
	scene.provenance.formatVersion = std::move( versionStr );
	ImportedAnimationClip animClip{};
	animClip.name = "alembic_time_sampled";

	if ( auto r = decodeAbcObjectRecursive( bytes, rootCh[2], "/", "", -1, timeSamplings, indexedMeta, cfg,
											scene, animClip, 0u );
		 !r ) {
		return importErr<ImportedScene>( std::move( r ).error() );
	}
	if ( !animClip.channels.empty() ) {
		scene.animations.push_back( std::move( animClip ) );
	}
	if ( auto fin = finalizeImportedScene( scene, cfg, kFmt ); !fin ) {
		return importErr<ImportedScene>( std::move( fin ).error() );
	}
	return importOk<ImportedScene>( std::move( scene ) );
}

} // namespace detail::alembic

// ============================================================================
// Unified Auto-Detecting Multi-Format StandardAssetImporter
// ============================================================================

class StandardAssetImporter {
	StandardAssetImportersConfig cfg_{};

public:
	StandardAssetImporter() = default;
	explicit StandardAssetImporter( StandardAssetImportersConfig cfg ) noexcept : cfg_( std::move( cfg ) ) {}

	[[nodiscard]] const StandardAssetImportersConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] static ImportFormat detectFormat( std::span<const uint8_t> bytes,
													std::string_view pathHint = {} ) noexcept {
		// 1. Magic byte detection takes highest precedence.
		if ( bytes.size() >= 4u && std::memcmp( bytes.data(), "glTF", 4u ) == 0 ) {
			return ImportFormat::GlbBinary;
		}
		if ( bytes.size() >= 8u && std::memcmp( bytes.data(), "PXR-USDC", 8u ) == 0 ) {
			return ImportFormat::UsdCrateBinary;
		}
		if ( bytes.size() >= 4u && bytes[0] == 'P' && bytes[1] == 'K' &&
			 ( ( bytes[2] == 0x03u && bytes[3] == 0x04u ) || ( bytes[2] == 0x05u && bytes[3] == 0x06u ) ) ) {
			return ImportFormat::UsdzArchive;
		}
		if ( bytes.size() >= 5u && std::memcmp( bytes.data(), "#usda", 5u ) == 0 ) {
			return ImportFormat::UsdAscii;
		}
		if ( ( bytes.size() >= 23u && std::memcmp( bytes.data(), "Kaydara FBX Binary  \0\x1a\0", 23u ) == 0 ) ||
			 ( bytes.size() >= 18u && bytes.size() < 23u &&
			   std::memcmp( bytes.data(), "Kaydara FBX Binary", 18u ) == 0 ) ) {
			return ImportFormat::FbxBinary;
		}
		if ( bytes.size() >= 5u && std::memcmp( bytes.data(), "Ogawa", 5u ) == 0 ) {
			return ImportFormat::AlembicOgawa;
		}

		// Inspect leading non-whitespace ASCII bytes for glTF JSON / ASCII FBX.
		size_t p = 0u;
		if ( bytes.size() >= 3u && bytes[0] == 0xEFu && bytes[1] == 0xBBu && bytes[2] == 0xBFu ) {
			p = 3u;
		}
		while ( p < bytes.size() &&
				( bytes[p] == ' ' || bytes[p] == '\t' || bytes[p] == '\r' || bytes[p] == '\n' ) ) {
			++p;
		}
		if ( p < bytes.size() ) {
			if ( bytes[p] == '{' ) {
				return ImportFormat::GltfJson;
			}
			const std::string_view head( reinterpret_cast<const char*>( bytes.data() + p ),
										 std::min<size_t>( bytes.size() - p, 64u ) );
			if ( head.find( "FBX" ) != std::string_view::npos ) {
				return ImportFormat::FbxAscii;
			}
		}

		// 2. Extension fallback from pathHint.
		const size_t dot = pathHint.find_last_of( '.' );
		if ( dot != std::string_view::npos ) {
			const std::string ext = detail::toLowerAscii( pathHint.substr( dot ) );
			if ( ext == ".glb" ) {
				return ImportFormat::GlbBinary;
			}
			if ( ext == ".gltf" ) {
				return ImportFormat::GltfJson;
			}
			if ( ext == ".usdc" ) {
				return ImportFormat::UsdCrateBinary;
			}
			if ( ext == ".usda" || ext == ".usd" ) {
				return ImportFormat::UsdAscii;
			}
			if ( ext == ".usdz" ) {
				return ImportFormat::UsdzArchive;
			}
			if ( ext == ".fbx" ) {
				return ImportFormat::FbxBinary;
			}
			if ( ext == ".abc" ) {
				return ImportFormat::AlembicOgawa;
			}
		}
		return ImportFormat::Unknown;
	}

	[[nodiscard]] ImportResult<ImportedScene>
	importBytes( std::span<const uint8_t> bytes, std::string_view pathHint = {},
				 const std::filesystem::path& baseDir = {} ) const {
		if ( bytes.empty() ) {
			return importErr<ImportedScene>( ImportErrorCode::TruncatedData, ImportFormat::Unknown, 0u,
											 std::string( pathHint ), "input asset buffer is empty" );
		}
		if ( cfg_.maxFileBytes > 0u && bytes.size() > cfg_.maxFileBytes ) {
			return importErr<ImportedScene>( ImportErrorCode::LimitExceeded, ImportFormat::Unknown, 0u,
											 std::string( pathHint ), "asset size exceeds max_file_bytes" );
		}

		const ImportFormat fmt = detectFormat( bytes, pathHint );
		ImportResult<ImportedScene> res = [&]() -> ImportResult<ImportedScene> {
			switch ( fmt ) {
				case ImportFormat::GlbBinary:
					return detail::gltf::importGlb( bytes, baseDir, cfg_ );
				case ImportFormat::GltfJson:
					return detail::gltf::importGltf( bytes, baseDir, cfg_ );
				case ImportFormat::UsdAscii:
					return detail::usd::importUsda( bytes, cfg_ );
				case ImportFormat::UsdCrateBinary:
					return detail::usd::crate::importCrate( bytes, cfg_ );
				case ImportFormat::UsdzArchive:
					return detail::usd::importUsdz( bytes, cfg_ );
				case ImportFormat::FbxBinary:
					return detail::fbx::importFbxBinary( bytes, cfg_ );
				case ImportFormat::FbxAscii:
					return detail::fbx::importFbxAscii( bytes, cfg_ );
				case ImportFormat::AlembicOgawa:
					return detail::alembic::importAlembicOgawa( bytes, cfg_ );
				case ImportFormat::Unknown:
					break;
			}
			return importErr<ImportedScene>( ImportErrorCode::UnsupportedFormat, ImportFormat::Unknown, 0u,
											 std::string( pathHint ),
											 "unable to detect supported asset format (glTF/GLB/USD/FBX/ABC)" );
		}();

		if ( !res ) {
			return res;
		}
		ImportedScene scene = std::move( res ).value();
		scene.provenance.sourcePath = std::string( pathHint );
		scene.provenance.sourceByteSize = static_cast<uint64_t>( bytes.size() );
		if ( cfg_.computeSha256Provenance ) {
			scene.provenance.sha256Bytes = detail::computeSha256Bytes( bytes );
			scene.provenance.sha256Hex = detail::sha256BytesToHex( scene.provenance.sha256Bytes );
			detail::recomputeProvenanceDigests( scene, cfg_ );
		}
		return importOk<ImportedScene>( std::move( scene ) );
	}

	[[nodiscard]] ImportResult<ImportedScene> importFile( const std::filesystem::path& filePath ) const {
		std::error_code ec;
		if ( !std::filesystem::exists( filePath, ec ) || ec ) {
			return importErr<ImportedScene>( ImportErrorCode::FileNotFound, ImportFormat::Unknown, 0u,
											 filePath.string(), "asset file does not exist" );
		}
		const uint64_t fsz = std::filesystem::file_size( filePath, ec );
		if ( ec ) {
			return importErr<ImportedScene>( ImportErrorCode::IoError, ImportFormat::Unknown, 0u,
											 filePath.string(), "failed to stat asset file size" );
		}
		if ( cfg_.maxFileBytes > 0u && fsz > cfg_.maxFileBytes ) {
			return importErr<ImportedScene>( ImportErrorCode::LimitExceeded, ImportFormat::Unknown, 0u,
											 filePath.string(), "asset file exceeds max_file_bytes" );
		}
		std::ifstream ifs( filePath, std::ios::binary );
		if ( !ifs ) {
			return importErr<ImportedScene>( ImportErrorCode::IoError, ImportFormat::Unknown, 0u,
											 filePath.string(), "failed to open asset file" );
		}
		std::vector<uint8_t> bytes( static_cast<size_t>( fsz ) );
		if ( fsz > 0u ) {
			ifs.read( reinterpret_cast<char*>( bytes.data() ), static_cast<std::streamsize>( fsz ) );
			if ( !ifs ) {
				return importErr<ImportedScene>( ImportErrorCode::IoError, ImportFormat::Unknown, 0u,
												 filePath.string(), "I/O error reading asset file" );
			}
		}
		return importBytes( bytes, filePath.string(), filePath.parent_path() );
	}
};

// ============================================================================
// Event- & Effect-Driven Asset Import / Cook / Dependency Digest Pipeline
// (Coarse ordered EventBus payloads, composable engine::fx effects, and
//  wake-on-demand / sleep-when-idle SystemScheduler worker — zero locks,
//  never 1 event per vertex!)
// ============================================================================

struct AssetImportRequestEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint64_t requestId = 0u;
	uint64_t assetId = 0u;
	uint32_t flags = 0u;
	uint32_t reserved = 0u;
};
static_assert( std::is_trivially_copyable_v<AssetImportRequestEvent> );

struct AssetImportedEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint64_t requestId = 0u;
	uint64_t assetId = 0u;
	uint64_t sourceByteSize = 0u;
	uint32_t meshCount = 0u;
	uint32_t primitiveCount = 0u;
	uint32_t materialCount = 0u;
	uint32_t skeletonCount = 0u;
	uint32_t animationCount = 0u;
	uint32_t groomCount = 0u;
	uint32_t imageCount = 0u;
	uint32_t dependencyCount = 0u;
	ImportFormat format = ImportFormat::Unknown;
	ImportErrorCode errorCode = ImportErrorCode::None;
	uint8_t succeeded = 0u;
	uint8_t pad = 0u;
	std::array<uint8_t, 32> combinedSha256{};
};
static_assert( std::is_trivially_copyable_v<AssetImportedEvent> );

struct AssetDependencyChangedEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint64_t assetId = 0u;
	uint64_t previousByteSize = 0u;
	uint64_t currentByteSize = 0u;
	uint32_t dependencyCount = 0u;
	uint8_t sameSizeEdit = 0u;
	uint8_t pad[3]{};
	std::array<uint8_t, 32> previousCombinedSha256{};
	std::array<uint8_t, 32> currentCombinedSha256{};
};
static_assert( std::is_trivially_copyable_v<AssetDependencyChangedEvent> );

struct AssetImportServices {
	const StandardAssetImporter* importer = nullptr;
	std::filesystem::path baseDir{};
};

struct DependencyChangeCheckResult {
	bool changed = false;
	bool sameSizeEdit = false;
	uint64_t previousByteSize = 0u;
	uint64_t currentByteSize = 0u;
	std::array<uint8_t, 32> previousDigest{};
	std::array<uint8_t, 32> currentDigest{};
};

[[nodiscard]] inline uint64_t computeTrackedContentBytes( const ImportedScene& scene ) noexcept {
	uint64_t total = scene.provenance.sourceByteSize;
	for ( const auto& dep : scene.provenance.dependencies ) {
		if ( !dep.embedded ) {
			total += dep.byteSize;
		}
	}
	return total;
}

[[nodiscard]] inline uint32_t countScenePrimitives( const ImportedScene& scene ) noexcept {
	uint32_t total = 0u;
	for ( const auto& m : scene.meshes ) {
		total += std::max<uint32_t>( 1u, static_cast<uint32_t>( m.primitiveRanges.size() ) );
	}
	return total;
}

[[nodiscard]] inline auto importFileEffect( std::filesystem::path filePath ) {
	return engine::fx::defer<ImportedScene, ImportError, AssetImportServices>(
		[filePath = std::move( filePath )]( const AssetImportServices& svc ) -> ImportResult<ImportedScene> {
			if ( !svc.importer ) {
				return importErr<ImportedScene>( ImportErrorCode::CorruptData, ImportFormat::Unknown, 0u,
												 filePath.string(), "AssetImportServices missing importer" );
			}
			return svc.importer->importFile( filePath );
		} );
}

[[nodiscard]] inline auto importBytesEffect( std::vector<uint8_t> bytes, std::string pathHint ) {
	return engine::fx::defer<ImportedScene, ImportError, AssetImportServices>(
		[bytes = std::move( bytes ),
		 pathHint = std::move( pathHint )]( const AssetImportServices& svc ) -> ImportResult<ImportedScene> {
			if ( !svc.importer ) {
				return importErr<ImportedScene>( ImportErrorCode::CorruptData, ImportFormat::Unknown, 0u,
												 pathHint, "AssetImportServices missing importer" );
			}
			return svc.importer->importBytes( bytes, pathHint, svc.baseDir );
		} );
}

[[nodiscard]] inline auto buildCookerHandoffEffect( ImportedScene scene ) {
	return engine::fx::defer<ImportedCookerHandoff, ImportError, AssetImportServices>(
		[scene = std::move( scene )]( const AssetImportServices& svc ) -> ImportResult<ImportedCookerHandoff> {
			return importOk<ImportedCookerHandoff>( scene.toCookerHandoff( svc.baseDir ) );
		} );
}

[[nodiscard]] inline auto
checkDependencyDigestEffect( const ImportedCookerHandoff& handoff,
							 std::optional<std::array<uint8_t, 32>> previousDigest,
							 uint64_t previousByteSize, uint64_t currentByteSize ) {
	return engine::fx::defer<DependencyChangeCheckResult, ImportError, AssetImportServices>(
		[curDigest = handoff.combinedContentDigest.bytes, previousDigest, previousByteSize,
		 currentByteSize]( const AssetImportServices& ) -> ImportResult<DependencyChangeCheckResult> {
			DependencyChangeCheckResult out{};
			out.previousByteSize = previousByteSize;
			out.currentByteSize = currentByteSize;
			out.currentDigest = curDigest;
			if ( previousDigest.has_value() ) {
				out.previousDigest = *previousDigest;
				out.changed = ( *previousDigest != curDigest );
				out.sameSizeEdit = out.changed && ( previousByteSize == currentByteSize );
			}
			return importOk<DependencyChangeCheckResult>( out );
		} );
}

[[nodiscard]] inline auto importAndCookFileEffect( std::filesystem::path filePath ) {
	return importFileEffect( std::move( filePath ) ).flatMap( []( const ImportedScene& scene ) {
		return buildCookerHandoffEffect( scene );
	} );
}

using AssetImportPublishEnv = engine::fx::Env<AssetImportServices, engine::events::EventRuntime>;

[[nodiscard]] inline auto
importCookAndPublishEffect( uint64_t requestId, uint64_t assetId, std::filesystem::path filePath,
							std::optional<std::array<uint8_t, 32>> previousDigest = std::nullopt,
							uint64_t previousByteSize = 0u ) {
	return importFileEffect( std::move( filePath ) )
		.template lift<AssetImportPublishEnv>()
		.flatMap( [requestId, assetId, previousDigest, previousByteSize]( const ImportedScene& scene ) {
			return engine::fx::defer<ImportedCookerHandoff, ImportError, AssetImportPublishEnv>(
				[scene, requestId, assetId, previousDigest,
				 previousByteSize]( const AssetImportPublishEnv& env ) -> ImportResult<ImportedCookerHandoff> {
					const auto& svc = env.template get<AssetImportServices>();
					const auto& evRt = env.template get<engine::events::EventRuntime>();
					ImportedCookerHandoff handoff = scene.toCookerHandoff( svc.baseDir );
					const uint64_t curBytes = computeTrackedContentBytes( scene );
					auto depCheck =
						checkDependencyDigestEffect( handoff, previousDigest, previousByteSize, curBytes )
							.run( svc );
					if ( !depCheck ) {
						return importErr<ImportedCookerHandoff>( std::move( depCheck ).error() );
					}
					if ( evRt.bus ) {
						AssetImportedEvent ev{};
						ev.requestId = requestId;
						ev.assetId = assetId;
						ev.sourceByteSize = scene.provenance.sourceByteSize;
						ev.meshCount = static_cast<uint32_t>( scene.meshes.size() );
						ev.primitiveCount = countScenePrimitives( scene );
						ev.materialCount = static_cast<uint32_t>( scene.materials.size() );
						ev.skeletonCount = static_cast<uint32_t>( scene.skeletons.size() );
						ev.animationCount = static_cast<uint32_t>( scene.animations.size() );
						ev.groomCount = static_cast<uint32_t>( scene.hairGrooms.size() );
						ev.imageCount = static_cast<uint32_t>( scene.images.size() );
						ev.dependencyCount = static_cast<uint32_t>( scene.provenance.dependencies.size() );
						ev.format = scene.provenance.format;
						ev.errorCode = ImportErrorCode::None;
						ev.succeeded = 1u;
						ev.combinedSha256 = handoff.combinedContentDigest.bytes;
						(void)engine::events::emit<AssetImportedEvent>( ev ).run( evRt );

						if ( depCheck.value().changed ) {
							AssetDependencyChangedEvent depEv{};
							depEv.assetId = assetId;
							depEv.previousByteSize = depCheck.value().previousByteSize;
							depEv.currentByteSize = depCheck.value().currentByteSize;
							depEv.dependencyCount =
								static_cast<uint32_t>( scene.provenance.dependencies.size() );
							depEv.sameSizeEdit = depCheck.value().sameSizeEdit ? 1u : 0u;
							depEv.previousCombinedSha256 = depCheck.value().previousDigest;
							depEv.currentCombinedSha256 = depCheck.value().currentDigest;
							(void)engine::events::emit<AssetDependencyChangedEvent>( depEv ).run( evRt );
						}
					}
					return importOk<ImportedCookerHandoff>( std::move( handoff ) );
				} );
		} );
}

class AssetImportCookWorker {
	struct PendingRequest {
		uint64_t requestId = 0u;
		uint64_t assetId = 0u;
		bool isFile = true;
		std::filesystem::path filePath{};
		std::filesystem::path baseDir{};
		std::string pathHint{};
		std::vector<uint8_t> bytes{};
	};

	struct TrackedAssetState {
		std::array<uint8_t, 32> combinedSha256{};
		uint64_t sourceByteSize = 0u;
	};

	struct DeferredRequest {
		engine::events::SimTimeNs dueAtNs = 0u;
		uint64_t requestId = 0u;
	};

	StandardAssetImporter importer_{};
	std::atomic<uint64_t> nextRequestId_{ 1ull };
	std::unordered_map<uint64_t, PendingRequest> pendingById_{};
	std::deque<uint64_t> dueRequestIds_{};
	std::vector<DeferredRequest> deferredByTime_{};
	uint32_t maxRequestsPerTick_ = 8u;
	std::unordered_map<uint64_t, TrackedAssetState> trackedDigests_{};
	std::unordered_map<uint64_t, ImportResult<ImportedCookerHandoff>> completed_{};
	engine::events::EventCursor<AssetImportRequestEvent> reqCursor_{};
	engine::tick::DomainId domainId_ = engine::events::kGlobalDomain;

public:
	AssetImportCookWorker() = default;
	explicit AssetImportCookWorker( StandardAssetImportersConfig cfg,
									uint32_t maxRequestsPerTick = 8u ) noexcept
		: importer_( std::move( cfg ) ), maxRequestsPerTick_( maxRequestsPerTick ) {}

	[[nodiscard]] engine::tick::DomainId domainId() const noexcept { return domainId_; }
	[[nodiscard]] const StandardAssetImporter& importer() const noexcept { return importer_; }
	[[nodiscard]] size_t pendingCount() const noexcept { return pendingById_.size(); }
	[[nodiscard]] size_t dueCount() const noexcept { return dueRequestIds_.size(); }
	[[nodiscard]] uint32_t maxRequestsPerTick() const noexcept { return maxRequestsPerTick_; }
	void setMaxRequestsPerTick( uint32_t cap ) noexcept { maxRequestsPerTick_ = cap; }

	[[nodiscard]] engine::fx::Result<uint64_t, engine::events::EventError>
	enqueueFile( engine::events::EventBus& bus, uint64_t assetId, std::filesystem::path filePath,
				 engine::events::SimTimeNs atNs = 0u ) {
		const uint64_t reqId = nextRequestId_.fetch_add( 1ull, std::memory_order_relaxed );
		PendingRequest req{};
		req.requestId = reqId;
		req.assetId = assetId;
		req.isFile = true;
		req.baseDir = filePath.parent_path();
		req.filePath = std::move( filePath );
		auto [it, inserted] = pendingById_.emplace( reqId, std::move( req ) );
		(void)inserted;
		auto pub = bus.tryPublish<AssetImportRequestEvent>(
			atNs, engine::events::kGlobalDomain, AssetImportRequestEvent{ reqId, assetId, 0u, 0u } );
		if ( !pub ) {
			pendingById_.erase( it );
			return engine::fx::Result<uint64_t, engine::events::EventError>::failure( pub.error() );
		}
		return engine::fx::Result<uint64_t, engine::events::EventError>::success( reqId );
	}

	[[nodiscard]] engine::fx::Result<uint64_t, engine::events::EventError>
	enqueueBytes( engine::events::EventBus& bus, uint64_t assetId, std::vector<uint8_t> bytes,
				  std::string pathHint, std::filesystem::path baseDir = {},
				  engine::events::SimTimeNs atNs = 0u ) {
		const uint64_t reqId = nextRequestId_.fetch_add( 1ull, std::memory_order_relaxed );
		PendingRequest req{};
		req.requestId = reqId;
		req.assetId = assetId;
		req.isFile = false;
		req.baseDir = std::move( baseDir );
		req.pathHint = std::move( pathHint );
		req.bytes = std::move( bytes );
		auto [it, inserted] = pendingById_.emplace( reqId, std::move( req ) );
		(void)inserted;
		auto pub = bus.tryPublish<AssetImportRequestEvent>(
			atNs, engine::events::kGlobalDomain, AssetImportRequestEvent{ reqId, assetId, 1u, 0u } );
		if ( !pub ) {
			pendingById_.erase( it );
			return engine::fx::Result<uint64_t, engine::events::EventError>::failure( pub.error() );
		}
		return engine::fx::Result<uint64_t, engine::events::EventError>::success( reqId );
	}

	[[nodiscard]] bool hasCompleted( uint64_t requestId ) const { return completed_.contains( requestId ); }

	[[nodiscard]] std::optional<ImportResult<ImportedCookerHandoff>> takeCompleted( uint64_t requestId ) {
		auto it = completed_.find( requestId );
		if ( it == completed_.end() ) {
			return std::nullopt;
		}
		ImportResult<ImportedCookerHandoff> res = std::move( it->second );
		completed_.erase( it );
		return res;
	}

	[[nodiscard]] engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>
	processTick( const engine::tick::TickEnv& env ) {
		const auto& clk = env.template get<engine::tick::TickClockView>();
		const auto& evRt = env.template get<engine::events::EventRuntime>();
		auto drained = engine::events::drainEffect<AssetImportRequestEvent>( reqCursor_ ).run( evRt );
		if ( !drained ) {
			return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
				engine::tick::TickError::fromEvent( drained.error(), clk.domain ) );
		}

		// Match incoming committed request events strictly by requestId — NEVER indiscriminately drain
		// un-delivered or future-timestamped entries sitting in pendingById_!
		drained.value().forEach( [&]( const engine::events::EventEnvelope<AssetImportRequestEvent>& envEv ) {
			const uint64_t rid = envEv.payload.requestId;
			if ( !pendingById_.contains( rid ) ) {
				return;
			}
			if ( envEv.simTimeNs <= clk.simTimeNs ) {
				dueRequestIds_.push_back( rid );
			} else {
				deferredByTime_.push_back( DeferredRequest{ envEv.simTimeNs, rid } );
			}
		} );

		// Promote any previously deferred requests whose scheduled causal timestamp has now arrived.
		if ( !deferredByTime_.empty() ) {
			std::vector<DeferredRequest> stillDeferred;
			stillDeferred.reserve( deferredByTime_.size() );
			for ( const auto& def : deferredByTime_ ) {
				if ( def.dueAtNs <= clk.simTimeNs ) {
					dueRequestIds_.push_back( def.requestId );
				} else {
					stillDeferred.push_back( def );
				}
			}
			deferredByTime_ = std::move( stillDeferred );
		}

		uint32_t processedThisTick = 0u;
		while ( !dueRequestIds_.empty() ) {
			if ( maxRequestsPerTick_ > 0u && processedThisTick >= maxRequestsPerTick_ ) {
				break;
			}
			const uint64_t dueId = dueRequestIds_.front();
			dueRequestIds_.pop_front();
			auto pit = pendingById_.find( dueId );
			if ( pit == pendingById_.end() ) {
				continue;
			}
			PendingRequest req = std::move( pit->second );
			pendingById_.erase( pit );
			++processedThisTick;

			std::optional<std::array<uint8_t, 32>> prevDigest;
			uint64_t prevBytes = 0u;
			if ( auto it = trackedDigests_.find( req.assetId ); it != trackedDigests_.end() ) {
				prevDigest = it->second.combinedSha256;
				prevBytes = it->second.sourceByteSize;
			}

			AssetImportServices svc{ &importer_, req.baseDir };
			ImportResult<ImportedScene> sceneRes =
				req.isFile ? importFileEffect( req.filePath ).run( svc )
						   : importBytesEffect( std::move( req.bytes ), std::move( req.pathHint ) ).run( svc );

			if ( !sceneRes ) {
				AssetImportedEvent failEv{};
				failEv.requestId = req.requestId;
				failEv.assetId = req.assetId;
				failEv.format = sceneRes.error().format;
				failEv.errorCode = sceneRes.error().code;
				failEv.succeeded = 0u;
				auto emitRes = engine::events::emit<AssetImportedEvent>( failEv ).run( evRt );
				if ( !emitRes ) {
					return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
						engine::tick::TickError::fromEvent( emitRes.error(), clk.domain ) );
				}
				completed_.insert_or_assign(
					req.requestId, importErr<ImportedCookerHandoff>( std::move( sceneRes ).error() ) );
				continue;
			}

			ImportedScene scene = std::move( sceneRes ).value();
			const uint64_t curBytes = computeTrackedContentBytes( scene );
			const uint32_t meshCnt = static_cast<uint32_t>( scene.meshes.size() );
			const uint32_t primCnt = countScenePrimitives( scene );
			const uint32_t matCnt = static_cast<uint32_t>( scene.materials.size() );
			const uint32_t skelCnt = static_cast<uint32_t>( scene.skeletons.size() );
			const uint32_t animCnt = static_cast<uint32_t>( scene.animations.size() );
			const uint32_t groomCnt = static_cast<uint32_t>( scene.hairGrooms.size() );
			const uint32_t imgCnt = static_cast<uint32_t>( scene.images.size() );
			const uint32_t depCnt = static_cast<uint32_t>( scene.provenance.dependencies.size() );
			const ImportFormat fmt = scene.provenance.format;

			auto handoffRes = buildCookerHandoffEffect( std::move( scene ) ).run( svc );
			if ( !handoffRes ) {
				completed_.insert_or_assign(
					req.requestId, importErr<ImportedCookerHandoff>( std::move( handoffRes ).error() ) );
				continue;
			}
			ImportedCookerHandoff handoff = std::move( handoffRes ).value();
			auto depCheckRes = checkDependencyDigestEffect( handoff, prevDigest, prevBytes, curBytes ).run( svc );
			trackedDigests_[req.assetId] = TrackedAssetState{ handoff.combinedContentDigest.bytes, curBytes };

			AssetImportedEvent okEv{};
			okEv.requestId = req.requestId;
			okEv.assetId = req.assetId;
			okEv.sourceByteSize = curBytes;
			okEv.meshCount = meshCnt;
			okEv.primitiveCount = primCnt;
			okEv.materialCount = matCnt;
			okEv.skeletonCount = skelCnt;
			okEv.animationCount = animCnt;
			okEv.groomCount = groomCnt;
			okEv.imageCount = imgCnt;
			okEv.dependencyCount = depCnt;
			okEv.format = fmt;
			okEv.errorCode = ImportErrorCode::None;
			okEv.succeeded = 1u;
			okEv.combinedSha256 = handoff.combinedContentDigest.bytes;
			if ( auto em = engine::events::emit<AssetImportedEvent>( okEv ).run( evRt ); !em ) {
				return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
					engine::tick::TickError::fromEvent( em.error(), clk.domain ) );
			}

			if ( depCheckRes && depCheckRes.value().changed ) {
				AssetDependencyChangedEvent depEv{};
				depEv.assetId = req.assetId;
				depEv.previousByteSize = depCheckRes.value().previousByteSize;
				depEv.currentByteSize = depCheckRes.value().currentByteSize;
				depEv.dependencyCount = depCnt;
				depEv.sameSizeEdit = depCheckRes.value().sameSizeEdit ? 1u : 0u;
				depEv.previousCombinedSha256 = depCheckRes.value().previousDigest;
				depEv.currentCombinedSha256 = depCheckRes.value().currentDigest;
				if ( auto em = engine::events::emit<AssetDependencyChangedEvent>( depEv ).run( evRt ); !em ) {
					return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
						engine::tick::TickError::fromEvent( em.error(), clk.domain ) );
				}
			}

			completed_.insert_or_assign( req.requestId,
										 importOk<ImportedCookerHandoff>( std::move( handoff ) ) );
		}

		// Schedule immediate carryover wakeup if bounded per-tick cap left additional due events queued
		// (EventDriven domains sleep on TickAction::Continue, so wakeAfter(1) guarantees carryover drain!),
		// or wakeAt(earliestDueNs) if future-timestamped requests are waiting, else sleep until next event!
		if ( !dueRequestIds_.empty() ) {
			return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::success(
				engine::tick::TickOutcome::wakeAfter( 1u ) );
		}
		if ( !deferredByTime_.empty() ) {
			engine::events::SimTimeNs earliest = deferredByTime_.front().dueAtNs;
			for ( const auto& def : deferredByTime_ ) {
				if ( def.dueAtNs < earliest ) {
					earliest = def.dueAtNs;
				}
			}
			return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::success(
				engine::tick::TickOutcome::wakeAt( earliest ) );
		}
		return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::success(
			engine::tick::TickOutcome::sleepUntilEvent() );
	}

	void registerWithScheduler(
		engine::tick::SystemScheduler& scheduler, engine::events::EventBus& bus,
		engine::tick::DomainId domainId = engine::events::kGlobalDomain,
		bool asyncIoLane = false ) {
		domainId = scheduler.resolveApplicationDomain( "AssetImportCookWorker", domainId );
		domainId_ = domainId;
		bus.registerEvent<AssetImportRequestEvent>();
		bus.registerEvent<AssetImportedEvent>();
		bus.registerEvent<AssetDependencyChangedEvent>();

		engine::tick::DomainConfig dc{};
		dc.id = domainId;
		dc.name = "AssetImportCookWorker";
		dc.mode = engine::tick::TickMode::EventDriven;
		dc.rate = engine::tick::TickRate::eventDriven();
		dc.substeps = 1u;
		dc.maxCatchUpSteps = 4u;
		dc.priority = 75u;
		dc.reads = engine::tick::mask( engine::tick::Resource::None );
		dc.writes = engine::tick::mask( engine::tick::Resource::StreamingWorld );
		dc.startAsleep = true;
		dc.parallelSafe = false;
		dc.asyncIOLane = asyncIoLane;

		AssetImportCookWorker* self = this;
		scheduler.registerEffectDomain(
			dc, engine::fx::defer<engine::tick::TickOutcome, engine::tick::TickError, engine::tick::TickEnv>(
					[self]( const engine::tick::TickEnv& env ) { return self->processTick( env ); } ) );
		scheduler.wakeOnEvent<AssetImportRequestEvent>( domainId );
	}
};

} // namespace engine::importers
