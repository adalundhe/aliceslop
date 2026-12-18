// World: a mesh cut into clusters with coarser clusters above them, and the cut of them that a camera is given.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Geometry/RuntimeProceduralGeometry.hpp"
#include "Engine/World/ClusterLodDag.hpp"

#include <algorithm>

using namespace engine::world;

namespace {

// A ball of two materials, above and below, as the engine test's landmark has: a seam the simplifier must keep.
struct Ball {
	uint32_t subdivisions = 4;
	float radiusCm = 1200.f;
};

struct Source {
	std::vector<QemVertex> vertices;
	std::vector<QemTriangle> triangles;
};

[[nodiscard]] Source sourceOf( const Ball& in ) {
	const auto mesh = engine::geometry::procedural::makeIcoSphereMesh( {}, in.radiusCm, in.subdivisions );
	Source out;
	for ( const auto& from : mesh.vertices ) {
		QemVertex& vertex = out.vertices.emplace_back();
		vertex.posCm = { from.px, from.py, from.pz };
		vertex.normal = { from.nx, from.ny, from.nz };
		vertex.uv = { from.u, from.v };
		vertex.materialId = vertex.surfaceDomain = from.pz >= 0.f ? 1 : 2;
	}
	for ( size_t i = 0; i + 2 < mesh.indices.size(); i += 3 ) {
		// A triangle is of the material of its first corner, and is drawn in the main pass.
		const uint16_t material = out.vertices[mesh.indices[i]].materialId;
		out.triangles.push_back( { mesh.indices[i], mesh.indices[i + 1], mesh.indices[i + 2], material, material, 1u, 0u } );
	}
	return out;
}

// --- The hierarchy, and a camera's cut of it -----------------------------------------------------------

struct Options {
	bool generateVistaImpostor = true, lockOpenBoundaries = true, twoSided = false;
};

// A camera that looks at the ball from a distance, four metres up, as the engine's own test does.
struct Lens {
	float distanceCm = 8000.f, focalLengthMm = 50.f;
	simd_float2 viewportPx{ 1920.f, 1080.f };
	float errorThresholdPx = 1.f;
	DagPassKind pass = kDagPassMainCamera;
	bool frustumCull = true, coneCull = true, impostors = true;
	// How many of the streaming pages are in memory, from the first.
	uint32_t residentPages = 4096;
};

struct Built {
	ClusterDagAsset asset;
	DagInvariantReport invariants;
};

// A VisibleClusterDraw, by what somebody would look at.
struct Draw {
	uint32_t nodeIndex = 0, meshletIndex = 0, materialId = 0, lodDepth = 0;
	float projectedErrorPx = 0.f, crossFadeWeight = 0.f;
	bool impostor = false, residencyFallback = false;
};

struct Cut {
	uint32_t levelCount = 0, streamingPageCount = 0, leafTriangleCount = 0, leafVertexCount = 0;
	size_t nodeCount = 0, meshletCount = 0, vertexCount = 0, impostorCount = 0, totalGpuBytes = 0;
	DagInvariantReport invariants;
	DagTraversalStats traversal{};
	std::vector<Draw> draws;
};

// --- The simplifier -----------------------------------------------------------------------------------

struct Target {
	uint32_t targetTriangles = 320;
	bool lockOpenBoundaries = true, strictLockExteriorEdges = true, allowSmallShellCollapse = false;
};
struct Simplified {
	size_t vertexCount = 0, triangleCount = 0;
	float maxErrorCm = 0.f;
	uint32_t collapsesPerformed = 0, smallShellsCollapsed = 0, lockedBoundaryEdges = 0;
};

const orra::bench::Bound clusters{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/World/ClusterLodDag.hpp";
	bind.at( header, "Cluster hierarchy and its screen-error cut by camera distance" )
		.also( "OrraMetal/Engine/Geometry/RuntimeProceduralGeometry.hpp" )
		.config<ClusterLodDagConfig>()
		.input<Ball>()
		.input<Options>()
		.input<Lens>()
		.limit( "subdivisions", 0, 5 )
		.limit( "radiusCm", 10., 100000. )
		.limit( "distanceCm", 100., 2000000. )
		.limit( "focalLengthMm", 8., 800. )
		.limit( "viewportPx", 16., 8192. )
		.limit( "errorThresholdPx", 0., 64. )
		.make( []( const Ball& in, const Options& options, const ClusterLodDagConfig& config ) {
			const Source source = sourceOf( in );
			ClusterDagBuildOptions how;
			how.generateVistaImpostor = options.generateVistaImpostor;
			how.lockOpenBoundaries = options.lockOpenBoundaries;
			how.twoSided = options.twoSided;
			// On one thread: the engine builds the same hierarchy on one as on all of them.
			how.maxThreads = 1;
			Built made{ ClusterDagBuilder::build( source.vertices, source.triangles, config, how ), {} };
			made.invariants = made.asset.verifyInvariants( config.maxMeshletVertices, config.maxMeshletTriangles );
			return made;
		} )
		.answer( []( const Built& built, const Lens& lens, const ClusterLodDagConfig& config ) {
			const ClusterDagAsset& asset = built.asset;
			const DagCameraParams camera = DagCameraParams::lookAt( { -lens.distanceCm, 0.f, 400.f }, { 0.f, 0.f, 0.f },
																	lens.focalLengthMm, lens.viewportPx.x, lens.viewportPx.y );
			const uint32_t flags = ( lens.frustumCull ? uint32_t( kDagTraverseFrustumCull ) : 0u ) |
								   ( lens.coneCull ? uint32_t( kDagTraverseConeCull ) : 0u ) |
								   ( lens.impostors ? uint32_t( kDagTraverseEnableImpostors ) : 0u ) | kDagTraverseCrossFade;
			const DagTraversalUniforms uniforms = camera.makeTraversalUniforms( asset, config, { 0.f, 0.f, 0.f }, lens.pass,
																				lens.errorThresholdPx, 0u, flags );
			std::vector<uint32_t> resident( uniforms.pageBitWordCount, 0u );
			const uint32_t pages = std::min( lens.residentPages, uniforms.pageBitWordCount * 32u );
			for ( uint32_t page = 0; page < pages; ++page )
				resident[page >> 5u] |= 1u << ( page & 31u );
			const CpuDagTraversalResult told = ClusterDagBuilder::evaluateCpuReferenceTraversal( asset, uniforms, resident );
			Cut out{ asset.levelCount,	   asset.streamingPageCount, asset.leafTriangleCount, asset.leafVertexCount,
					 asset.nodes.size(),   asset.meshlets.size(),	 asset.vertices.size(),	  asset.impostors.size(),
					 asset.totalGpuBytes(), built.invariants,		 told.stats,			  {} };
			for ( const VisibleClusterDraw& each : told.draws )
				out.draws.push_back( { each.nodeIndex, each.meshletIndex, each.materialId, each.lodDepth, each.projectedErrorPx,
									   each.crossFadeWeight, ( each.drawFlags & kDagDrawImpostor ) != 0u,
									   ( each.drawFlags & kDagDrawResidencyFallback ) != 0u } );
			return out;
		} )
		.sweep( "distanceCm", 2000., 100000. );

	bind.at( header, "Quadric simplification with locked borders and material seams", "Simplify" )
		.also( "OrraMetal/Engine/Geometry/RuntimeProceduralGeometry.hpp" )
		.config<ClusterLodDagConfig>()
		.input<Ball>( Ball{ 3, 1200.f } )
		.input<Target>()
		.limit( "subdivisions", 0, 4 )
		.limit( "radiusCm", 10., 100000. )
		.limit( "targetTriangles", 0, 5120 )
		.make( []( const Ball& in ) { return sourceOf( in ); } )
		// The seam and crease penalties are the config's, as the builder hands them over.
		.answer( []( const Source& source, const Target& in, const ClusterLodDagConfig& config ) {
			QemSimplifyOptions how;
			how.targetTriangles = in.targetTriangles;
			how.lockOpenBoundaries = in.lockOpenBoundaries;
			how.strictLockExteriorEdges = in.strictLockExteriorEdges;
			how.allowSmallShellCollapse = in.allowSmallShellCollapse;
			how.uvSeamPenalty = config.qemUvSeamPenalty;
			how.materialSeamPenalty = config.qemMaterialSeamPenalty;
			how.normalCreasePenalty = config.qemNormalCreasePenalty;
			how.maxNormalFlipCos = config.qemMaxNormalFlipCos;
			const QemSimplifyResult told = QemSimplifier::simplify( source.vertices, source.triangles, how );
			return Simplified{ told.vertices.size(), told.triangles.size(), told.maxErrorCm, told.collapsesPerformed,
							   told.smallShellsCollapsed, told.lockedBoundaryEdges };
		} )
		.sweep( "targetTriangles", 20, 1280 );
} };

} // namespace
