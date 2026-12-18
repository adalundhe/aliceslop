#pragma once

#include "Engine/Cooker/AssetCooker.hpp"
#include "Engine/Cooker/AssetValidator.hpp"
#include "Engine/Core/Config.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::bridge {

// ============================================================================
// OrraMetal Native C++20 DCC Bridge, Headless Scene Importers, Unified
// Live-Sync IPC & Engine-Owned Host Adapter ABI (Header Definitions)
// ============================================================================

inline constexpr uint32_t kDccBridgeAbiVersion = 1u;
inline constexpr uint32_t kDccBridgeInterchangeSchemaVersion = 1u;
inline constexpr uint32_t kDccBridgeDefaultMeshletMaxVertices = 64u;
inline constexpr uint32_t kDccBridgeDefaultMeshletMaxTriangles = 124u;

// Strict mirrored Engine configuration for OrraMetal/Engine/Bridge/DccBridgeEngine.
// Mirrors OrraMetal/Engine/Config/Bridge/dcc_bridge_engine_config.json.
struct DccBridgeEngineConfig {
	uint32_t abiVersion = kDccBridgeAbiVersion;
	std::string socketPath = "/tmp/orra_dcc_bridge.sock";
	std::string liveSyncStagingDir = "Saved/LiveSync";
	std::string dylibDefaultPath = "Saved/OrraMetal/liborra_bridge.dylib";
	uint32_t maxMeshletVertices = kDccBridgeDefaultMeshletMaxVertices;
	uint32_t maxMeshletTriangles = kDccBridgeDefaultMeshletMaxTriangles;
	uint32_t maxBoneInfluences = 8u;
	bool strictRecursiveOslBan = true;
	uint32_t headlessMaxBlendBlocks = 262144u;
	uint32_t headlessMaxMayaNodes = 262144u;
	uint32_t headlessMaxSdnaStructs = 16384u;
	uint32_t headlessMaxMeshVertices = 4194304u;
	uint32_t headlessMaxMeshTriangles = 8388608u;
	uint32_t maxPayloadMib = 256u;
	uint32_t liveSyncPollTimeoutMs = 50u;
	uint32_t liveSyncMaxPendingPackets = 64u;
	bool autoInstallBlenderShim = false;
	bool autoInstallMayaShim = false;
	bool autoInstallMayaCppPlugin = false;
	bool verifyOrckAfterCook = true;
	bool runOmissionCanariesOnCook = false;

	[[nodiscard]] size_t maxPayloadBytes() const noexcept {
		return size_t( maxPayloadMib ) * 1024ull * 1024ull;
	}

	[[nodiscard]] static engine::core::ConfigResult<DccBridgeEngineConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		DccBridgeEngineConfig cfg{};
		cfg.abiVersion = r.requireUint( "abi_version", kDccBridgeAbiVersion, kDccBridgeAbiVersion );
		cfg.socketPath = r.requireString( "socket_path" );
		cfg.liveSyncStagingDir = r.requireString( "live_sync_staging_dir" );
		cfg.dylibDefaultPath = r.requireString( "dylib_default_path" );
		cfg.maxMeshletVertices =
			r.requireUint( "max_meshlet_vertices", 3u, engine::cooker::kMeshletFormatMaxVertices );
		cfg.maxMeshletTriangles = r.requireUint( "max_meshlet_triangles", 1u, 512u );
		cfg.maxBoneInfluences = r.requireUint( "max_bone_influences", 1u, 65535u );
		cfg.strictRecursiveOslBan = r.requireBool( "strict_recursive_osl_ban" );
		cfg.headlessMaxBlendBlocks = r.requireUintAtLeast( "headless_max_blend_blocks", 16u );
		cfg.headlessMaxMayaNodes = r.requireUintAtLeast( "headless_max_maya_nodes", 16u );
		cfg.headlessMaxSdnaStructs = r.requireUintAtLeast( "headless_max_sdna_structs", 16u );
		cfg.headlessMaxMeshVertices = r.requireUintAtLeast( "headless_max_mesh_vertices", 3u );
		cfg.headlessMaxMeshTriangles = r.requireUintAtLeast( "headless_max_mesh_triangles", 1u );
		cfg.maxPayloadMib = r.requireUint( "max_payload_mib", 1u, 4096u );
		cfg.liveSyncPollTimeoutMs = r.requireUint( "live_sync_poll_timeout_ms", 0u, 60000u );
		cfg.liveSyncMaxPendingPackets = r.requireUint( "live_sync_max_pending_packets", 1u, 4096u );
		cfg.autoInstallBlenderShim = r.requireBool( "auto_install_blender_shim" );
		cfg.autoInstallMayaShim = r.requireBool( "auto_install_maya_shim" );
		cfg.autoInstallMayaCppPlugin = r.requireBool( "auto_install_maya_cpp_plugin" );
		cfg.verifyOrckAfterCook = r.requireBool( "verify_orck_after_cook" );
		cfg.runOmissionCanariesOnCook = r.requireBool( "run_omission_canaries_on_cook" );

		if ( r.ok() && !cfg.strictRecursiveOslBan ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "strict_recursive_osl_ban",
					"strict recursive OSL shader ban is mandatory and cannot be disabled" );
		}
		if ( r.ok() && cfg.socketPath.size() >= 100u ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "socket_path",
					"Unix domain socket path must be shorter than 100 bytes for macOS sun_path safety" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<DccBridgeEngineConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<DccBridgeEngineConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const DccBridgeEngineConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<DccBridgeEngineConfig>( "Bridge/DccBridgeEngine" );
	}
};

enum class BridgeHostTarget : uint32_t {
	BlenderPython = 0u,
	MayaPython = 1u,
	MayaCppPlugin = 2u,
};

[[nodiscard]] inline constexpr std::string_view bridgeHostTargetName( BridgeHostTarget target ) noexcept {
	switch ( target ) {
		case BridgeHostTarget::BlenderPython:
			return "blender_python";
		case BridgeHostTarget::MayaPython:
			return "maya_python";
		case BridgeHostTarget::MayaCppPlugin:
			return "maya_cpp_plugin";
	}
	return "unknown";
}

[[nodiscard]] inline constexpr std::string_view bridgeHostTargetFilename( BridgeHostTarget target ) noexcept {
	switch ( target ) {
		case BridgeHostTarget::BlenderPython:
			return "orra_blender_shim.py";
		case BridgeHostTarget::MayaPython:
			return "orra_maya_shim.py";
		case BridgeHostTarget::MayaCppPlugin:
			return "OrraMayaPlugin.cpp";
	}
	return "";
}

enum class BridgeSourceFormat : uint8_t {
	Unknown = 0u,
	OrraAssetJson = 1u,
	BlenderBlend = 2u,
	MayaAscii = 3u,
	MayaBinary = 4u,
	UsdShadeUsda = 5u,
	MaterialX = 6u,
	WavefrontObj = 7u,
};

[[nodiscard]] inline constexpr std::string_view bridgeSourceFormatName( BridgeSourceFormat fmt ) noexcept {
	switch ( fmt ) {
		case BridgeSourceFormat::Unknown:
			return "unknown";
		case BridgeSourceFormat::OrraAssetJson:
			return "orra_asset_json";
		case BridgeSourceFormat::BlenderBlend:
			return "blender_blend";
		case BridgeSourceFormat::MayaAscii:
			return "maya_ascii";
		case BridgeSourceFormat::MayaBinary:
			return "maya_binary";
		case BridgeSourceFormat::UsdShadeUsda:
			return "usd_shade_usda";
		case BridgeSourceFormat::MaterialX:
			return "materialx";
		case BridgeSourceFormat::WavefrontObj:
			return "wavefront_obj";
	}
	return "unknown";
}

enum class BridgeErrorCode : uint16_t {
	None = 0u,
	FileNotFound = 1u,
	IoError = 2u,
	PayloadTooLarge = 3u,
	ParseError = 4u,
	UnsupportedFormat = 5u,
	CompressedStreamError = 6u,
	ForbiddenOslDetected = 7u,
	ValidationFailed = 8u,
	CookFailed = 9u,
	SocketError = 10u,
	InvalidArgument = 11u,
	AbiMismatch = 12u,
};

[[nodiscard]] inline constexpr std::string_view bridgeErrorCodeName( BridgeErrorCode code ) noexcept {
	switch ( code ) {
		case BridgeErrorCode::None:
			return "None";
		case BridgeErrorCode::FileNotFound:
			return "FileNotFound";
		case BridgeErrorCode::IoError:
			return "IoError";
		case BridgeErrorCode::PayloadTooLarge:
			return "PayloadTooLarge";
		case BridgeErrorCode::ParseError:
			return "ParseError";
		case BridgeErrorCode::UnsupportedFormat:
			return "UnsupportedFormat";
		case BridgeErrorCode::CompressedStreamError:
			return "CompressedStreamError";
		case BridgeErrorCode::ForbiddenOslDetected:
			return "ForbiddenOslDetected";
		case BridgeErrorCode::ValidationFailed:
			return "ValidationFailed";
		case BridgeErrorCode::CookFailed:
			return "CookFailed";
		case BridgeErrorCode::SocketError:
			return "SocketError";
		case BridgeErrorCode::InvalidArgument:
			return "InvalidArgument";
		case BridgeErrorCode::AbiMismatch:
			return "AbiMismatch";
	}
	return "Unknown";
}

// ============================================================================
// Canonical DCC-Agnostic Scene Graph Types (Z-Up, +X Forward, Right-Handed cm)
// ============================================================================

struct BridgeVec2 {
	float x = 0.f;
	float y = 0.f;
};

struct BridgeVec3 {
	float x = 0.f;
	float y = 0.f;
	float z = 0.f;
};

struct BridgeVec4 {
	float x = 0.f;
	float y = 0.f;
	float z = 0.f;
	float w = 1.f;
};

struct BridgeQuat {
	float x = 0.f;
	float y = 0.f;
	float z = 0.f;
	float w = 1.f;
};

struct BridgeCoordinateSystem {
	std::string upAxis = "Z";
	std::string forwardAxis = "+X";
	std::string handedness = "right";
	std::string unit = "cm";
};

struct BridgeVertexSkinWeights {
	std::vector<uint16_t> bones{};
	std::vector<float> weights{};
};

struct BridgeBlendShapeDelta {
	uint32_t vertexIndex = 0u;
	BridgeVec3 delta{};
};

struct BridgeBlendShape {
	std::string name{};
	std::vector<BridgeBlendShapeDelta> sparseDeltas{};
};

struct BridgeMesh {
	std::string name{};
	std::string uuidStr{};
	uint32_t materialSlot = 0u;
	bool skinned = false;
	bool closed = true;
	std::vector<BridgeVec3> positions{};
	std::vector<BridgeVec3> normals{};
	std::vector<BridgeVec4> tangents{};
	std::vector<BridgeVec2> uvs{};
	std::vector<uint32_t> indices{};
	std::vector<BridgeVertexSkinWeights> skinWeights{};
	std::vector<BridgeBlendShape> blendshapes{};
};

struct BridgeMaterialNode {
	std::string name{};
	std::string type{};
	std::string groupPath{};
	std::string shaderAssetPath{};
	std::vector<std::pair<std::string, std::string>> stringParams{};
	std::vector<BridgeMaterialNode> children{};
};

struct BridgeMaterialLink {
	std::string fromNode{};
	std::string fromSocket{};
	std::string toNode{};
	std::string toSocket{};
};

struct BridgeShaderGraph {
	std::string name{};
	std::string uuidStr{};
	std::array<float, 4> baseColor{ 0.8f, 0.8f, 0.8f, 1.f };
	float roughness = 0.5f;
	float metallic = 0.f;
	uint32_t flags = 0u;
	std::string albedoTexture{};
	std::string normalTexture{};
	std::vector<BridgeMaterialNode> nodes{};
	std::vector<BridgeMaterialLink> links{};
};

struct BridgeJointLimits {
	float swingYRad = 1.2f;
	float swingZRad = 1.2f;
	float twistMinRad = -0.8f;
	float twistMaxRad = 0.8f;
	float hingeMinRad = 0.f;
	float hingeMaxRad = 2.45f;
};

struct BridgeJoint {
	std::string name{};
	int32_t parent = -1;
	BridgeVec3 bindPos{};
	BridgeQuat bindRot{};
	BridgeVec3 bindScale{ 1.f, 1.f, 1.f };
	std::string jointKind = "ball_and_socket";
	BridgeJointLimits limits{};
};

struct BridgeSkeleton {
	std::string name{};
	std::vector<BridgeJoint> joints{};
};

struct BridgeRbfPose {
	std::string name{};
	std::vector<BridgeQuat> driverRots{};
	std::vector<std::pair<std::string, float>> targets{};
};

struct BridgeRbfSolver {
	std::string name{};
	std::string kernel = "wendland_c2";
	float radius = 1.25f;
	std::vector<std::string> driverBones{};
	std::vector<BridgeRbfPose> poses{};
};

struct BridgeGroomStrand {
	std::vector<BridgeVec3> points{};
	std::vector<float> widths{};
};

struct BridgeGroomStrandSet {
	uint32_t expectedStrandCount = 0u;
	std::vector<BridgeGroomStrand> strands{};
};

struct BridgeSocket {
	std::string name{};
	std::string parentBone{};
	BridgeVec3 localPos{};
	BridgeQuat localRot{};
};

struct BridgeCollider {
	std::string name{};
	std::string bone{};
	std::string shape = "capsule";
	BridgeVec3 pointA{};
	BridgeVec3 pointB{ 0.f, 0.f, 10.f };
	float radius = 5.f;
	BridgeVec3 center{};
	BridgeVec3 halfExtents{ 5.f, 5.f, 5.f };
};

struct BridgeCamera {
	std::string name{};
	BridgeVec3 position{};
	BridgeQuat rotation{};
	float focalLengthMm = 35.f;
	float sensorWidthMm = 36.f;
	float nearClipCm = 1.f;
	float farClipCm = 100000.f;
	bool orthographic = false;
};

struct BridgeLight {
	std::string name{};
	std::string kind = "point";
	BridgeVec3 position{};
	BridgeQuat rotation{};
	std::array<float, 3> color{ 1.f, 1.f, 1.f };
	float intensity = 1.f;
	float spotConeRad = 0.785398f;
	float radiusCm = 10.f;
};

struct BridgeSceneObject {
	std::string name{};
	std::string kind{};
	BridgeVec3 location{};
	BridgeQuat rotation{};
	BridgeVec3 scale{ 1.f, 1.f, 1.f };
	std::string dataName{};
};

struct BridgeScenePackage {
	uint32_t schemaVersion = kDccBridgeInterchangeSchemaVersion;
	std::string assetName = "unnamed";
	std::string assetUuidStr{};
	std::string sourceDcc = "native";
	std::string sourceFile{};
	BridgeSourceFormat sourceFormat = BridgeSourceFormat::Unknown;
	uint32_t maxBoneInfluences = 8u;
	BridgeCoordinateSystem coordinateSystem{};
	std::vector<BridgeShaderGraph> materials{};
	std::vector<BridgeMesh> meshes{};
	bool hasSkeleton = false;
	BridgeSkeleton skeleton{};
	std::vector<BridgeRbfSolver> rbfCorrectives{};
	BridgeGroomStrandSet groom{};
	std::vector<BridgeSocket> sockets{};
	std::vector<BridgeCollider> colliders{};
	std::vector<BridgeCamera> cameras{};
	std::vector<BridgeLight> lights{};
	std::vector<BridgeSceneObject> objects{};
	std::vector<std::pair<std::string, std::string>> channelHashes{};
	std::string contentSha256{};
};

// ============================================================================
// Strict Recursive OSL Audit, Import, Cook & Live-Sync Report Types
// ============================================================================

inline void appendBridgeJsonEscaped( std::ostringstream& oss, std::string_view text ) {
	static constexpr char kHex[] = "0123456789abcdef";
	for ( unsigned char ch : text ) {
		switch ( ch ) {
			case '\"':
				oss << "\\\"";
				break;
			case '\\':
				oss << "\\\\";
				break;
			case '\b':
				oss << "\\b";
				break;
			case '\f':
				oss << "\\f";
				break;
			case '\n':
				oss << "\\n";
				break;
			case '\r':
				oss << "\\r";
				break;
			case '\t':
				oss << "\\t";
				break;
			default:
				if ( ch < 0x20u ) {
					oss << "\\u00" << kHex[( ch >> 4u ) & 0xFu] << kHex[ch & 0xFu];
				} else {
					oss << static_cast<char>( ch );
				}
				break;
		}
	}
}

struct BridgeOslFinding {
	std::string materialName{};
	std::string nodeName{};
	std::string nodeType{};
	std::string groupPath{};
	std::string matchedToken{};
	std::string detail{};
};

struct BridgeOslValidationResult {
	bool passed = true;
	uint32_t nodesScanned = 0u;
	std::vector<BridgeOslFinding> findings{};

	void addFinding( BridgeOslFinding finding ) {
		passed = false;
		findings.push_back( std::move( finding ) );
	}

	[[nodiscard]] std::string toJson() const {
		std::ostringstream oss;
		oss << "{";
		oss << "\"abi_version\":" << kDccBridgeAbiVersion << ",";
		oss << "\"passed\":" << ( passed ? "true" : "false" ) << ",";
		oss << "\"nodes_scanned\":" << nodesScanned << ",";
		oss << "\"finding_count\":" << findings.size() << ",";
		oss << "\"findings\":[";
		for ( size_t i = 0u; i < findings.size(); ++i ) {
			const auto& f = findings[i];
			if ( i > 0u ) {
				oss << ",";
			}
			oss << "{\"material\":\"";
			appendBridgeJsonEscaped( oss, f.materialName );
			oss << "\",\"node_name\":\"";
			appendBridgeJsonEscaped( oss, f.nodeName );
			oss << "\",\"node_type\":\"";
			appendBridgeJsonEscaped( oss, f.nodeType );
			oss << "\",\"group_path\":\"";
			appendBridgeJsonEscaped( oss, f.groupPath );
			oss << "\",\"matched_token\":\"";
			appendBridgeJsonEscaped( oss, f.matchedToken );
			oss << "\",\"detail\":\"";
			appendBridgeJsonEscaped( oss, f.detail );
			oss << "\"}";
		}
		oss << "]}";
		return oss.str();
	}
};

struct BridgeImportResult {
	bool ok = false;
	BridgeErrorCode errorCode = BridgeErrorCode::None;
	std::string errorMessage{};
	BridgeSourceFormat detectedFormat = BridgeSourceFormat::Unknown;
	uint32_t parsedBlockCount = 0u;
	uint32_t parsedSdnaStructCount = 0u;
	std::string blendVersionString{};
	BridgeOslValidationResult oslAudit{};
	BridgeScenePackage package{};
};

struct BridgeCookReport {
	bool ok = false;
	BridgeErrorCode errorCode = BridgeErrorCode::None;
	std::string errorMessage{};
	uint64_t orckByteSize = 0u;
	uint32_t meshCount = 0u;
	uint32_t materialCount = 0u;
	uint32_t vertexCount = 0u;
	uint32_t meshletCount = 0u;
	uint32_t maxObservedMeshletVertices = 0u;
	uint32_t maxObservedMeshletTriangles = 0u;
	uint32_t crc32 = 0u;
	std::string contentSha256{};
	uint32_t canaryTotalCount = 0u;
	uint32_t canaryCaughtCount = 0u;
	std::string canonicalInterchangeJson{};
	std::vector<uint8_t> orckBytes{};
	engine::cooker::ValidationReport validationReport{};
	BridgeOslValidationResult oslAudit{};

	[[nodiscard]] std::string toJson() const {
		std::ostringstream oss;
		oss << "{";
		oss << "\"abi_version\":" << kDccBridgeAbiVersion << ",";
		oss << "\"ok\":" << ( ok ? "true" : "false" ) << ",";
		oss << "\"error_code\":\"" << bridgeErrorCodeName( errorCode ) << "\",";
		oss << "\"error_message\":\"";
		appendBridgeJsonEscaped( oss, errorMessage );
		oss << "\",";
		oss << "\"orck_byte_size\":" << orckByteSize << ",";
		oss << "\"mesh_count\":" << meshCount << ",";
		oss << "\"material_count\":" << materialCount << ",";
		oss << "\"vertex_count\":" << vertexCount << ",";
		oss << "\"meshlet_count\":" << meshletCount << ",";
		oss << "\"max_meshlet_vertices\":" << maxObservedMeshletVertices << ",";
		oss << "\"max_meshlet_triangles\":" << maxObservedMeshletTriangles << ",";
		oss << "\"crc32\":" << crc32 << ",";
		oss << "\"content_sha256\":\"";
		appendBridgeJsonEscaped( oss, contentSha256 );
		oss << "\",";
		oss << "\"canary_total_count\":" << canaryTotalCount << ",";
		oss << "\"canary_caught_count\":" << canaryCaughtCount << ",";
		oss << "\"validation_error_count\":" << validationReport.errorCount << ",";
		oss << "\"osl_passed\":" << ( oslAudit.passed ? "true" : "false" );
		oss << "}";
		return oss.str();
	}
};

struct BridgeLiveSyncPacket {
	uint32_t schemaVersion = 1u;
	uint32_t abiVersion = kDccBridgeAbiVersion;
	uint64_t sequence = 0u;
	std::string timestampUtc{};
	std::string sourceDcc{};
	std::string assetName{};
	std::string assetUuid{};
	std::string contentSha256{};
	std::vector<std::pair<std::string, std::string>> channelHashes{};
	std::vector<std::string> changedChannels{};
	std::string interchangePath{};
	std::string cookedBundlePath{};
	std::string rawPayloadJson{};
	bool skippedUnchanged = false;

	[[nodiscard]] std::string toJson() const {
		std::ostringstream oss;
		oss << "{";
		oss << "\"schema_version\":" << schemaVersion << ",";
		oss << "\"abi_version\":" << abiVersion << ",";
		oss << "\"sequence\":" << sequence << ",";
		oss << "\"timestamp_utc\":\"";
		appendBridgeJsonEscaped( oss, timestampUtc );
		oss << "\",\"source_dcc\":\"";
		appendBridgeJsonEscaped( oss, sourceDcc );
		oss << "\",\"asset_name\":\"";
		appendBridgeJsonEscaped( oss, assetName );
		oss << "\",\"asset_uuid\":\"";
		appendBridgeJsonEscaped( oss, assetUuid );
		oss << "\",\"content_sha256\":\"";
		appendBridgeJsonEscaped( oss, contentSha256 );
		oss << "\",\"channel_hashes\":{";
		for ( size_t i = 0u; i < channelHashes.size(); ++i ) {
			if ( i > 0u ) {
				oss << ",";
			}
			oss << "\"";
			appendBridgeJsonEscaped( oss, channelHashes[i].first );
			oss << "\":\"";
			appendBridgeJsonEscaped( oss, channelHashes[i].second );
			oss << "\"";
		}
		oss << "},\"changed_channels\":[";
		for ( size_t i = 0u; i < changedChannels.size(); ++i ) {
			if ( i > 0u ) {
				oss << ",";
			}
			oss << "\"";
			appendBridgeJsonEscaped( oss, changedChannels[i] );
			oss << "\"";
		}
		oss << "],\"interchange_path\":\"";
		appendBridgeJsonEscaped( oss, interchangePath );
		oss << "\",\"cooked_bundle_path\":\"";
		appendBridgeJsonEscaped( oss, cookedBundlePath );
		oss << "\",\"skipped_unchanged\":" << ( skippedUnchanged ? "true" : "false" );
		oss << "}";
		return oss.str();
	}
};

struct BridgeShimArtifact {
	BridgeHostTarget target = BridgeHostTarget::BlenderPython;
	uint32_t abiVersion = kDccBridgeAbiVersion;
	std::string defaultFilename{};
	std::string sourceCode{};
	std::string contentSha256{};
};

struct BridgeShimInstallResult {
	bool ok = false;
	BridgeErrorCode errorCode = BridgeErrorCode::None;
	std::string errorMessage{};
	BridgeHostTarget target = BridgeHostTarget::BlenderPython;
	std::string installedPath{};
	std::string contentSha256{};
};

} // namespace engine::bridge
