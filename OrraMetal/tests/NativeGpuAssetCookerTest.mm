// Live Apple Silicon Metal 3.1 GPU + C++20 Verification Suite for Build/Cook Lane 4:
//   - OrraMetal/Engine/Cooker/NativeGpuAssetCooker.{h,hpp,metal}
//   - OrraMetal/Engine/Config/Cooker/native_gpu_asset_cooker_config.json
//
// Verifies:
//   Suite 0: Exact POD ABI static_asserts, strict Engine JSON config + upward overrides
//            + 6 negative controls + zero-cost disabled path
//   Suite 1: Forsyth linear-speed vertex-cache optimizer (strict ACMR reduction), 3D Hilbert
//            spatial meshlets (bounds & normal cones), 16-bit quantized vertices (3x leaner,
//            sub-mm round-trip), multi-level QEM ClusterLodDag monotonicity, & throughput telemetry
//   Suite 2: Live Metal 3.1 GPU Kaiser mipchain, ASTC 4x4 / 6x6 / 8x8, BC7 Mode 6, & NTC
//            8x8/16x16 encoding (4x..16x VRAM reduction, >=30 dB PSNR, hardware ASTC/BC7
//            texture-unit decode parity, CPU<->GPU consistency, 0 NaN/Inf)
//   Suite 3: Apple LZFSE & LZ4 ORCK v2 streaming chunk pack/unpack, ORCK v1 backward
//            compatibility, CRC32 & SHA-256 single-bit corruption rejection, & live
//            Apple Silicon MTLIOCommandQueue hardware decompression readback!

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Cooker/AssetCooker.hpp"
#include "Engine/Cooker/NativeGpuAssetCooker.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/World/ClusterLodDag.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

using namespace engine::cooker;
using engine::core::ConfigErrorCode;
using engine::core::ConfigRegistry;
using engine::core::Uuid;

void require( bool cond, const std::string& msg ) {
	if ( !cond ) {
		std::fprintf( stderr, "[FAIL] NativeGpuAssetCookerTest: %s\n", msg.c_str() );
		throw std::runtime_error( "NativeGpuAssetCookerTest FAILED: " + msg );
	}
}

std::filesystem::path findRepoRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::is_directory( cur / "OrraMetal" / "Engine" / "Config", ec ) ) {
			return cur;
		}
		if ( std::filesystem::is_directory( cur / "Engine" / "Config", ec ) &&
			 cur.filename() == "OrraMetal" ) {
			return cur.parent_path();
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	throw std::runtime_error( "Unable to locate repo root containing OrraMetal/Engine/Config" );
}

std::vector<uint8_t> readFileBytes( const std::filesystem::path& p ) {
	std::ifstream ifs( p, std::ios::binary );
	require( bool( ifs ), "Failed to open file: " + p.string() );
	return std::vector<uint8_t>( std::istreambuf_iterator<char>( ifs ), std::istreambuf_iterator<char>() );
}

Uuid makeTestUuid( uint32_t domain, uint32_t id ) noexcept {
	Uuid u{};
	std::memcpy( u.bytes.data(), &domain, 4u );
	std::memcpy( u.bytes.data() + 4u, &id, 4u );
	const uint64_t tag = 0x4F52434B56325453ull ^ ( uint64_t( domain ) << 32u ) ^ uint64_t( id );
	std::memcpy( u.bytes.data() + 8u, &tag, 8u );
	return u;
}

struct TempDirGuard {
	std::filesystem::path dir{};

	explicit TempDirGuard( std::string_view tag ) {
		std::error_code ec;
		dir = std::filesystem::temp_directory_path( ec ) /
			  ( "orra_native_cooker_" + std::string( tag ) + "_" + std::to_string( ::getpid() ) );
		std::filesystem::remove_all( dir, ec );
		std::filesystem::create_directories( dir, ec );
		require( !ec && std::filesystem::is_directory( dir, ec ),
				 "Failed to create temp directory: " + dir.string() );
	}

	~TempDirGuard() {
		std::error_code ec;
		std::filesystem::remove_all( dir, ec );
	}

	[[nodiscard]] std::string file( std::string_view name ) const { return ( dir / name ).string(); }
};

// Build a smooth parametric 3D wavy torus mesh with row-major (unoptimized) indices:
// segU=180, segV=180 -> 32,400 vertices and 64,800 triangles.
void buildWavyTorusMesh( uint32_t segU, uint32_t segV, std::vector<CookVertex>& outVerts,
						 std::vector<uint32_t>& outIndices ) {
	constexpr float kTwoPi = 6.28318530718f;
	constexpr float kMajorR = 4.0f;
	constexpr float kMinorR = 1.4f;
	outVerts.clear();
	outVerts.reserve( static_cast<size_t>( segU ) * segV );
	for ( uint32_t iv = 0u; iv < segV; ++iv ) {
		const float vf = static_cast<float>( iv ) / static_cast<float>( segV );
		const float phi = vf * kTwoPi;
		const float cosP = std::cos( phi );
		const float sinP = std::sin( phi );
		for ( uint32_t iu = 0u; iu < segU; ++iu ) {
			const float uf = static_cast<float>( iu ) / static_cast<float>( segU );
			const float theta = uf * kTwoPi;
			const float cosT = std::cos( theta );
			const float sinT = std::sin( theta );
			const float ripple = 0.12f * std::sin( 5.0f * theta + 3.0f * phi );
			const float rTube = kMinorR + ripple;
			const float ringR = kMajorR + rTube * cosP;

			CookVertex v{};
			v.px = ringR * cosT;
			v.py = ringR * sinT;
			v.pz = rTube * sinP;

			const simd_float3 n = simd_normalize( simd_float3{ cosP * cosT, cosP * sinT, sinP } );
			const simd_float3 t = simd_normalize( simd_float3{ -sinT, cosT, 0.0f } );
			v.nx = n.x;
			v.ny = n.y;
			v.nz = n.z;
			v.tx = t.x;
			v.ty = t.y;
			v.tz = t.z;
			v.tw = ( ( iu + iv ) & 1u ) ? -1.0f : 1.0f;
			v.u = uf;
			v.v = vf;
			outVerts.push_back( v );
		}
	}

	outIndices.clear();
	outIndices.reserve( static_cast<size_t>( segU ) * segV * 6u );
	for ( uint32_t iv = 0u; iv < segV; ++iv ) {
		const uint32_t ivNext = ( iv + 1u ) % segV;
		for ( uint32_t iu = 0u; iu < segU; ++iu ) {
			const uint32_t iuNext = ( iu + 1u ) % segU;
			const uint32_t v00 = iv * segU + iu;
			const uint32_t v10 = iv * segU + iuNext;
			const uint32_t v01 = ivNext * segU + iu;
			const uint32_t v11 = ivNext * segU + iuNext;
			outIndices.push_back( v00 );
			outIndices.push_back( v10 );
			outIndices.push_back( v11 );
			outIndices.push_back( v00 );
			outIndices.push_back( v11 );
			outIndices.push_back( v01 );
		}
	}
}

// Synthesize a rich multi-frequency PBR albedo+alpha test texture (exact multiple of 4, 6, 8, 16).
std::vector<uint8_t> buildSyntheticPbrTexture( uint32_t width, uint32_t height ) {
	std::vector<uint8_t> rgba( static_cast<size_t>( width ) * height * 4u, 255u );
	for ( uint32_t y = 0u; y < height; ++y ) {
		const float fy = static_cast<float>( y ) / static_cast<float>( height );
		for ( uint32_t x = 0u; x < width; ++x ) {
			const float fx = static_cast<float>( x ) / static_cast<float>( width );
			const float waveA = 0.5f + 0.5f * std::sin( 6.2831853f * ( 2.0f * fx + 1.0f * fy ) );
			const float waveB = 0.5f + 0.5f * std::cos( 6.2831853f * ( 3.0f * fy - 1.5f * fx ) );
			const float waveC = 0.5f + 0.5f * std::sin( 6.2831853f * ( 6.0f * fx + 5.0f * fy ) );
			const float detail = 0.04f * std::sin( 6.2831853f * ( 14.0f * fx - 11.0f * fy ) );

			const float r = std::clamp( 0.18f + 0.58f * waveA + 0.16f * waveC + detail, 0.0f, 1.0f );
			const float g = std::clamp( 0.14f + 0.52f * waveB + 0.22f * waveA - detail, 0.0f, 1.0f );
			const float b = std::clamp( 0.22f + 0.45f * ( 1.0f - waveA ) + 0.24f * waveB + detail, 0.0f, 1.0f );
			const float a = std::clamp( 0.62f + 0.34f * ( 0.5f * waveA + 0.5f * waveB ), 0.0f, 1.0f );

			const size_t off = ( static_cast<size_t>( y ) * width + x ) * 4u;
			rgba[off + 0u] = static_cast<uint8_t>( std::lrintf( r * 255.0f ) );
			rgba[off + 1u] = static_cast<uint8_t>( std::lrintf( g * 255.0f ) );
			rgba[off + 2u] = static_cast<uint8_t>( std::lrintf( b * 255.0f ) );
			rgba[off + 3u] = static_cast<uint8_t>( std::lrintf( a * 255.0f ) );
		}
	}
	return rgba;
}

// ============================================================================
// Suite 0: ABI static_asserts, Engine Config, Upward Overrides, 6 Negative Controls & Disabled Path
// ============================================================================
NativeGpuAssetCookerConfig runSuite0ConfigAndAbi( const std::filesystem::path& repoRoot ) {
	std::cout << "[Suite 0] ABI POD static_asserts, Engine JSON config, upward overrides, negative controls "
				 "& disabled path...\n";

	static_assert( sizeof( QuantizedVertex16 ) == 16 );
	static_assert( sizeof( CookedMeshletV2 ) == 64 );
	static_assert( sizeof( CookedStreamChunkHeader ) == 48 );
	static_assert( sizeof( CookerUniformsGpu ) == 96 );
	static_assert( sizeof( CookerThroughputStats ) == 64 );
	static_assert( sizeof( OrckV2BundleHeader ) == 96 );
	static_assert( sizeof( NtcLatentTile32 ) == 32 );
	static_assert( sizeof( NtcLatentTile64 ) == 64 );
	static_assert( std::is_trivially_copyable_v<QuantizedVertex16> );
	static_assert( std::is_trivially_copyable_v<CookedMeshletV2> );
	static_assert( std::is_trivially_copyable_v<CookedStreamChunkHeader> );
	static_assert( std::is_trivially_copyable_v<CookerUniformsGpu> );
	static_assert( std::is_trivially_copyable_v<CookerThroughputStats> );

	// Verify Engine cooker config exists and is non-empty.
	const auto engineCfgPath =
		repoRoot / "OrraMetal" / "Engine" / "Config" / "Cooker" / "native_gpu_asset_cooker_config.json";
	const auto engineBytes = readFileBytes( engineCfgPath );
	require( !engineBytes.empty(), "Engine native_gpu_asset_cooker_config.json must be non-empty" );

	ConfigRegistry reg( repoRoot / "OrraMetal" );
	auto loadedEngine = NativeGpuAssetCookerConfig::loadDefaultConfig( reg );
	require( bool( loadedEngine ),
			 "Failed to load Engine cooker config: " + ( loadedEngine ? "" : loadedEngine.error().format() ) );
	const NativeGpuAssetCookerConfig defaultCfg = *loadedEngine.value();
	require( defaultCfg.enabled, "default config must have enabled=true" );
	require( defaultCfg.maxMeshletVertices == 64u && defaultCfg.maxMeshletTriangles == 124u,
			 "default meshlet caps must be 64v/124t" );
	require( defaultCfg.vertexCacheSize == 32u && defaultCfg.maxLodLevels == 4u,
			 "default vertex cache/LOD config mismatch" );
	require( defaultCfg.astcBlockWidth == 4u && defaultCfg.astcBlockHeight == 4u,
			 "default ASTC footprint must be 4x4" );
	require( defaultCfg.ntcTileSize == 8u && defaultCfg.ntcLatentChannels == 2u && defaultCfg.ntcQuantBits == 4u,
			 "default NTC parameters mismatch" );
	require( defaultCfg.chunkCompressionCodec == "lzfse" && defaultCfg.chunkBlockSizeBytes == 262144u,
			 "default chunk streaming parameters mismatch" );

	// Upward overrides via ConfigRegistry hot-reload.
	reg.setEngineOverrideJson( "Cooker/NativeGpuAssetCooker",
							   R"({
								 "max_meshlet_vertices": 128,
								 "max_meshlet_triangles": 256,
								 "max_lod_levels": 8,
								 "astc_block_width": 6,
								 "astc_block_height": 6,
								 "ntc_tile_size": 16,
								 "chunk_compression_codec": "lz4",
								 "chunk_block_size_bytes": 1048576,
								 "thread_worker_budget": 32,
								 "memory_budget_mib": 2048
							   })" );
	auto reloaded = reg.reloadIfModified( "Engine/Cooker/NativeGpuAssetCooker" );
	require( bool( reloaded ) && reloaded.value() == engine::core::ReloadStatus::Reloaded,
			 "Upward config override reload failed" );
	const auto& upCfg = reg.get<NativeGpuAssetCookerConfig>( "Engine/Cooker/NativeGpuAssetCooker" );
	require( upCfg.maxMeshletVertices == 128u && upCfg.maxMeshletTriangles == 256u && upCfg.maxLodLevels == 8u &&
				 upCfg.astcBlockWidth == 6u && upCfg.ntcTileSize == 16u &&
				 upCfg.resolvedChunkCodec() == kChunkLz4 && upCfg.chunkBlockSizeBytes == 1048576u &&
				 upCfg.threadWorkerBudget == 32u && upCfg.memoryBudgetMib == 2048u,
			 "Upward config overrides did not apply cleanly" );

	// 6 strict negative controls must fail loudly AND preserve prior valid config intact!
	auto expectReject = [&]( std::string_view patch, ConfigErrorCode expectedCode, const char* label ) {
		reg.setEngineOverrideJson( "Cooker/NativeGpuAssetCooker", std::string( patch ) );
		auto res = reg.reloadIfModified( "Engine/Cooker/NativeGpuAssetCooker" );
		require( !res, std::string( "Invalid override unexpectedly succeeded: " ) + label );
		require( res.error().code == expectedCode,
				 std::string( "Wrong ConfigErrorCode for " ) + label + ": " + res.error().format() );
		require( reg.get<NativeGpuAssetCookerConfig>( "Engine/Cooker/NativeGpuAssetCooker" ).maxMeshletVertices ==
					 128u,
				 "Prior valid config was mutated after rejected override" );
	};
	expectReject( R"({"unknown_cooker_knob": 99})", ConfigErrorCode::UnknownKey, "unknown key" );
	expectReject( R"({"max_meshlet_vertices": 512})", ConfigErrorCode::RangeViolation,
				  "meshlet vertices > uint8 ABI ceiling" );
	expectReject( R"({"astc_block_width": 4, "astc_block_height": 6})", ConfigErrorCode::RangeViolation,
				  "non-square ASTC footprint" );
	expectReject( R"({"chunk_compression_codec": "deflate"})", ConfigErrorCode::RangeViolation,
				  "invalid chunk compression codec" );
	expectReject( R"({"chunk_block_size_bytes": 100000})", ConfigErrorCode::RangeViolation,
				  "non-power-of-two chunk block size" );
	expectReject( R"({"ntc_tile_size": 12})", ConfigErrorCode::RangeViolation, "invalid NTC tile size" );

	// Zero-cost disabled path check.
	NativeGpuAssetCookerConfig disabledCfg = defaultCfg;
	disabledCfg.enabled = false;
	std::vector<CookVertex> tinyV( 3 );
	std::vector<uint32_t> tinyI{ 0u, 1u, 2u };
	const auto t0 = std::chrono::steady_clock::now();
	auto disabledMeshRes = cookMeshToMeshletsAndLodDag( tinyV, tinyI, disabledCfg );
	const auto t1 = std::chrono::steady_clock::now();
	const double disabledUs = std::chrono::duration<double, std::micro>( t1 - t0 ).count();
	require( !disabledMeshRes && disabledMeshRes.error() == NativeCookError::Disabled,
			 "Disabled cooker must return NativeCookError::Disabled" );
	std::array<StreamChunkInput, 1> dummyChunk{ StreamChunkInput{ std::span<const uint8_t>{}, 0u, 0u } };
	auto disabledPackRes = packOrckV2StreamBundle( makeTestUuid( 1u, 0u ), dummyChunk, disabledCfg, kChunkLzfse );
	require( !disabledPackRes && disabledPackRes.error() == NativeCookError::Disabled,
			 "Disabled packOrckV2StreamBundle must return NativeCookError::Disabled" );

	std::printf( "  [PASS] Suite 0: 8 POD ABIs exact, Engine JSON config verified, upward overrides OK, "
				 "6/6 negative controls rejected, disabled path %.2f us.\n",
				 disabledUs );
	return defaultCfg;
}

// ============================================================================
// Suite 1: Forsyth VCache + Hilbert Meshlets + QuantizedVertex16 + ClusterLodDag Proof
// ============================================================================
CookedMeshAssetV2 runSuite1MeshletAndLodDag( const NativeGpuAssetCookerConfig& defaultCfg ) {
	std::cout << "[Suite 1] Forsyth VCache, 3D Hilbert meshlets, 16-bit quantized vertices, QEM ClusterLodDag & "
				 "throughput...\n";

	std::vector<CookVertex> verts;
	std::vector<uint32_t> indices;
	buildWavyTorusMesh( 180u, 180u, verts, indices );
	const uint32_t triCount = static_cast<uint32_t>( indices.size() / 3u );
	require( triCount == 64800u && verts.size() == 32400u, "Expected 64,800 triangles / 32,400 vertices" );

	// Warm worker pool once before timed benchmark run so OS thread-wakeup latency is excluded.
	{
		std::vector<CookVertex> warmV;
		std::vector<uint32_t> warmI;
		buildWavyTorusMesh( 24u, 24u, warmV, warmI );
		auto warmRes = cookMeshToMeshletsAndLodDag( warmV, warmI, defaultCfg );
		require( bool( warmRes ), "Warmup mesh cook failed" );
	}

	auto cookedRes = cookMeshToMeshletsAndLodDag( verts, indices, defaultCfg );
	require( bool( cookedRes ),
			 std::string( "cookMeshToMeshletsAndLodDag failed: " ) +
				 ( cookedRes ? "" : nativeCookErrorName( cookedRes.error() ) ) );
	CookedMeshAssetV2 asset = std::move( cookedRes ).value();

	// 1. Strict ACMR improvement.
	require( asset.optimizedIndices.size() == indices.size(), "Optimized index count mismatch" );
	require( asset.stats.acmrAfter < asset.stats.acmrBefore,
			 "Forsyth optimizer failed to strictly improve ACMR" );
	require( asset.stats.acmrAfter < asset.stats.acmrBefore * 0.85f && asset.stats.acmrAfter < 0.85f,
			 "Forsyth ACMR reduction below expected threshold" );

	// 2. QuantizedVertex16 round-trip accuracy across ALL emitted LOD levels (3x leaner than CookVertex).
	require( asset.quantizedVertices.size() == asset.lodVertices.size() &&
				 asset.quantizedVertices.size() > verts.size(),
			 "Quantized vertex buffer must cover LOD0 and all simplified coarse LOD vertices" );
	float maxPosErrM = 0.0f;
	float minNormalDot = 1.0f;
	float minTangentDot = 1.0f;
	float maxUvErr = 0.0f;
	for ( size_t i = 0u; i < asset.lodVertices.size(); ++i ) {
		const CookVertex& refV = asset.lodVertices[i];
		const CookVertex dec =
			unpackQuantizedVertex16( asset.quantizedVertices[i], asset.boundsMin, asset.boundsMax );
		const simd_float3 dp{ dec.px - refV.px, dec.py - refV.py, dec.pz - refV.pz };
		maxPosErrM = std::max( maxPosErrM, simd_length( dp ) );
		const simd_float3 nRef = simd_normalize( simd_float3{ refV.nx, refV.ny, refV.nz } );
		const simd_float3 nDec = simd_normalize( simd_float3{ dec.nx, dec.ny, dec.nz } );
		minNormalDot = std::min( minNormalDot, simd_dot( nRef, nDec ) );
		const simd_float3 tRefRaw{ refV.tx, refV.ty, refV.tz };
		const simd_float3 tRefOrtho = tRefRaw - nDec * simd_dot( tRefRaw, nDec );
		if ( simd_length( tRefOrtho ) > 1e-4f ) {
			const simd_float3 tDec = simd_normalize( simd_float3{ dec.tx, dec.ty, dec.tz } );
			minTangentDot = std::min( minTangentDot, simd_dot( simd_normalize( tRefOrtho ), tDec ) );
		}
		maxUvErr = std::max( maxUvErr, std::max( std::fabs( dec.u - refV.u ), std::fabs( dec.v - refV.v ) ) );
		require( ( dec.tw < 0.0f ) == ( refV.tw < 0.0f ), "Tangent handedness sign mismatch" );
	}
	require( maxPosErrM < 0.001f, "QuantizedVertex16 position error exceeded 1 mm" );
	require( minNormalDot > 0.998f, "QuantizedVertex16 octahedral normal dot < 0.998" );
	require( minTangentDot > 0.99f,
			 "QuantizedVertex16 tangent angular error too high: minTangentDot=" + std::to_string( minTangentDot ) );
	require( maxUvErr < 1e-4f, "QuantizedVertex16 UV error exceeded 1e-4" );

	// 2b. Tangent pole-threshold stability test: normal right on |n.z| ~= 0.999 must not flip tangent by 180 deg!
	{
		CookVertex poleV{};
		const simd_float3 nPole = simd_normalize( simd_float3{ 0.0449f, 0.0005f, 0.99899f } );
		const simd_float3 tPole = simd_normalize( simd_cross( simd_float3{ 0.0f, 1.0f, 0.0f }, nPole ) );
		poleV.nx = nPole.x;
		poleV.ny = nPole.y;
		poleV.nz = nPole.z;
		poleV.tx = tPole.x;
		poleV.ty = tPole.y;
		poleV.tz = tPole.z;
		poleV.tw = 1.0f;
		const QuantizedVertex16 qPole = packQuantizedVertex16( poleV, asset.boundsMin, asset.boundsMax );
		const CookVertex dPole = unpackQuantizedVertex16( qPole, asset.boundsMin, asset.boundsMax );
		const float poleDot = simd_dot( simd_normalize( simd_float3{ dPole.tx, dPole.ty, dPole.tz } ), tPole );
		require( poleDot > 0.98f,
				 "Tangent flipped near octahedral normal basis cutoff |n.z|=0.999: dot=" + std::to_string( poleDot ) );
	}

	// 3. Every meshlet satisfies configured caps, in-bounds quantized indices, quantized Ritter containment & cone.
	uint32_t cullableConeCount = 0u;
	for ( size_t mi = 0u; mi < asset.meshlets.size(); ++mi ) {
		const CookedMeshletV2& ml = asset.meshlets[mi];
		require( ml.vertexCount > 0u && ml.vertexCount <= defaultCfg.maxMeshletVertices,
				 "Meshlet vertexCount out of configured range" );
		require( ml.triCount > 0u && ml.triCount <= defaultCfg.maxMeshletTriangles,
				 "Meshlet triCount out of configured range" );
		require( std::isfinite( ml.boundRadius ) && ml.boundRadius > 0.0f &&
					 std::isfinite( ml.coneCutoff ) && std::isfinite( ml.maxGeometricErrorM ),
				 "Non-finite meshlet bounds/cone/error" );
		const simd_float3 center{ ml.boundCenter[0], ml.boundCenter[1], ml.boundCenter[2] };
		for ( uint32_t lv = 0u; lv < ml.vertexCount; ++lv ) {
			const uint32_t gv = asset.meshletVertexIndices[ml.vertexOffset + lv];
			require( gv < asset.lodVertices.size() && gv < asset.quantizedVertices.size(),
					 "Meshlet global vertex index out of bounds of lodVertices/quantizedVertices" );
			const CookVertex& cv = asset.lodVertices[gv];
			const float dist = simd_length( simd_float3{ cv.px, cv.py, cv.pz } - center );
			require( dist <= ml.boundRadius + 1e-4f, "Meshlet vertex escaped Ritter bounding sphere" );
			const CookVertex qv =
				unpackQuantizedVertex16( asset.quantizedVertices[gv], asset.boundsMin, asset.boundsMax );
			const float qDist = simd_length( simd_float3{ qv.px, qv.py, qv.pz } - center );
			require( qDist <= ml.boundRadius + 1e-6f,
					 "QuantizedVertex16 decoded position escaped meshlet culling sphere" );
		}
		if ( ml.coneCutoff < 0.99f ) {
			++cullableConeCount;
			const simd_float3 axis{ ml.coneAxis[0], ml.coneAxis[1], ml.coneAxis[2] };
			require( std::fabs( simd_length( axis ) - 1.0f ) < 1e-3f, "Non-unit cone axis" );
			const float minAllowedDot = std::sqrt( std::max( 0.0f, 1.0f - ml.coneCutoff * ml.coneCutoff ) ) - 0.03f;
			for ( uint32_t t = 0u; t < ml.triCount; ++t ) {
				const uint8_t l0 = asset.meshletPrimIndices[ml.primOffset + t * 3u + 0u];
				const uint8_t l1 = asset.meshletPrimIndices[ml.primOffset + t * 3u + 1u];
				const uint8_t l2 = asset.meshletPrimIndices[ml.primOffset + t * 3u + 2u];
				require( l0 < ml.vertexCount && l1 < ml.vertexCount && l2 < ml.vertexCount,
						 "Local primitive index >= meshlet vertexCount" );
				const CookVertex& a = asset.lodVertices[asset.meshletVertexIndices[ml.vertexOffset + l0]];
				const CookVertex& b = asset.lodVertices[asset.meshletVertexIndices[ml.vertexOffset + l1]];
				const CookVertex& c = asset.lodVertices[asset.meshletVertexIndices[ml.vertexOffset + l2]];
				const simd_float3 cr = simd_cross( simd_float3{ b.px - a.px, b.py - a.py, b.pz - a.pz },
												   simd_float3{ c.px - a.px, c.py - a.py, c.pz - a.pz } );
				if ( simd_length( cr ) > 1e-7f ) {
					require( simd_dot( simd_normalize( cr ), axis ) >= minAllowedDot,
							 "Triangle normal violated meshlet backface cone" );
				}
			}
		}
	}
	require( cullableConeCount > asset.lodSpans[0].meshletCount / 2u,
			 "Expected majority of Hilbert-clustered torus meshlets to have tight backface cones" );

	// 4. Multi-level QEM ClusterLodDag strict monotonicity & containment.
	require( asset.lodSpans.size() == defaultCfg.maxLodLevels,
			 "Expected all 4 configured LOD levels to be generated" );
	for ( size_t l = 1u; l < asset.lodSpans.size(); ++l ) {
		require( asset.lodSpans[l].triangleCount > 0u &&
					 asset.lodSpans[l].triangleCount < asset.lodSpans[l - 1u].triangleCount,
				 "LOD triangle counts must decrease strictly monotonically" );
		require( asset.lodSpans[l].maxGeometricErrorM > asset.lodSpans[l - 1u].maxGeometricErrorM,
				 "LOD geometric errors must increase strictly monotonically" );
	}
	require( asset.dagNodes.size() == asset.meshlets.size(), "ClusterDagNode count mismatch" );
	uint32_t internalNodesWithChildren = 0u;
	uint32_t totalChildLinks = 0u;
	std::vector<uint32_t> rootIndices;
	for ( size_t i = 0u; i < asset.meshlets.size(); ++i ) {
		const CookedMeshletV2& ml = asset.meshlets[i];
		const auto& dn = asset.dagNodes[i];
		const uint32_t cFirst = engine::world::dagNodeFirstChild( dn );
		const uint32_t cCount = engine::world::dagNodeChildCount( dn );
		const uint32_t dFlags = engine::world::dagNodeFlags( dn );
		if ( ( dFlags & engine::world::kDagFlagRoot ) != 0u ) {
			rootIndices.push_back( static_cast<uint32_t>( i ) );
		}
		if ( cCount > 0u ) {
			++internalNodesWithChildren;
			totalChildLinks += cCount;
			require( cCount <= engine::world::kDagMaxChildrenPerNode,
					 "ClusterDagNode childCount exceeded kDagMaxChildrenPerNode" );
			require( cFirst + cCount <= asset.meshlets.size(),
					 "ClusterDagNode contiguous child range out of bounds" );
			require( ( dFlags & engine::world::kDagFlagLeaf ) == 0u,
					 "ClusterDagNode with children must not be marked leaf" );
			for ( uint32_t k = 0u; k < cCount; ++k ) {
				const CookedMeshletV2& ch = asset.meshlets[cFirst + k];
				require( ch.parentClusterId == static_cast<uint32_t>( i ),
						 "ClusterDagNode child does not point back to parent index" );
				require( ch.lodLevel + 1u == ml.lodLevel,
						 "ClusterDagNode child must live at parent.lodLevel - 1" );
			}
		} else {
			require( cFirst == engine::world::kDagNoChild,
					 "Leaf ClusterDagNode must encode kDagNoChild" );
			require( ( dFlags & engine::world::kDagFlagLeaf ) != 0u,
					 "ClusterDagNode with 0 children must be marked leaf" );
		}
		if ( ml.parentClusterId != kCookerNoParentCluster ) {
			require( ml.parentClusterId < asset.meshlets.size(), "Invalid parentClusterId" );
			const CookedMeshletV2& par = asset.meshlets[ml.parentClusterId];
			require( par.lodLevel == ml.lodLevel + 1u, "Parent cluster must be at lodLevel + 1" );
			const float dist = simd_length( simd_float3{ par.boundCenter[0] - ml.boundCenter[0],
														 par.boundCenter[1] - ml.boundCenter[1],
														 par.boundCenter[2] - ml.boundCenter[2] } );
			require( dist + ml.boundRadius <= par.boundRadius + 1e-3f,
					 "Parent cluster bounding sphere failed strict containment of child" );
			require( engine::world::dagHalfToFloat( dn.parentErrorHalf ) >
						 engine::world::dagHalfToFloat( dn.selfErrorHalf ),
					 "ClusterDagNode fp16 parent error must strictly exceed self error" );
		} else {
			require( dn.parentErrorHalf == engine::world::kDagHalfPosInf,
					 "Root ClusterDagNode must have +Inf parentErrorHalf" );
		}
	}
	require( !rootIndices.empty() && internalNodesWithChildren > 0u && totalChildLinks > 0u,
			 "ClusterDagNode hierarchy must have populated roots and contiguous child slices" );

	// 4b. Top-down ClusterDagNode refinement proof at 2 camera distances (near 1.5 m vs far 10 km).
	auto traverseDagAtDistance = [&]( float camDistCm, uint32_t& outRefined, double& outMeanLod ) -> uint32_t {
		std::vector<uint32_t> stack = rootIndices;
		uint32_t draws = 0u;
		uint64_t lodSum = 0u;
		outRefined = 0u;
		constexpr float kNearCm = 10.0f;
		constexpr float kViewportH = 1080.0f;
		constexpr float kProjP11 = 1.73205f;
		constexpr float kErrThreshPx = 0.5f;
		while ( !stack.empty() ) {
			const uint32_t idx = stack.back();
			stack.pop_back();
			const auto& dn = asset.dagNodes[idx];
			const uint32_t cCount = engine::world::dagNodeChildCount( dn );
			const float selfErrCm = engine::world::dagHalfToFloat( dn.selfErrorHalf );
			const float projPx = engine::world::dagProjectErrorPx( selfErrCm, camDistCm, dn.boundSphere.w, kNearCm,
																   kViewportH, kProjP11 );
			if ( cCount > 0u && projPx > kErrThreshPx ) {
				++outRefined;
				const uint32_t cFirst = engine::world::dagNodeFirstChild( dn );
				for ( uint32_t k = 0u; k < cCount; ++k ) {
					stack.push_back( cFirst + k );
				}
			} else {
				++draws;
				lodSum += asset.meshlets[idx].lodLevel;
			}
		}
		outMeanLod = ( draws > 0u ) ? ( double( lodSum ) / double( draws ) ) : 0.0;
		return draws;
	};
	uint32_t nearRefined = 0u;
	uint32_t farRefined = 0u;
	double nearMeanLod = 0.0;
	double farMeanLod = 0.0;
	const uint32_t nearDraws = traverseDagAtDistance( 150.0f, nearRefined, nearMeanLod );
	const uint32_t farDraws = traverseDagAtDistance( 1000000.0f, farRefined, farMeanLod );
	require( nearRefined > 0u && farRefined < nearRefined && nearDraws > farDraws && nearMeanLod < farMeanLod,
			 "ClusterDagNode top-down traversal failed to refine from coarse to fine across distances" );

	// Verify bridge to GpuVisibility QueryInstance.
	const auto qi =
		toVisibilityQueryInstance( asset.meshlets[0], simd_int3{ 0, 0, 0 }, simd_float3{ 0.0f, 0.0f, 0.0f }, 0u, 0u );
	require( qi.localBoundsCenterRadius.w > 0.0f && std::isfinite( qi.normalConeAxisCutoff.w ),
			 "GpuVisibility QueryInstance bridge produced invalid bounds/cone" );

	// 5. Deterministic lossless LOD 0 meshlet partition & telemetry sanity (avoid brittle wall-clock fail).
	uint32_t lod0MeshletTris = 0u;
	for ( uint32_t i = 0u; i < asset.lodSpans[0].meshletCount; ++i ) {
		lod0MeshletTris += asset.meshlets[asset.lodSpans[0].firstMeshlet + i].triCount;
	}
	require( lod0MeshletTris == triCount,
			 "LOD 0 meshlets did not partition all input triangles losslessly" );
	require( asset.stats.trianglesIn == triCount && asset.stats.meshletsOut == asset.meshlets.size() &&
				 asset.stats.lodLevelsOut == defaultCfg.maxLodLevels,
			 "Cooker telemetry counts disagree with cooked meshlet/LOD outputs" );
	require( std::isfinite( asset.stats.cookTimeMs ) && asset.stats.cookTimeMs > 0.0f &&
				 std::isfinite( asset.stats.throughputTrisPerMs ) && asset.stats.throughputTrisPerMs > 0.0f,
			 "Cooker timing/throughput telemetry must be finite and positive" );

	// 6. Verify upward meshlet-cap config override changes meshlet partitioning.
	NativeGpuAssetCookerConfig bigMeshletCfg = defaultCfg;
	bigMeshletCfg.maxMeshletVertices = 128u;
	bigMeshletCfg.maxMeshletTriangles = 252u;
	auto bigRes = cookMeshToMeshletsAndLodDag( verts, indices, bigMeshletCfg );
	require( bool( bigRes ), "Upward meshlet-cap override cook failed" );
	require( bigRes.value().lodSpans[0].meshletCount < asset.lodSpans[0].meshletCount,
			 "Larger meshlet cap override must produce fewer LOD 0 meshlets" );

	std::printf( "  [PASS] Suite 1: %u tris -> %zu meshlets across %zu LODs (tris: %u -> %u -> %u -> %u), "
				 "ACMR %.3f -> %.3f, Quant16 maxPosErr=%.4f mm, minNormDot=%.5f, throughput=%.1fK tris/ms (%.3f ms).\n",
				 triCount, asset.meshlets.size(), asset.lodSpans.size(), asset.lodSpans[0].triangleCount,
				 asset.lodSpans[1].triangleCount, asset.lodSpans[2].triangleCount, asset.lodSpans[3].triangleCount,
				 asset.stats.acmrBefore, asset.stats.acmrAfter, maxPosErrM * 1000.0f, minNormalDot,
				 asset.stats.throughputTrisPerMs / 1000.0f, asset.stats.cookTimeMs );
	return asset;
}

// ============================================================================
// Suite 2: Live Metal 3.1 GPU Kaiser Mipchain + ASTC 4x4/6x6/8x8 + BC7 + NTC Proof
// ============================================================================
struct Suite2CookedTextures {
	CookedMipLevelData astc4x4{};
	CookedMipLevelData astc6x6{};
	CookedMipLevelData astc8x8{};
	CookedMipLevelData bc7{};
	CookedMipLevelData ntc8{};
	CookedMipLevelData ntc16{};
	std::vector<CookedMipLevelData> kaiserMips{};
};

Suite2CookedTextures runSuite2GpuTextureCooking( NativeGpuAssetCookerMetal& gpuCooker,
												 const NativeGpuAssetCookerConfig& cfg ) {
	std::cout << "[Suite 2] Live Metal 3.1 GPU Kaiser mipchain, ASTC 4x4/6x6/8x8, BC7 Mode 6, & NTC 8x8/16x16 "
				 "(with real HW ASTC/BC7 decode)...\n";

	constexpr uint32_t kTexW = 240u;
	constexpr uint32_t kTexH = 240u;
	const std::vector<uint8_t> srcRgba = buildSyntheticPbrTexture( kTexW, kTexH );
	const size_t rawBytes = srcRgba.size();

	Suite2CookedTextures out{};

	// Verify GPU zero-cost disabled path as well.
	{
		NativeGpuAssetCookerConfig offCfg = cfg;
		offCfg.enabled = false;
		auto offEnc = gpuCooker.encodeTextureGpu( srcRgba, kTexW, kTexH, kCodecAstc4x4Ldr, offCfg );
		require( !offEnc && offEnc.error() == NativeCookError::Disabled,
				 "Disabled GPU texture cook must return NativeCookError::Disabled" );
	}

	// 1. GPU Kaiser-Sinc mipchain + CPU <-> GPU consistency check.
	auto mipRes = gpuCooker.generateKaiserMipchainGpu( srcRgba, kTexW, kTexH, cfg, false );
	require( bool( mipRes ), "GPU Kaiser mipchain failed" );
	out.kaiserMips = std::move( mipRes ).value();
	require( out.kaiserMips.size() >= 8u && out.kaiserMips.back().width == 1u &&
				 out.kaiserMips.back().height == 1u,
			 "Kaiser mipchain did not terminate at 1x1" );
	const std::vector<uint8_t> cpuMip1 =
		cookKaiserMipDownsampleCpu( srcRgba, kTexW, kTexH, out.kaiserMips[1].width, out.kaiserMips[1].height,
									cfg.kaiserAlpha, cfg.kaiserRadius, false );
	const float kaiserParityPsnr = computePsnrDb( cpuMip1, out.kaiserMips[1].bytes, true );
	require( std::isfinite( kaiserParityPsnr ) && kaiserParityPsnr >= 50.0f,
			 "GPU vs CPU Kaiser mip1 parity PSNR too low: " + std::to_string( kaiserParityPsnr ) );

	// 2. ASTC 4x4 (4x reduction, CEM=12 full RGBA) + SW oracle + HW Apple Silicon ASTC unit + CPU<->GPU parity.
	CookerThroughputStats stAstc4{};
	auto astc4Res = gpuCooker.encodeTextureGpu( srcRgba, kTexW, kTexH, kCodecAstc4x4Ldr, cfg, &stAstc4 );
	require( bool( astc4Res ), "GPU ASTC 4x4 encode failed" );
	out.astc4x4 = std::move( astc4Res ).value();
	require( stAstc4.textureRatio >= 3.99f && out.astc4x4.bytes.size() * 4u == rawBytes,
			 "ASTC 4x4 must achieve exact 4x VRAM reduction" );
	auto astc4Sw = decodeAstcLdrBlocksCpu( out.astc4x4.bytes, kTexW, kTexH, 4u, 4u );
	require( bool( astc4Sw ), "Software ASTC 4x4 decode failed" );
	auto astc4Hw = gpuCooker.hardwareDecodeBlockTextureGpu( out.astc4x4 );
	require( bool( astc4Hw ), "Hardware Apple Silicon ASTC 4x4 decode failed" );
	const float astc4SwPsnr = computePsnrDb( srcRgba, astc4Sw.value(), true );
	const float astc4HwPsnr = computePsnrDb( srcRgba, astc4Hw.value(), true );
	const float astc4HwSwParity = computePsnrDb( astc4Sw.value(), astc4Hw.value(), true );
	require( std::isfinite( astc4SwPsnr ) && astc4SwPsnr >= cfg.minTargetPsnrDb,
			 "ASTC 4x4 SW RGBA PSNR < target: " + std::to_string( astc4SwPsnr ) );
	require( std::isfinite( astc4HwPsnr ) && astc4HwPsnr >= cfg.minTargetPsnrDb,
			 "ASTC 4x4 HW RGBA PSNR < target: " + std::to_string( astc4HwPsnr ) );
	require( astc4HwSwParity >= 48.0f,
			 "ASTC 4x4 HW vs SW RGBA oracle mismatch: " + std::to_string( astc4HwSwParity ) );

	auto astc4CpuEnc = encodeAstcLdrBlocksCpu( srcRgba, kTexW, kTexH, 4u, 4u, cfg.textureQualityIterations );
	require( bool( astc4CpuEnc ), "CPU ASTC 4x4 encode failed" );
	auto astc4CpuDec = decodeAstcLdrBlocksCpu( astc4CpuEnc.value(), kTexW, kTexH, 4u, 4u );
	require( bool( astc4CpuDec ), "CPU ASTC 4x4 decode failed" );
	const float astc4CpuGpuParity = computePsnrDb( astc4CpuDec.value(), astc4Sw.value(), true );
	require( astc4CpuGpuParity >= 45.0f,
			 "ASTC 4x4 CPU vs GPU RGBA encode consistency too low: " + std::to_string( astc4CpuGpuParity ) );

	// 3. ASTC 6x6 (9x reduction, CEM=12 full RGBA) + SW oracle + HW Apple Silicon ASTC unit.
	CookerThroughputStats stAstc6{};
	auto astc6Res = gpuCooker.encodeTextureGpu( srcRgba, kTexW, kTexH, kCodecAstc6x6Ldr, cfg, &stAstc6 );
	require( bool( astc6Res ), "GPU ASTC 6x6 encode failed" );
	out.astc6x6 = std::move( astc6Res ).value();
	require( stAstc6.textureRatio >= 8.99f && out.astc6x6.bytes.size() * 9u == rawBytes,
			 "ASTC 6x6 must achieve exact 9x VRAM reduction" );
	auto astc6Sw = decodeAstcLdrBlocksCpu( out.astc6x6.bytes, kTexW, kTexH, 6u, 6u );
	auto astc6Hw = gpuCooker.hardwareDecodeBlockTextureGpu( out.astc6x6 );
	require( bool( astc6Sw ) && bool( astc6Hw ), "ASTC 6x6 decode failed" );
	const float astc6SwPsnr = computePsnrDb( srcRgba, astc6Sw.value(), true );
	const float astc6HwSwParity = computePsnrDb( astc6Sw.value(), astc6Hw.value(), true );
	require( std::isfinite( astc6SwPsnr ) && astc6SwPsnr >= cfg.minTargetPsnrDb,
			 "ASTC 6x6 RGBA PSNR < target: " + std::to_string( astc6SwPsnr ) );
	require( astc6HwSwParity >= 48.0f,
			 "ASTC 6x6 HW vs SW RGBA oracle mismatch: " + std::to_string( astc6HwSwParity ) );

	// 4. ASTC 8x8 (16x reduction, CEM=12 full RGBA) + SW oracle + HW Apple Silicon ASTC unit.
	CookerThroughputStats stAstc8{};
	auto astc8Res = gpuCooker.encodeTextureGpu( srcRgba, kTexW, kTexH, kCodecAstc8x8Ldr, cfg, &stAstc8 );
	require( bool( astc8Res ), "GPU ASTC 8x8 encode failed" );
	out.astc8x8 = std::move( astc8Res ).value();
	require( stAstc8.textureRatio >= 15.99f && out.astc8x8.bytes.size() * 16u == rawBytes,
			 "ASTC 8x8 must achieve exact 16x VRAM reduction" );
	auto astc8Sw = decodeAstcLdrBlocksCpu( out.astc8x8.bytes, kTexW, kTexH, 8u, 8u );
	auto astc8Hw = gpuCooker.hardwareDecodeBlockTextureGpu( out.astc8x8 );
	require( bool( astc8Sw ) && bool( astc8Hw ), "ASTC 8x8 decode failed" );
	const float astc8SwPsnr = computePsnrDb( srcRgba, astc8Sw.value(), true );
	const float astc8HwSwParity = computePsnrDb( astc8Sw.value(), astc8Hw.value(), true );
	require( std::isfinite( astc8SwPsnr ) && astc8SwPsnr >= cfg.minTargetPsnrDb,
			 "ASTC 8x8 RGBA PSNR < target: " + std::to_string( astc8SwPsnr ) );
	require( astc8HwSwParity >= 48.0f,
			 "ASTC 8x8 HW vs SW RGBA oracle mismatch: " + std::to_string( astc8HwSwParity ) );

	// 4b. Opponent red/green checkerboard PCA seed-restart proof (exercises opaque ASTC CEM=8 + BC7 Mode 6).
	{
		constexpr uint32_t kChkDim = 32u;
		std::vector<uint8_t> checkerRgba( static_cast<size_t>( kChkDim ) * kChkDim * 4u, 255u );
		for ( uint32_t y = 0u; y < kChkDim; ++y ) {
			for ( uint32_t x = 0u; x < kChkDim; ++x ) {
				const size_t off = ( static_cast<size_t>( y ) * kChkDim + x ) * 4u;
				const bool isRed = ( ( x ^ y ) & 1u ) == 0u;
				checkerRgba[off + 0u] = isRed ? 255u : 0u;
				checkerRgba[off + 1u] = isRed ? 0u : 255u;
				checkerRgba[off + 2u] = 0u;
				checkerRgba[off + 3u] = 255u;
			}
		}
		auto chkGpuAstc = gpuCooker.encodeTextureGpu( checkerRgba, kChkDim, kChkDim, kCodecAstc4x4Ldr, cfg );
		require( bool( chkGpuAstc ), "GPU ASTC opponent checkerboard encode failed" );
		auto chkGpuAstcHw = gpuCooker.hardwareDecodeBlockTextureGpu( chkGpuAstc.value() );
		require( bool( chkGpuAstcHw ), "HW ASTC opponent checkerboard decode failed" );
		const float chkGpuAstcPsnr = computePsnrDb( checkerRgba, chkGpuAstcHw.value(), true );
		require( chkGpuAstcPsnr >= 40.0f,
				 "GPU ASTC opponent red/green checkerboard collapsed (PCA orthogonal seed): PSNR=" +
					 std::to_string( chkGpuAstcPsnr ) );

		auto chkCpuAstc = encodeAstcLdrBlocksCpu( checkerRgba, kChkDim, kChkDim, 4u, 4u, cfg.textureQualityIterations );
		require( bool( chkCpuAstc ), "CPU ASTC opponent checkerboard encode failed" );
		auto chkCpuAstcDec = decodeAstcLdrBlocksCpu( chkCpuAstc.value(), kChkDim, kChkDim, 4u, 4u );
		require( bool( chkCpuAstcDec ), "CPU ASTC opponent checkerboard decode failed" );
		const float chkCpuAstcPsnr = computePsnrDb( checkerRgba, chkCpuAstcDec.value(), true );
		require( chkCpuAstcPsnr >= 40.0f,
				 "CPU ASTC opponent red/green checkerboard collapsed: PSNR=" + std::to_string( chkCpuAstcPsnr ) );

		auto chkGpuBc7 = gpuCooker.encodeTextureGpu( checkerRgba, kChkDim, kChkDim, kCodecBc7Unorm, cfg );
		require( bool( chkGpuBc7 ), "GPU BC7 opponent checkerboard encode failed" );
		auto chkGpuBc7Hw = gpuCooker.hardwareDecodeBlockTextureGpu( chkGpuBc7.value() );
		require( bool( chkGpuBc7Hw ), "HW BC7 opponent checkerboard decode failed" );
		const float chkGpuBc7Psnr = computePsnrDb( checkerRgba, chkGpuBc7Hw.value(), true );
		require( chkGpuBc7Psnr >= 40.0f,
				 "GPU BC7 opponent red/green checkerboard collapsed: PSNR=" + std::to_string( chkGpuBc7Psnr ) );
	}

	// 5. BC7 Mode 6 (4x reduction, full RGBA) + SW oracle + HW Apple Silicon BC7 unit.
	CookerThroughputStats stBc7{};
	auto bc7Res = gpuCooker.encodeTextureGpu( srcRgba, kTexW, kTexH, kCodecBc7Unorm, cfg, &stBc7 );
	require( bool( bc7Res ), "GPU BC7 Mode 6 encode failed" );
	out.bc7 = std::move( bc7Res ).value();
	require( stBc7.textureRatio >= 3.99f && out.bc7.bytes.size() * 4u == rawBytes,
			 "BC7 Mode 6 must achieve exact 4x VRAM reduction" );
	auto bc7Sw = decodeBc7Mode6BlocksCpu( out.bc7.bytes, kTexW, kTexH );
	auto bc7Hw = gpuCooker.hardwareDecodeBlockTextureGpu( out.bc7 );
	require( bool( bc7Sw ) && bool( bc7Hw ), "BC7 Mode 6 decode failed" );
	const float bc7SwPsnr = computePsnrDb( srcRgba, bc7Sw.value(), true );
	const float bc7HwSwParity = computePsnrDb( bc7Sw.value(), bc7Hw.value(), true );
	require( std::isfinite( bc7SwPsnr ) && bc7SwPsnr >= 35.0f,
			 "BC7 Mode 6 RGBA PSNR < 35 dB: " + std::to_string( bc7SwPsnr ) );
	require( bc7HwSwParity >= 48.0f,
			 "BC7 Mode 6 HW vs SW oracle mismatch: " + std::to_string( bc7HwSwParity ) );

	// 6. NTC 8x8 (8x reduction) & NTC 16x16 (16x reduction) + GPU<->CPU decode consistency.
	CookerThroughputStats stNtc8{};
	auto ntc8Res = gpuCooker.encodeTextureGpu( srcRgba, kTexW, kTexH, kCodecNtcLatent, cfg, &stNtc8, 8u );
	require( bool( ntc8Res ), "GPU NTC 8x8 encode failed" );
	out.ntc8 = std::move( ntc8Res ).value();
	require( stNtc8.textureRatio >= 7.99f && out.ntc8.bytes.size() * 8u == rawBytes,
			 "NTC 8x8 must achieve exact 8x VRAM reduction" );
	auto ntc8GpuDec = gpuCooker.decodeNtcGpu( out.ntc8.bytes, kTexW, kTexH, 8u );
	auto ntc8CpuDec = decodeNtcLatentBlocksCpu( out.ntc8.bytes, kTexW, kTexH, 8u );
	require( bool( ntc8GpuDec ) && bool( ntc8CpuDec ), "NTC 8x8 decode failed" );
	const float ntc8Psnr = computePsnrDb( srcRgba, ntc8GpuDec.value(), true );
	const float ntc8CpuGpuParity = computePsnrDb( ntc8CpuDec.value(), ntc8GpuDec.value(), true );
	require( std::isfinite( ntc8Psnr ) && ntc8Psnr >= cfg.minTargetPsnrDb,
			 "NTC 8x8 PSNR < target: " + std::to_string( ntc8Psnr ) );
	require( ntc8CpuGpuParity >= 50.0f,
			 "NTC 8x8 CPU vs GPU decode mismatch: " + std::to_string( ntc8CpuGpuParity ) );

	CookerThroughputStats stNtc16{};
	auto ntc16Res = gpuCooker.encodeTextureGpu( srcRgba, kTexW, kTexH, kCodecNtcLatent, cfg, &stNtc16, 16u );
	require( bool( ntc16Res ), "GPU NTC 16x16 encode failed" );
	out.ntc16 = std::move( ntc16Res ).value();
	require( stNtc16.textureRatio >= 15.99f && out.ntc16.bytes.size() * 16u == rawBytes,
			 "NTC 16x16 must achieve exact 16x VRAM reduction" );
	auto ntc16GpuDec = gpuCooker.decodeNtcGpu( out.ntc16.bytes, kTexW, kTexH, 16u );
	auto ntc16CpuDec = decodeNtcLatentBlocksCpu( out.ntc16.bytes, kTexW, kTexH, 16u );
	require( bool( ntc16GpuDec ) && bool( ntc16CpuDec ), "NTC 16x16 decode failed" );
	const float ntc16Psnr = computePsnrDb( srcRgba, ntc16GpuDec.value(), true );
	const float ntc16CpuGpuParity = computePsnrDb( ntc16CpuDec.value(), ntc16GpuDec.value(), true );
	require( std::isfinite( ntc16Psnr ) && ntc16Psnr >= cfg.minTargetPsnrDb,
			 "NTC 16x16 PSNR < target: " + std::to_string( ntc16Psnr ) );
	require( ntc16CpuGpuParity >= 50.0f,
			 "NTC 16x16 CPU vs GPU decode mismatch: " + std::to_string( ntc16CpuGpuParity ) );

	// 7. GPU decode buffer size validation negative controls (must reject before Metal upload/dispatch).
	{
		std::vector<uint8_t> truncNtc( out.ntc8.bytes.begin(), out.ntc8.bytes.begin() + 16u );
		auto badNtc = gpuCooker.decodeNtcGpu( truncNtc, kTexW, kTexH, 8u );
		require( !badNtc && badNtc.error() == NativeCookError::SizeMismatch,
				 "decodeNtcGpu must reject truncated NTC tile payload with SizeMismatch" );

		CookedMipLevelData badMip = out.astc4x4;
		badMip.bytes.resize( 16u );
		auto badHw = gpuCooker.hardwareDecodeBlockTextureGpu( badMip );
		require( !badHw && badHw.error() == NativeCookError::SizeMismatch,
				 "hardwareDecodeBlockTextureGpu must reject truncated block payload with SizeMismatch" );

		CookedMipLevelData badStrideMip = out.astc4x4;
		badStrideMip.bytesPerRow = 16u;
		auto badStride = gpuCooker.hardwareDecodeBlockTextureGpu( badStrideMip );
		require( !badStride && badStride.error() == NativeCookError::SizeMismatch,
				 "hardwareDecodeBlockTextureGpu must reject undersized bytesPerRow with SizeMismatch" );
	}

	std::printf( "  [PASS] Suite 2: Kaiser GPU==CPU %.1f dB | ASTC4x4 %.1fx %.1f dB (HW==SW %.1f dB) | "
				 "ASTC6x6 %.1fx %.1f dB | ASTC8x8 %.1fx %.1f dB | BC7 %.1fx %.1f dB (HW==SW %.1f dB) | "
				 "NTC8 %.1fx %.1f dB | NTC16 %.1fx %.1f dB (0 NaN/Inf).\n",
				 kaiserParityPsnr, stAstc4.textureRatio, astc4HwPsnr, astc4HwSwParity, stAstc6.textureRatio,
				 astc6SwPsnr, stAstc8.textureRatio, astc8SwPsnr, stBc7.textureRatio, bc7SwPsnr, bc7HwSwParity,
				 stNtc8.textureRatio, ntc8Psnr, stNtc16.textureRatio, ntc16Psnr );
	return out;
}

// ============================================================================
// Suite 3: LZFSE & LZ4 ORCK v2 Pack/Unpack + ORCK v1 Compat + Corruption + Live MTLIOCommandQueue
// ============================================================================
void runSuite3OrckV2AndMtlIo( NativeGpuAssetCookerMetal& gpuCooker, const NativeGpuAssetCookerConfig& cfg,
							  const CookedMeshAssetV2& mesh, const Suite2CookedTextures& tex ) {
	std::cout << "[Suite 3] ORCK v2 LZFSE/LZ4 chunk streaming, ORCK v1 compat, CRC32/SHA-256 corruption "
				 "detection & live MTLIOCommandQueue readback...\n";

	// 1. Build a backward-compatible ORCK v1 bundle via CookBundleBuilder using LOD 0 cooked meshlets.
	const CookedLodLevelSpan& lod0 = mesh.lodSpans[0];
	std::vector<CookMeshletDesc> v1Meshlets;
	v1Meshlets.reserve( lod0.meshletCount );
	size_t lod0VertIdxCount = 0u;
	size_t lod0PrimBytes = 0u;
	for ( uint32_t i = 0u; i < lod0.meshletCount; ++i ) {
		const CookedMeshletV2& ml0 = mesh.meshlets[lod0.firstMeshlet + i];
		v1Meshlets.push_back( toOrckV1MeshletDesc( ml0, 0u ) );
		lod0VertIdxCount = std::max( lod0VertIdxCount, static_cast<size_t>( ml0.vertexOffset ) + ml0.vertexCount );
		lod0PrimBytes = std::max( lod0PrimBytes, static_cast<size_t>( ml0.primOffset ) + ml0.triCount * 3u );
	}
	CookBundleBuilder v1Builder( makeTestUuid( 10u, 1u ) );
	(void)v1Builder.addMesh(
		"torus_lod0", makeTestUuid( 10u, 2u ),
		std::span<const CookVertex>( mesh.lodVertices.data(), lod0.vertexCount ), v1Meshlets,
		std::span<const uint32_t>( mesh.meshletVertexIndices.data(), lod0VertIdxCount ),
		std::span<const uint8_t>( mesh.meshletPrimIndices.data(), lod0PrimBytes ), 0u );
	const std::vector<uint8_t> v1Bytes = v1Builder.build();
	auto v1Ver = inspectOrckBundleVersion( v1Bytes );
	require( bool( v1Ver ) && v1Ver.value() == kOrckV1Version, "ORCK v1 version inspection failed" );
	auto v1Opened = CookBundleView::open( v1Bytes );
	require( bool( v1Opened ) && v1Opened.value().meshlets().size() == lod0.meshletCount,
			 "ORCK v1 CookBundleView::open failed on converted LOD 0 meshlets" );

	// 2. Assemble streaming chunks: QuantizedVertex16, CookedMeshletV2, ClusterDagNode, ASTC4x4, NTC8.
	auto asBytes = []( const auto& vec ) -> std::span<const uint8_t> {
		return std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( vec.data() ),
										 vec.size() * sizeof( vec[0] ) );
	};
	const std::array<StreamChunkInput, 5> chunks = {
		StreamChunkInput{ asBytes( mesh.quantizedVertices ), 0u, kChunkFlagMeshletStream },
		StreamChunkInput{ asBytes( mesh.meshlets ), 0u, kChunkFlagMeshletStream },
		StreamChunkInput{ asBytes( mesh.dagNodes ), 1u, kChunkFlagLodDag },
		StreamChunkInput{ tex.astc4x4.bytes, 0u, kChunkFlagTextureMip },
		StreamChunkInput{ tex.ntc8.bytes, 0u, static_cast<uint16_t>( kChunkFlagTextureMip | kChunkFlagNtcLatent ) },
	};

	uint64_t totalRaw = 0u;
	for ( const auto& c : chunks ) {
		totalRaw += c.payload.size();
	}

	auto verifyBundleCodec = [&]( ChunkCompressionCodec codec, const char* name ) -> std::vector<uint8_t> {
		auto packedRes = packOrckV2StreamBundle(
			makeTestUuid( 20u, static_cast<uint32_t>( codec ) ), chunks, cfg, codec, kCodecAstc4x4Ldr,
			static_cast<uint32_t>( mesh.meshlets.size() ),
			static_cast<uint32_t>( mesh.quantizedVertices.size() ),
			static_cast<uint32_t>( mesh.dagNodes.size() ), v1Bytes );
		require( bool( packedRes ), std::string( "packOrckV2StreamBundle failed for " ) + name );
		std::vector<uint8_t> bundle = std::move( packedRes ).value();

		auto verRes = inspectOrckBundleVersion( bundle );
		require( bool( verRes ) && verRes.value() == kOrckV2Version, "Expected ORCK v2 version" );

		auto viewRes = OrckV2StreamBundleView::open( bundle, cfg );
		require( bool( viewRes ), std::string( "OrckV2StreamBundleView::open failed for " ) + name );
		const auto& view = viewRes.value();
		require( view.chunkCount() == chunks.size(), "Chunk count mismatch" );
		require( view.totalBytes() == bundle.size(), "Bundle size mismatch" );

		// Verify embedded ORCK v1 compatibility section opens cleanly!
		auto embeddedV1 = CookBundleView::open( view.embeddedV1CompatBytes() );
		require( bool( embeddedV1 ) && embeddedV1.value().meshlets().size() == lod0.meshletCount,
				 "Embedded ORCK v1 compatibility view failed to open" );

		uint64_t totalComp = 0u;
		for ( uint32_t i = 0u; i < view.chunkCount(); ++i ) {
			const CookedStreamChunkHeader ch = view.chunkHeader( i );
			require( ch.chunkMagic == kCookedStreamChunkMagic, "Chunk magic mismatch" );
			require( ch.codec == static_cast<uint32_t>( codec ), "Chunk codec mismatch" );
			totalComp += ch.compressedBytes;

			auto unpacked = unpackOrckV2Chunk( bundle, i, cfg );
			require( bool( unpacked ),
					 std::string( "unpackOrckV2Chunk failed for " ) + name + " chunk " + std::to_string( i ) );
			require( unpacked.value().size() == chunks[i].payload.size() &&
						 std::memcmp( unpacked.value().data(), chunks[i].payload.data(),
									  chunks[i].payload.size() ) == 0,
					 std::string( "Bit-exact round-trip mismatch for " ) + name + " chunk " +
						 std::to_string( i ) );
		}
		if ( codec != kChunkUncompressed ) {
			require( totalComp < totalRaw,
					 std::string( name ) + " failed to shrink streaming chunks (" + std::to_string( totalComp ) +
						 " vs " + std::to_string( totalRaw ) + ")" );
		}
		return bundle;
	};

	std::vector<uint8_t> lzfseBundle = verifyBundleCodec( kChunkLzfse, "LZFSE" );
	std::vector<uint8_t> lz4Bundle = verifyBundleCodec( kChunkLz4, "LZ4" );
	std::vector<uint8_t> rawBundle = verifyBundleCodec( kChunkUncompressed, "Uncompressed" );

	// 3. Strict CRC32 / SHA-256 / Magic / Truncation-Sentinel / Budget negative controls!
	auto recomputeHeaderCrc = []( std::vector<uint8_t>& bundle ) {
		OrckV2BundleHeader h{};
		std::memcpy( &h, bundle.data(), sizeof( h ) );
		const size_t tableBytes = static_cast<size_t>( h.chunkCount ) * sizeof( CookedStreamChunkHeader );
		const std::span<const uint8_t> tableSpan( bundle.data() + h.chunkTableOffset, tableBytes );
		h.headerCrc32 = engine::cooker::detail::computeOrckV2HeaderCrc( h, tableSpan );
		std::memcpy( bundle.data(), &h, sizeof( h ) );
	};
	{
		// 3a. Flip 1 bit in ORCK v2 header -> CorruptHeaderCrc.
		std::vector<uint8_t> badHdr = lzfseBundle;
		badHdr[offsetof( OrckV2BundleHeader, dagNodeCount )] ^= 0x01u;
		auto r = OrckV2StreamBundleView::open( badHdr, cfg );
		require( !r && r.error() == NativeCookError::CorruptHeaderCrc,
				 "Header bit flip must fail with CorruptHeaderCrc" );
	}
	{
		// 3a2. Flip 1 bit in chunk table -> CorruptHeaderCrc (chunk table is covered by headerCrc32).
		std::vector<uint8_t> badTable = lzfseBundle;
		auto view = OrckV2StreamBundleView::open( badTable, cfg ).value();
		badTable[view.header().chunkTableOffset + offsetof( CookedStreamChunkHeader, uncompressedBytes )] ^= 0x01u;
		auto r = OrckV2StreamBundleView::open( badTable, cfg );
		require( !r && r.error() == NativeCookError::CorruptHeaderCrc,
				 "Chunk table bit flip must fail with CorruptHeaderCrc" );
	}
	{
		// 3b. Flip 1 bit in uncompressed chunk payload -> CorruptChunkChecksum.
		std::vector<uint8_t> badPayload = rawBundle;
		auto view = OrckV2StreamBundleView::open( badPayload, cfg ).value();
		const auto ch0 = view.chunkHeader( 0u );
		badPayload[ch0.fileOffset + ch0.compressedBytes / 2u] ^= 0x80u;
		auto r = unpackOrckV2Chunk( badPayload, 0u, cfg );
		require( !r && r.error() == NativeCookError::CorruptChunkChecksum,
				 "Uncompressed payload bit flip must fail with CorruptChunkChecksum" );
	}
	{
		// 3c. Flip 1 bit in compressed LZFSE payload -> DecompressionFailed or CorruptChunkChecksum/Hash.
		std::vector<uint8_t> badComp = lzfseBundle;
		auto view = OrckV2StreamBundleView::open( badComp, cfg ).value();
		const auto ch0 = view.chunkHeader( 0u );
		badComp[ch0.fileOffset + ch0.compressedBytes / 2u] ^= 0x40u;
		auto r = unpackOrckV2Chunk( badComp, 0u, cfg );
		require( !r && ( r.error() == NativeCookError::DecompressionFailed ||
						 r.error() == NativeCookError::CorruptChunkChecksum ||
						 r.error() == NativeCookError::CorruptChunkHash ),
				 "LZFSE payload bit flip must be caught cleanly" );
	}
	{
		// 3d. Tamper SHA-256 prefix (with updated header CRC) while keeping valid payload CRC32 -> CorruptChunkHash.
		std::vector<uint8_t> badSha = lz4Bundle;
		auto view = OrckV2StreamBundleView::open( badSha, cfg ).value();
		const uint64_t shaPos = view.header().chunkTableOffset + offsetof( CookedStreamChunkHeader, contentSha256Prefix );
		badSha[shaPos] ^= 0x01u;
		recomputeHeaderCrc( badSha );
		auto r = unpackOrckV2Chunk( badSha, 0u, cfg );
		require( !r && r.error() == NativeCookError::CorruptChunkHash,
				 "SHA-256 prefix tamper must fail with CorruptChunkHash" );
	}
	{
		// 3e. Tamper chunkMagic (with updated header CRC) -> CorruptChunkMagic.
		std::vector<uint8_t> badMagic = lz4Bundle;
		auto view = OrckV2StreamBundleView::open( badMagic, cfg ).value();
		badMagic[view.header().chunkTableOffset] ^= 0xFFu;
		recomputeHeaderCrc( badMagic );
		auto r = OrckV2StreamBundleView::open( badMagic, cfg );
		require( !r && r.error() == NativeCookError::CorruptChunkMagic,
				 "Chunk magic tamper must fail with CorruptChunkMagic" );
	}
	{
		// 3f. Truncation sentinel proof with verify_checksum_on_unpack == false:
		// shrinking declared uncompressedBytes by 1 must still fail with DecompressionFailed for LZFSE & LZ4!
		NativeGpuAssetCookerConfig noChecksumCfg = cfg;
		noChecksumCfg.verifyChecksumOnUnpack = false;
		for ( const auto* srcBundle : { &lzfseBundle, &lz4Bundle } ) {
			std::vector<uint8_t> truncBundle = *srcBundle;
			auto view = OrckV2StreamBundleView::open( truncBundle, noChecksumCfg ).value();
			CookedStreamChunkHeader ch0 = view.chunkHeader( 0u );
			require( ch0.uncompressedBytes > 1u, "Expected non-trivial chunk size for truncation sentinel test" );
			ch0.uncompressedBytes -= 1u;
			std::memcpy( truncBundle.data() + view.header().chunkTableOffset, &ch0, sizeof( ch0 ) );
			auto r = unpackOrckV2Chunk( truncBundle, 0u, noChecksumCfg );
			require( !r && r.error() == NativeCookError::DecompressionFailed,
					 "+1 truncation sentinel must reject truncated LZFSE/LZ4 chunk even without checksum verification" );
		}
	}
	{
		// 3g. Memory budget guard: forged uncompressedBytes > memoryBudgetMib must reject before allocation!
		NativeGpuAssetCookerConfig tightBudgetCfg = cfg;
		tightBudgetCfg.memoryBudgetMib = 1u;
		tightBudgetCfg.verifyChecksumOnUnpack = false;
		std::vector<uint8_t> overBudget = lzfseBundle;
		auto view = OrckV2StreamBundleView::open( overBudget, tightBudgetCfg ).value();
		CookedStreamChunkHeader ch0 = view.chunkHeader( 0u );
		ch0.uncompressedBytes = 2u * 1024u * 1024u;
		std::memcpy( overBudget.data() + view.header().chunkTableOffset, &ch0, sizeof( ch0 ) );
		auto r = unpackOrckV2Chunk( overBudget, 0u, tightBudgetCfg );
		require( !r && r.error() == NativeCookError::MemoryBudgetExceeded,
				 "Chunk uncompressedBytes exceeding memoryBudgetMib must fail with MemoryBudgetExceeded" );

		// 3h. Pack-side memory budget guard must reject oversized payload before copying/allocating output bundle.
		std::vector<uint8_t> twoMib( 2u * 1024u * 1024u, 0xA5u );
		std::array<StreamChunkInput, 1> bigChunk{ StreamChunkInput{ twoMib, 0u, 0u } };
		auto packOver = packOrckV2StreamBundle( makeTestUuid( 99u, 1u ), bigChunk, tightBudgetCfg, kChunkUncompressed );
		require( !packOver && packOver.error() == NativeCookError::MemoryBudgetExceeded,
				 "packOrckV2StreamBundle must reject chunk exceeding memoryBudgetMib" );
	}

	// 4. Live Apple Silicon Metal 3+ MTLIOCommandQueue readback:
	//    (a) Direct offset readback of actual serialized ORCK v2 artifact chunk ranges from disk!
	//    (b) Dedicated MTLIOCompressionContext LZFSE/LZ4/Raw hardware-decompressed stream files.
	TempDirGuard tmp( "mtlio" );
	{
		const std::string orckPath = tmp.file( "cooked_bundle_v2.orck" );
		{
			std::ofstream ofs( orckPath, std::ios::binary );
			require( bool( ofs ), "Failed to create serialized ORCK v2 file on disk" );
			ofs.write( reinterpret_cast<const char*>( lzfseBundle.data() ),
					   static_cast<std::streamsize>( lzfseBundle.size() ) );
			require( bool( ofs ), "Failed to write serialized ORCK v2 artifact" );
		}
		auto orckViewRes = OrckV2StreamBundleView::open( lzfseBundle, cfg );
		require( bool( orckViewRes ), "Failed to open serialized ORCK v2 bundle view" );
		const auto& orckView = orckViewRes.value();
		for ( uint32_t ci = 0u; ci < orckView.chunkCount(); ++ci ) {
			const CookedStreamChunkHeader ch = orckView.chunkHeader( ci );
			auto rangeRb = gpuCooker.readbackFileRangeMtlIo( orckPath, ch.fileOffset, ch.compressedBytes );
			require( bool( rangeRb ), "MTLIOCommandQueue ORCK v2 chunk range readback failed for chunk " +
										  std::to_string( ci ) + ": " + gpuCooker.lastError() );
			require( rangeRb.value().size() == ch.compressedBytes &&
						 std::memcmp( rangeRb.value().data(), lzfseBundle.data() + ch.fileOffset,
									  ch.compressedBytes ) == 0,
					 "MTLIOCommandQueue ORCK v2 chunk offset bytes mismatched serialized bundle" );
			// Verify the MTLIO-fetched compressed chunk decompresses bit-exact to original chunk payload.
			std::vector<uint8_t> singleChunkBundle = lzfseBundle;
			std::memcpy( singleChunkBundle.data() + ch.fileOffset, rangeRb.value().data(), ch.compressedBytes );
			auto unpacked = unpackOrckV2Chunk( singleChunkBundle, ci, cfg );
			require( bool( unpacked ) && unpacked.value().size() == chunks[ci].payload.size() &&
						 std::memcmp( unpacked.value().data(), chunks[ci].payload.data(),
									  chunks[ci].payload.size() ) == 0,
					 "ORCK v2 chunk fetched via MTLIOCommandQueue failed decompression/checksum verification" );
		}
	}

	std::vector<uint8_t> streamBlob;
	streamBlob.reserve( totalRaw );
	for ( const auto& c : chunks ) {
		streamBlob.insert( streamBlob.end(), c.payload.begin(), c.payload.end() );
	}
	const uint32_t refCrc = engine::core::fastCrc32( streamBlob );
	const auto refSha = engine::persistence::frontier::Sha256::hash( streamBlob );

	auto verifyMtlIo = [&]( ChunkCompressionCodec codec, const char* fileName ) -> uint64_t {
		const std::string path = tmp.file( fileName );
		auto rb = gpuCooker.writeAndReadbackMtlIoStream( path, streamBlob, codec, cfg.chunkBlockSizeBytes );
		require( bool( rb ), std::string( "MTLIOCommandQueue readback failed for " ) + fileName + ": " +
								 gpuCooker.lastError() );
		require( rb.value().size() == streamBlob.size() &&
					 std::memcmp( rb.value().data(), streamBlob.data(), streamBlob.size() ) == 0,
				 std::string( "MTLIOCommandQueue bit-exact mismatch for " ) + fileName );
		require( engine::core::fastCrc32( rb.value() ) == refCrc &&
					 engine::persistence::frontier::Sha256::hash( rb.value() ) == refSha,
				 "MTLIOCommandQueue readback CRC32/SHA-256 mismatch" );
		struct stat st{};
		require( ::stat( path.c_str(), &st ) == 0 && st.st_size > 0, "Failed to stat MTLIO stream file" );
		return static_cast<uint64_t>( st.st_size );
	};

	const uint64_t mtlioLzfseBytes = verifyMtlIo( kChunkLzfse, "cooked_stream.lzfse.mtlio" );
	const uint64_t mtlioLz4Bytes = verifyMtlIo( kChunkLz4, "cooked_stream.lz4.mtlio" );
	const uint64_t mtlioRawBytes = verifyMtlIo( kChunkUncompressed, "cooked_stream.raw.mtlio" );
	require( mtlioLzfseBytes < mtlioRawBytes && mtlioLz4Bytes < mtlioRawBytes,
			 "MTLIO compressed stream files must shrink below raw payload size" );

	std::printf( "  [PASS] Suite 3: ORCK v1+v2 compat verified, 8/8 corruption/truncation/budget canaries caught, "
				 "MTLIOCommandQueue bit-exact readback: Raw=%llu B, LZ4=%llu B (%.2fx), LZFSE=%llu B (%.2fx).\n",
				 static_cast<unsigned long long>( mtlioRawBytes ),
				 static_cast<unsigned long long>( mtlioLz4Bytes ),
				 double( mtlioRawBytes ) / double( mtlioLz4Bytes ),
				 static_cast<unsigned long long>( mtlioLzfseBytes ),
				 double( mtlioRawBytes ) / double( mtlioLzfseBytes ) );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			const std::filesystem::path repoRoot = findRepoRoot();
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			require( gpu != nil, "No Apple Silicon Metal device available" );
			std::printf( "=== NativeGpuAssetCookerTest (ORCK v2) on %s ===\n", gpu.name.UTF8String );

			const NativeGpuAssetCookerConfig cfg = runSuite0ConfigAndAbi( repoRoot );
			const CookedMeshAssetV2 cookedMesh = runSuite1MeshletAndLodDag( cfg );

			NativeGpuAssetCookerMetal gpuCooker;
			const std::string hdrPath =
				( repoRoot / "OrraMetal" / "Engine" / "Cooker" / "NativeGpuAssetCooker.h" ).string();
			const std::string mtlPath =
				( repoRoot / "OrraMetal" / "Engine" / "Cooker" / "NativeGpuAssetCooker.metal" ).string();
			auto initRes = gpuCooker.initializeFromFiles( gpu, hdrPath, mtlPath );
			require( bool( initRes ),
					 "Failed to initialize NativeGpuAssetCookerMetal: " + gpuCooker.lastError() );

			const Suite2CookedTextures cookedTex = runSuite2GpuTextureCooking( gpuCooker, cfg );
			runSuite3OrckV2AndMtlIo( gpuCooker, cfg, cookedMesh, cookedTex );

			std::printf( "\n[ALL PASS] NativeGpuAssetCookerTest completed 4/4 suites with 0 failures on %s!\n",
						 gpu.name.UTF8String );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "[FATAL] %s\n", ex.what() );
			return 1;
		}
	}
}
