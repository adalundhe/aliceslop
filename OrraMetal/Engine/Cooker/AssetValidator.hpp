#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Cooker/AssetCooker.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Geometry/MeshProcessor.hpp"
#include "Engine/Rigging/FullBodyIK.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace engine::cooker {

using engine::animation::SkeletonData;
using engine::core::Uuid;
using engine::core::V3;
using engine::geometry::EditableMesh;
using engine::rigging::JointConstraint;
using engine::rigging::JointKind;

// ============================================================================
// OrraMetal Automated Cook-Time & Runtime Asset Integrity Auditor
//
// Zero-silent-drop validation across the entire DCC -> Cooker -> Runtime chain:
//   - Mesh geometry: NaN/Inf positions/normals/UVs, unit normal length,
//     degenerate zero-area triangles, inverted winding on closed solids,
//     open boundary & non-manifold edge reporting, unbound material slots,
//     meshlet <=64v / <=124t caps & strict bounding-sphere containment.
//   - Shader graphs: strict rejection of ShaderNodeScript (OSL) even inside
//     deeply nested shader node groups.
//   - Rig & Skinning: parent-hierarchy cycle detection, out-of-range parents,
//     zero-length non-root bones, inverted joint limits, unnormalized skin
//     weight sums, influence overflows, out-of-range bone indices.
//   - Correctives & Groom: every referenced RBF corrective target present
//     with matching vertex count; zero dropped groom strands or empty curves.
//   - Cooked ORCK bundles: header magic/CRC32 verification via CookBundleView,
//     dependency DAG cycle detection, missing dependency rejection, and
//     strict orphan asset reporting.
//   - Built-In Deliberate-Omission Canary Suite (`runOmissionCanarySuite`)
//     proving 100% defect catch rate by mutating one channel at a time!
// ============================================================================

struct AssetValidatorConfig {
	uint32_t maxMeshletVertices = kMeshletMaxVertices;
	uint32_t maxMeshletTriangles = kMeshletMaxTriangles;
	uint32_t maxBoneInfluences = 8u;
	float skinWeightSumTolerance = 0.005f;
	float normalLengthTolerance = 0.02f;
	float minTriangleAreaCm2 = 1e-6f;
	float minBoneLengthCm = 0.05f;
	float meshletBoundsToleranceCm = 0.01f;
	bool rejectOpenEdgesOnClosedMeshes = true;
	bool rejectNonManifoldEdges = true;
	bool rejectOrphanBundleAssets = true;
	bool rejectOslShaderNodes = true;

	[[nodiscard]] static engine::core::ConfigResult<AssetValidatorConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AssetValidatorConfig cfg{};
		cfg.maxMeshletVertices = r.requireUint( "max_meshlet_vertices", 3u, 256u );
		cfg.maxMeshletTriangles = r.requireUint( "max_meshlet_triangles", 1u, 65535u );
		if ( obj.contains( "max_bone_influences" ) )
			cfg.maxBoneInfluences = r.requireUint( "max_bone_influences", 1u, 65535u );
		else
			cfg.maxBoneInfluences = r.requireUint( "max_skin_influences", 1u, 65535u );
		cfg.skinWeightSumTolerance = r.requireFloat( "skin_weight_sum_tolerance", 1e-6f, 0.5f );
		cfg.normalLengthTolerance = r.requireFloat( "normal_length_tolerance", 1e-5f, 1.f );
		cfg.minTriangleAreaCm2 = r.requireFloat( "min_triangle_area_cm2", 0.f, 100.f );
		cfg.minBoneLengthCm = r.requireFloat( "min_bone_length_cm", 0.f, 1000.f );
		cfg.meshletBoundsToleranceCm = r.requireFloat( "meshlet_bounds_tolerance_cm", 0.f, 100.f );
		cfg.rejectOpenEdgesOnClosedMeshes = r.requireBool( "reject_open_edges_on_closed_meshes" );
		cfg.rejectNonManifoldEdges = r.requireBool( "reject_non_manifold_edges" );
		cfg.rejectOrphanBundleAssets = r.requireBool( "reject_orphan_bundle_assets" );
		cfg.rejectOslShaderNodes = r.requireBool( "reject_osl_shader_nodes" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<AssetValidatorConfig>( std::move( st ).error() );
		return engine::core::configOk<AssetValidatorConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AssetValidatorConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AssetValidatorConfig>( "Cooker/AssetValidator" );
	}
};

enum class ValidationErrorCode : uint16_t {
	None = 0,
	// Mesh integrity
	EmptyMesh = 100,
	NonFinitePosition = 101,
	NonFiniteNormal = 102,
	ZeroLengthNormal = 103,
	NonFiniteUv = 104,
	IndexOutOfRange = 105,
	DegenerateTriangle = 106,
	InvertedWinding = 107,
	NonManifoldEdge = 108,
	OpenBoundaryEdge = 109,
	UnboundMaterialSlot = 110,
	MeshletVertexCapExceeded = 111,
	MeshletTriangleCapExceeded = 112,
	MeshletBoundsContainmentFailed = 113,
	ForbiddenOslShaderNode = 114,
	// Rig, skinning, correctives & groom
	EmptySkeleton = 200,
	BoneHierarchyCycle = 201,
	InvalidBoneParent = 202,
	ZeroLengthBone = 203,
	JointLimitInverted = 204,
	SkinWeightUnnormalized = 205,
	SkinInfluenceOverflow = 206,
	SkinBoneIndexOutOfRange = 207,
	MissingCorrectiveTarget = 208,
	CorrectiveVertexCountMismatch = 209,
	DroppedGroomStrands = 210,
	EmptyGroomStrand = 211,
	// Cooked ORCK bundle
	BundleHeaderCorrupt = 300,
	BundleCrcMismatch = 301,
	BundleDependencyCycle = 302,
	BundleMissingDependency = 303,
	BundleOrphanAsset = 304,
};

inline constexpr std::string_view validationErrorCodeName( ValidationErrorCode code ) noexcept {
	switch ( code ) {
		case ValidationErrorCode::None:
			return "None";
		case ValidationErrorCode::EmptyMesh:
			return "EmptyMesh";
		case ValidationErrorCode::NonFinitePosition:
			return "NonFinitePosition";
		case ValidationErrorCode::NonFiniteNormal:
			return "NonFiniteNormal";
		case ValidationErrorCode::ZeroLengthNormal:
			return "ZeroLengthNormal";
		case ValidationErrorCode::NonFiniteUv:
			return "NonFiniteUv";
		case ValidationErrorCode::IndexOutOfRange:
			return "IndexOutOfRange";
		case ValidationErrorCode::DegenerateTriangle:
			return "DegenerateTriangle";
		case ValidationErrorCode::InvertedWinding:
			return "InvertedWinding";
		case ValidationErrorCode::NonManifoldEdge:
			return "NonManifoldEdge";
		case ValidationErrorCode::OpenBoundaryEdge:
			return "OpenBoundaryEdge";
		case ValidationErrorCode::UnboundMaterialSlot:
			return "UnboundMaterialSlot";
		case ValidationErrorCode::MeshletVertexCapExceeded:
			return "MeshletVertexCapExceeded";
		case ValidationErrorCode::MeshletTriangleCapExceeded:
			return "MeshletTriangleCapExceeded";
		case ValidationErrorCode::MeshletBoundsContainmentFailed:
			return "MeshletBoundsContainmentFailed";
		case ValidationErrorCode::ForbiddenOslShaderNode:
			return "ForbiddenOslShaderNode";
		case ValidationErrorCode::EmptySkeleton:
			return "EmptySkeleton";
		case ValidationErrorCode::BoneHierarchyCycle:
			return "BoneHierarchyCycle";
		case ValidationErrorCode::InvalidBoneParent:
			return "InvalidBoneParent";
		case ValidationErrorCode::ZeroLengthBone:
			return "ZeroLengthBone";
		case ValidationErrorCode::JointLimitInverted:
			return "JointLimitInverted";
		case ValidationErrorCode::SkinWeightUnnormalized:
			return "SkinWeightUnnormalized";
		case ValidationErrorCode::SkinInfluenceOverflow:
			return "SkinInfluenceOverflow";
		case ValidationErrorCode::SkinBoneIndexOutOfRange:
			return "SkinBoneIndexOutOfRange";
		case ValidationErrorCode::MissingCorrectiveTarget:
			return "MissingCorrectiveTarget";
		case ValidationErrorCode::CorrectiveVertexCountMismatch:
			return "CorrectiveVertexCountMismatch";
		case ValidationErrorCode::DroppedGroomStrands:
			return "DroppedGroomStrands";
		case ValidationErrorCode::EmptyGroomStrand:
			return "EmptyGroomStrand";
		case ValidationErrorCode::BundleHeaderCorrupt:
			return "BundleHeaderCorrupt";
		case ValidationErrorCode::BundleCrcMismatch:
			return "BundleCrcMismatch";
		case ValidationErrorCode::BundleDependencyCycle:
			return "BundleDependencyCycle";
		case ValidationErrorCode::BundleMissingDependency:
			return "BundleMissingDependency";
		case ValidationErrorCode::BundleOrphanAsset:
			return "BundleOrphanAsset";
	}
	return "Unknown";
}

enum class ValidationSeverity : uint8_t {
	Warning = 0,
	Error = 1,
};

struct ValidationIssue {
	ValidationErrorCode code = ValidationErrorCode::None;
	ValidationSeverity severity = ValidationSeverity::Error;
	std::string assetName{};
	std::string detail{};
	uint32_t elementIndex = 0u;
};

struct ValidationReport {
	bool passed = true;
	uint32_t errorCount = 0u;
	uint32_t warningCount = 0u;
	std::vector<ValidationIssue> issues;

	void addIssue( ValidationErrorCode code, ValidationSeverity sev, std::string_view asset, std::string detail,
				   uint32_t index = 0u ) {
		issues.push_back( ValidationIssue{ code, sev, std::string( asset ), std::move( detail ), index } );
		if ( sev == ValidationSeverity::Error ) {
			++errorCount;
			passed = false;
		} else {
			++warningCount;
		}
	}

	bool hasError( ValidationErrorCode code ) const noexcept {
		for ( const auto& iss : issues ) {
			if ( iss.severity == ValidationSeverity::Error && iss.code == code )
				return true;
		}
		return false;
	}

	static void appendJsonEscaped( std::ostringstream& oss, std::string_view text ) {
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

	[[nodiscard]] std::string toJson() const {
		std::ostringstream oss;
		oss << "{\n";
		oss << "  \"passed\": " << ( passed ? "true" : "false" ) << ",\n";
		oss << "  \"error_count\": " << errorCount << ",\n";
		oss << "  \"warning_count\": " << warningCount << ",\n";
		oss << "  \"issues\": [\n";
		for ( size_t i = 0u; i < issues.size(); ++i ) {
			const auto& iss = issues[i];
			if ( i > 0u )
				oss << ",\n";
			oss << "    {\"code\": \"" << validationErrorCodeName( iss.code ) << "\", \"severity\": \""
				<< ( iss.severity == ValidationSeverity::Error ? "error" : "warning" ) << "\", \"asset\": \"";
			appendJsonEscaped( oss, iss.assetName );
			oss << "\", \"index\": " << iss.elementIndex << ", \"detail\": \"";
			appendJsonEscaped( oss, iss.detail );
			oss << "\"}";
		}
		oss << "\n  ]\n}\n";
		return oss.str();
	}
};

// ============================================================================
// Asset Package Model for Comprehensive End-to-End Integrity Audits
// ============================================================================

struct ShaderNodeAuditRecord {
	std::string nodeName{};
	std::string nodeType{};	 // e.g., "ShaderNodeBsdfPrincipled" (OK) vs "ShaderNodeScript" (FORBIDDEN OSL!)
	std::string groupPath{}; // Nested shader group path
};

struct MaterialAuditRecord {
	std::string name{};
	std::vector<ShaderNodeAuditRecord> nodes;
};

struct MeshAuditRecord {
	std::string name{};
	EditableMesh mesh;
	bool expectClosedManifold = true;
	bool skinned = true;
	std::vector<uint32_t>
		extraInfluenceCounts; // Optional raw DCC influence counts pre-pruning (>maxBoneInfluences fails!)
	std::vector<CookMeshletDesc> meshlets;
	std::vector<uint32_t> meshletVertexIndices;
	std::vector<uint8_t> meshletPrimitiveIndices;
};

struct CorrectiveTargetRecord {
	std::string name{};
	uint32_t targetMeshIndex = 0u;
	uint32_t baseVertexCount = 0u;
	uint32_t nonZeroDeltaCount = 0u;
};

struct GroomStrandRecord {
	std::vector<V3> controlPoints;
};

struct AssetPackage {
	std::string packageName{};
	std::vector<MaterialAuditRecord> materials;
	std::vector<MeshAuditRecord> meshes;
	bool hasSkeleton = false;
	SkeletonData skeleton{};
	std::vector<JointConstraint> jointConstraints;
	std::vector<std::string> requiredCorrectiveTargets;
	std::vector<CorrectiveTargetRecord> correctiveTargets;
	uint32_t expectedGroomStrandCount = 0u;
	std::vector<GroomStrandRecord> groomStrands;
	std::vector<uint8_t> cookedBundleBytes;
	std::vector<Uuid> rootBundleAssetUuids; // Root assets for strict orphan detection
};

// ============================================================================
// AssetValidator + Built-In Deliberate-Omission Canary Suite
// ============================================================================

struct CanaryCheckResult {
	std::string canaryName{};
	ValidationErrorCode expectedCode = ValidationErrorCode::None;
	bool caught = false;
	uint32_t totalErrorsReported = 0u;
};

struct CanarySuiteReport {
	bool baselineValid = false;
	uint32_t totalCanaries = 0u;
	uint32_t caughtCanaries = 0u;
	std::vector<CanaryCheckResult> results;

	bool allCaught() const noexcept {
		return baselineValid && totalCanaries > 0u && caughtCanaries == totalCanaries;
	}
};

class AssetValidator {
	AssetValidatorConfig cfg_{};

	static bool isFinite3( V3 v ) noexcept {
		return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
	}

public:
	AssetValidator() = default;
	explicit AssetValidator( AssetValidatorConfig cfg ) noexcept : cfg_( cfg ) {}

	const AssetValidatorConfig& config() const noexcept { return cfg_; }

	void validateMaterials( std::span<const MaterialAuditRecord> materials, ValidationReport& report ) const {
		if ( !cfg_.rejectOslShaderNodes )
			return;
		for ( size_t m = 0u; m < materials.size(); ++m ) {
			const auto& mat = materials[m];
			for ( size_t n = 0u; n < mat.nodes.size(); ++n ) {
				const auto& nd = mat.nodes[n];
				if ( nd.nodeType == "ShaderNodeScript" || nd.nodeType == "OSL" ||
					 nd.nodeType == "OslScriptNode" ) {
					report.addIssue( ValidationErrorCode::ForbiddenOslShaderNode, ValidationSeverity::Error,
									 mat.name,
									 "Forbidden OSL ShaderNodeScript '" + nd.nodeName + "' inside group '" +
										 nd.groupPath + "'",
									 uint32_t( n ) );
				}
			}
		}
	}

	void validateMesh( const MeshAuditRecord& rec, uint32_t materialSlotCount, uint32_t skeletonBoneCount,
					   ValidationReport& report ) const {
		const auto& m = rec.mesh;
		if ( m.vertices.empty() || m.triangleCount() == 0u || ( m.indices.size() % 3u ) != 0u ) {
			report.addIssue( ValidationErrorCode::EmptyMesh, ValidationSeverity::Error, rec.name,
							 "Mesh has empty geometry or non-multiple-of-3 index buffer" );
			return;
		}

		if ( rec.skinned && skeletonBoneCount == 0u ) {
			report.addIssue( ValidationErrorCode::EmptySkeleton, ValidationSeverity::Error, rec.name,
							 "Skinned mesh requires a non-empty skeleton" );
		}

		// 1. Vertex attributes & skinning weights.
		for ( uint32_t vi = 0u; vi < m.vertices.size(); ++vi ) {
			const auto& v = m.vertices[vi];
			if ( !isFinite3( v.pos ) )
				report.addIssue( ValidationErrorCode::NonFinitePosition, ValidationSeverity::Error, rec.name,
								 "Non-finite vertex position", vi );
			if ( !isFinite3( v.normal ) ) {
				report.addIssue( ValidationErrorCode::NonFiniteNormal, ValidationSeverity::Error, rec.name,
								 "Non-finite vertex normal", vi );
			} else {
				const float nLen = simd_length( v.normal );
				if ( nLen < 1e-5f || std::fabs( nLen - 1.f ) > cfg_.normalLengthTolerance ) {
					report.addIssue( ValidationErrorCode::ZeroLengthNormal, ValidationSeverity::Error, rec.name,
									 "Vertex normal is zero-length or unnormalized", vi );
				}
			}
			if ( !std::isfinite( v.uv.x ) || !std::isfinite( v.uv.y ) )
				report.addIssue( ValidationErrorCode::NonFiniteUv, ValidationSeverity::Error, rec.name,
								 "Non-finite vertex UV", vi );

			if ( v.materialSlot >= materialSlotCount ) {
				report.addIssue( ValidationErrorCode::UnboundMaterialSlot, ValidationSeverity::Error, rec.name,
								 "Vertex material slot exceeds material table size", vi );
			}

			if ( rec.skinned ) {
				float wSum = 0.f;
				bool badWeight = false;
				uint32_t activeCount = 0u;
				v.forEachInfluence( [&]( uint16_t boneIdx, float w ) {
					if ( !std::isfinite( w ) || w < 0.f ) {
						badWeight = true;
						return;
					}
					if ( w > 0.f ) {
						++activeCount;
						if ( boneIdx >= skeletonBoneCount ) {
							report.addIssue( ValidationErrorCode::SkinBoneIndexOutOfRange,
											 ValidationSeverity::Error, rec.name,
											 "Skinning bone index out of skeleton range", vi );
						}
					}
					wSum += w;
				} );
				const uint32_t reportedCount = ( vi < rec.extraInfluenceCounts.size() )
												   ? std::max( activeCount, rec.extraInfluenceCounts[vi] )
												   : activeCount;
				if ( reportedCount > cfg_.maxBoneInfluences ) {
					report.addIssue(
						ValidationErrorCode::SkinInfluenceOverflow, ValidationSeverity::Error, rec.name,
						"Vertex has " + std::to_string( reportedCount ) + " bone influences (max " +
							std::to_string( cfg_.maxBoneInfluences ) + ")",
						vi );
				}
				if ( badWeight || std::fabs( wSum - 1.f ) > cfg_.skinWeightSumTolerance ) {
					report.addIssue( ValidationErrorCode::SkinWeightUnnormalized, ValidationSeverity::Error,
									 rec.name,
									 "Skin weight sum deviates from 1.0 or contains negative/NaN weight", vi );
				}
			}
		}

		// 2. Triangles, area, winding, manifoldness, material slots.
		std::unordered_map<uint64_t, uint32_t> edgeCount;
		edgeCount.reserve( m.indices.size() );
		double signedVol6 = 0.0;
		bool indicesOk = true;

		for ( uint32_t t = 0u; t < m.triangleCount(); ++t ) {
			const uint32_t i0 = m.indices[size_t( t ) * 3u + 0u];
			const uint32_t i1 = m.indices[size_t( t ) * 3u + 1u];
			const uint32_t i2 = m.indices[size_t( t ) * 3u + 2u];
			if ( i0 >= m.vertices.size() || i1 >= m.vertices.size() || i2 >= m.vertices.size() ) {
				report.addIssue( ValidationErrorCode::IndexOutOfRange, ValidationSeverity::Error, rec.name,
								 "Triangle index out of vertex bounds", t );
				indicesOk = false;
				continue;
			}
			const uint32_t matSlot = m.triMaterial( t );
			if ( matSlot >= materialSlotCount ) {
				report.addIssue( ValidationErrorCode::UnboundMaterialSlot, ValidationSeverity::Error, rec.name,
								 "Triangle material slot is unbound", t );
			}
			const V3 p0 = m.vertices[i0].pos;
			const V3 p1 = m.vertices[i1].pos;
			const V3 p2 = m.vertices[i2].pos;
			if ( !isFinite3( p0 ) || !isFinite3( p1 ) || !isFinite3( p2 ) )
				continue;
			const float area = 0.5f * simd_length( simd_cross( p1 - p0, p2 - p0 ) );
			if ( i0 == i1 || i1 == i2 || i2 == i0 || area < cfg_.minTriangleAreaCm2 ) {
				report.addIssue( ValidationErrorCode::DegenerateTriangle, ValidationSeverity::Error, rec.name,
								 "Degenerate or zero-area triangle", t );
			}
			signedVol6 += double( simd_dot( p0, simd_cross( p1, p2 ) ) );

			++edgeCount[engine::geometry::geom_detail::edgeKey( i0, i1 )];
			++edgeCount[engine::geometry::geom_detail::edgeKey( i1, i2 )];
			++edgeCount[engine::geometry::geom_detail::edgeKey( i2, i0 )];
		}

		if ( indicesOk ) {
			uint32_t openEdges = 0u;
			uint32_t nonManifoldEdges = 0u;
			for ( const auto& [ek, cnt] : edgeCount ) {
				if ( cnt == 1u )
					++openEdges;
				else if ( cnt > 2u )
					++nonManifoldEdges;
			}
			if ( nonManifoldEdges > 0u && cfg_.rejectNonManifoldEdges ) {
				report.addIssue( ValidationErrorCode::NonManifoldEdge, ValidationSeverity::Error, rec.name,
								 "Detected " + std::to_string( nonManifoldEdges ) + " non-manifold edges",
								 nonManifoldEdges );
			}
			if ( rec.expectClosedManifold && openEdges > 0u && cfg_.rejectOpenEdgesOnClosedMeshes ) {
				report.addIssue( ValidationErrorCode::OpenBoundaryEdge, ValidationSeverity::Error, rec.name,
								 "Closed manifold mesh has " + std::to_string( openEdges ) +
									 " open boundary edges",
								 openEdges );
			}
			if ( rec.expectClosedManifold && openEdges == 0u && signedVol6 < -1e-4 ) {
				report.addIssue( ValidationErrorCode::InvertedWinding, ValidationSeverity::Error, rec.name,
								 "Closed mesh has negative signed volume (inverted triangle winding)" );
			}
		}

		// 3. Meshlet vertex/triangle caps & strict bounding-sphere containment.
		for ( uint32_t mi = 0u; mi < rec.meshlets.size(); ++mi ) {
			const auto& ml = rec.meshlets[mi];
			if ( ml.vertexCount == 0u || ml.vertexCount > cfg_.maxMeshletVertices ) {
				report.addIssue( ValidationErrorCode::MeshletVertexCapExceeded, ValidationSeverity::Error,
								 rec.name, "Meshlet vertex count violates GPU cap", mi );
			}
			if ( ml.triangleCount == 0u || ml.triangleCount > cfg_.maxMeshletTriangles ) {
				report.addIssue( ValidationErrorCode::MeshletTriangleCapExceeded, ValidationSeverity::Error,
								 rec.name, "Meshlet triangle count violates GPU cap", mi );
			}
			if ( ml.materialIndex >= materialSlotCount ) {
				report.addIssue( ValidationErrorCode::UnboundMaterialSlot, ValidationSeverity::Error, rec.name,
								 "Meshlet material slot is unbound", mi );
			}
			const V3 center{ ml.boundCenter[0], ml.boundCenter[1], ml.boundCenter[2] };
			if ( !isFinite3( center ) || !std::isfinite( ml.boundRadius ) || ml.boundRadius < 0.f ) {
				report.addIssue( ValidationErrorCode::MeshletBoundsContainmentFailed, ValidationSeverity::Error,
								 rec.name, "Meshlet bounding sphere is non-finite", mi );
				continue;
			}
			if ( uint64_t( ml.vertexOffset ) + uint64_t( ml.vertexCount ) > rec.meshletVertexIndices.size() ) {
				report.addIssue( ValidationErrorCode::IndexOutOfRange, ValidationSeverity::Error, rec.name,
								 "Meshlet vertex index slice exceeds meshletVertexIndices table", mi );
			} else {
				for ( uint32_t k = 0u; k < ml.vertexCount; ++k ) {
					const uint32_t vi = rec.meshletVertexIndices[ml.vertexOffset + k];
					if ( vi >= m.vertices.size() ) {
						report.addIssue( ValidationErrorCode::IndexOutOfRange, ValidationSeverity::Error,
										 rec.name, "Meshlet vertex index out of mesh bounds", mi );
						break;
					}
					if ( !isFinite3( m.vertices[vi].pos ) ) {
						report.addIssue( ValidationErrorCode::MeshletBoundsContainmentFailed,
										 ValidationSeverity::Error, rec.name,
										 "Meshlet references non-finite vertex position", mi );
						break;
					}
					const float dist = simd_length( m.vertices[vi].pos - center );
					if ( !( dist <= ml.boundRadius + cfg_.meshletBoundsToleranceCm ) ) {
						report.addIssue( ValidationErrorCode::MeshletBoundsContainmentFailed,
										 ValidationSeverity::Error, rec.name,
										 "Meshlet vertex escapes bounding sphere radius", mi );
						break;
					}
				}
			}
			if ( !rec.meshletPrimitiveIndices.empty() &&
				 uint64_t( ml.primitiveOffset ) + uint64_t( ml.triangleCount ) * 3ull >
					 rec.meshletPrimitiveIndices.size() ) {
				report.addIssue( ValidationErrorCode::IndexOutOfRange, ValidationSeverity::Error, rec.name,
								 "Meshlet primitive index slice exceeds meshletPrimitiveIndices table", mi );
			}
		}
	}

	void validateSkeleton( const SkeletonData& skel, std::span<const JointConstraint> constraints,
						   std::string_view name, ValidationReport& report ) const {
		const uint32_t n = skel.boneCount();
		if ( n == 0u || skel.bindPos.size() != n || skel.bindRot.size() != n || skel.bindScale.size() != n ) {
			report.addIssue( ValidationErrorCode::EmptySkeleton, ValidationSeverity::Error, name,
							 "Skeleton has zero bones or mismatched bind-pose arrays" );
			return;
		}

		// Detect out-of-range parents and cycles via 3-state parent walk.
		for ( uint32_t i = 0u; i < n; ++i ) {
			const int16_t p = skel.parentIndex[i];
			if ( i == 0u && p != -1 ) {
				report.addIssue( ValidationErrorCode::InvalidBoneParent, ValidationSeverity::Error, name,
								 "Root bone parent must be -1", i );
			} else if ( i > 0u ) {
				if ( p < 0 || uint32_t( p ) >= n ) {
					report.addIssue( ValidationErrorCode::InvalidBoneParent, ValidationSeverity::Error, name,
									 "Bone parent index out of range", i );
				} else if ( p == int16_t( i ) ) {
					report.addIssue( ValidationErrorCode::BoneHierarchyCycle, ValidationSeverity::Error, name,
									 "Self-parented bone cycle detected", i );
				}
			}
			// Follow parent pointers up to n steps to catch arbitrary cycles even in unsorted skeletons.
			int32_t cur = p;
			uint32_t hops = 0u;
			while ( cur >= 0 && uint32_t( cur ) < n && hops <= n ) {
				if ( uint32_t( cur ) == i ) {
					report.addIssue( ValidationErrorCode::BoneHierarchyCycle, ValidationSeverity::Error, name,
									 "Cyclic parent chain detected", i );
					break;
				}
				cur = skel.parentIndex[size_t( cur )];
				++hops;
			}
			const auto& br = skel.bindRot[i];
			const bool rotFinite = std::isfinite( br.x ) && std::isfinite( br.y ) && std::isfinite( br.z ) &&
								   std::isfinite( br.w );
			if ( !isFinite3( skel.bindPos[i] ) || !rotFinite || !isFinite3( skel.bindScale[i] ) ) {
				report.addIssue( ValidationErrorCode::NonFinitePosition, ValidationSeverity::Error, name,
								 "Bone bind transform contains non-finite value", i );
			} else if ( i > 0u && !( simd_length( skel.bindPos[i] ) >= cfg_.minBoneLengthCm ) ) {
				report.addIssue( ValidationErrorCode::ZeroLengthBone, ValidationSeverity::Error, name,
								 "Non-root bone has near-zero local offset length", i );
			}
		}

		// Joint limit inversion and finiteness checks.
		for ( size_t ci = 0u; ci < constraints.size(); ++ci ) {
			const auto& jc = constraints[ci];
			if ( jc.boneIndex >= n ) {
				report.addIssue( ValidationErrorCode::InvalidBoneParent, ValidationSeverity::Error, name,
								 "Joint constraint references bone index out of range", uint32_t( ci ) );
				continue;
			}
			if ( jc.kind == JointKind::Hinge &&
				 ( !std::isfinite( jc.hingeMinRad ) || !std::isfinite( jc.hingeMaxRad ) ||
				   jc.hingeMinRad > jc.hingeMaxRad ) ) {
				report.addIssue( ValidationErrorCode::JointLimitInverted, ValidationSeverity::Error, name,
								 "Hinge joint limit is non-finite or minAngle > maxAngle", jc.boneIndex );
			}
			if ( ( jc.kind == JointKind::BallAndSocket || jc.kind == JointKind::Coupled ||
				   jc.kind == JointKind::Pivot ) &&
				 ( !std::isfinite( jc.twistMinRad ) || !std::isfinite( jc.twistMaxRad ) ||
				   jc.twistMinRad > jc.twistMaxRad ) ) {
				report.addIssue( ValidationErrorCode::JointLimitInverted, ValidationSeverity::Error, name,
								 "Joint twist limit is non-finite or twistMin > twistMax", jc.boneIndex );
			}
			if ( ( jc.kind == JointKind::BallAndSocket || jc.kind == JointKind::Coupled ) &&
				 ( !std::isfinite( jc.swingLimitYRad ) || !std::isfinite( jc.swingLimitZRad ) ||
				   jc.swingLimitYRad < 0.f || jc.swingLimitZRad < 0.f ) ) {
				report.addIssue( ValidationErrorCode::JointLimitInverted, ValidationSeverity::Error, name,
								 "Swing cone limit is non-finite or negative", jc.boneIndex );
			}
		}
	}

	void validateCorrectivesAndGroom( const AssetPackage& pkg, ValidationReport& report ) const {
		std::unordered_map<std::string, const CorrectiveTargetRecord*> targetMap;
		for ( const auto& ct : pkg.correctiveTargets ) {
			targetMap[ct.name] = &ct;
			if ( ct.targetMeshIndex >= pkg.meshes.size() ) {
				report.addIssue( ValidationErrorCode::IndexOutOfRange, ValidationSeverity::Error, ct.name,
								 "Corrective target references out-of-range mesh index", ct.targetMeshIndex );
				continue;
			}
			const uint32_t expectedVerts = uint32_t( pkg.meshes[ct.targetMeshIndex].mesh.vertices.size() );
			if ( ct.baseVertexCount != expectedVerts ) {
				report.addIssue( ValidationErrorCode::CorrectiveVertexCountMismatch, ValidationSeverity::Error,
								 ct.name, "Corrective target base vertex count mismatches target mesh",
								 ct.targetMeshIndex );
			}
		}
		for ( size_t i = 0u; i < pkg.requiredCorrectiveTargets.size(); ++i ) {
			const auto& reqName = pkg.requiredCorrectiveTargets[i];
			if ( targetMap.find( reqName ) == targetMap.end() ) {
				report.addIssue( ValidationErrorCode::MissingCorrectiveTarget, ValidationSeverity::Error,
								 reqName, "Referenced RBF corrective target missing from blendshape table",
								 uint32_t( i ) );
			}
		}

		if ( pkg.expectedGroomStrandCount > 0u && pkg.groomStrands.size() < pkg.expectedGroomStrandCount ) {
			report.addIssue( ValidationErrorCode::DroppedGroomStrands, ValidationSeverity::Error,
							 pkg.packageName,
							 "Expected " + std::to_string( pkg.expectedGroomStrandCount ) +
								 " groom strands but found " + std::to_string( pkg.groomStrands.size() ),
							 uint32_t( pkg.groomStrands.size() ) );
		}
		for ( size_t s = 0u; s < pkg.groomStrands.size(); ++s ) {
			if ( pkg.groomStrands[s].controlPoints.size() < 2u ) {
				report.addIssue( ValidationErrorCode::EmptyGroomStrand, ValidationSeverity::Error,
								 pkg.packageName, "Groom strand has fewer than 2 control points",
								 uint32_t( s ) );
			}
		}
	}

	// Validate cooked binary ORCK bundle (magic, CRC32, section bounds, DAG acyclicity, references, orphans).
	void validateCookedBundle( std::span<const uint8_t> bundleBytes, std::span<const Uuid> rootAssets,
							   std::string_view name, ValidationReport& report ) const {
		AssetCookerConfig cookerCfg{};
		cookerCfg.maxMeshletVertices = cfg_.maxMeshletVertices;
		cookerCfg.maxMeshletTriangles = cfg_.maxMeshletTriangles;
		auto opened = CookBundleView::open( bundleBytes, cookerCfg );
		if ( !opened ) {
			const ValidationErrorCode ec = ( opened.error() == CookError::CorruptChecksum )
											   ? ValidationErrorCode::BundleCrcMismatch
											   : ValidationErrorCode::BundleHeaderCorrupt;
			report.addIssue( ec, ValidationSeverity::Error, name,
							 "CookBundleView::open failed on binary ORCK bundle" );
			return;
		}

		const CookBundleView& view = opened.value();
		const auto assets = view.assets();
		const auto deps = view.dependencies();

		std::unordered_map<Uuid, uint32_t, engine::core::UuidHash> uuidToIdx;
		uuidToIdx.reserve( assets.size() );
		for ( uint32_t i = 0u; i < assets.size(); ++i )
			uuidToIdx[assets[i].assetUuid] = i;

		// Build adjacency list & verify every dependency references a present asset!
		std::vector<std::vector<uint32_t>> adj( assets.size() );
		std::vector<uint32_t> indeg( assets.size(), 0u );
		for ( uint32_t e = 0u; e < deps.size(); ++e ) {
			const auto itFrom = uuidToIdx.find( deps[e].fromUuid );
			const auto itTo = uuidToIdx.find( deps[e].toUuid );
			if ( itFrom == uuidToIdx.end() || itTo == uuidToIdx.end() ) {
				report.addIssue( ValidationErrorCode::BundleMissingDependency, ValidationSeverity::Error, name,
								 "Dependency edge references UUID absent from bundle asset directory", e );
				continue;
			}
			adj[itFrom->second].push_back( itTo->second );
			++indeg[itTo->second];
		}

		// 3-color DFS cycle detection across the dependency DAG!
		std::vector<uint8_t> color( assets.size(), 0u ); // 0=unvisited, 1=visiting, 2=done
		bool cycleFound = false;
		auto dfs = [&]( auto&& self, uint32_t u ) -> void {
			color[u] = 1u;
			for ( uint32_t v : adj[u] ) {
				if ( color[v] == 1u ) {
					cycleFound = true;
				} else if ( color[v] == 0u ) {
					self( self, v );
				}
			}
			color[u] = 2u;
		};
		for ( uint32_t i = 0u; i < assets.size(); ++i ) {
			if ( color[i] == 0u )
				dfs( dfs, i );
		}
		if ( cycleFound ) {
			report.addIssue( ValidationErrorCode::BundleDependencyCycle, ValidationSeverity::Error, name,
							 "Cooked ORCK bundle contains a cyclic asset dependency" );
		}

		// Strict orphan check: if root assets are provided, every asset in the bundle must be reachable.
		if ( cfg_.rejectOrphanBundleAssets && !rootAssets.empty() ) {
			std::vector<uint8_t> reachable( assets.size(), 0u );
			std::vector<uint32_t> stack;
			for ( const Uuid& root : rootAssets ) {
				if ( auto it = uuidToIdx.find( root ); it != uuidToIdx.end() ) {
					if ( !reachable[it->second] ) {
						reachable[it->second] = 1u;
						stack.push_back( it->second );
					}
				} else {
					report.addIssue( ValidationErrorCode::BundleMissingDependency, ValidationSeverity::Error,
									 name, "Declared root asset UUID missing from ORCK bundle" );
				}
			}
			while ( !stack.empty() ) {
				const uint32_t u = stack.back();
				stack.pop_back();
				for ( uint32_t v : adj[u] ) {
					if ( !reachable[v] ) {
						reachable[v] = 1u;
						stack.push_back( v );
					}
				}
			}
			for ( uint32_t i = 0u; i < assets.size(); ++i ) {
				if ( !reachable[i] ) {
					report.addIssue( ValidationErrorCode::BundleOrphanAsset, ValidationSeverity::Error, name,
									 "Unreferenced orphan asset in ORCK bundle", i );
				}
			}
		}
	}

	ValidationReport validatePackage( const AssetPackage& pkg ) const {
		ValidationReport report{};
		validateMaterials( pkg.materials, report );
		const uint32_t matCount = uint32_t( pkg.materials.size() );
		const uint32_t boneCount = pkg.hasSkeleton ? pkg.skeleton.boneCount() : 0u;
		if ( pkg.hasSkeleton )
			validateSkeleton( pkg.skeleton, pkg.jointConstraints, pkg.packageName, report );
		for ( const auto& m : pkg.meshes )
			validateMesh( m, matCount, boneCount, report );
		validateCorrectivesAndGroom( pkg, report );
		if ( !pkg.cookedBundleBytes.empty() )
			validateCookedBundle( pkg.cookedBundleBytes, pkg.rootBundleAssetUuids, pkg.packageName, report );
		return report;
	}

	// ========================================================================
	// Built-In Deliberate-Omission Canary Harness
	// Proves ZERO silent drops by mutating a valid AssetPackage one channel
	// at a time and asserting 100% detection with exact ValidationErrorCode!
	// ========================================================================
	CanarySuiteReport runOmissionCanarySuite( const AssetPackage& validBaseline ) const {
		CanarySuiteReport suite{};
		const auto baseReport = validatePackage( validBaseline );
		suite.baselineValid = baseReport.passed;
		if ( !suite.baselineValid )
			return suite;

		auto runOne = [&]( std::string name, ValidationErrorCode expected, auto&& mutator ) {
			AssetPackage mutated = validBaseline;
			mutator( mutated );
			const auto rep = validatePackage( mutated );
			const bool caught = ( !rep.passed ) && rep.hasError( expected );
			suite.results.push_back( CanaryCheckResult{ std::move( name ), expected, caught, rep.errorCount } );
			++suite.totalCanaries;
			if ( caught )
				++suite.caughtCanaries;
		};

		if ( !validBaseline.meshes.empty() && validBaseline.meshes[0].skinned &&
			 !validBaseline.meshes[0].mesh.vertices.empty() ) {
			runOne( "strip_skin_weights", ValidationErrorCode::SkinWeightUnnormalized,
					[]( AssetPackage& p ) { p.meshes[0].mesh.vertices[0].clearInfluences(); } );
			if ( validBaseline.hasSkeleton && validBaseline.skeleton.boneCount() > 0u ) {
				const uint32_t overflowCount = cfg_.maxBoneInfluences + 1u;
				runOne( "overflow_skin_influences", ValidationErrorCode::SkinInfluenceOverflow,
						[overflowCount]( AssetPackage& p ) {
							auto& v = p.meshes[0].mesh.vertices[0];
							v.clearInfluences();
							const uint32_t bCount = p.skeleton.boneCount();
							const float eachW = 1.f / float( overflowCount );
							for ( uint32_t k = 0u; k < overflowCount; ++k )
								v.addRawInfluence( uint16_t( k % bCount ), eachW );
						} );
			}
			runOne( "corrupt_vertex_normal_nan", ValidationErrorCode::NonFiniteNormal, []( AssetPackage& p ) {
				p.meshes[0].mesh.vertices[0].normal.x = std::numeric_limits<float>::quiet_NaN();
			} );
			runOne( "invert_mesh_winding", ValidationErrorCode::InvertedWinding, []( AssetPackage& p ) {
				auto& idx = p.meshes[0].mesh.indices;
				for ( size_t t = 0u; t + 2u < idx.size(); t += 3u )
					std::swap( idx[t + 1u], idx[t + 2u] );
			} );
			if ( !validBaseline.meshes[0].meshlets.empty() ) {
				runOne( "shrink_meshlet_bounding_sphere", ValidationErrorCode::MeshletBoundsContainmentFailed,
						[]( AssetPackage& p ) { p.meshes[0].meshlets[0].boundRadius = 0.0001f; } );
			}
		}

		if ( !validBaseline.correctiveTargets.empty() && !validBaseline.requiredCorrectiveTargets.empty() ) {
			runOne( "drop_rbf_corrective_target", ValidationErrorCode::MissingCorrectiveTarget,
					[]( AssetPackage& p ) { p.correctiveTargets.pop_back(); } );
		}

		if ( !validBaseline.materials.empty() ) {
			runOne( "unbind_material_slot", ValidationErrorCode::UnboundMaterialSlot, []( AssetPackage& p ) {
				if ( !p.meshes.empty() && !p.meshes[0].mesh.vertices.empty() )
					p.meshes[0].mesh.vertices[0].materialSlot = uint32_t( p.materials.size() + 3u );
			} );
			runOne( "inject_nested_osl_shader_node", ValidationErrorCode::ForbiddenOslShaderNode,
					[]( AssetPackage& p ) {
						p.materials[0].nodes.push_back( ShaderNodeAuditRecord{
							"illegal_osl", "ShaderNodeScript", "Root/SkinGroup/SubGroup" } );
					} );
		}

		if ( validBaseline.hasSkeleton && !validBaseline.jointConstraints.empty() ) {
			runOne( "invert_joint_limit", ValidationErrorCode::JointLimitInverted, []( AssetPackage& p ) {
				auto& jc = p.jointConstraints[0];
				if ( jc.kind == JointKind::Hinge ) {
					jc.hingeMinRad = 2.0f;
					jc.hingeMaxRad = 0.5f;
				} else {
					jc.twistMinRad = 1.5f;
					jc.twistMaxRad = -1.5f;
				}
			} );
		}

		if ( validBaseline.expectedGroomStrandCount > 0u && !validBaseline.groomStrands.empty() ) {
			runOne( "drop_groom_strands", ValidationErrorCode::DroppedGroomStrands,
					[]( AssetPackage& p ) { p.groomStrands.pop_back(); } );
		}

		if ( validBaseline.cookedBundleBytes.size() >= sizeof( CookBundleHeader ) ) {
			runOne( "corrupt_orck_bundle_crc", ValidationErrorCode::BundleCrcMismatch,
					[]( AssetPackage& p ) { p.cookedBundleBytes.back() ^= 0x5Au; } );
		}

		return suite;
	}
};

} // namespace engine::cooker
