#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Render/Visibility/GpuVisibility.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::cooker {

using engine::core::Uuid;

// ============================================================================
// OrraMetal Cooked Asset Bundle (.orracook / .orrapak) — Zero-Copy Runtime ABI
//
// Byte-exact counterpart to Tools/cook_assets.py:
//   - Strictly little-endian, 16-byte section-aligned binary layout
//   - Hardware-accelerated IEEE-802.3 CRC32 (matches Python zlib.crc32)
//   - GPU-visibility-ready 64-vertex / 124-triangle meshlets with bounding
//     spheres and normal cones convertible straight into
//     engine::render::visibility::QueryInstance
//   - Complete Box / Kaiser RGBA8 mipmap pyramids
//   - Zero heap allocations on open(), validation, and runtime queries
// ============================================================================

inline constexpr uint32_t kOrraCookMagic = 0x4B43524Fu; // "ORCK"
inline constexpr uint32_t kOrraCookVersion = 1u;
inline constexpr uint32_t kOrraCookSchemaVersion = 1u;
inline constexpr uint32_t kOrraCookFlagLittleEndianArm64 = 1u << 0u;

// Binary format ABI default & 8-bit primitive index ceiling (primitiveIndices are uint8_t 0..255).
inline constexpr uint32_t kMeshletDefaultMaxVertices = 64u;
inline constexpr uint32_t kMeshletDefaultMaxTriangles = 124u;
inline constexpr uint32_t kMeshletFormatMaxVertices = 256u;
inline constexpr uint32_t kMeshletMaxVertices = kMeshletDefaultMaxVertices;
inline constexpr uint32_t kMeshletMaxTriangles = kMeshletDefaultMaxTriangles;

struct AssetCookerConfig {
	uint32_t maxMeshletVertices = kMeshletDefaultMaxVertices;
	uint32_t maxMeshletTriangles = kMeshletDefaultMaxTriangles;
	uint32_t maxAssets = 0u;			// 0 = unbounded
	uint32_t maxMeshlets = 0u;			// 0 = unbounded
	uint32_t maxDependencies = 0u;		// 0 = unbounded
	uint32_t maxMipLevels = 0u;			// 0 = unbounded
	uint32_t maxMaterials = 0u;			// 0 = unbounded
	uint32_t maxTextures = 0u;			// 0 = unbounded
	uint32_t maxVerticesPerBundle = 0u; // 0 = unbounded
	uint32_t sectionAlignmentBytes = 16u;
	float defaultRoughness = 0.5f;
	float defaultMetallic = 0.0f;
	bool verifyChecksumOnOpen = true;

	[[nodiscard]] static engine::core::ConfigResult<AssetCookerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AssetCookerConfig cfg{};
		constexpr uint32_t kU32Max = std::numeric_limits<uint32_t>::max();
		cfg.maxMeshletVertices = r.requireUint( "max_meshlet_vertices", 3u, kMeshletFormatMaxVertices );
		cfg.maxMeshletTriangles = r.requireUint( "max_meshlet_triangles", 1u, 65535u );
		cfg.maxAssets = r.requireUint( "max_assets", 0u, kU32Max );
		cfg.maxMeshlets = r.requireUint( "max_meshlets", 0u, kU32Max );
		cfg.maxDependencies = r.requireUint( "max_dependencies", 0u, kU32Max );
		cfg.maxMipLevels = r.requireUint( "max_mip_levels", 0u, kU32Max );
		cfg.maxMaterials = r.requireUint( "max_materials", 0u, kU32Max );
		cfg.maxTextures = r.requireUint( "max_textures", 0u, kU32Max );
		cfg.maxVerticesPerBundle = r.requireUint( "max_vertices_per_bundle", 0u, kU32Max );
		cfg.sectionAlignmentBytes = r.requireUint( "section_alignment_bytes", 16u, 65536u );
		cfg.defaultRoughness = r.requireFloat( "default_roughness", 0.0f, 1.0f );
		cfg.defaultMetallic = r.requireFloat( "default_metallic", 0.0f, 1.0f );
		cfg.verifyChecksumOnOpen = r.requireBool( "verify_checksum_on_open" );
		if ( r.ok() && ( cfg.sectionAlignmentBytes & ( cfg.sectionAlignmentBytes - 1u ) ) != 0u ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "section_alignment_bytes",
					"section_alignment_bytes must be a power of two" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<AssetCookerConfig>( std::move( st ).error() );
		return engine::core::configOk<AssetCookerConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AssetCookerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AssetCookerConfig>( "Cooker/AssetCooker" );
	}
};

enum class CookAssetKind : uint32_t {
	Mesh = 1u,
	Texture = 2u,
	Material = 3u,
	Scene = 4u,
	Config = 5u,
};

enum class CookDependencyKind : uint32_t {
	Hard = 0u,
	Material = 1u,
	Texture = 2u,
	SceneMesh = 3u,
};

enum class CookTextureFormat : uint32_t {
	Rgba8Unorm = 1u,
	Rgba8Srgb = 2u,
};

enum class CookMipFilter : uint32_t {
	Box = 0u,
	Kaiser = 1u,
};

enum CookMaterialFlag : uint32_t {
	kMatFlagDoubleSided = 1u << 0u,
	kMatFlagAlphaCutout = 1u << 1u,
	kMatFlagConductive = 1u << 2u,
};

enum class CookError : uint8_t {
	TruncatedHeader,
	UnalignedBuffer,
	BadMagic,
	UnsupportedVersion,
	SizeMismatch,
	CorruptChecksum,
	OutOfBoundsSection,
	InvalidMeshlet,
	InvalidMesh,
	InvalidTextureMip,
	NonFiniteBounds,
	AssetNotFound,
	LimitExceeded,
};

// 144-byte binary bundle header (matches FMT_BUNDLE_HEADER = "<IIIIQ16s26I").
struct CookBundleHeader {
	uint32_t magic = kOrraCookMagic;
	uint32_t version = kOrraCookVersion;
	uint32_t schemaVersion = kOrraCookSchemaVersion;
	uint32_t flags = kOrraCookFlagLittleEndianArm64;
	uint64_t totalBytes = 0;
	Uuid bundleUuid{};
	uint32_t assetCount = 0;
	uint32_t dependencyCount = 0;
	uint32_t meshCount = 0;
	uint32_t meshletCount = 0;
	uint32_t vertexCount = 0;
	uint32_t vertexIndexCount = 0;
	uint32_t primitiveIndexBytes = 0;
	uint32_t textureCount = 0;
	uint32_t mipLevelCount = 0;
	uint32_t texelDataBytes = 0;
	uint32_t materialCount = 0;
	uint32_t stringTableBytes = 0;
	uint32_t assetsOffset = 0;
	uint32_t dependenciesOffset = 0;
	uint32_t meshesOffset = 0;
	uint32_t meshletsOffset = 0;
	uint32_t verticesOffset = 0;
	uint32_t vertexIndicesOffset = 0;
	uint32_t primitiveIndicesOffset = 0;
	uint32_t texturesOffset = 0;
	uint32_t mipLevelsOffset = 0;
	uint32_t texelDataOffset = 0;
	uint32_t materialsOffset = 0;
	uint32_t stringTableOffset = 0;
	uint32_t crc32 = 0;
	uint32_t reserved = 0;
};
static_assert( sizeof( CookBundleHeader ) == 144 );
static_assert( offsetof( CookBundleHeader, totalBytes ) == 16 );
static_assert( offsetof( CookBundleHeader, bundleUuid ) == 24 );
static_assert( offsetof( CookBundleHeader, assetCount ) == 40 );
static_assert( offsetof( CookBundleHeader, assetsOffset ) == 88 );
static_assert( offsetof( CookBundleHeader, crc32 ) == 136 );
static_assert( std::is_trivially_copyable_v<CookBundleHeader> );

// 48-byte asset directory entry (matches FMT_ASSET_RECORD = "<16sQQIIII").
struct CookAssetRecord {
	Uuid assetUuid{};
	uint64_t contentHashLo = 0;
	uint64_t contentHashHi = 0;
	uint32_t kind = 0;
	uint32_t payloadIndex = 0;
	uint32_t nameOffset = 0;
	uint32_t nameLength = 0;
};
static_assert( sizeof( CookAssetRecord ) == 48 );
static_assert( std::is_trivially_copyable_v<CookAssetRecord> );

// 40-byte dependency DAG edge (matches FMT_DEP_EDGE = "<16s16sII").
struct CookDependencyEdge {
	Uuid fromUuid{};
	Uuid toUuid{};
	uint32_t kind = 0;
	uint32_t reserved = 0;
};
static_assert( sizeof( CookDependencyEdge ) == 40 );
static_assert( std::is_trivially_copyable_v<CookDependencyEdge> );

// 48-byte unpacked PBR vertex (matches FMT_VERTEX = "<12f").
struct CookVertex {
	float px = 0.f, py = 0.f, pz = 0.f;
	float nx = 0.f, ny = 0.f, nz = 1.f;
	float tx = 1.f, ty = 0.f, tz = 0.f, tw = 1.f;
	float u = 0.f, v = 0.f;
};
static_assert( sizeof( CookVertex ) == 48 );
static_assert( std::is_trivially_copyable_v<CookVertex> );

// 64-byte GPU-visibility meshlet descriptor (matches FMT_MESHLET = "<4I11fI").
struct CookMeshletDesc {
	uint32_t vertexOffset = 0;
	uint32_t vertexCount = 0;
	uint32_t primitiveOffset = 0;
	uint32_t triangleCount = 0;
	float boundCenter[3]{ 0.f, 0.f, 0.f };
	float boundRadius = 0.f;
	float coneApex[3]{ 0.f, 0.f, 0.f };
	float coneCutoff = 1.f;
	float coneAxis[3]{ 0.f, 0.f, 1.f };
	uint32_t materialIndex = 0;
};
static_assert( sizeof( CookMeshletDesc ) == 64 );
static_assert( offsetof( CookMeshletDesc, boundCenter ) == 16 );
static_assert( offsetof( CookMeshletDesc, coneApex ) == 32 );
static_assert( offsetof( CookMeshletDesc, coneCutoff ) == 44 );
static_assert( std::is_trivially_copyable_v<CookMeshletDesc> );

// 64-byte cooked mesh descriptor (matches FMT_MESH_DESC = "<16s4I6f2I").
struct CookMeshDesc {
	Uuid assetUuid{};
	uint32_t firstMeshlet = 0;
	uint32_t meshletCount = 0;
	uint32_t firstVertex = 0;
	uint32_t vertexCount = 0;
	float boundsMin[3]{ 0.f, 0.f, 0.f };
	float boundsMax[3]{ 0.f, 0.f, 0.f };
	uint32_t materialIndex = 0;
	uint32_t nameOffset = 0;
};
static_assert( sizeof( CookMeshDesc ) == 64 );
static_assert( std::is_trivially_copyable_v<CookMeshDesc> );

// 24-byte texture mip descriptor (matches FMT_MIP_DESC = "<6I").
struct CookMipDesc {
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t rowPitchBytes = 0;
	uint32_t byteSize = 0;
	uint32_t dataOffset = 0;
	uint32_t reserved = 0;
};
static_assert( sizeof( CookMipDesc ) == 24 );
static_assert( std::is_trivially_copyable_v<CookMipDesc> );

// 48-byte cooked texture descriptor (matches FMT_TEX_DESC = "<16s8I").
struct CookTextureDesc {
	Uuid assetUuid{};
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t mipCount = 0;
	uint32_t firstMip = 0;
	uint32_t format = 0;
	uint32_t filterKind = 0;
	uint32_t nameOffset = 0;
	uint32_t reserved = 0;
};
static_assert( sizeof( CookTextureDesc ) == 48 );
static_assert( std::is_trivially_copyable_v<CookTextureDesc> );

// 80-byte cooked PBR material descriptor (matches FMT_MAT_DESC = "<16s16s16s6f2I").
struct CookMaterialDesc {
	Uuid assetUuid{};
	Uuid albedoTexUuid{};
	Uuid normalTexUuid{};
	float baseColor[4]{ 1.f, 1.f, 1.f, 1.f };
	float roughness = 0.5f;
	float metallic = 0.f;
	uint32_t flags = 0;
	uint32_t nameOffset = 0;
};
static_assert( sizeof( CookMaterialDesc ) == 80 );
static_assert( std::is_trivially_copyable_v<CookMaterialDesc> );

// ============================================================================
// Zero-Copy Validated Cooked Bundle View
// ============================================================================
class CookBundleView {
	const uint8_t* base = nullptr;
	size_t totalSize = 0;
	CookBundleHeader hdr{};

	static bool rangeFits( size_t offset, size_t count, size_t elemSize, size_t elemAlign,
						   size_t limit ) noexcept {
		if ( count == 0 )
			return offset <= limit;
		if ( ( offset & ( elemAlign - 1u ) ) != 0 )
			return false;
		if ( count > ( limit / elemSize ) )
			return false;
		const size_t byteLen = count * elemSize;
		return offset <= limit && byteLen <= ( limit - offset );
	}

	static bool finite3( const float v[3] ) noexcept {
		return std::isfinite( v[0] ) && std::isfinite( v[1] ) && std::isfinite( v[2] );
	}

	template <class T> std::span<const T> tableSpan( uint32_t offset, uint32_t count ) const noexcept {
		if ( !base || count == 0 )
			return {};
		return { reinterpret_cast<const T*>( base + offset ), count };
	}

public:
	CookBundleView() = default;

	static uint32_t computeBundleCrc32( std::span<const uint8_t> bytes ) noexcept {
		if ( bytes.size() < sizeof( CookBundleHeader ) )
			return 0u;
		static constexpr size_t kCrcOff = offsetof( CookBundleHeader, crc32 );
		static constexpr size_t kTailOff = kCrcOff + sizeof( uint32_t );
		static constexpr uint32_t kZero = 0u;
		uint32_t crc = 0u;
		crc = engine::core::resources::checksumUpdate( crc, bytes.data(), kCrcOff );
		crc = engine::core::resources::checksumUpdate( crc, &kZero, sizeof( kZero ) );
		crc = engine::core::resources::checksumUpdate( crc, bytes.data() + kTailOff, bytes.size() - kTailOff );
		return crc;
	}

	// Zero-copy, zero-allocation open + full structural & CRC32 validation with config-backed limits
	// (including optional SceneConfig per-mesh vertex/index caps, where 0 = unbounded).
	static fx::Result<CookBundleView, CookError> open( std::span<const uint8_t> bytes,
													   const AssetCookerConfig& cfg,
													   const engine::core::SceneConfig& sceneCfg ) noexcept {
		if ( bytes.size() < sizeof( CookBundleHeader ) )
			return fx::Result<CookBundleView, CookError>::failure( CookError::TruncatedHeader );
		if ( ( reinterpret_cast<uintptr_t>( bytes.data() ) & 7u ) != 0 )
			return fx::Result<CookBundleView, CookError>::failure( CookError::UnalignedBuffer );

		CookBundleHeader h{};
		std::memcpy( &h, bytes.data(), sizeof( CookBundleHeader ) );
		if ( h.magic != kOrraCookMagic )
			return fx::Result<CookBundleView, CookError>::failure( CookError::BadMagic );
		if ( h.version != kOrraCookVersion || h.schemaVersion != kOrraCookSchemaVersion )
			return fx::Result<CookBundleView, CookError>::failure( CookError::UnsupportedVersion );
		if ( h.totalBytes != bytes.size() )
			return fx::Result<CookBundleView, CookError>::failure( CookError::SizeMismatch );

		if ( cfg.verifyChecksumOnOpen ) {
			const uint32_t computedCrc = computeBundleCrc32( bytes );
			if ( computedCrc != h.crc32 )
				return fx::Result<CookBundleView, CookError>::failure( CookError::CorruptChecksum );
		}

		// Optional user-configured bundle ceilings (0 = unbounded).
		if ( ( cfg.maxAssets > 0u && h.assetCount > cfg.maxAssets ) ||
			 ( cfg.maxMeshlets > 0u && h.meshletCount > cfg.maxMeshlets ) ||
			 ( cfg.maxDependencies > 0u && h.dependencyCount > cfg.maxDependencies ) ||
			 ( cfg.maxMipLevels > 0u && h.mipLevelCount > cfg.maxMipLevels ) ||
			 ( cfg.maxMaterials > 0u && h.materialCount > cfg.maxMaterials ) ||
			 ( cfg.maxTextures > 0u && h.textureCount > cfg.maxTextures ) ||
			 ( cfg.maxVerticesPerBundle > 0u && h.vertexCount > cfg.maxVerticesPerBundle ) ) {
			return fx::Result<CookBundleView, CookError>::failure( CookError::LimitExceeded );
		}

		const size_t n = bytes.size();
		if ( !rangeFits( h.assetsOffset, h.assetCount, sizeof( CookAssetRecord ), alignof( CookAssetRecord ),
						 n ) ||
			 !rangeFits( h.dependenciesOffset, h.dependencyCount, sizeof( CookDependencyEdge ),
						 alignof( CookDependencyEdge ), n ) ||
			 !rangeFits( h.meshesOffset, h.meshCount, sizeof( CookMeshDesc ), alignof( CookMeshDesc ), n ) ||
			 !rangeFits( h.meshletsOffset, h.meshletCount, sizeof( CookMeshletDesc ),
						 alignof( CookMeshletDesc ), n ) ||
			 !rangeFits( h.verticesOffset, h.vertexCount, sizeof( CookVertex ), alignof( CookVertex ), n ) ||
			 !rangeFits( h.vertexIndicesOffset, h.vertexIndexCount, sizeof( uint32_t ), alignof( uint32_t ),
						 n ) ||
			 !rangeFits( h.primitiveIndicesOffset, h.primitiveIndexBytes, 1u, 1u, n ) ||
			 !rangeFits( h.texturesOffset, h.textureCount, sizeof( CookTextureDesc ),
						 alignof( CookTextureDesc ), n ) ||
			 !rangeFits( h.mipLevelsOffset, h.mipLevelCount, sizeof( CookMipDesc ), alignof( CookMipDesc ),
						 n ) ||
			 !rangeFits( h.texelDataOffset, h.texelDataBytes, 1u, 1u, n ) ||
			 !rangeFits( h.materialsOffset, h.materialCount, sizeof( CookMaterialDesc ),
						 alignof( CookMaterialDesc ), n ) ||
			 !rangeFits( h.stringTableOffset, h.stringTableBytes, 1u, 1u, n ) ) {
			return fx::Result<CookBundleView, CookError>::failure( CookError::OutOfBoundsSection );
		}

		CookBundleView view{};
		view.base = bytes.data();
		view.totalSize = bytes.size();
		view.hdr = h;

		// Validate every asset directory record (string table slice and typed payloadIndex bounds).
		for ( const auto& rec : view.assets() ) {
			if ( uint64_t( rec.nameOffset ) + uint64_t( rec.nameLength ) > h.stringTableBytes )
				return fx::Result<CookBundleView, CookError>::failure( CookError::OutOfBoundsSection );
			switch ( static_cast<CookAssetKind>( rec.kind ) ) {
				case CookAssetKind::Mesh:
					if ( rec.payloadIndex >= h.meshCount )
						return fx::Result<CookBundleView, CookError>::failure( CookError::InvalidMesh );
					break;
				case CookAssetKind::Texture:
					if ( rec.payloadIndex >= h.textureCount )
						return fx::Result<CookBundleView, CookError>::failure( CookError::InvalidTextureMip );
					break;
				case CookAssetKind::Material:
					if ( rec.payloadIndex >= h.materialCount )
						return fx::Result<CookBundleView, CookError>::failure( CookError::OutOfBoundsSection );
					break;
				case CookAssetKind::Scene:
				case CookAssetKind::Config:
					break;
				default:
					return fx::Result<CookBundleView, CookError>::failure( CookError::OutOfBoundsSection );
			}
		}

		// Validate every meshlet constraint against configured caps (default 64 verts / 124 tris;
		// user-overridable up to 256 verts due to uint8_t local primitive indices).
		const uint32_t maxVerts = cfg.maxMeshletVertices > 0u
									  ? std::min( cfg.maxMeshletVertices, kMeshletFormatMaxVertices )
									  : kMeshletFormatMaxVertices;
		const uint32_t maxTris = cfg.maxMeshletTriangles;
		const auto vIndices = view.vertexIndices();
		const auto pIndices = view.primitiveIndices();
		for ( const auto& ml : view.meshlets() ) {
			if ( ml.vertexCount == 0 || ml.vertexCount > maxVerts || ml.triangleCount == 0 ||
				 ( maxTris > 0u && ml.triangleCount > maxTris ) ) {
				return fx::Result<CookBundleView, CookError>::failure( CookError::InvalidMeshlet );
			}
			if ( ( h.materialCount > 0u && ml.materialIndex >= h.materialCount ) ||
				 ( h.materialCount == 0u && ml.materialIndex != 0u ) ) {
				return fx::Result<CookBundleView, CookError>::failure( CookError::InvalidMeshlet );
			}
			if ( uint64_t( ml.vertexOffset ) + uint64_t( ml.vertexCount ) > h.vertexIndexCount )
				return fx::Result<CookBundleView, CookError>::failure( CookError::InvalidMeshlet );
			const uint64_t primBytes = uint64_t( ml.triangleCount ) * 3ull;
			if ( uint64_t( ml.primitiveOffset ) + primBytes > h.primitiveIndexBytes )
				return fx::Result<CookBundleView, CookError>::failure( CookError::InvalidMeshlet );
			if ( !finite3( ml.boundCenter ) || !std::isfinite( ml.boundRadius ) || ml.boundRadius < 0.f ||
				 !finite3( ml.coneApex ) || !finite3( ml.coneAxis ) || !std::isfinite( ml.coneCutoff ) ) {
				return fx::Result<CookBundleView, CookError>::failure( CookError::NonFiniteBounds );
			}
			for ( uint32_t i = 0; i < ml.vertexCount; ++i ) {
				if ( vIndices[ml.vertexOffset + i] >= h.vertexCount )
					return fx::Result<CookBundleView, CookError>::failure( CookError::InvalidMeshlet );
			}
			for ( uint32_t i = 0; i < ml.triangleCount * 3u; ++i ) {
				if ( pIndices[ml.primitiveOffset + i] >= ml.vertexCount )
					return fx::Result<CookBundleView, CookError>::failure( CookError::InvalidMeshlet );
			}
		}

		// Validate every mesh range, material index, SceneConfig per-mesh caps & bounding box.
		const auto allMeshlets = view.meshlets();
		for ( const auto& m : view.meshes() ) {
			if ( uint64_t( m.firstMeshlet ) + uint64_t( m.meshletCount ) > h.meshletCount ||
				 uint64_t( m.firstVertex ) + uint64_t( m.vertexCount ) > h.vertexCount ) {
				return fx::Result<CookBundleView, CookError>::failure( CookError::InvalidMesh );
			}
			if ( ( h.materialCount > 0u && m.materialIndex >= h.materialCount ) ||
				 ( h.materialCount == 0u && m.materialIndex != 0u ) ) {
				return fx::Result<CookBundleView, CookError>::failure( CookError::InvalidMesh );
			}
			if ( !finite3( m.boundsMin ) || !finite3( m.boundsMax ) )
				return fx::Result<CookBundleView, CookError>::failure( CookError::NonFiniteBounds );
			if ( sceneCfg.maxVerticesPerMesh > 0u || sceneCfg.maxIndicesPerMesh > 0u ) {
				uint64_t meshIndexCount = 0ull;
				if ( sceneCfg.maxIndicesPerMesh > 0u ) {
					for ( uint32_t k = 0u; k < m.meshletCount; ++k ) {
						meshIndexCount += uint64_t( allMeshlets[m.firstMeshlet + k].triangleCount ) * 3ull;
					}
				}
				if ( !sceneCfg.validateMeshCounts( uint64_t( m.vertexCount ), meshIndexCount ) ) {
					return fx::Result<CookBundleView, CookError>::failure( CookError::LimitExceeded );
				}
			}
		}

		// Validate every texture mip pyramid format, row pitch, byte size & texelDataBytes bounds.
		const auto allMips = view.mipLevels();
		for ( const auto& tex : view.textures() ) {
			if ( tex.width == 0 || tex.height == 0 || tex.mipCount == 0 ||
				 uint64_t( tex.firstMip ) + uint64_t( tex.mipCount ) > h.mipLevelCount ) {
				return fx::Result<CookBundleView, CookError>::failure( CookError::InvalidTextureMip );
			}
			const auto fmt = static_cast<CookTextureFormat>( tex.format );
			if ( fmt != CookTextureFormat::Rgba8Unorm && fmt != CookTextureFormat::Rgba8Srgb )
				return fx::Result<CookBundleView, CookError>::failure( CookError::InvalidTextureMip );
			constexpr uint64_t kBytesPerPixel = 4ull;
			for ( uint32_t i = 0; i < tex.mipCount; ++i ) {
				const auto& mip = allMips[tex.firstMip + i];
				const uint64_t minRowPitch = uint64_t( mip.width ) * kBytesPerPixel;
				const uint64_t minImageBytes = uint64_t( mip.rowPitchBytes ) * uint64_t( mip.height );
				if ( mip.width == 0u || mip.height == 0u || mip.byteSize == 0u ||
					 uint64_t( mip.rowPitchBytes ) < minRowPitch || minImageBytes > uint64_t( mip.byteSize ) ||
					 uint64_t( mip.dataOffset ) + uint64_t( mip.byteSize ) > h.texelDataBytes ) {
					return fx::Result<CookBundleView, CookError>::failure( CookError::InvalidTextureMip );
				}
			}
		}

		return fx::Result<CookBundleView, CookError>::success( view );
	}

	static fx::Result<CookBundleView, CookError> open( std::span<const uint8_t> bytes,
													   const AssetCookerConfig& cfg ) noexcept {
		return open( bytes, cfg, engine::core::SceneConfig{} );
	}

	static fx::Result<CookBundleView, CookError> open( std::span<const uint8_t> bytes ) noexcept {
		return open( bytes, AssetCookerConfig{}, engine::core::SceneConfig{} );
	}

	const CookBundleHeader& header() const noexcept { return hdr; }
	size_t byteSize() const noexcept { return totalSize; }

	std::span<const CookAssetRecord> assets() const noexcept {
		return tableSpan<CookAssetRecord>( hdr.assetsOffset, hdr.assetCount );
	}
	std::span<const CookDependencyEdge> dependencies() const noexcept {
		return tableSpan<CookDependencyEdge>( hdr.dependenciesOffset, hdr.dependencyCount );
	}
	std::span<const CookMeshDesc> meshes() const noexcept {
		return tableSpan<CookMeshDesc>( hdr.meshesOffset, hdr.meshCount );
	}
	std::span<const CookMeshletDesc> meshlets() const noexcept {
		return tableSpan<CookMeshletDesc>( hdr.meshletsOffset, hdr.meshletCount );
	}
	std::span<const CookVertex> vertices() const noexcept {
		return tableSpan<CookVertex>( hdr.verticesOffset, hdr.vertexCount );
	}
	std::span<const uint32_t> vertexIndices() const noexcept {
		return tableSpan<uint32_t>( hdr.vertexIndicesOffset, hdr.vertexIndexCount );
	}
	std::span<const uint8_t> primitiveIndices() const noexcept {
		return tableSpan<uint8_t>( hdr.primitiveIndicesOffset, hdr.primitiveIndexBytes );
	}
	std::span<const CookTextureDesc> textures() const noexcept {
		return tableSpan<CookTextureDesc>( hdr.texturesOffset, hdr.textureCount );
	}
	std::span<const CookMipDesc> mipLevels() const noexcept {
		return tableSpan<CookMipDesc>( hdr.mipLevelsOffset, hdr.mipLevelCount );
	}
	std::span<const CookMaterialDesc> materials() const noexcept {
		return tableSpan<CookMaterialDesc>( hdr.materialsOffset, hdr.materialCount );
	}

	std::span<const CookMeshletDesc> meshletsOf( size_t meshIndex ) const noexcept {
		const auto ms = meshes();
		if ( meshIndex >= ms.size() )
			return {};
		return meshlets().subspan( ms[meshIndex].firstMeshlet, ms[meshIndex].meshletCount );
	}

	std::span<const CookMipDesc> mipsOf( size_t textureIndex ) const noexcept {
		const auto ts = textures();
		if ( textureIndex >= ts.size() )
			return {};
		return mipLevels().subspan( ts[textureIndex].firstMip, ts[textureIndex].mipCount );
	}

	std::span<const uint8_t> mipPixels( const CookMipDesc& mip ) const noexcept {
		if ( !base || uint64_t( mip.dataOffset ) + uint64_t( mip.byteSize ) > hdr.texelDataBytes )
			return {};
		return { base + hdr.texelDataOffset + mip.dataOffset, mip.byteSize };
	}

	std::string_view stringAt( uint32_t offset ) const noexcept {
		if ( !base || offset >= hdr.stringTableBytes )
			return {};
		const char* start = reinterpret_cast<const char*>( base + hdr.stringTableOffset + offset );
		const size_t maxLen = size_t( hdr.stringTableBytes - offset );
		size_t len = 0;
		while ( len < maxLen && start[len] != '\0' )
			++len;
		return { start, len };
	}

	fx::Result<CookAssetRecord, CookError> findAsset( const Uuid& uuid ) const noexcept {
		for ( const auto& rec : assets() ) {
			if ( rec.assetUuid == uuid )
				return fx::Result<CookAssetRecord, CookError>::success( rec );
		}
		return fx::Result<CookAssetRecord, CookError>::failure( CookError::AssetNotFound );
	}

	// Direct zero-alloc bridge from a cooked meshlet into OrraMetal's GPU Visibility ABI!
	static engine::render::visibility::QueryInstance
	makeVisibilityInstance( const CookMeshletDesc& ml, simd_int3 worldCellM, simd_float3 localOffsetCm,
							uint32_t setupIndex, uint32_t objectIndex,
							uint32_t filterMask = engine::render::visibility::kVisFilterMain ) noexcept {
		engine::render::visibility::QueryInstance qi{};
		qi.worldCellM = worldCellM;
		qi.localOffsetCm = localOffsetCm;
		qi.localBoundsCenterRadius =
			simd_make_float4( ml.boundCenter[0], ml.boundCenter[1], ml.boundCenter[2], ml.boundRadius );
		qi.localBoundsExtent = simd_make_float3( ml.boundRadius, ml.boundRadius, ml.boundRadius );
		qi.normalConeAxisCutoff =
			simd_make_float4( ml.coneAxis[0], ml.coneAxis[1], ml.coneAxis[2], ml.coneCutoff );
		qi.setupIndex = setupIndex;
		qi.objectIndex = objectIndex;
		qi.filterMask = filterMask;
		qi.parentInstanceId = engine::render::visibility::kVisNoParent;
		return qi;
	}
};

// ============================================================================
// C++20 CookBundleBuilder (mirrors Tools/cook_assets.py binary emission)
// ============================================================================
class CookBundleBuilder {
	Uuid bundleUuid{};
	AssetCookerConfig cfg_{};
	engine::core::SceneConfig sceneCfg_{};
	std::vector<CookAssetRecord> assetRecs;
	std::vector<CookDependencyEdge> depEdges;
	std::vector<CookMeshDesc> meshDescs;
	std::vector<CookMeshletDesc> meshletDescs;
	std::vector<CookVertex> verts;
	std::vector<uint32_t> vertIndices;
	std::vector<uint8_t> primIndices;
	std::vector<CookTextureDesc> texDescs;
	std::vector<CookMipDesc> mipDescs;
	std::vector<uint8_t> texelData;
	std::vector<CookMaterialDesc> matDescs;
	std::vector<uint8_t> stringTable{ 0 };

	[[nodiscard]] size_t sectionAlignment() const noexcept {
		const size_t a = cfg_.sectionAlignmentBytes;
		return ( a >= 16u && ( a & ( a - 1u ) ) == 0u ) ? a : 16u;
	}

	uint32_t addString( std::string_view s ) {
		const uint32_t off = uint32_t( stringTable.size() );
		stringTable.insert( stringTable.end(), s.begin(), s.end() );
		stringTable.push_back( 0 );
		return off;
	}

public:
	explicit CookBundleBuilder( Uuid id, const AssetCookerConfig& cfg = {},
								const engine::core::SceneConfig& sceneCfg = {} )
		: bundleUuid( id ), cfg_( cfg ), sceneCfg_( sceneCfg ) {}

	void setConfig( const AssetCookerConfig& cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const AssetCookerConfig& config() const noexcept { return cfg_; }
	void setSceneConfig( const engine::core::SceneConfig& sceneCfg ) noexcept { sceneCfg_ = sceneCfg; }
	[[nodiscard]] const engine::core::SceneConfig& sceneConfig() const noexcept { return sceneCfg_; }

	[[nodiscard]] fx::Result<uint32_t, CookError>
	tryAddMesh( std::string_view name, Uuid id, std::span<const CookVertex> meshVerts,
				std::span<const CookMeshletDesc> localMeshlets, std::span<const uint32_t> localVertIndices,
				std::span<const uint8_t> localPrimBytes, uint32_t materialIdx = 0 ) {
		if ( sceneCfg_.maxVerticesPerMesh > 0u || sceneCfg_.maxIndicesPerMesh > 0u ) {
			uint64_t meshIndexCount = 0ull;
			for ( const auto& ml : localMeshlets ) {
				meshIndexCount += uint64_t( ml.triangleCount ) * 3ull;
			}
			const uint64_t effectiveIndexCount = std::max<uint64_t>( meshIndexCount, localPrimBytes.size() );
			if ( !sceneCfg_.validateMeshCounts( uint64_t( meshVerts.size() ), effectiveIndexCount ) ) {
				return fx::Result<uint32_t, CookError>::failure( CookError::LimitExceeded );
			}
		}

		const uint32_t nameOff = addString( name );
		const uint32_t meshIdx = uint32_t( meshDescs.size() );
		const uint32_t firstVertex = uint32_t( verts.size() );
		const uint32_t firstMeshlet = uint32_t( meshletDescs.size() );
		const uint32_t baseVertIdxOff = uint32_t( vertIndices.size() );
		const uint32_t basePrimOff = uint32_t( primIndices.size() );

		float bmin[3]{ 0.f, 0.f, 0.f };
		float bmax[3]{ 0.f, 0.f, 0.f };
		if ( !meshVerts.empty() ) {
			bmin[0] = bmax[0] = meshVerts[0].px;
			bmin[1] = bmax[1] = meshVerts[0].py;
			bmin[2] = bmax[2] = meshVerts[0].pz;
			for ( const auto& v : meshVerts ) {
				bmin[0] = std::min( bmin[0], v.px );
				bmin[1] = std::min( bmin[1], v.py );
				bmin[2] = std::min( bmin[2], v.pz );
				bmax[0] = std::max( bmax[0], v.px );
				bmax[1] = std::max( bmax[1], v.py );
				bmax[2] = std::max( bmax[2], v.pz );
			}
		}

		verts.insert( verts.end(), meshVerts.begin(), meshVerts.end() );
		for ( uint32_t idx : localVertIndices )
			vertIndices.push_back( firstVertex + idx );
		primIndices.insert( primIndices.end(), localPrimBytes.begin(), localPrimBytes.end() );
		for ( auto ml : localMeshlets ) {
			ml.vertexOffset += baseVertIdxOff;
			ml.primitiveOffset += basePrimOff;
			meshletDescs.push_back( ml );
		}

		CookMeshDesc md{};
		md.assetUuid = id;
		md.firstMeshlet = firstMeshlet;
		md.meshletCount = uint32_t( localMeshlets.size() );
		md.firstVertex = firstVertex;
		md.vertexCount = uint32_t( meshVerts.size() );
		std::memcpy( md.boundsMin, bmin, sizeof( bmin ) );
		std::memcpy( md.boundsMax, bmax, sizeof( bmax ) );
		md.materialIndex = materialIdx;
		md.nameOffset = nameOff;
		meshDescs.push_back( md );

		CookAssetRecord rec{};
		rec.assetUuid = id;
		rec.kind = uint32_t( CookAssetKind::Mesh );
		rec.payloadIndex = meshIdx;
		rec.nameOffset = nameOff;
		rec.nameLength = uint32_t( name.size() );
		assetRecs.push_back( rec );
		return fx::Result<uint32_t, CookError>::success( meshIdx );
	}

	uint32_t addMesh( std::string_view name, Uuid id, std::span<const CookVertex> meshVerts,
					  std::span<const CookMeshletDesc> localMeshlets,
					  std::span<const uint32_t> localVertIndices, std::span<const uint8_t> localPrimBytes,
					  uint32_t materialIdx = 0 ) {
		auto res =
			tryAddMesh( name, id, meshVerts, localMeshlets, localVertIndices, localPrimBytes, materialIdx );
		if ( !res )
			throw std::length_error( "CookBundleBuilder::addMesh exceeded SceneConfig per-mesh limit" );
		return res.value();
	}

	uint32_t
	addTexture( std::string_view name, Uuid id, uint32_t width, uint32_t height, CookTextureFormat format,
				CookMipFilter filter,
				std::span<const std::pair<std::pair<uint32_t, uint32_t>, std::span<const uint8_t>>> mips ) {
		const uint32_t nameOff = addString( name );
		const uint32_t texIdx = uint32_t( texDescs.size() );
		const uint32_t firstMip = uint32_t( mipDescs.size() );
		const size_t align = sectionAlignment();
		for ( const auto& [dims, pixels] : mips ) {
			const size_t alignedOff = core::alignUp( texelData.size(), align );
			texelData.resize( alignedOff, 0u );
			CookMipDesc md{};
			md.width = dims.first;
			md.height = dims.second;
			md.rowPitchBytes = dims.first * 4u;
			md.byteSize = uint32_t( pixels.size() );
			md.dataOffset = uint32_t( alignedOff );
			mipDescs.push_back( md );
			texelData.insert( texelData.end(), pixels.begin(), pixels.end() );
		}
		CookTextureDesc td{};
		td.assetUuid = id;
		td.width = width;
		td.height = height;
		td.mipCount = uint32_t( mips.size() );
		td.firstMip = firstMip;
		td.format = uint32_t( format );
		td.filterKind = uint32_t( filter );
		td.nameOffset = nameOff;
		texDescs.push_back( td );

		CookAssetRecord rec{};
		rec.assetUuid = id;
		rec.kind = uint32_t( CookAssetKind::Texture );
		rec.payloadIndex = texIdx;
		rec.nameOffset = nameOff;
		rec.nameLength = uint32_t( name.size() );
		assetRecs.push_back( rec );
		return texIdx;
	}

	uint32_t addMaterial( std::string_view name, Uuid id, Uuid albedoTex, Uuid normalTex,
						  const std::array<float, 4>& baseColor, float roughness, float metallic,
						  uint32_t flags = 0u ) {
		const uint32_t nameOff = addString( name );
		const uint32_t matIdx = uint32_t( matDescs.size() );
		CookMaterialDesc md{};
		md.assetUuid = id;
		md.albedoTexUuid = albedoTex;
		md.normalTexUuid = normalTex;
		std::memcpy( md.baseColor, baseColor.data(), sizeof( md.baseColor ) );
		md.roughness = roughness;
		md.metallic = metallic;
		md.flags = flags;
		md.nameOffset = nameOff;
		matDescs.push_back( md );

		CookAssetRecord rec{};
		rec.assetUuid = id;
		rec.kind = uint32_t( CookAssetKind::Material );
		rec.payloadIndex = matIdx;
		rec.nameOffset = nameOff;
		rec.nameLength = uint32_t( name.size() );
		assetRecs.push_back( rec );
		return matIdx;
	}

	void addDependency( Uuid from, Uuid to, CookDependencyKind kind = CookDependencyKind::Hard ) {
		depEdges.push_back( CookDependencyEdge{ from, to, uint32_t( kind ), 0u } );
	}

	std::vector<uint8_t> build() const {
		CookBundleHeader h{};
		h.bundleUuid = bundleUuid;
		h.assetCount = uint32_t( assetRecs.size() );
		h.dependencyCount = uint32_t( depEdges.size() );
		h.meshCount = uint32_t( meshDescs.size() );
		h.meshletCount = uint32_t( meshletDescs.size() );
		h.vertexCount = uint32_t( verts.size() );
		h.vertexIndexCount = uint32_t( vertIndices.size() );
		h.primitiveIndexBytes = uint32_t( primIndices.size() );
		h.textureCount = uint32_t( texDescs.size() );
		h.mipLevelCount = uint32_t( mipDescs.size() );
		h.texelDataBytes = uint32_t( texelData.size() );
		h.materialCount = uint32_t( matDescs.size() );
		h.stringTableBytes = uint32_t( stringTable.size() );

		const size_t align = sectionAlignment();
		size_t cursor = core::alignUp( sizeof( CookBundleHeader ), align );
		auto place = [&]( size_t bytes ) -> uint32_t {
			const uint32_t off = uint32_t( cursor );
			cursor = core::alignUp( cursor + bytes, align );
			return off;
		};

		h.assetsOffset = place( assetRecs.size() * sizeof( CookAssetRecord ) );
		h.dependenciesOffset = place( depEdges.size() * sizeof( CookDependencyEdge ) );
		h.meshesOffset = place( meshDescs.size() * sizeof( CookMeshDesc ) );
		h.meshletsOffset = place( meshletDescs.size() * sizeof( CookMeshletDesc ) );
		h.verticesOffset = place( verts.size() * sizeof( CookVertex ) );
		h.vertexIndicesOffset = place( vertIndices.size() * sizeof( uint32_t ) );
		h.primitiveIndicesOffset = place( primIndices.size() );
		h.texturesOffset = place( texDescs.size() * sizeof( CookTextureDesc ) );
		h.mipLevelsOffset = place( mipDescs.size() * sizeof( CookMipDesc ) );
		h.texelDataOffset = place( texelData.size() );
		h.materialsOffset = place( matDescs.size() * sizeof( CookMaterialDesc ) );
		h.stringTableOffset = place( stringTable.size() );
		h.totalBytes = cursor;

		std::vector<uint8_t> blob( cursor, 0u );
		std::memcpy( blob.data(), &h, sizeof( h ) );
		auto copySec = [&]( uint32_t off, const void* src, size_t bytes ) {
			if ( bytes > 0 )
				std::memcpy( blob.data() + off, src, bytes );
		};
		copySec( h.assetsOffset, assetRecs.data(), assetRecs.size() * sizeof( CookAssetRecord ) );
		copySec( h.dependenciesOffset, depEdges.data(), depEdges.size() * sizeof( CookDependencyEdge ) );
		copySec( h.meshesOffset, meshDescs.data(), meshDescs.size() * sizeof( CookMeshDesc ) );
		copySec( h.meshletsOffset, meshletDescs.data(), meshletDescs.size() * sizeof( CookMeshletDesc ) );
		copySec( h.verticesOffset, verts.data(), verts.size() * sizeof( CookVertex ) );
		copySec( h.vertexIndicesOffset, vertIndices.data(), vertIndices.size() * sizeof( uint32_t ) );
		copySec( h.primitiveIndicesOffset, primIndices.data(), primIndices.size() );
		copySec( h.texturesOffset, texDescs.data(), texDescs.size() * sizeof( CookTextureDesc ) );
		copySec( h.mipLevelsOffset, mipDescs.data(), mipDescs.size() * sizeof( CookMipDesc ) );
		copySec( h.texelDataOffset, texelData.data(), texelData.size() );
		copySec( h.materialsOffset, matDescs.data(), matDescs.size() * sizeof( CookMaterialDesc ) );
		copySec( h.stringTableOffset, stringTable.data(), stringTable.size() );

		const uint32_t crc = CookBundleView::computeBundleCrc32( blob );
		std::memcpy( blob.data() + offsetof( CookBundleHeader, crc32 ), &crc, sizeof( crc ) );
		return blob;
	}
};

} // namespace engine::cooker
