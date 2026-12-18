// Comprehensive C++20 Verification Suite for Phase 2B:
//   - OrraMetal/Engine/Cooker/AssetCookerFrontends.{h,hpp}
//   - OrraMetal/Engine/Config/Cooker/asset_cooker_frontends_config.json
//   - OrraMetal/Engine/Build/MachineLock.hpp
//   - OrraMetal/Engine/Build/BuildProvenanceAndPackager.{h,hpp}
//   - OrraMetal/Engine/Config/Build/build_provenance_and_packager_config.json
//
// Suites:
//   Suite 0: ABI static_asserts, strict mirrored Engine JSON configs, upward overrides,
//            negative controls, and disabled paths.
//   Suite 1: Wavefront .obj parser, glTF 2.0 .gltf (external .bin + TRS/cofactor normals
//            + PBR material), .glb (embedded JSON+BIN), & Base64 data: URI.
//   Suite 2: Pure C++20 PNG (-lz) encode/decode across all 5 filters + CRC tamper reject,
//            PPM (P6 & P3 with comments), RAW decode, & sRGB Box / Kaiser-Sinc mip pyramids.
//   Suite 3: <=64v / <=124t spatial meshlet partitioner, tight Ritter spheres, & normal cones.
//   Suite 4: RFC 4122/9562 UUIDv5 + StaticResourceCompiler (ORR1 binary + C++20/Metal emitter).
//   Suite 5: Byte-exact ORCK .orracook/.orrapak round-trip, CRC32 tamper detection,
//            DAG cycle rejection, & SHA-256 incremental directory cooker.
//   Suite 6: CookCanaryValidator all 18/18 deliberate-omission canaries + interchange audit.
//   Suite 7: MachineLock (Flock & Fcntl) contention, ORRA_JOB_FD re-entrancy, escalation
//            denial, sysctl(KERN_PROC_ALL) process detection, & Mach free RAM query.
//   Suite 8: ProvenanceGuard freshness/edit detection, -MMD -MP depfiles, signed immutable
//            snapshots, & BindingBuilder incremental / ld -r / fault-isolated build.
//   Suite 9: AtomicPackager staged write + fsync + rename/RENAME_SWAP + signed Release.json
//            receipt verification & tamper rejection.

#import <Foundation/Foundation.h>

#include "Engine/Build/BuildProvenanceAndPackager.hpp"
#include "Engine/Build/MachineLock.hpp"
#include "Engine/Cooker/AssetCookerFrontends.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>

namespace {

using namespace engine::cooker;
using namespace engine::build;
using engine::core::ConfigErrorCode;
using engine::core::ConfigRegistry;
using engine::core::ReloadStatus;
using engine::core::Uuid;

void require( bool cond, const std::string& msg ) {
	if ( !cond ) {
		std::fprintf( stderr, "[FAIL] NativeCookerAndBuildPackagerTest: %s\n", msg.c_str() );
		throw std::runtime_error( "NativeCookerAndBuildPackagerTest FAILED: " + msg );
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

struct TempDirGuard {
	std::filesystem::path dir{};

	explicit TempDirGuard( std::string_view tag ) {
		std::error_code ec;
		dir = std::filesystem::temp_directory_path( ec ) /
			  ( "orra_p2b_" + std::string( tag ) + "_" + std::to_string( static_cast<long long>( ::getpid() ) ) );
		std::filesystem::remove_all( dir, ec );
		std::filesystem::create_directories( dir, ec );
		require( !ec && std::filesystem::is_directory( dir, ec ),
				 "Failed to create temp directory: " + dir.string() );
	}

	~TempDirGuard() {
		std::error_code ec;
		std::filesystem::remove_all( dir, ec );
	}

	[[nodiscard]] std::filesystem::path path( std::string_view rel ) const { return dir / rel; }
};

void writeBytesFile( const std::filesystem::path& p, std::span<const uint8_t> data ) {
	std::error_code ec;
	if ( p.has_parent_path() ) {
		std::filesystem::create_directories( p.parent_path(), ec );
	}
	std::ofstream ofs( p, std::ios::binary | std::ios::trunc );
	require( bool( ofs ), "Failed to open file for writing: " + p.string() );
	if ( !data.empty() ) {
		ofs.write( reinterpret_cast<const char*>( data.data() ), static_cast<std::streamsize>( data.size() ) );
	}
	ofs.flush();
	require( bool( ofs ), "Failed writing file: " + p.string() );
}

void writeTextFile( const std::filesystem::path& p, std::string_view text ) {
	const auto* ptr = reinterpret_cast<const uint8_t*>( text.data() );
	writeBytesFile( p, std::span<const uint8_t>( ptr, text.size() ) );
}

std::vector<uint8_t> readBytesFile( const std::filesystem::path& p ) {
	std::ifstream ifs( p, std::ios::binary );
	require( bool( ifs ), "Failed to open file for reading: " + p.string() );
	return std::vector<uint8_t>( std::istreambuf_iterator<char>( ifs ), std::istreambuf_iterator<char>() );
}

std::string readTextFile( const std::filesystem::path& p ) {
	const auto bytes = readBytesFile( p );
	return std::string( reinterpret_cast<const char*>( bytes.data() ), bytes.size() );
}

std::string encodeBase64( std::span<const uint8_t> bytes ) {
	static constexpr char kTab[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string out;
	out.reserve( ( ( bytes.size() + 2u ) / 3u ) * 4u );
	for ( size_t i = 0u; i < bytes.size(); i += 3u ) {
		const uint32_t b0 = bytes[i];
		const uint32_t b1 = ( i + 1u < bytes.size() ) ? bytes[i + 1u] : 0u;
		const uint32_t b2 = ( i + 2u < bytes.size() ) ? bytes[i + 2u] : 0u;
		const uint32_t triple = ( b0 << 16u ) | ( b1 << 8u ) | b2;
		out.push_back( kTab[( triple >> 18u ) & 0x3Fu] );
		out.push_back( kTab[( triple >> 12u ) & 0x3Fu] );
		out.push_back( ( i + 1u < bytes.size() ) ? kTab[( triple >> 6u ) & 0x3Fu] : '=' );
		out.push_back( ( i + 2u < bytes.size() ) ? kTab[triple & 0x3Fu] : '=' );
	}
	return out;
}

std::vector<uint8_t> buildMinimalGltfBin() {
	// 3 vertices (positions 36B + normals 36B + uvs 24B + uint16 indices 6B + 2B pad = 104B)
	const float positions[9] = { 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f };
	const float normals[9] = { 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f };
	const float uvs[6] = { 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f };
	const uint16_t indices[3] = { 0u, 1u, 2u };
	const uint16_t pad = 0u;
	std::vector<uint8_t> bin;
	auto appendRaw = [&]( const void* ptr, size_t len ) {
		const auto* p = static_cast<const uint8_t*>( ptr );
		bin.insert( bin.end(), p, p + len );
	};
	appendRaw( positions, sizeof( positions ) );
	appendRaw( normals, sizeof( normals ) );
	appendRaw( uvs, sizeof( uvs ) );
	appendRaw( indices, sizeof( indices ) );
	appendRaw( &pad, sizeof( pad ) );
	return bin;
}

std::string buildMinimalGltfJson( std::string_view bufferUri, size_t binByteLength, bool withNodeTransform ) {
	std::ostringstream oss;
	oss << "{\n"
		<< "  \"asset\": {\"version\": \"2.0\"},\n"
		<< "  \"scene\": 0,\n"
		<< "  \"scenes\": [{\"nodes\": [0]}],\n"
		<< "  \"nodes\": [{\"name\": \"TriNode\", \"mesh\": 0";
	if ( withNodeTransform ) {
		oss << ", \"translation\": [2.0, 3.0, 4.0], \"scale\": [2.0, 1.0, 1.0]";
	}
	oss << "}],\n"
		<< "  \"materials\": [{\n"
		<< "    \"name\": \"BrushedBrass\",\n"
		<< "    \"doubleSided\": true,\n"
		<< "    \"alphaMode\": \"MASK\",\n"
		<< "    \"pbrMetallicRoughness\": {\n"
		<< "      \"baseColorFactor\": [0.8, 0.6, 0.2, 1.0],\n"
		<< "      \"roughnessFactor\": 0.35,\n"
		<< "      \"metallicFactor\": 0.9\n"
		<< "    }\n"
		<< "  }],\n"
		<< "  \"meshes\": [{\"name\": \"UnitTri\", \"primitives\": [{\n"
		<< "    \"attributes\": {\"POSITION\": 0, \"NORMAL\": 1, \"TEXCOORD_0\": 2},\n"
		<< "    \"indices\": 3,\n"
		<< "    \"material\": 0\n"
		<< "  }]}],\n"
		<< "  \"buffers\": [{\"byteLength\": " << binByteLength;
	if ( !bufferUri.empty() ) {
		oss << ", \"uri\": \"" << bufferUri << "\"";
	}
	oss << "}],\n"
		<< "  \"bufferViews\": [\n"
		<< "    {\"buffer\": 0, \"byteOffset\": 0, \"byteLength\": 36},\n"
		<< "    {\"buffer\": 0, \"byteOffset\": 36, \"byteLength\": 36},\n"
		<< "    {\"buffer\": 0, \"byteOffset\": 72, \"byteLength\": 24},\n"
		<< "    {\"buffer\": 0, \"byteOffset\": 96, \"byteLength\": 6}\n"
		<< "  ],\n"
		<< "  \"accessors\": [\n"
		<< "    {\"bufferView\": 0, \"componentType\": 5126, \"count\": 3, \"type\": \"VEC3\"},\n"
		<< "    {\"bufferView\": 1, \"componentType\": 5126, \"count\": 3, \"type\": \"VEC3\"},\n"
		<< "    {\"bufferView\": 2, \"componentType\": 5126, \"count\": 3, \"type\": \"VEC2\"},\n"
		<< "    {\"bufferView\": 3, \"componentType\": 5123, \"count\": 3, \"type\": \"SCALAR\"}\n"
		<< "  ]\n"
		<< "}\n";
	return oss.str();
}

std::vector<uint8_t> buildGlbBytes( std::string_view jsonText, std::span<const uint8_t> binData ) {
	std::vector<uint8_t> jsonChunk( jsonText.begin(), jsonText.end() );
	while ( ( jsonChunk.size() % 4u ) != 0u ) {
		jsonChunk.push_back( static_cast<uint8_t>( ' ' ) );
	}
	std::vector<uint8_t> binChunk( binData.begin(), binData.end() );
	while ( ( binChunk.size() % 4u ) != 0u ) {
		binChunk.push_back( 0u );
	}
	const uint32_t totalLen = static_cast<uint32_t>( 12u + 8u + jsonChunk.size() + 8u + binChunk.size() );
	std::vector<uint8_t> out;
	out.reserve( totalLen );
	auto pushU32 = [&]( uint32_t v ) {
		const size_t off = out.size();
		out.resize( off + 4u );
		std::memcpy( out.data() + off, &v, 4u );
	};
	pushU32( 0x46546C67u ); // "glTF"
	pushU32( 2u );
	pushU32( totalLen );
	pushU32( static_cast<uint32_t>( jsonChunk.size() ) );
	pushU32( 0x4E4F534Au ); // "JSON"
	out.insert( out.end(), jsonChunk.begin(), jsonChunk.end() );
	pushU32( static_cast<uint32_t>( binChunk.size() ) );
	pushU32( 0x004E4942u ); // "BIN\0"
	out.insert( out.end(), binChunk.begin(), binChunk.end() );
	return out;
}

// ============================================================================
// Suite 0: ABI static_asserts, Mirrored Engine JSON Configs & Disabled Paths
// ============================================================================

std::pair<AssetCookerFrontendsConfig, BuildProvenanceAndPackagerConfig>
runSuite0Configs( const std::filesystem::path& repoRoot ) {
	std::cout << "[Suite 0] ABI static_asserts, mirrored Engine JSON configs, upward overrides & negative "
				 "controls...\n";

	static_assert( sizeof( StaticResourceHeader ) == 32u );
	static_assert( sizeof( CookBundleHeader ) == 144u );
	static_assert( kOrckCrc32FieldOffset == 136u );
	static_assert( std::is_trivially_copyable_v<StaticResourceHeader> );
	static_assert( std::is_trivially_copyable_v<CookBundleHeader> );

	ConfigRegistry reg( repoRoot / "OrraMetal" );

	auto cookerCfgRes = AssetCookerFrontendsConfig::loadDefaultConfig( reg );
	require( bool( cookerCfgRes ),
			 "Failed loading AssetCookerFrontends config: " +
				 ( cookerCfgRes ? "" : cookerCfgRes.error().format() ) );
	const AssetCookerFrontendsConfig cookerCfg = *cookerCfgRes.value();
	require( cookerCfg.enabled && cookerCfg.schemaVersion == 1u, "Cooker config must be enabled v1" );
	require( cookerCfg.maxMeshletVertices == 64u && cookerCfg.maxMeshletTriangles == 124u,
			 "Default meshlet caps must be 64v/124t" );
	require( cookerCfg.resolvedMipFilter() == CookMipFilter::Kaiser && cookerCfg.kaiserRadius == 3u,
			 "Default mip filter must be kaiser radius 3" );

	auto buildCfgRes = BuildProvenanceAndPackagerConfig::loadDefaultConfig( reg );
	require( bool( buildCfgRes ),
			 "Failed loading BuildProvenanceAndPackager config: " +
				 ( buildCfgRes ? "" : buildCfgRes.error().format() ) );
	const BuildProvenanceAndPackagerConfig buildCfg = *buildCfgRes.value();
	require( buildCfg.enabled && buildCfg.schemaVersion == 1u, "Build config must be enabled v1" );
	require( buildCfg.bindingLocalizeSymbols && buildCfg.packagerFullFsync &&
				 buildCfg.packagerRejectSymlinks && buildCfg.packagerReleaseReceiptFilename == "Release.json" &&
				 buildCfg.packagerInventoryFilename == "Content.tsv",
			 "Build config defaults mismatch" );

	// Upward overrides on both configs.
	reg.setEngineOverrideJson( "Cooker/AssetCookerFrontends", R"({
		"max_meshlet_vertices": 128,
		"max_meshlet_triangles": 248,
		"default_mip_filter": "box",
		"kaiser_radius": 5
	})" );
	auto cookerReload = reg.reloadIfModified( "Engine/Cooker/AssetCookerFrontends" );
	require( bool( cookerReload ) && cookerReload.value() == ReloadStatus::Reloaded,
			 "Cooker config upward override reload failed" );
	const auto& cookerUp = reg.get<AssetCookerFrontendsConfig>( "Engine/Cooker/AssetCookerFrontends" );
	require( cookerUp.maxMeshletVertices == 128u && cookerUp.maxMeshletTriangles == 248u &&
				 cookerUp.resolvedMipFilter() == CookMipFilter::Box && cookerUp.kaiserRadius == 5u,
			 "Cooker config upward override values mismatch" );

	reg.setEngineOverrideJson( "Build/BuildProvenanceAndPackager", R"({
		"binding_parallel_jobs": 8,
		"max_single_input_bytes": 33554432,
		"max_total_snapshot_bytes": 134217728
	})" );
	auto buildReload = reg.reloadIfModified( "Engine/Build/BuildProvenanceAndPackager" );
	require( bool( buildReload ) && buildReload.value() == ReloadStatus::Reloaded,
			 "Build config upward override reload failed" );
	const auto& buildUp = reg.get<BuildProvenanceAndPackagerConfig>( "Engine/Build/BuildProvenanceAndPackager" );
	require( buildUp.bindingParallelJobs == 8u && buildUp.maxSingleInputBytes == 33554432u &&
				 buildUp.maxTotalSnapshotBytes == 134217728u,
			 "Build config upward override values mismatch" );

	// Negative controls: unknown key, invalid enum, range violation, preserve prior valid state.
	reg.setEngineOverrideJson( "Cooker/AssetCookerFrontends", R"({"bogus_cooker_key": 1})" );
	auto badCooker1 = reg.reloadIfModified( "Engine/Cooker/AssetCookerFrontends" );
	require( !badCooker1 && badCooker1.error().code == ConfigErrorCode::UnknownKey,
			 "Unknown cooker key must fail with UnknownKey" );

	reg.setEngineOverrideJson( "Cooker/AssetCookerFrontends", R"({"default_mip_filter": "lanczos"})" );
	auto badCooker2 = reg.reloadIfModified( "Engine/Cooker/AssetCookerFrontends" );
	require( !badCooker2 && badCooker2.error().code == ConfigErrorCode::RangeViolation,
			 "Invalid mip filter must fail with RangeViolation" );
	require( reg.get<AssetCookerFrontendsConfig>( "Engine/Cooker/AssetCookerFrontends" ).maxMeshletVertices ==
				 128u,
			 "Prior valid cooker config must remain intact after rejected override" );

	reg.setEngineOverrideJson( "Build/BuildProvenanceAndPackager", R"({
		"max_single_input_bytes": 1000000,
		"max_total_snapshot_bytes": 500000
	})" );
	auto badBuild1 = reg.reloadIfModified( "Engine/Build/BuildProvenanceAndPackager" );
	require( !badBuild1 && badBuild1.error().code == ConfigErrorCode::RangeViolation,
			 "max_total_snapshot_bytes < max_single_input_bytes must fail with RangeViolation" );

	reg.setEngineOverrideJson( "Build/BuildProvenanceAndPackager", R"({"unknown_build_flag": true})" );
	auto badBuild2 = reg.reloadIfModified( "Engine/Build/BuildProvenanceAndPackager" );
	require( !badBuild2 && badBuild2.error().code == ConfigErrorCode::UnknownKey,
			 "Unknown build config key must fail with UnknownKey" );
	require( reg.get<BuildProvenanceAndPackagerConfig>( "Engine/Build/BuildProvenanceAndPackager" )
					 .bindingParallelJobs == 8u,
			 "Prior valid build config must remain intact after rejected override" );

	// Disabled paths must return typed Disabled errors immediately.
	AssetCookerFrontendsConfig disabledCooker = cookerCfg;
	disabledCooker.enabled = false;
	auto disOrck = emitOrckBundle( "disabled", {}, {}, {}, {}, disabledCooker );
	require( !disOrck && disOrck.error().code == CookFrontendErrorCode::Disabled,
			 "Disabled emitOrckBundle must return Disabled" );
	std::unordered_map<Uuid, std::string, engine::core::UuidHash> usedU;
	auto disRes = StaticResourceCompiler::compileFromJson( "{}", "empty", usedU, disabledCooker );
	require( !disRes && disRes.error().code == CookFrontendErrorCode::Disabled,
			 "Disabled StaticResourceCompiler must return Disabled" );

	BuildProvenanceAndPackagerConfig disabledBuild = buildCfg;
	disabledBuild.enabled = false;
	ProvenanceGuard disGuard( disabledBuild );
	auto disRec = disGuard.recordProduct( "k", "c", "/tmp/none", {} );
	require( !disRec && disRec.error().status == BuildGuardStatus::Disabled,
			 "Disabled ProvenanceGuard must return Disabled" );
	BindingBuilder disBuilder( disabledBuild );
	auto disBind = disBuilder.buildBindings( BindingBuildSpec{} );
	require( !disBind && disBind.error().status == BuildGuardStatus::Disabled,
			 "Disabled BindingBuilder must return Disabled" );
	AtomicPackager disPack( disabledBuild );
	auto disPub = disPack.publishPackage( PackagePublishSpec{} );
	require( !disPub && disPub.error().status == BuildGuardStatus::Disabled,
			 "Disabled AtomicPackager must return Disabled" );

	std::cout << "  [OK] Suite 0 passed.\n";
	return { cookerCfg, buildCfg };
}

// ============================================================================
// Suite 1: Wavefront .obj + glTF 2.0 (.gltf, .glb, Base64 data: URI)
// ============================================================================

void runSuite1GeometryFrontends() {
	std::cout << "[Suite 1] Wavefront .obj, glTF 2.0 (.gltf + external .bin), .glb, & Base64 data URI...\n";
	TempDirGuard tmp( "geom" );

	// 1. Wavefront OBJ with quad fan triangulation, negative indices, and synthesized normals/tangents.
	const std::string objSrc = R"(
# Two connected quads (4 triangles total)
v 0.0 0.0 0.0
v 2.0 0.0 0.0
v 2.0 2.0 0.0
v 0.0 2.0 0.0
v 4.0 0.0 0.0
v 4.0 2.0 0.0
vt 0.0 0.0
vt 0.5 0.0
vt 0.5 1.0
vt 0.0 1.0
vt 1.0 0.0
vt 1.0 1.0
f 1/1 2/2 3/3 4/4
f -5/-5 -2/-2 -1/-1 -4/-4
)";
	const auto objPath = tmp.path( "quads.obj" );
	writeTextFile( objPath, objSrc );
	auto objRes = parseObjFile( objPath );
	require( bool( objRes ), "parseObjFile failed: " + ( objRes ? "" : objRes.error().format() ) );
	const RawMeshInput& objMesh = objRes.value();
	require( objMesh.positions.size() == 6u, "OBJ vertex deduplication expected 6 vertices" );
	require( objMesh.indices.size() == 12u, "OBJ two quads must fan-triangulate into 4 triangles (12 indices)" );
	require( objMesh.normals.empty(), "OBJ without vn lines should leave normals empty for synthesis" );

	const auto cookedVerts = computeNormalsAndTangents( objMesh.positions, objMesh.normals, objMesh.uvs,
														objMesh.tangents, objMesh.indices );
	require( cookedVerts.size() == 6u, "computeNormalsAndTangents vertex count mismatch" );
	for ( const auto& v : cookedVerts ) {
		const float nLen = std::sqrt( v.nx * v.nx + v.ny * v.ny + v.nz * v.nz );
		const float tLen = std::sqrt( v.tx * v.tx + v.ty * v.ty + v.tz * v.tz );
		const float ntDot = v.nx * v.tx + v.ny * v.ty + v.nz * v.tz;
		require( std::fabs( nLen - 1.0f ) < 1e-4f && v.nz > 0.99f, "Synthesized OBJ normal must be +Z unit" );
		require( std::fabs( tLen - 1.0f ) < 1e-4f && std::fabs( ntDot ) < 1e-4f,
				 "Synthesized OBJ tangent must be unit and orthogonal to normal" );
	}

	// Negative OBJ control: out-of-range index rejected.
	auto badObj = parseObjText( "v 0 0 0\nf 1 2 99\n", "bad_obj" );
	require( !badObj && badObj.error().code == CookFrontendErrorCode::ParseError,
			 "Out-of-range OBJ index must fail with ParseError" );

	// 2. glTF 2.0 (.gltf + external .bin + node TRS transform + PBR material).
	const auto binBytes = buildMinimalGltfBin();
	const auto binPath = tmp.path( "tri.bin" );
	writeBytesFile( binPath, binBytes );
	const std::string gltfJson = buildMinimalGltfJson( "tri.bin", binBytes.size(), /*withNodeTransform=*/true );
	const auto gltfPath = tmp.path( "tri.gltf" );
	writeTextFile( gltfPath, gltfJson );

	auto gltfRes = parseGltfOrGlbFile( gltfPath );
	require( bool( gltfRes ), "parseGltfOrGlbFile(.gltf) failed: " + ( gltfRes ? "" : gltfRes.error().format() ) );
	const ParsedGltfScene& gltfScene = gltfRes.value();
	require( gltfScene.meshes.size() == 1u && gltfScene.materials.size() == 1u,
			 "glTF scene expected 1 mesh and 1 material" );
	require( gltfScene.externalDependencies.size() == 1u, "glTF external .bin dependency must be tracked" );
	const auto& gm = gltfScene.meshes[0];
	require( gm.positions.size() == 3u && gm.indices.size() == 3u, "glTF mesh vertex/index count mismatch" );
	// Vertex (1,0,0) scaled by (2,1,1) + translated by (2,3,4) -> (4,3,4).
	require( std::fabs( gm.positions[1].x - 4.0f ) < 1e-5f && std::fabs( gm.positions[1].y - 3.0f ) < 1e-5f &&
				 std::fabs( gm.positions[1].z - 4.0f ) < 1e-5f,
			 "glTF node TRS transform did not apply accurately" );
	require( gm.normals.size() == 3u && std::fabs( gm.normals[0].z - 1.0f ) < 1e-5f,
			 "glTF cofactor normal transform mismatch" );
	const auto& gmat = gltfScene.materials[0];
	require( gmat.name == "BrushedBrass" && std::fabs( gmat.roughness - 0.35f ) < 1e-5f &&
				 std::fabs( gmat.metallic - 0.9f ) < 1e-5f && ( gmat.flags & kMatFlagDoubleSided ) != 0u &&
				 ( gmat.flags & kMatFlagAlphaCutout ) != 0u,
			 "glTF PBR material properties mismatch" );

	// 3. GLB binary container (.glb) with embedded JSON + BIN chunks.
	const std::string glbJson = buildMinimalGltfJson( "", binBytes.size(), /*withNodeTransform=*/false );
	const auto glbBytes = buildGlbBytes( glbJson, binBytes );
	const auto glbPath = tmp.path( "tri.glb" );
	writeBytesFile( glbPath, glbBytes );
	auto glbRes = parseGltfOrGlbFile( glbPath );
	require( bool( glbRes ), "parseGltfOrGlbFile(.glb) failed: " + ( glbRes ? "" : glbRes.error().format() ) );
	require( glbRes.value().meshes.size() == 1u && glbRes.value().meshes[0].positions.size() == 3u &&
				 std::fabs( glbRes.value().meshes[0].positions[1].x - 1.0f ) < 1e-5f,
			 "GLB decoded mesh mismatch" );

	// 4. Base64 embedded data: URI glTF.
	const std::string dataUri = "data:application/octet-stream;base64," + encodeBase64( binBytes );
	const std::string embeddedJson = buildMinimalGltfJson( dataUri, binBytes.size(), false );
	const std::span<const uint8_t> embeddedSpan( reinterpret_cast<const uint8_t*>( embeddedJson.data() ),
												 embeddedJson.size() );
	auto dataUriRes = parseGltfOrGlbBytes( embeddedSpan, /*isGlb=*/false, tmp.dir, "embedded" );
	require( bool( dataUriRes ) && dataUriRes.value().meshes.size() == 1u &&
				 dataUriRes.value().meshes[0].positions.size() == 3u,
			 "glTF Base64 data: URI decode failed" );

	// Negative GLB control: bad magic rejected.
	std::vector<uint8_t> badGlb = glbBytes;
	badGlb[0] = 'X';
	auto badGlbRes = parseGltfOrGlbBytes( badGlb, true, tmp.dir, "bad_glb" );
	require( !badGlbRes && badGlbRes.error().code == CookFrontendErrorCode::ParseError,
			 "Corrupt GLB magic must fail with ParseError" );

	std::cout << "  [OK] Suite 1 passed.\n";
}

// ============================================================================
// Suite 2: Pure C++20 PNG (-lz), PPM, RAW Decoders & Box / Kaiser-Sinc Mips
// ============================================================================

void runSuite2TexturesAndMips( const AssetCookerFrontendsConfig& cfg ) {
	std::cout << "[Suite 2] Pure C++20 PNG (-lz) filters 0..4, PPM (P3/P6), RAW, & sRGB Box/Kaiser mips...\n";

	constexpr uint32_t kW = 32u;
	constexpr uint32_t kH = 32u;
	std::vector<uint8_t> rgba( static_cast<size_t>( kW ) * kH * 4u, 255u );
	for ( uint32_t y = 0u; y < kH; ++y ) {
		for ( uint32_t x = 0u; x < kW; ++x ) {
			const size_t i = ( static_cast<size_t>( y ) * kW + x ) * 4u;
			rgba[i + 0u] = static_cast<uint8_t>( ( x * 7u + y * 3u ) & 0xFFu );
			rgba[i + 1u] = static_cast<uint8_t>( ( x * 13u ^ y * 17u ) & 0xFFu );
			rgba[i + 2u] = static_cast<uint8_t>( ( ( x + y ) * 5u + 40u ) & 0xFFu );
			rgba[i + 3u] = static_cast<uint8_t>( 128u + ( ( x * 3u + y ) & 0x7Fu ) );
		}
	}

	// 1. Round-trip PNG across ALL 5 scanline filters (None, Sub, Up, Average, Paeth).
	std::vector<uint8_t> encodedPaeth;
	for ( uint8_t filterType = 0u; filterType <= 4u; ++filterType ) {
		auto enc = encodePngRgba( kW, kH, rgba, filterType );
		require( bool( enc ), "encodePngRgba failed for filter " + std::to_string( filterType ) );
		auto dec = decodePngRgba( enc.value(), cfg );
		require( bool( dec ), "decodePngRgba failed for filter " + std::to_string( filterType ) );
		require( dec.value().width == kW && dec.value().height == kH && dec.value().rgba == rgba,
				 "PNG round-trip pixel mismatch for filter " + std::to_string( filterType ) );
		if ( filterType == 4u ) {
			encodedPaeth = std::move( enc ).value();
		}
	}

	// Negative PNG control: flip 1 bit inside IDAT chunk -> ChecksumMismatch.
	std::vector<uint8_t> corruptPng = encodedPaeth;
	corruptPng[corruptPng.size() / 2u] ^= 0x01u;
	auto badPng = decodePngRgba( corruptPng, cfg );
	require( !badPng && badPng.error().code == CookFrontendErrorCode::ChecksumMismatch,
			 "Corrupt PNG chunk must fail with ChecksumMismatch" );

	// 2. PPM P6 (binary) and P3 (ASCII with comments).
	std::vector<uint8_t> p6;
	const std::string p6Hdr = "P6\n# binary test\n2 2\n255\n";
	p6.insert( p6.end(), p6Hdr.begin(), p6Hdr.end() );
	const uint8_t p6Pixels[12] = { 10u, 20u, 30u, 40u, 50u, 60u, 70u, 80u, 90u, 100u, 110u, 120u };
	p6.insert( p6.end(), p6Pixels, p6Pixels + 12u );
	auto decP6 = decodePpmRgba( p6 );
	require( bool( decP6 ) && decP6.value().width == 2u && decP6.value().height == 2u &&
				 decP6.value().rgba[0] == 10u && decP6.value().rgba[3] == 255u && decP6.value().rgba[12] == 100u,
			 "PPM P6 decode mismatch" );

	const std::string p3Text = "P3\n# ascii comment\n2 1 # inline comment\n255\n255 0 128  12 34 56\n";
	auto decP3 = decodePpmRgba(
		std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( p3Text.data() ), p3Text.size() ) );
	require( bool( decP3 ) && decP3.value().width == 2u && decP3.value().height == 1u &&
				 decP3.value().rgba[0] == 255u && decP3.value().rgba[2] == 128u && decP3.value().rgba[4] == 12u &&
				 decP3.value().rgba[7] == 255u,
			 "PPM P3 decode mismatch" );

	// 3. RAW RGBA square inference & explicit dims.
	auto decRawSquare = decodeRawRgba( rgba );
	require( bool( decRawSquare ) && decRawSquare.value().width == kW && decRawSquare.value().height == kH &&
				 decRawSquare.value().rgba == rgba,
			 "RAW RGBA auto-square decode mismatch" );

	// 4. sRGB Box & Kaiser-Sinc mip pyramids (32x32 -> 6 levels down to 1x1).
	auto boxMips = generateMipPyramid( kW, kH, rgba, CookMipFilter::Box, true, 3u, 4.0 );
	auto kaiserMips = generateMipPyramid( kW, kH, rgba, CookMipFilter::Kaiser, true, 3u, 4.0 );
	require( bool( boxMips ) && bool( kaiserMips ), "Mip pyramid generation failed" );
	require( boxMips.value().size() == 6u && kaiserMips.value().size() == 6u,
			 "32x32 mip pyramid must produce 6 mip levels" );
	require( kaiserMips.value().back().width == 1u && kaiserMips.value().back().height == 1u,
			 "Final mip level must be 1x1" );

	// Verify physically linear sRGB filtering on a 50/50 black/white checkerboard (linear 0.5 -> sRGB ~188).
	std::vector<uint8_t> checker( 16u * 16u * 4u, 255u );
	for ( uint32_t y = 0u; y < 16u; ++y ) {
		for ( uint32_t x = 0u; x < 16u; ++x ) {
			const uint8_t c = ( ( x + y ) & 1u ) ? 255u : 0u;
			const size_t i = ( static_cast<size_t>( y ) * 16u + x ) * 4u;
			checker[i + 0u] = c;
			checker[i + 1u] = c;
			checker[i + 2u] = c;
			checker[i + 3u] = 255u;
		}
	}
	auto chkBox = generateMipPyramid( 16u, 16u, checker, CookMipFilter::Box, /*srgb=*/true );
	require( bool( chkBox ) && chkBox.value().size() == 5u, "Checkerboard mip pyramid failed" );
	const uint8_t avgSrgb = chkBox.value()[1].rgba[0];
	require( avgSrgb >= 184u && avgSrgb <= 192u,
			 "sRGB mip downsampling must average in linear light (~188), got " + std::to_string( avgSrgb ) );

	std::cout << "  [OK] Suite 2 passed.\n";
}

// ============================================================================
// Suite 3: <=64v / <=124t Spatial Meshlets, Ritter Spheres & Normal Cones
// ============================================================================

void runSuite3Meshlets() {
	std::cout << "[Suite 3] <=64v / <=124t spatial meshlet partitioner, Ritter spheres & normal cones...\n";

	// 16x16 subdivided wavy grid -> 17x17 = 289 vertices, 16*16*2 = 512 triangles.
	constexpr uint32_t kCells = 16u;
	constexpr uint32_t kGrid = kCells + 1u;
	std::vector<Vec3f> positions;
	positions.reserve( kGrid * kGrid );
	for ( uint32_t y = 0u; y < kGrid; ++y ) {
		for ( uint32_t x = 0u; x < kGrid; ++x ) {
			const float fx = static_cast<float>( x );
			const float fy = static_cast<float>( y );
			const float fz = 0.05f * std::sin( fx * 0.5f ) * std::cos( fy * 0.5f );
			positions.push_back( Vec3f{ fx, fy, fz } );
		}
	}
	std::vector<uint32_t> indices;
	indices.reserve( kCells * kCells * 6u );
	for ( uint32_t y = 0u; y < kCells; ++y ) {
		for ( uint32_t x = 0u; x < kCells; ++x ) {
			const uint32_t v00 = y * kGrid + x;
			const uint32_t v10 = y * kGrid + ( x + 1u );
			const uint32_t v01 = ( y + 1u ) * kGrid + x;
			const uint32_t v11 = ( y + 1u ) * kGrid + ( x + 1u );
			indices.push_back( v00 );
			indices.push_back( v10 );
			indices.push_back( v11 );
			indices.push_back( v00 );
			indices.push_back( v11 );
			indices.push_back( v01 );
		}
	}

	const auto meshlets = buildMeshlets( positions, indices, /*materialIndex=*/0u, 64u, 124u, 64u );
	require( meshlets.size() >= 5u, "512-triangle grid must split into >= 5 meshlets" );

	uint32_t totalTris = 0u;
	for ( const auto& ml : meshlets ) {
		require( !ml.vertexIndices.empty() && ml.vertexIndices.size() <= 64u,
				 "Meshlet exceeded 64-vertex cap" );
		require( ml.triangleCount > 0u && ml.triangleCount <= 124u, "Meshlet exceeded 124-triangle cap" );
		require( ml.primitiveIndices.size() == static_cast<size_t>( ml.triangleCount ) * 3u,
				 "Meshlet primitiveIndices byte length mismatch" );
		totalTris += ml.triangleCount;

		// Verify strict bounding-sphere containment & tightness.
		float minX = positions[ml.vertexIndices[0]].x, maxX = minX;
		float minY = positions[ml.vertexIndices[0]].y, maxY = minY;
		float minZ = positions[ml.vertexIndices[0]].z, maxZ = minZ;
		for ( const uint32_t vi : ml.vertexIndices ) {
			const Vec3f p = positions[vi];
			minX = std::min( minX, p.x );
			maxX = std::max( maxX, p.x );
			minY = std::min( minY, p.y );
			maxY = std::max( maxY, p.y );
			minZ = std::min( minZ, p.z );
			maxZ = std::max( maxZ, p.z );
			const float dx = p.x - ml.boundCenter[0];
			const float dy = p.y - ml.boundCenter[1];
			const float dz = p.z - ml.boundCenter[2];
			const float d = std::sqrt( dx * dx + dy * dy + dz * dz );
			require( d <= ml.boundRadius + 1e-4f, "Meshlet vertex escaped Ritter bounding sphere" );
		}
		const float halfDiag =
			0.5f * std::sqrt( ( maxX - minX ) * ( maxX - minX ) + ( maxY - minY ) * ( maxY - minY ) +
							  ( maxZ - minZ ) * ( maxZ - minZ ) );
		require( ml.boundRadius <= halfDiag * 1.25f + 1e-3f, "Ritter bounding sphere not tight" );

		// Verify unit normal cone axis & tight cutoff on nearly-planar wave mesh.
		const float axLen = std::sqrt( ml.coneAxis[0] * ml.coneAxis[0] + ml.coneAxis[1] * ml.coneAxis[1] +
									   ml.coneAxis[2] * ml.coneAxis[2] );
		require( std::fabs( axLen - 1.0f ) < 1e-4f && ml.coneAxis[2] > 0.9f, "Normal cone axis mismatch" );
		require( ml.coneCutoff >= 0.0f && ml.coneCutoff < 0.25f,
				 "Nearly-planar meshlet must produce tight cullable normal cone" );
	}
	require( totalTris == 512u, "Meshlet partitioning lost or duplicated triangles" );

	std::cout << "  [OK] Suite 3 passed (" << meshlets.size() << " meshlets, 512 tris).\n";
}

// ============================================================================
// Suite 4: RFC 4122/9562 UUIDv5 & StaticResourceCompiler (ORR1 + C++/Metal)
// ============================================================================

void runSuite4StaticResourceCompiler( const AssetCookerFrontendsConfig& cfg ) {
	std::cout << "[Suite 4] RFC 4122/9562 UUIDv5 & StaticResourceCompiler (ORR1 + C++20/Metal emitter)...\n";

	// 1. Standard RFC 4122/9562 UUIDv5 test vector: DNS namespace + "www.example.com".
	auto dnsNsRes = parseUuidString( "6ba7b810-9dad-11d1-80b4-00c04fd430c8", true );
	require( bool( dnsNsRes ), "Failed parsing DNS namespace UUID" );
	const Uuid v5Example = deriveUuidV5( dnsNsRes.value(), "www.example.com" );
	require( formatUuidString( v5Example ) == "2ed6657d-e927-568b-95e1-2665a8aea6a2",
			 "UUIDv5 RFC 9562 test vector mismatch: got " + formatUuidString( v5Example ) );

	// 2. Compile full multi-type static resource table.
	const Uuid recA = deriveCookUuid( "static:surface_a" );
	const Uuid recB = deriveCookUuid( "static:surface_b" );
	const Uuid refU = deriveCookUuid( "static:ref_target" );
	std::ostringstream json;
	json << "{\n"
		 << "  \"version\": 1,\n"
		 << "  \"name\": \"SurfacePresets\",\n"
		 << "  \"fields\": {\n"
		 << "    \"idCode\": \"uint\",\n"
		 << "    \"tier\": \"int\",\n"
		 << "    \"roughness\": \"float\",\n"
		 << "    \"enabled\": \"bool\",\n"
		 << "    \"refAsset\": \"uuid\",\n"
		 << "    \"albedo\": \"float3\"\n"
		 << "  },\n"
		 << "  \"resources\": [\n"
		 << "    {\"id\": \"matte\", \"uuid\": \"" << formatUuidString( recA ) << "\", \"values\": {\n"
		 << "      \"idCode\": 7, \"tier\": -2, \"roughness\": 0.75, \"enabled\": true,\n"
		 << "      \"refAsset\": \"" << formatUuidString( refU ) << "\", \"albedo\": [0.25, 0.5, 0.75]\n"
		 << "    }},\n"
		 << "    {\"id\": \"gloss\", \"uuid\": \"" << formatUuidString( recB ) << "\", \"values\": {\n"
		 << "      \"idCode\": 9, \"tier\": 3, \"roughness\": 0.125, \"enabled\": false,\n"
		 << "      \"refAsset\": \"" << formatUuidString( refU ) << "\", \"albedo\": [1.0, 0.5, 0.0]\n"
		 << "    }}\n"
		 << "  ]\n"
		 << "}\n";

	std::unordered_map<Uuid, std::string, engine::core::UuidHash> usedUuids;
	auto compRes = StaticResourceCompiler::compileFromJson( json.str(), "SurfacePresets.json", usedUuids, cfg );
	require( bool( compRes ),
			 "StaticResourceCompiler failed: " + ( compRes ? "" : compRes.error().format() ) );
	const CompiledStaticResource& compiled = compRes.value();
	// Stride = 16(uuid) + 4(uint) + 4(int) + 4(float) + 1(bool) + 16(uuid) + 12(float3) = 57 B.
	require( compiled.recordCount == 2u && compiled.recordStride == 57u, "ORR1 record count/stride mismatch" );
	require( compiled.binaryOrr.size() == 32u + 2u * 57u + 4u, "ORR1 binary byte length mismatch" );
	// Cross-verify against engine's runtime ORR1 validator!
	require( engine::core::resources::valid( compiled.binaryOrr, compiled.schemaUuid, compiled.recordCount,
											 compiled.recordStride ),
			 "Engine runtime resources::valid() rejected compiled ORR1 binary" );
	// Verify C++20 emitted header markers.
	require( compiled.generatedHeader.find( "namespace orra::resources::SurfacePresets" ) != std::string::npos &&
				 compiled.generatedHeader.find( "sortedKeys" ) != std::string::npos &&
				 compiled.generatedHeader.find( "constexpr const Resource<Data>* find(Uuid id)" ) !=
					 std::string::npos &&
				 compiled.generatedHeader.find( "simd_float3" ) != std::string::npos,
			 "Emitted C++20 resource header missing required constructs" );

	// 3. Compile Metal-constant collection.
	const Uuid recM = deriveCookUuid( "static:metal_preset" );
	std::ostringstream metalJson;
	metalJson << "{\"version\":1,\"name\":\"OpticTable\",\"metal\":true,"
			  << "\"fields\":{\"ior\":\"float\",\"tint\":\"float3\"},"
			  << "\"resources\":[{\"id\":\"glass\",\"uuid\":\"" << formatUuidString( recM )
			  << "\",\"values\":{\"ior\":1.5,\"tint\":[1.0,0.95,0.9]}}]}";
	auto metalRes = StaticResourceCompiler::compileFromJson( metalJson.str(), "OpticTable.json", usedUuids, cfg );
	require( bool( metalRes ) && metalRes.value().metal, "Metal static resource compile failed" );
	require( metalRes.value().generatedHeader.find( "#ifdef __METAL_VERSION__" ) != std::string::npos &&
				 metalRes.value().generatedHeader.find( "constant Entry glass" ) != std::string::npos,
			 "Metal static resource header missing Metal constant guard" );

	// 4. Negative controls: duplicate UUID, C++ keyword field, portable+float3, portable+metal.
	auto dupUuidRes = StaticResourceCompiler::compileFromJson( json.str(), "Dup.json", usedUuids, cfg );
	require( !dupUuidRes && dupUuidRes.error().code == CookFrontendErrorCode::ValidationFailed,
			 "Duplicate UUID across collections must be rejected" );

	std::unordered_map<Uuid, std::string, engine::core::UuidHash> freshUuids;
	const std::string badKeywordJson = "{\"version\":1,\"name\":\"BadCol\",\"fields\":{\"class\":\"float\"},"
									   "\"resources\":[{\"id\":\"a\",\"uuid\":\"" +
									   formatUuidString( recA ) + "\",\"values\":{\"class\":1.0}}]}";
	auto badKwRes = StaticResourceCompiler::compileFromJson( badKeywordJson, "kw.json", freshUuids, cfg );
	require( !badKwRes && badKwRes.error().code == CookFrontendErrorCode::ValidationFailed,
			 "Reserved C++ keyword field name must be rejected" );

	const std::string badPortableJson =
		"{\"version\":1,\"name\":\"PortCol\",\"portable\":true,\"fields\":{\"v\":\"float3\"},"
		"\"resources\":[{\"id\":\"a\",\"uuid\":\"" +
		formatUuidString( recA ) + "\",\"values\":{\"v\":[1.0,2.0,3.0]}}]}";
	auto badPortRes = StaticResourceCompiler::compileFromJson( badPortableJson, "port.json", freshUuids, cfg );
	require( !badPortRes && badPortRes.error().code == CookFrontendErrorCode::ValidationFailed,
			 "portable:true with float3 must be rejected" );

	std::cout << "  [OK] Suite 4 passed.\n";
}

// ============================================================================
// Suite 5: ORCK Round-Trip, CRC32 Tamper, DAG Cycle & SHA-256 Incremental Cook
// ============================================================================

void runSuite5OrckAndIncrementalCook( const AssetCookerFrontendsConfig& cfg ) {
	std::cout << "[Suite 5] Byte-exact ORCK round-trip, CRC32 tamper, DAG cycle & SHA-256 incremental cook...\n";
	TempDirGuard tmp( "orck_dir" );

	// 1. Direct ORCK emission + zero-copy CookBundleView::open + single-bit CRC32 tamper + cycle reject.
	const Uuid texU = deriveCookUuid( "tex:albedo" );
	const Uuid matU = deriveCookUuid( "mat:brass" );
	const Uuid meshU = deriveCookUuid( "mesh:tri" );

	std::vector<uint8_t> tex4x4( 4u * 4u * 4u, 200u );
	auto mips = generateMipPyramid( 4u, 4u, tex4x4, CookMipFilter::Kaiser, true );
	require( bool( mips ), "4x4 mip gen failed" );
	CookedTextureData cTex{};
	cTex.name = "albedo.png";
	cTex.assetUuid = texU;
	cTex.contentHash = cooker_detail::sha256Bytes( tex4x4 );
	cTex.width = 4u;
	cTex.height = 4u;
	cTex.mips = std::move( mips ).value();

	CookedMaterialData cMat{};
	cMat.name = "brass";
	cMat.assetUuid = matU;
	cMat.contentHash = cooker_detail::sha256String( "brass" );
	cMat.albedoTexUuid = texU;
	cMat.roughness = 0.4f;
	cMat.metallic = 0.8f;

	std::vector<Vec3f> triPos{ { 0.f, 0.f, 0.f }, { 1.f, 0.f, 0.f }, { 0.f, 1.f, 0.f } };
	std::vector<uint32_t> triIdx{ 0u, 1u, 2u };
	CookedMeshData cMesh{};
	cMesh.name = "tri";
	cMesh.assetUuid = meshU;
	cMesh.contentHash = cooker_detail::sha256String( "tri" );
	cMesh.vertices = computeNormalsAndTangents( triPos, {}, {}, {}, triIdx );
	cMesh.meshlets = buildMeshlets( triPos, triIdx, 0u, 64u, 124u, 64u );
	cMesh.boundsMin = { 0.f, 0.f, 0.f };
	cMesh.boundsMax = { 1.f, 1.f, 0.f };
	cMesh.materialIndex = 0u;

	const std::array<CookedMeshData, 1> meshesArr{ cMesh };
	const std::array<CookedTextureData, 1> texArr{ cTex };
	const std::array<CookedMaterialData, 1> matsArr{ cMat };
	const std::array<CookDependencyInput, 2> depsArr{
		CookDependencyInput{ meshU, matU, CookDependencyKind::Material },
		CookDependencyInput{ matU, texU, CookDependencyKind::Texture },
	};

	auto blobRes = emitOrckBundle( "unit_bundle", meshesArr, texArr, matsArr, depsArr, cfg );
	require( bool( blobRes ), "emitOrckBundle failed: " + ( blobRes ? "" : blobRes.error().format() ) );
	auto viewRes = CookBundleView::open( blobRes.value(), cfg.toCookerConfig() );
	require( bool( viewRes ), "CookBundleView::open failed on emitted ORCK bundle" );
	require( viewRes.value().header().assetCount == 3u && viewRes.value().header().dependencyCount == 2u &&
				 viewRes.value().header().meshCount == 1u && viewRes.value().header().textureCount == 1u &&
				 viewRes.value().header().materialCount == 1u && viewRes.value().header().mipLevelCount == 3u,
			 "ORCK round-trip header counts mismatch" );
	require( bool( viewRes.value().findAsset( meshU ) ) && bool( viewRes.value().findAsset( matU ) ) &&
				 bool( viewRes.value().findAsset( texU ) ),
			 "ORCK UUID directory lookup failed" );

	// Single-bit CRC32 tamper detection.
	std::vector<uint8_t> tampered = blobRes.value();
	tampered.back() ^= 0x01u;
	auto badView = CookBundleView::open( tampered, cfg.toCookerConfig() );
	require( !badView && badView.error() == CookError::CorruptChecksum,
			 "CookBundleView::open must detect 1-bit ORCK tamper with CorruptChecksum" );
	auto badSum = validateOrckBundleSummary( tampered, cfg );
	require( !badSum && badSum.error().code == CookFrontendErrorCode::ChecksumMismatch,
			 "validateOrckBundleSummary must report ChecksumMismatch on tampered ORCK" );

	// Dependency cycle rejected at emit time.
	const std::array<CookDependencyInput, 2> cyclicDeps{
		CookDependencyInput{ meshU, matU, CookDependencyKind::Material },
		CookDependencyInput{ matU, meshU, CookDependencyKind::Hard },
	};
	auto cycRes = emitOrckBundle( "cyclic", meshesArr, texArr, matsArr, cyclicDeps, cfg );
	require( !cycRes && cycRes.error().code == CookFrontendErrorCode::CyclicDependency,
			 "emitOrckBundle must reject cyclic dependencies" );

	// 2. Full directory cook (cold -> warm cache hit -> incremental single-file edit).
	const auto assetsDir = tmp.path( "assets" );
	const auto outBundle = tmp.path( "out/scene.orracook" );
	const auto cacheDir = tmp.path( "cache" );
	const auto manifestPath = tmp.path( "out/manifest.json" );

	auto pngBytes = encodePngRgba( 4u, 4u, tex4x4, 4u );
	require( bool( pngBytes ), "PNG encode for cookDirectory failed" );
	writeBytesFile( assetsDir / "albedo.png", pngBytes.value() );
	writeTextFile( assetsDir / "surface.mat.json",
				   R"({"name":"Stone","albedoTexture":"albedo.png","roughness":0.6,"metallic":0.1})" );
	const auto objFile = assetsDir / "prop.obj";
	writeTextFile( objFile, "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n" );
	const auto binBytes = buildMinimalGltfBin();
	writeBytesFile( assetsDir / "embedded.glb", buildGlbBytes( buildMinimalGltfJson( "", binBytes.size(), false ),
															   binBytes ) );

	auto coldRes = cookDirectory( assetsDir, outBundle, cacheDir, manifestPath, cfg );
	require( bool( coldRes ), "Cold cookDirectory failed: " + ( coldRes ? "" : coldRes.error().format() ) );
	require( coldRes.value().cookedCount == 4u && coldRes.value().cacheHits == 0u &&
				 !coldRes.value().reusedBundle,
			 "Cold cookDirectory expected 4 cooked, 0 cache hits" );
	require( coldRes.value().summary.meshes == 2u && coldRes.value().summary.textures == 1u &&
				 coldRes.value().summary.materials == 2u,
			 "Cold cookDirectory summary counts mismatch" );
	require( std::filesystem::is_regular_file( outBundle ) && std::filesystem::is_regular_file( manifestPath ),
			 "cookDirectory must emit both .orracook bundle and manifest JSON" );

	// Warm run: 100% cache hit and bundle reused without rewrite.
	auto warmRes = cookDirectory( assetsDir, outBundle, cacheDir, manifestPath, cfg );
	require( bool( warmRes ), "Warm cookDirectory failed" );
	require( warmRes.value().cookedCount == 0u && warmRes.value().cacheHits == 4u && warmRes.value().reusedBundle,
			 "Warm cookDirectory must hit cache on all 4 assets and reuse bundle" );

	// Edit ONLY prop.obj -> exactly 1 asset recooks, 3 hit cache, bundle updates with 4 vertices.
	writeTextFile( objFile, "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nf 1 2 3 4\n" );
	auto incRes = cookDirectory( assetsDir, outBundle, cacheDir, manifestPath, cfg );
	require( bool( incRes ), "Incremental cookDirectory failed" );
	require( incRes.value().cookedCount == 1u && incRes.value().cacheHits == 3u && !incRes.value().reusedBundle,
			 "Incremental edit must recook only the 1 edited asset (got cooked=" +
				 std::to_string( incRes.value().cookedCount ) + ", hits=" +
				 std::to_string( incRes.value().cacheHits ) + ")" );
	require( incRes.value().summary.vertices == 7u,
			 "Updated ORCK bundle must reflect edited OBJ (4v + 3v GLB = 7v)" );

	std::cout << "  [OK] Suite 5 passed.\n";
}

// ============================================================================
// Suite 6: CookCanaryValidator — All 18/18 Deliberate-Omission Canaries
// ============================================================================

void runSuite6All18Canaries( const AssetCookerFrontendsConfig& cfg ) {
	std::cout << "[Suite 6] CookCanaryValidator 18/18 deliberate-omission canaries + interchange audit...\n";

	CookCanaryValidator validator( cfg );
	const CanarySuiteReport suite = validator.runAll18Canaries();
	require( suite.baselineValid, "Canary baseline AssetPackage must validate cleanly" );
	require( suite.totalCanaries == 18u,
			 "Expected exactly 18 canaries, got " + std::to_string( suite.totalCanaries ) );
	for ( const auto& res : suite.results ) {
		require( res.caught, "Canary '" + res.canaryName + "' was NOT caught (expected " +
								 std::string( validationErrorCodeName( res.expectedCode ) ) + ")" );
	}
	require( suite.allCaught() && suite.caughtCanaries == 18u, "All 18/18 canaries must be caught" );

	// Also verify validateInterchangeJson catches nested OSL, inverted limits, missing RBF & dropped groom.
	const std::string badInterchange = R"({
		"asset_name": "audit_fixture",
		"materials": [{
			"name": "skin_mat",
			"shader_nodes": [
				{"name": "BSDF", "type": "ShaderNodeBsdfPrincipled"},
				{"name": "NestedScript", "type": "ShaderNodeScript"}
			]
		}],
		"skeleton": {
			"bones": [
				{"name": "root", "parent": -1, "bind_pos": [0.0, 0.0, 0.0]},
				{"name": "spine", "parent": 2, "bind_pos": [0.0, 0.0, 12.0],
				 "limits": {"twist_min_rad": 1.0, "twist_max_rad": -1.0}},
				{"name": "chest", "parent": 1, "bind_pos": [0.0, 0.0, 12.0]}
			]
		},
		"meshes": [{"name": "body", "material_slot": 0, "blendshapes": []}],
		"rbf_correctives": [{"name": "shoulder", "poses": [{"targets": {"missing_target": 1.0}}]}],
		"groom": {"expected_strand_count": 10, "strands": [[0, 1]]}
	})";
	auto parsedInterchange = engine::core::parseConfigJson( badInterchange, "audit_fixture.orra_asset.json" );
	require( bool( parsedInterchange ) && parsedInterchange.value().isObject(),
			 "Failed parsing interchange JSON fixture" );
	ValidationReport iRep{};
	validator.validateInterchangeJson( parsedInterchange.value().asObject(), iRep );
	require( !iRep.passed, "Mutated interchange JSON must fail validation" );
	require( iRep.hasError( ValidationErrorCode::ForbiddenOslShaderNode ), "Must catch OSL node in interchange" );
	require( iRep.hasError( ValidationErrorCode::BoneHierarchyCycle ), "Must catch bone cycle in interchange" );
	require( iRep.hasError( ValidationErrorCode::JointLimitInverted ), "Must catch inverted twist limits" );
	require( iRep.hasError( ValidationErrorCode::MissingCorrectiveTarget ), "Must catch missing RBF target" );
	require( iRep.hasError( ValidationErrorCode::DroppedGroomStrands ), "Must catch dropped groom strands" );

	std::cout << "  [OK] Suite 6 passed (18/18 canaries caught).\n";
}

// ============================================================================
// Suite 7: MachineLock Contention, ORRA_JOB_FD Inheritance & macOS sysctl
// ============================================================================

void runSuite7MachineLock() {
	std::cout << "[Suite 7] MachineLock (Flock & Fcntl), ORRA_JOB_FD inheritance, sysctl & Mach RAM...\n";
	TempDirGuard tmp( "lock" );

	// 1. Test both Flock and Fcntl backends for contention, re-entrancy & release.
	for ( const MachineLockBackend backend : { MachineLockBackend::Flock, MachineLockBackend::Fcntl } ) {
		const std::string tag = ( backend == MachineLockBackend::Flock ) ? "flock" : "fcntl";
		const auto lockPath = tmp.path( "machine_" + tag + ".lock" );

		MachineLockOptions outerOpts{};
		outerOpts.backend = backend;
		outerOpts.lockClass = MachineLockClass::Exclusive;
		outerOpts.allowInheritEnv = false;

		auto outerRes = MachineLock::acquire( lockPath, outerOpts );
		require( bool( outerRes ), "MachineLock::acquire(" + tag + ") failed" );
		MachineLock outer = std::move( outerRes ).value();
		require( outer.isHeld() && !outer.isInherited() && outer.ownsDescriptor() && outer.rawFd() >= 0,
				 "Outer MachineLock state invalid (" + tag + ")" );

		auto probeHeld = MachineLock::probeLockState( lockPath, backend );
		require( bool( probeHeld ) && probeHeld.value() == MachineLockState::Exclusive,
				 "probeLockState must report Exclusive while held (" + tag + ")" );

		// Non-inherited tryAcquire must fail with AlreadyLocked without disturbing outer lock.
		auto contend = MachineLock::tryAcquire( lockPath, outerOpts );
		require( !contend && contend.error().code == MachineLockErrorCode::AlreadyLocked,
				 "Contending tryAcquire must fail with AlreadyLocked (" + tag + ")" );

		// Re-entrant inheritance via ORRA_JOB_FD succeeds and keeps outer lock intact on inner destruction.
		{
			auto envGuard = outer.exportJobFdEnv();
			MachineLockOptions innerOpts{};
			innerOpts.backend = backend;
			innerOpts.lockClass = MachineLockClass::Exclusive;
			innerOpts.allowInheritEnv = true;

			auto innerRes = MachineLock::acquire( lockPath, innerOpts );
			require( bool( innerRes ),
					 "Re-entrant ORRA_JOB_FD acquire failed (" + tag + "): " +
						 ( innerRes ? "" : innerRes.error().format() ) );
			require( innerRes.value().isHeld() && innerRes.value().isInherited() &&
						 !innerRes.value().ownsDescriptor() && innerRes.value().rawFd() == outer.rawFd(),
					 "Inherited MachineLock must borrow outer descriptor (" + tag + ")" );
		}

		// After inner inherited lock destructs, outer lock MUST still be held!
		auto stillContended = MachineLock::tryAcquire( lockPath, outerOpts );
		require( !stillContended && stillContended.error().code == MachineLockErrorCode::AlreadyLocked,
				 "Destroying inherited lock must NOT release outer lock (" + tag + ")" );

		// Release outer lock -> probeLockState returns Free and fresh tryAcquire succeeds.
		outer.release();
		require( !outer.isHeld(), "Released MachineLock must report !isHeld()" );
		auto probeFree = MachineLock::probeLockState( lockPath, backend );
		require( bool( probeFree ) && probeFree.value() == MachineLockState::Free,
				 "probeLockState must report Free after release (" + tag + ")" );
		auto reacquire = MachineLock::tryAcquire( lockPath, outerOpts );
		require( bool( reacquire ) && reacquire.value().isHeld(),
				 "Fresh tryAcquire must succeed after release (" + tag + ")" );
	}

	// 2. Shared -> Exclusive inheritance escalation denial + invalid/mismatched ORRA_JOB_FD rejection.
	{
		const auto sharedLockPath = tmp.path( "shared.lock" );
		const auto otherPath = tmp.path( "other.lock" );
		writeTextFile( otherPath, "other" );

		MachineLockOptions sharedOpts{};
		sharedOpts.backend = MachineLockBackend::Flock;
		sharedOpts.lockClass = MachineLockClass::Shared;
		sharedOpts.allowInheritEnv = false;

		auto shRes = MachineLock::acquire( sharedLockPath, sharedOpts );
		require( bool( shRes ), "Shared MachineLock acquire failed" );

		{
			auto envGuard = shRes.value().exportJobFdEnv();
			MachineLockOptions escOpts{};
			escOpts.backend = MachineLockBackend::Flock;
			escOpts.lockClass = MachineLockClass::Exclusive;
			escOpts.allowInheritEnv = true;
			auto escRes = MachineLock::acquire( sharedLockPath, escOpts );
			require( !escRes && escRes.error().code == MachineLockErrorCode::ClassEscalationDenied,
					 "Shared inherited job must not escalate to Exclusive" );

			// Mismatched inode (pointing ORRA_JOB_FD at sharedLockPath while opening otherPath).
			MachineLockOptions mismatchOpts{};
			mismatchOpts.lockClass = MachineLockClass::Shared;
			mismatchOpts.allowInheritEnv = true;
			auto mismatchRes = MachineLock::acquire( otherPath, mismatchOpts );
			require( !mismatchRes && mismatchRes.error().code == MachineLockErrorCode::InheritedFdMismatch,
					 "Mismatched ORRA_JOB_FD inode must fail with InheritedFdMismatch" );
		}

		// Invalid closed FD in ORRA_JOB_FD.
		{
			ScopedJobFdEnv badEnv( 999999, MachineLockClass::Exclusive );
			MachineLockOptions badFdOpts{};
			badFdOpts.allowInheritEnv = true;
			auto badFdRes = MachineLock::acquire( sharedLockPath, badFdOpts );
			require( !badFdRes && badFdRes.error().code == MachineLockErrorCode::InheritedFdInvalid,
					 "Closed/invalid ORRA_JOB_FD must fail with InheritedFdInvalid" );
		}
	}

	// 3. macOS sysctl(KERN_PROC_ALL) process enumeration (zero shell spawn) & Mach free RAM.
	auto procs = enumerateRunningProcessesSysctl();
	require( bool( procs ) && !procs.value().empty(), "sysctl(KERN_PROC_ALL) returned empty process list" );
	const int32_t selfPid = static_cast<int32_t>( ::getpid() );
	std::string selfName;
	for ( const auto& p : procs.value() ) {
		if ( p.pid == selfPid ) {
			selfName = p.name;
			break;
		}
	}
	require( !selfName.empty(), "sysctl(KERN_PROC_ALL) must find our own running test process" );

	auto sentinelCheck = checkNoProtectedProcessesRunning( { "__OrraNonExistentEditorSentinel__" } );
	require( bool( sentinelCheck ), "Non-existent protected process sentinel must pass cleanly" );

	auto selfCheck = checkNoProtectedProcessesRunning( { selfName }, /*excludeSelf=*/false );
	require( !selfCheck && selfCheck.error().code == MachineLockErrorCode::ProtectedProcessActive,
			 "Protected process detector must catch active matching process name" );

	auto freeGib = queryFreePhysicalMemoryGib();
	require( bool( freeGib ) && std::isfinite( freeGib.value() ) && freeGib.value() >= 0.0,
			 "Mach queryFreePhysicalMemoryGib() failed" );

	std::cout << "  [OK] Suite 7 passed (self='" << selfName << "', freeRAM=" << freeGib.value()
			  << " GiB).\n";
}

// ============================================================================
// Suite 8: ProvenanceGuard & BindingBuilder (Incremental, ld -r, Isolation)
// ============================================================================

void runSuite8ProvenanceAndBindingBuilder( const BuildProvenanceAndPackagerConfig& cfg ) {
	std::cout << "[Suite 8] ProvenanceGuard freshness/edit detection, depfiles & BindingBuilder...\n";
	TempDirGuard tmp( "prov_bind" );

	// 1. ProvenanceGuard freshness, JSON round-trip, edit detection & symlink rejection.
	const auto srcA = tmp.path( "src/a.cpp" );
	const auto hdrA = tmp.path( "src/a.hpp" );
	const auto outObj = tmp.path( "out/a.o" );
	const auto guardJson = tmp.path( "state/CompileInputs.json" );
	writeTextFile( srcA, "int alpha() { return 10; }\n" );
	writeTextFile( hdrA, "#pragma once\ninline constexpr int kVal = 10;\n" );
	writeTextFile( outObj, "OBJECT_PAYLOAD_V1" );

	ProvenanceGuard guard( cfg );
	auto recRes = guard.recordProduct( "unit_a", "cfg_v1", outObj, { srcA, hdrA } );
	require( bool( recRes ), "ProvenanceGuard::recordProduct failed" );

	auto fresh1 = guard.isCurrent( "unit_a", "cfg_v1", outObj, { hdrA, srcA }, /*verifyContentHash=*/true );
	require( fresh1.current && fresh1.reason == ProvenanceFreshnessReason::Current,
			 "Unmodified product must be current regardless of input vector order" );

	// Persist and reload guard record into a brand-new ProvenanceGuard instance.
	require( bool( guard.saveGuardRecord( guardJson ) ), "saveGuardRecord failed" );
	ProvenanceGuard reloadedGuard( cfg );
	auto loadRes = reloadedGuard.loadGuardRecord( guardJson );
	require( bool( loadRes ) && loadRes.value() == 1u, "loadGuardRecord failed" );
	auto fresh2 = reloadedGuard.isCurrent( "unit_a", "cfg_v1", outObj, { srcA, hdrA }, true );
	require( fresh2.current, "Reloaded ProvenanceGuard must recognize unmodified product as current" );

	// Config key change invalidates freshness.
	auto badCfg = reloadedGuard.isCurrent( "unit_a", "cfg_v2", outObj, { srcA, hdrA }, true );
	require( !badCfg.current && badCfg.reason == ProvenanceFreshnessReason::ConfigKeyChanged,
			 "Changed config key must invalidate provenance" );

	// Same-length byte edit in header invalidates via SHA-256 content digest!
	writeTextFile( hdrA, "#pragma once\ninline constexpr int kVal = 20;\n" );
	auto editedIn = reloadedGuard.isCurrent( "unit_a", "cfg_v1", outObj, { srcA, hdrA }, true );
	require( !editedIn.current && editedIn.reason == ProvenanceFreshnessReason::InputContentChanged,
			 "Edited header content must be detected as InputContentChanged" );

	// Re-record, then tamper target output bytes.
	require( bool( reloadedGuard.recordProduct( "unit_a", "cfg_v1", outObj, { srcA, hdrA } ) ),
			 "Re-record after edit failed" );
	writeTextFile( outObj, "OBJECT_PAYLOAD_V2" );
	auto editedOut = reloadedGuard.isCurrent( "unit_a", "cfg_v1", outObj, { srcA, hdrA }, true );
	require( !editedOut.current && editedOut.reason == ProvenanceFreshnessReason::TargetContentChanged,
			 "Tampered output must be detected as TargetContentChanged" );

	// Symlink rejection.
	const auto symInput = tmp.path( "src/symlink.cpp" );
	std::error_code ec;
	std::filesystem::create_symlink( srcA, symInput, ec );
	require( !ec, "Failed to create test symlink" );
	auto symCheck = ProvenanceGuard::captureStamp( symInput, /*rejectSymlinks=*/true );
	require( !symCheck && symCheck.error().status == BuildGuardStatus::SymlinkRejected,
			 "ProvenanceGuard must reject symlinked inputs" );

	// 2. Clang `-MMD -MP` depfile parser.
	const std::string depText =
		"build/a.o: src/a.cpp src/a.hpp \\\n"
		"  /System/Library/Frameworks/Metal.framework/Headers/Metal.h \\\n"
		"  /usr/include/zlib.h \\\n"
		"  src/my\\ spaced\\ header.h \\\n"
		"  src/dollar$$name.h\n"
		"src/a.hpp:\n"
		"/usr/include/zlib.h:\n";
	auto parsedDep = ProvenanceGuard::parseDepfile( depText );
	require( bool( parsedDep ), "parseDepfile failed" );
	require( parsedDep.value().target == "build/a.o" && parsedDep.value().dependencies.size() == 6u &&
				 parsedDep.value().dependencies[4] == "src/my spaced header.h" &&
				 parsedDep.value().dependencies[5] == "src/dollar$name.h" &&
				 parsedDep.value().phonyTargets.size() == 2u,
			 "Depfile parser continuation/escape/phony parsing mismatch" );

	// 3. Immutable signed build snapshot + tamper detection.
	const auto buildsDir = tmp.path( "Builds" );
	BuildSnapshotSpec snapSpec{};
	snapSpec.producer = "native_test_builder";
	snapSpec.targetName = "unit_a";
	snapSpec.rootDir = tmp.dir;
	snapSpec.outputPath = outObj;
	snapSpec.inputPaths = { srcA, hdrA };
	snapSpec.metadata = { { "arch", "arm64" }, { "std", "c++20" } };
	auto snapRes = reloadedGuard.createSignedBuildSnapshot( snapSpec );
	require( bool( snapRes ) && !snapRes.value().recordDigest.isZero(), "createSignedBuildSnapshot failed" );
	auto recFile1 = reloadedGuard.writeImmutableBuildRecord( buildsDir, snapRes.value() );
	require( bool( recFile1 ) && std::filesystem::is_regular_file( recFile1.value() ),
			 "writeImmutableBuildRecord failed" );
	// Idempotent rewrite succeeds.
	auto recFile2 = reloadedGuard.writeImmutableBuildRecord( buildsDir, snapRes.value() );
	require( bool( recFile2 ) && recFile2.value() == recFile1.value(),
			 "Immutable build record rewrite must be idempotent" );

	// 4. BindingBuilder static helpers (error extractor, framework/lib discovery, bound headers).
	const std::string sampleErr =
		"In file included from foo.cpp:1:\n"
		"foo.cpp:42:9: error: use of undeclared identifier 'missingSym'\n"
		"1 error generated.\n";
	require( BindingBuilder::extractFirstCompilerError( sampleErr ) ==
				 "foo.cpp:42:9: error: use of undeclared identifier 'missingSym'",
			 "extractFirstCompilerError mismatch" );

	const auto [discFws, discLibs] = BindingBuilder::discoverLinkDepsFromHeaders( {
		"/SDK/System/Library/Frameworks/Metal.framework/Headers/MTLDevice.h",
		"/SDK/System/Library/Frameworks/Kernel.framework/Headers/kern.h",
		"/SDK/System/Library/Frameworks/DriverKit.framework/Headers/dk.h",
		"/SDK/System/Library/Frameworks/Foundation.framework/Versions/C/Headers/NSObject.h",
		"/SDK/usr/include/zlib.h",
		"/SDK/usr/include/compression.h",
	} );
	require( discFws.size() == 2u && discFws[0] == "Foundation" && discFws[1] == "Metal",
			 "Framework discovery must find Foundation & Metal and exclude Kernel & DriverKit" );
	require( discLibs.size() == 2u && discLibs[0] == "compression" && discLibs[1] == "z",
			 "Library discovery must map zlib.h->z and compression.h->compression" );

	for ( const auto& name : { "vecLib", "vImage" } ) {
		const auto [top, libs] = BindingBuilder::discoverLinkDepsFromHeaders(
			{ "/SDK/System/Library/Frameworks/" + std::string( name ) + ".framework/Headers/types.h" } );
		require( top == std::vector<std::string>{ "Accelerate" } && libs.empty(),
				 "Direct component headers must also link through Accelerate" );
	}
	const auto [umbrella, indirect] = BindingBuilder::discoverLinkDepsFromHeaders( {
		"/SDK/System/Library/Frameworks/CoreServices.framework/Frameworks/AE.framework/Headers/AE.h",
		"/SDK/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/CarbonCore.framework/Headers/CarbonCore.h",
		"/SDK/System/Library/Frameworks/DriverKit.framework/Frameworks/IOHidden.framework/Headers/Foo.h",
		"/SDK/System/Library/Frameworks/Accelerate.framework/Frameworks/vecLib.framework/Headers/cblas.h",
		"/SDK/System/Library/Frameworks/Accelerate.framework/Headers/Accelerate.h",
		"/SDK/System/Library/Frameworks/Direct.framework/Versions/A/Headers/Direct.h",
	} );
	require( umbrella == std::vector<std::string>{ "Accelerate", "CoreServices", "Direct" } && indirect.empty(),
			 "Nested frameworks must link through the top-level umbrella only" );

	const auto boundKeys = BindingBuilder::extractBoundHeaders(
		"auto& a = map.at(\"Engine/Core/Config.hpp\"); auto& b = map.at(\"Engine/Build/MachineLock.hpp\");" );
	require( boundKeys.size() == 2u && boundKeys[0] == "Engine/Core/Config.hpp" &&
				 boundKeys[1] == "Engine/Build/MachineLock.hpp",
			 "extractBoundHeaders mismatch" );

	// 5. BindingBuilder full incremental + ld -r symbol localization + compile/link failure isolation
	//    via injected mock CommandRunnerFn (no compiler binary spawned).
	const auto bSrcDir = tmp.path( "bind_src" );
	const auto bBuildDir = tmp.path( "bind_build" );
	const auto bBinPath = tmp.path( "bind_out/studio_bench" );
	const auto bMissingCpp = tmp.path( "bind_build/missing.cpp" );
	const auto sharedHdr = bSrcDir / "shared_binding.hpp";
	const auto hostSrc = bSrcDir / "host_main.cpp";
	const auto goodSrc = bSrcDir / "good_binding.cpp";
	const auto badCompileSrc = bSrcDir / "broken_compile.cpp";
	const auto badLinkSrc = bSrcDir / "broken_link.cpp";

	writeTextFile( sharedHdr, "#pragma once\ninline constexpr int kApi = 1;\n" );
	writeTextFile( hostSrc, "int main() { return 0; }\n" );
	writeTextFile( goodSrc, "#include \"shared_binding.hpp\"\nint goodFn() { return kApi; }\n" );
	writeTextFile( badCompileSrc, "broken syntax here\n" );
	writeTextFile( badLinkSrc, "extern void missingSymbol(); void f() { missingSymbol(); }\n" );

	uint32_t compileCalls = 0u;
	uint32_t ldLocalizeCalls = 0u;
	uint32_t linkCalls = 0u;
	bool forceTotalLinkFailure = false;
	bool sawHiddenOnBinding = false;
	bool sawHiddenOnHost = false;

	CommandRunnerFn mockRunner = [&]( const SubprocessSpec& spec ) -> BuildGuardResult<SubprocessResult> {
		auto findFlagVal = [&]( std::string_view flag ) -> std::string {
			for ( size_t i = 0u; i + 1u < spec.argv.size(); ++i ) {
				if ( spec.argv[i] == flag ) {
					return spec.argv[i + 1u];
				}
			}
			return {};
		};
		auto hasArg = [&]( std::string_view arg ) -> bool {
			return std::find( spec.argv.begin(), spec.argv.end(), arg ) != spec.argv.end();
		};

		SubprocessResult res{};
		res.exitCode = 0;

		if ( hasArg( "-r" ) ) {
			// Symbol-localization relocatable link (`xcrun ld -r -arch arm64 <raw.o> -o <final.o>`).
			++ldLocalizeCalls;
			const std::string outObjStr = findFlagVal( "-o" );
			require( !outObjStr.empty() && hasArg( "-arch" ) && hasArg( "arm64" ),
					 "ld -r must pass -arch arm64 and -o" );
			writeTextFile( std::filesystem::path( outObjStr ), "LOCALIZED_ARM64_OBJ" );
			return buildGuardOk<SubprocessResult>( std::move( res ) );
		}

		if ( hasArg( "-c" ) ) {
			++compileCalls;
			const std::string srcStr = findFlagVal( "-c" );
			const std::string outStr = findFlagVal( "-o" );
			const std::string mfStr = findFlagVal( "-MF" );
			if ( srcStr.find( "good_binding.cpp" ) != std::string::npos ) {
				sawHiddenOnBinding = hasArg( "-fvisibility=hidden" ) && hasArg( "-fvisibility-inlines-hidden" );
			}
			if ( srcStr.find( "host_main.cpp" ) != std::string::npos ) {
				sawHiddenOnHost = hasArg( "-fvisibility=hidden" );
			}
			if ( srcStr.find( "broken_compile.cpp" ) != std::string::npos ) {
				res.exitCode = 1;
				res.stderrText = "broken_compile.cpp:1:1: error: unknown type name 'broken'\n";
				return buildGuardOk<SubprocessResult>( std::move( res ) );
			}
			writeTextFile( std::filesystem::path( outStr ), "RAW_OBJ_" + srcStr );
			std::string depLine = outStr + ": " + srcStr;
			if ( srcStr.find( "good_binding.cpp" ) != std::string::npos ) {
				depLine += " " + sharedHdr.string() +
						   " /SDK/System/Library/Frameworks/Metal.framework/Headers/Metal.h /usr/include/zlib.h";
			}
			depLine += "\n";
			writeTextFile( std::filesystem::path( mfStr ), depLine );
			return buildGuardOk<SubprocessResult>( std::move( res ) );
		}

		// Final link invocation.
		++linkCalls;
		const std::string outBin = findFlagVal( "-o" );
		bool linksBroken = false;
		for ( const auto& a : spec.argv ) {
			if ( a.find( "broken_link.o" ) != std::string::npos ) {
				linksBroken = true;
			}
		}
		if ( forceTotalLinkFailure || linksBroken ) {
			res.exitCode = 1;
			res.stderrText = "Undefined symbols for architecture arm64:\n  \"missingSymbol()\"\nld: symbol(s) not found\n";
			return buildGuardOk<SubprocessResult>( std::move( res ) );
		}
		writeTextFile( std::filesystem::path( outBin ), "LINKED_MACHO_V" + std::to_string( linkCalls ) );
		return buildGuardOk<SubprocessResult>( std::move( res ) );
	};

	BindingBuilder builder( cfg, mockRunner );
	BindingBuildSpec bspec{};
	bspec.rootDir = tmp.dir;
	bspec.buildDir = bBuildDir;
	bspec.outputBinaryPath = bBinPath;
	bspec.missingDomainsSourcePath = bMissingCpp;
	bspec.includeDirs = { bSrcDir };
	bspec.baseFrameworks = { "Foundation" };
	bspec.configKey = "test_cfg_1";
	bspec.allowPartial = true; // Here the purpose is to diagnose the healthy subset.
	bspec.knownDomains = { "good_binding", "broken_compile", "broken_link", "unbuilt_domain" };
	bspec.units = {
		BindingUnitSpec{ "host_main", hostSrc, /*isHostUnit=*/true, {} },
		BindingUnitSpec{ "good_binding", goodSrc, /*isHostUnit=*/false, {} },
		BindingUnitSpec{ "broken_compile", badCompileSrc, /*isHostUnit=*/false, {} },
		BindingUnitSpec{ "broken_link", badLinkSrc, /*isHostUnit=*/false, {} },
	};

	auto bRep1 = builder.buildBindings( bspec );
	require( bool( bRep1 ), "BindingBuilder::buildBindings failed" );
	require( bRep1.value().linked && bRep1.value().binaryUpdated, "Healthy subset must link and install" );
	require( bRep1.value().compiledUnits == 3u && bRep1.value().failedCompileUnits == 1u &&
				 bRep1.value().failedLinkUnits == 1u,
			 "Expected 3 compiled, 1 compile-failed, 1 link-failed" );
	require( sawHiddenOnBinding && !sawHiddenOnHost,
			 "Non-host binding TU must use -fvisibility=hidden while host TU exports symbols" );
	require( ldLocalizeCalls == 2u,
			 "Expected ld -r localization for the 2 compiled non-host binding TUs, got " +
				 std::to_string( ldLocalizeCalls ) );
	require( std::find( bRep1.value().resolvedFrameworks.begin(), bRep1.value().resolvedFrameworks.end(),
						"Metal" ) != bRep1.value().resolvedFrameworks.end() &&
				 std::find( bRep1.value().resolvedLibraries.begin(), bRep1.value().resolvedLibraries.end(), "z" ) !=
					 bRep1.value().resolvedLibraries.end(),
			 "BindingBuilder must propagate Metal framework & -lz discovered from .d depfile" );
	const std::string missingSrc = readTextFile( bMissingCpp );
	require( missingSrc.find( "broken_compile" ) != std::string::npos &&
				 missingSrc.find( "broken_link" ) != std::string::npos &&
				 missingSrc.find( "unbuilt_domain" ) != std::string::npos,
			 "missing.cpp must enumerate compile-failed, link-failed, and unbuilt domains" );
	// The failure-isolation runner above cannot diagnose a malformed generated
	// translation unit. Compile that exact file with the host's real warning policy.
	const auto missingUnit = BindingBuilder( cfg ).compileUnit( bspec, { "missing", bMissingCpp, true, {} } );
	require( bool( missingUnit ), "Generated missing-domain table could not be submitted to the compiler" );
	if ( missingUnit.value().status != BindingUnitStatus::Compiled )
		throw std::runtime_error( "Generated missing-domain table does not compile: " + missingUnit.value().firstError );
	const std::string installedV1 = readTextFile( bBinPath );
	require( !installedV1.empty(), "Installed binary must be non-empty" );

	bspec.allowPartial = false;
	const auto strict = builder.buildBindings( bspec );
	require( bool( strict ) && !strict.value().linked && !strict.value().binaryUpdated &&
				 strict.value().failedCompileUnits == 1u && strict.value().failedLinkUnits == 1u &&
				 strict.value().preservedPreviousBinary && readTextFile(bBinPath) == installedV1,
			 "An incomplete request must leave the installed product unchanged" );
	require( !bspec.accepts(2,1,1,1) && !bspec.accepts(2,1,1,0) && bspec.accepts(2,2,1,1),
			 "Binding completeness must account for the host" );
	// Incremental rerun with healthy units only -> 0 compiles!
	bspec.units = {
		BindingUnitSpec{ "host_main", hostSrc, true, {} },
		BindingUnitSpec{ "good_binding", goodSrc, false, {} },
	};
	const uint32_t compilesBeforeWarm = compileCalls;
	auto bRep2 = builder.buildBindings( bspec );
	require( bool( bRep2 ) && bRep2.value().upToDateUnits == 2u && bRep2.value().compiledUnits == 0u &&
				 compileCalls == compilesBeforeWarm,
			 "Warm BindingBuilder run must skip compiling all up-to-date TUs" );

	// Edit header tracked in good_binding.d -> ONLY good_binding recompiles!
	writeTextFile( sharedHdr, "#pragma once\ninline constexpr int kApi = 2;\n" );
	auto bRep3 = builder.buildBindings( bspec );
	require( bool( bRep3 ) && bRep3.value().upToDateUnits == 1u && bRep3.value().compiledUnits == 1u &&
				 compileCalls == compilesBeforeWarm + 1u,
			 "Header edit must recompile only the dependent binding TU" );

	// A binding's name is stable when its source moves to a new package.
	// Keeping the old file intact must never select the old executable.
	const auto second = bSrcDir / "replacement.cpp";
	writeTextFile( second, "int goodFn() { return 17; }\n" );
	bspec.units.back().sourcePath = second;
	const auto redirected = builder.buildBindings( bspec );
	require( bool( redirected ) && redirected.value().linked && redirected.value().compiledUnits == 1u &&
				 redirected.value().upToDateUnits == 1u && compileCalls == compilesBeforeWarm + 2u,
			 "Rebinding a unit requires the newly requested source" );
	const auto retained = builder.buildBindings( bspec );
	require( bool( retained ) && retained.value().linked && retained.value().upToDateUnits == 2u &&
				 compileCalls == compilesBeforeWarm + 2u,
			 "The new binding must be reusable after its source has been verified" );

	// Total link failure preserves previously installed working binary untouched!
	const std::string workingBinBeforeFail = readTextFile( bBinPath );
	forceTotalLinkFailure = true;
	auto bRepFail = builder.buildBindings( bspec );
	require( bool( bRepFail ) && !bRepFail.value().linked && !bRepFail.value().binaryUpdated &&
				 bRepFail.value().preservedPreviousBinary,
			 "Failed link must preserve previous working binary" );
	require( readTextFile( bBinPath ) == workingBinBeforeFail,
			 "Previous working binary bytes were corrupted after failed link" );

	std::cout << "  [OK] Suite 8 passed.\n";
}

// ============================================================================
// Suite 9: AtomicPackager — Staged Write, fsync, Atomic Swap & Signed Receipt
// ============================================================================

void runSuite9AtomicPackager( const BuildProvenanceAndPackagerConfig& cfg ) {
	std::cout << "[Suite 9] AtomicPackager staged write, fsync, RENAME_SWAP & signed receipt verification...\n";
	TempDirGuard tmp( "packager" );

	// 1. Atomic single-file overwrite.
	const auto atomFile = tmp.path( "single/config.dat" );
	require( bool( AtomicPackager::atomicWriteText( atomFile, "VERSION_ONE" ) ), "atomicWriteText v1 failed" );
	require( readTextFile( atomFile ) == "VERSION_ONE", "atomicWriteText v1 content mismatch" );
	require( bool( AtomicPackager::atomicWriteText( atomFile, "VERSION_TWO_REPLACED" ) ),
			 "atomicWriteText v2 failed" );
	require( readTextFile( atomFile ) == "VERSION_TWO_REPLACED", "atomicWriteText v2 content mismatch" );

	// 2. Full staged package publish v1 -> independent verifyPackage passes.
	const auto srcDir = tmp.path( "staging_inputs" );
	const auto binSrc = srcDir / "orra_runtime";
	const auto dataSrc = srcDir / "world.orracook";
	const auto cfgSrc = srcDir / "manifest.json";
	writeTextFile( binSrc, "#!/bin/sh\necho v1\n" );
	writeTextFile( dataSrc, "ORCK_BINARY_PAYLOAD_V1_1234567890" );
	writeTextFile( cfgSrc, "{\"release\":\"v1\"}\n" );

	AtomicPackager packager( cfg );
	const auto installDir = tmp.path( "releases/current" );

	PackagePublishSpec pubV1{};
	pubV1.packageId = "orra_engine_pkg";
	pubV1.versionLabel = "1.0.0";
	pubV1.installDir = installDir;
	pubV1.artifacts = {
		PackageArtifactSpec{ "bin/orra_runtime", binSrc, /*executable=*/true },
		PackageArtifactSpec{ "data/world.orracook", dataSrc, /*executable=*/false },
		PackageArtifactSpec{ "meta/manifest.json", cfgSrc, /*executable=*/false },
	};
	pubV1.metadata = { { "platform", "macos-arm64" }, { "channel", "release" } };

	auto rcpt1 = packager.publishPackage( pubV1 );
	require( bool( rcpt1 ), "publishPackage v1 failed: " + ( rcpt1 ? "" : rcpt1.error().format() ) );
	require( rcpt1.value().artifactCount == 3u && !rcpt1.value().signatureSha256.isZero() &&
				 !rcpt1.value().receiptFileSha256.isZero(),
			 "v1 receipt summary invalid" );

	auto ver1 = packager.verifyPackage( installDir, rcpt1.value().receiptFileSha256 );
	require( bool( ver1 ) && ver1.value().valid && ver1.value().verifiedFiles == 3u,
			 "verifyPackage v1 failed: " + ( ver1 ? ver1.value().failureDetail : ver1.error().format() ) );

	// Verify executable bit on installed binary.
	struct stat binSt{};
	require( ::lstat( ( installDir / "bin/orra_runtime" ).c_str(), &binSt ) == 0 &&
				 ( binSt.st_mode & 0111u ) != 0u,
			 "Installed executable artifact missing +x mode bits" );

	// 3. Atomic swap publish v2 over existing installDir (macOS RENAME_SWAP).
	const auto binSrcV2 = srcDir / "orra_runtime_v2";
	const auto dataSrcV2 = srcDir / "world_v2.orracook";
	writeTextFile( binSrcV2, "#!/bin/sh\necho v2_atomic_swapped\n" );
	writeTextFile( dataSrcV2, "ORCK_BINARY_PAYLOAD_V2_UPDATED_CONTENT" );

	PackagePublishSpec pubV2{};
	pubV2.packageId = "orra_engine_pkg";
	pubV2.versionLabel = "2.0.0";
	pubV2.installDir = installDir;
	pubV2.artifacts = {
		PackageArtifactSpec{ "bin/orra_runtime", binSrcV2, true },
		PackageArtifactSpec{ "data/world_v2.orracook", dataSrcV2, false },
	};
	pubV2.metadata = { { "platform", "macos-arm64" }, { "channel", "release" } };

	auto rcpt2 = packager.publishPackage( pubV2 );
	require( bool( rcpt2 ), "publishPackage v2 (atomic swap) failed: " + ( rcpt2 ? "" : rcpt2.error().format() ) );
	require( !std::filesystem::exists( installDir / "data/world.orracook" ) &&
				 std::filesystem::is_regular_file( installDir / "data/world_v2.orracook" ),
			 "Atomic RENAME_SWAP must replace old directory contents completely" );

	auto ver2 = packager.verifyPackage( installDir, rcpt2.value().receiptFileSha256 );
	require( bool( ver2 ) && ver2.value().valid && ver2.value().verifiedFiles == 2u,
			 "verifyPackage v2 failed: " + ( ver2 ? ver2.value().failureDetail : ver2.error().format() ) );

	// Verify zero leftover staging directories in install parent.
	for ( const auto& entry : std::filesystem::directory_iterator( installDir.parent_path() ) ) {
		const std::string fname = entry.path().filename().string();
		require( fname.rfind( ".stage.", 0u ) != 0u, "Leftover staging directory found: " + fname );
	}

	// 4. Negative security controls: path traversal, symlink source, empty source.
	PackagePublishSpec badTrav = pubV2;
	badTrav.installDir = tmp.path( "releases/bad_trav" );
	badTrav.artifacts[0].relPath = "../escape.bin";
	auto travRes = packager.publishPackage( badTrav );
	require( !travRes && travRes.error().status == BuildGuardStatus::PathTraversalRejected,
			 "Path traversal in artifact relPath must be rejected" );

	const auto symSrc = srcDir / "sym_artifact";
	std::error_code ec;
	std::filesystem::create_symlink( dataSrcV2, symSrc, ec );
	require( !ec, "Failed to create symlink artifact fixture" );
	PackagePublishSpec badSym = pubV2;
	badSym.installDir = tmp.path( "releases/bad_sym" );
	badSym.artifacts = { PackageArtifactSpec{ "data/sym.bin", symSrc, false } };
	auto symRes = packager.publishPackage( badSym );
	require( !symRes && symRes.error().status == BuildGuardStatus::SymlinkRejected,
			 "Symlinked artifact source must be rejected" );

	const auto emptySrc = srcDir / "empty.bin";
	writeTextFile( emptySrc, "" );
	PackagePublishSpec badEmpty = pubV2;
	badEmpty.installDir = tmp.path( "releases/bad_empty" );
	badEmpty.artifacts = { PackageArtifactSpec{ "data/empty.bin", emptySrc, false } };
	auto emptyRes = packager.publishPackage( badEmpty );
	require( !emptyRes && emptyRes.error().status == BuildGuardStatus::EmptyFileRejected,
			 "Empty artifact source must be rejected" );

	// 5. Tamper detection on installed package: (a) 1-byte payload flip, (b) stray file, (c) receipt tamper.
	const auto payloadPath = installDir / "data/world_v2.orracook";
	const std::string origPayload = readTextFile( payloadPath );
	std::string flipped = origPayload;
	flipped[0] = ( flipped[0] == 'X' ) ? 'Y' : 'X';
	writeTextFile( payloadPath, flipped );
	auto verTamperPayload = packager.verifyPackage( installDir, rcpt2.value().receiptFileSha256 );
	require( bool( verTamperPayload ) && !verTamperPayload.value().valid,
			 "1-byte payload tamper must fail verifyPackage" );
	writeTextFile( payloadPath, origPayload );

	const auto strayPath = installDir / "stray_untracked.txt";
	writeTextFile( strayPath, "intruder" );
	auto verStray = packager.verifyPackage( installDir, rcpt2.value().receiptFileSha256 );
	require( bool( verStray ) && !verStray.value().valid, "Unrecorded stray file must fail verifyPackage" );
	std::filesystem::remove( strayPath, ec );

	const auto receiptPath = installDir / cfg.packagerReleaseReceiptFilename;
	std::string badReceipt = readTextFile( receiptPath );
	const size_t pos = badReceipt.find( "2.0.0" );
	require( pos != std::string::npos, "Release.json missing version_label" );
	badReceipt.replace( pos, 5u, "9.9.9" );
	writeTextFile( receiptPath, badReceipt );
	auto verTamperReceipt = packager.verifyPackage( installDir );
	require( bool( verTamperReceipt ) && !verTamperReceipt.value().valid,
			 "Tampered Release.json must fail signature verification" );

	std::cout << "  [OK] Suite 9 passed.\n";
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			const auto repoRoot = findRepoRoot();
			const auto [cookerCfg, buildCfg] = runSuite0Configs( repoRoot );
			runSuite1GeometryFrontends();
			runSuite2TexturesAndMips( cookerCfg );
			runSuite3Meshlets();
			runSuite4StaticResourceCompiler( cookerCfg );
			runSuite5OrckAndIncrementalCook( cookerCfg );
			runSuite6All18Canaries( cookerCfg );
			runSuite7MachineLock();
			runSuite8ProvenanceAndBindingBuilder( buildCfg );
			runSuite9AtomicPackager( buildCfg );
			std::cout << "[PASS] NativeCookerAndBuildPackagerTest: ALL 10 SUITES PASSED!\n";
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "[FATAL] Unhandled exception: %s\n", ex.what() );
			return 1;
		}
	}
}
