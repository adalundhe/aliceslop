// Cooker: what is packed for a game to load, and what is caught before it gets there.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Cooker/AssetValidator.hpp"
#include "Engine/Geometry/RuntimeProceduralGeometry.hpp"

#include <array>
#include <numeric>

using namespace engine::cooker;
using namespace engine::geometry;
namespace fx = engine::fx;

namespace {

[[nodiscard]] Uuid uuid( uint8_t tag ) {
	Uuid out{};
	std::iota( out.bytes.begin(), out.bytes.end(), uint8_t( tag * 16u ) );
	return out;
}

[[nodiscard]] EditableMesh editable( const procedural::ProceduralMesh& mesh ) {
	EditableMesh out;
	out.indices = mesh.indices;
	for ( const procedural::ProceduralVertexGpu& from : mesh.vertices ) {
		SkinnedVertex& vertex = out.vertices.emplace_back();
		vertex.pos = { from.px, from.py, from.pz };
		vertex.normal = { from.nx, from.ny, from.nz };
		vertex.uv = { from.u, from.v };
	}
	return out;
}

// --- One bundle --------------------------------------------------------------------------------------

// A ball, its material and a square texture with all of its mips.
struct Contents {
	uint32_t subdivisions = 3, textureSizePx = 64;
	// One byte of the bundle, turned over as a failing disk might. The header is its first 144; -1 is none.
	int32_t damagedByte = -1;
};

struct Cooked {
	std::vector<uint8_t> bytes;
	MeshProcError problem = MeshProcError::None;
};

enum class Part {
	Assets, Dependencies, Meshes, Meshlets, Vertices, VertexIndices, PrimitiveIndices, Textures, MipLevels, TexelData,
	Materials, StringTable
};
struct Section {
	Part part{};
	uint32_t offsetBytes = 0, count = 0;
};
struct Meshlet {
	simd_float3 boundCenterCm{}, coneAxis{};
	float boundRadiusCm = 0.f, coneCutoff = 0.f;
	uint32_t vertexCount = 0, triangleCount = 0;
};

// What the bundle's own header says, and its meshlets.
struct Opened {
	uint64_t totalBytes = 0;
	uint32_t meshletCount = 0, vertexCount = 0, vertexIndexCount = 0, primitiveIndexBytes = 0;
	uint32_t mipLevelCount = 0, texelDataBytes = 0;
	std::vector<Section> sections;
	std::vector<Meshlet> meshlets;
};

// --- One package -------------------------------------------------------------------------------------

enum class ShaderNode { ShaderNodeBsdfPrincipled, ShaderNodeScript };

// What may be wrong with a package. As it starts, nothing is.
struct Package {
	float skinWeightSum = 1.f, normalLength = 1.f;
	uint32_t boneInfluences = 4;
	float meshletRadiusScale = 1.f;
	float hingeMinRad = 0.f, hingeMaxRad = 2.4f;
	uint32_t groomStrandCount = 4;
	ShaderNode nestedNode = ShaderNode::ShaderNodeBsdfPrincipled;
	bool invertedWinding = false, openMesh = false, correctiveTarget = true;
	bool orphanMaterial = false, dependencyCycle = false;
};

// A ValidationIssue and a CanaryCheckResult, with their codes by name: those are numbered from 100.
struct Issue {
	std::string code;
	ValidationSeverity severity{};
	std::string assetName, detail;
	uint32_t elementIndex = 0;
};
struct Canary {
	std::string canaryName, expectedCode;
	bool caught = false;
	uint32_t totalErrorsReported = 0;
};
struct Report {
	bool passed = false;
	uint32_t errorCount = 0, warningCount = 0;
	std::vector<Issue> issues;
};
struct Canaries {
	bool baselineValid = false, allCaught = false;
	uint32_t totalCanaries = 0, caughtCanaries = 0;
	std::vector<Canary> results;
};

// The package of the engine's own test: a closed box on a short chain of bones, with a hinge, a corrective shape,
// four strands of hair and the bundle cooked from it.
[[nodiscard]] AssetPackage packageOf( const Package& in, const AssetValidatorConfig& config ) {
	AssetPackage out;
	out.packageName = "character";
	out.materials.push_back( { "skin", { { "Surface", "ShaderNodeBsdfPrincipled", "" } } } );
	out.materials.back().nodes.push_back(
		{ "Detail", in.nestedNode == ShaderNode::ShaderNodeScript ? "ShaderNodeScript" : "ShaderNodeBsdfPrincipled", "Skin/Pores" } );

	EditableMesh body = editable( procedural::makeBoxMesh( { 0.f, 0.f, 100.f }, { 18.f, 14.f, 30.f } ) );
	for ( SkinnedVertex& vertex : body.vertices ) {
		vertex.normal = simd_normalize( vertex.pos - simd_float3{ 0.f, 0.f, 100.f } ) * in.normalLength;
		vertex.clearInfluences();
		for ( uint32_t i = 0; i < in.boneInfluences; ++i )
			vertex.addRawInfluence( uint16_t( i % 4 ), in.skinWeightSum / float( in.boneInfluences ) );
	}
	if ( in.invertedWinding )
		for ( size_t i = 0; i + 2 < body.indices.size(); i += 3 )
			std::swap( body.indices[i + 1], body.indices[i + 2] );
	if ( in.openMesh )
		body.indices.resize( body.indices.size() - 3 );

	MeshAuditRecord& mesh = out.meshes.emplace_back();
	mesh.name = "torso";
	mesh.mesh = body;
	MeshProcessorConfig cut;
	cut.maxMeshletVertices = config.maxMeshletVertices;
	cut.maxMeshletTriangles = config.maxMeshletTriangles;
	const auto meshlets = buildMeshlets( body, cut );
	if ( !meshlets )
		throw std::runtime_error( "The box could not be cut into meshlets" );
	mesh.meshlets = meshlets.value().meshlets;
	for ( CookMeshletDesc& meshlet : mesh.meshlets )
		meshlet.boundRadius *= in.meshletRadiusScale;
	mesh.meshletVertexIndices = meshlets.value().vertexIndices;
	mesh.meshletPrimitiveIndices = meshlets.value().primitiveIndices;

	out.hasSkeleton = true;
	out.skeleton.parentIndex = { -1, 0, 1, 2 };
	out.skeleton.bindPos = { V3{ 0.f, 0.f, 70.f }, V3{ 0.f, 0.f, 16.f }, V3{ 0.f, 0.f, 18.f }, V3{ 0.f, 0.f, 18.f } };
	out.skeleton.bindRot.assign( 4, engine::animation::Quat::identity() );
	out.skeleton.bindScale.assign( 4, V3{ 1.f, 1.f, 1.f } );
	out.skeleton.computeInverseBindPose();
	JointConstraint hinge;
	hinge.boneIndex = 2;
	hinge.kind = JointKind::Hinge;
	hinge.hingeMinRad = in.hingeMinRad;
	hinge.hingeMaxRad = in.hingeMaxRad;
	out.jointConstraints.push_back( hinge );

	out.requiredCorrectiveTargets = { "raised" };
	if ( in.correctiveTarget )
		out.correctiveTargets.push_back( { "raised", 0, uint32_t( body.vertices.size() ), 4 } );
	out.expectedGroomStrandCount = 4;
	for ( uint32_t i = 0; i < in.groomStrandCount; ++i )
		out.groomStrands.push_back( { { V3{ 0.f, 0.f, 160.f }, V3{ -5.f, float( i ), 145.f } } } );

	CookBundleBuilder builder( uuid( 1 ) );
	builder.addMaterial( "skin", uuid( 2 ), {}, {}, { .8f, .65f, .55f, 1.f }, .45f, 0.f );
	if ( in.orphanMaterial )
		builder.addMaterial( "unused", uuid( 4 ), {}, {}, { 1.f, 1.f, 1.f, 1.f }, .5f, 0.f );
	builder.addMesh( "torso", uuid( 3 ), body.toCookVertices(), mesh.meshlets, mesh.meshletVertexIndices,
					 mesh.meshletPrimitiveIndices );
	builder.addDependency( uuid( 3 ), uuid( 2 ), CookDependencyKind::Material );
	if ( in.dependencyCycle )
		builder.addDependency( uuid( 2 ), uuid( 3 ) );
	out.cookedBundleBytes = builder.build();
	out.rootBundleAssetUuids = { uuid( 3 ) };
	return out;
}

const orra::bench::Bound cooker{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Cooker/AssetCooker.hpp", "Bundle sections, meshlet cuts and refusal of damage" )
		.also( "OrraMetal/Engine/Geometry/MeshProcessor.hpp" )
		.config<AssetCookerConfig>()
		.input<Contents>()
		.limit( "subdivisions", 0, 4 )
		.limit( "textureSizePx", 1, 512 )
		.limit( "damagedByte", -1, 1 << 24 )
		.make( []( const AssetCookerConfig& config, const Contents& in ) {
			Cooked made;
			const EditableMesh ball = editable( procedural::makeIcoSphereMesh( {}, 50.f, in.subdivisions ) );
			// The cooker packs meshlets and does not cut them: that is the mesh processor's, under the same two limits.
			MeshProcessorConfig cut;
			cut.maxMeshletVertices = config.maxMeshletVertices;
			cut.maxMeshletTriangles = config.maxMeshletTriangles;
			const auto meshlets = buildMeshlets( ball, cut );
			if ( !meshlets ) {
				made.problem = meshlets.error();
				return made;
			}
			CookBundleBuilder builder( uuid( 1 ), config );
			builder.addMaterial( "stone", uuid( 2 ), uuid( 4 ), {}, { .5f, .5f, .5f, 1.f }, config.defaultRoughness,
								 config.defaultMetallic );
			builder.addMesh( "ball", uuid( 3 ), ball.toCookVertices(), meshlets.value().meshlets,
							 meshlets.value().vertexIndices, meshlets.value().primitiveIndices );
			const std::vector<uint8_t> blank( size_t( in.textureSizePx ) * in.textureSizePx * 4 );
			std::vector<std::pair<std::pair<uint32_t, uint32_t>, std::span<const uint8_t>>> mips;
			for ( uint32_t size = in.textureSizePx; size; size /= 2 )
				mips.push_back( { { size, size }, std::span( blank ).first( size_t( size ) * size * 4 ) } );
			builder.addTexture( "stone", uuid( 4 ), in.textureSizePx, in.textureSizePx, CookTextureFormat::Rgba8Srgb,
								CookMipFilter::Box, mips );
			builder.addDependency( uuid( 3 ), uuid( 2 ), CookDependencyKind::Material );
			builder.addDependency( uuid( 2 ), uuid( 4 ), CookDependencyKind::Texture );
			made.bytes = builder.build();
			return made;
		} )
		.answer( []( Cooked cooked, const Contents& in, const AssetCookerConfig& config ) -> fx::Result<Opened, CookError> {
			using Answer = fx::Result<Opened, CookError>;
			if ( cooked.problem != MeshProcError::None )
				return Answer::failure( CookError::InvalidMesh );
			if ( in.damagedByte >= 0 && size_t( in.damagedByte ) < cooked.bytes.size() )
				cooked.bytes[size_t( in.damagedByte )] ^= 0xFFu;
			const auto opened = CookBundleView::open( cooked.bytes, config );
			if ( !opened )
				return Answer::failure( opened.error() );
			const CookBundleView& view = opened.value();
			const CookBundleHeader& header = view.header();
			Opened out{ header.totalBytes, header.meshletCount, header.vertexCount, header.vertexIndexCount,
						header.primitiveIndexBytes, header.mipLevelCount, header.texelDataBytes, {}, {} };
			out.sections = { { Part::Assets, header.assetsOffset, header.assetCount },
							 { Part::Dependencies, header.dependenciesOffset, header.dependencyCount },
							 { Part::Meshes, header.meshesOffset, header.meshCount },
							 { Part::Meshlets, header.meshletsOffset, header.meshletCount },
							 { Part::Vertices, header.verticesOffset, header.vertexCount },
							 { Part::VertexIndices, header.vertexIndicesOffset, header.vertexIndexCount },
							 { Part::PrimitiveIndices, header.primitiveIndicesOffset, header.primitiveIndexBytes },
							 { Part::Textures, header.texturesOffset, header.textureCount },
							 { Part::MipLevels, header.mipLevelsOffset, header.mipLevelCount },
							 { Part::TexelData, header.texelDataOffset, header.texelDataBytes },
							 { Part::Materials, header.materialsOffset, header.materialCount },
							 { Part::StringTable, header.stringTableOffset, header.stringTableBytes } };
			for ( const CookMeshletDesc& from : view.meshlets() )
				out.meshlets.push_back( { { from.boundCenter[0], from.boundCenter[1], from.boundCenter[2] },
										  { from.coneAxis[0], from.coneAxis[1], from.coneAxis[2] },
										  from.boundRadius, from.coneCutoff, from.vertexCount, from.triangleCount } );
			return Answer::success( std::move( out ) );
		} )
		.sweep( "config.max_meshlet_triangles", 4, 256 );

	bind.at( "OrraMetal/Engine/Cooker/AssetValidator.hpp", "Asset package integrity errors and omission canaries" )
		.also( "OrraMetal/Engine/Cooker/AssetCooker.hpp" )
		.config<AssetValidatorConfig>()
		.input<Package>()
		.limit( "boneInfluences", 1, 16 )
		.limit( "groomStrandCount", 0, 4 )
		.limit( "skinWeightSum", 0., 2. )
		.limit( "normalLength", 0., 2. )
		.limit( "meshletRadiusScale", 0., 2. )
		.make( []( const Package& in, const AssetValidatorConfig& config ) { return packageOf( in, config ); } )
		.answer( []( const AssetPackage& package, const AssetValidatorConfig& config ) {
			const ValidationReport report = AssetValidator( config ).validatePackage( package );
			Report out{ report.passed, report.errorCount, report.warningCount, {} };
			for ( const ValidationIssue& each : report.issues )
				out.issues.push_back( { std::string( validationErrorCodeName( each.code ) ), each.severity, each.assetName,
										each.detail, each.elementIndex } );
			return out;
		} )
		// Each canary spoils one thing in a copy of the package. They are only run on a package that is sound.
		.answer( "canaries", []( const AssetPackage& package, const AssetValidatorConfig& config ) {
			const CanarySuiteReport suite = AssetValidator( config ).runOmissionCanarySuite( package );
			Canaries out{ suite.baselineValid, suite.allCaught(), suite.totalCanaries, suite.caughtCanaries, {} };
			for ( const CanaryCheckResult& each : suite.results )
				out.results.push_back( { each.canaryName, std::string( validationErrorCodeName( each.expectedCode ) ),
										 each.caught, each.totalErrorsReported } );
			return out;
		} )
		.sweep( "skinWeightSum", .98, 1.02 );
} };

} // namespace
