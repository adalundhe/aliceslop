// Geometry: cutting meshes up and making them lighter.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Geometry/MeshProcessor.hpp"
#include "Engine/Geometry/RuntimeProceduralGeometry.hpp"

using namespace engine::geometry;
namespace fx = engine::fx;

namespace {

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

// The places a block is broken around, in centimetres. The first eight are the engine test's.
constexpr simd_float3 sites[] = {
	{ -25.f, -20.f, 25.f }, { 25.f, -25.f, 25.f }, { -20.f, 25.f, 25.f }, { 25.f, 20.f, 25.f },	 { -25.f, -25.f, 75.f },
	{ 25.f, -20.f, 75.f },	{ -20.f, 25.f, 75.f }, { 25.f, 25.f, 75.f },  { 0.f, -15.f, 22.f },	 { -23.f, 15.f, 41.f },
	{ 23.f, -36.f, 59.f },	{ -34.f, -5.f, 78.f }, { 12.f, 26.f, 8.f },	  { -12.f, -26.f, 26.f }, { 34.f, 5.f, 44.f },
	{ -40.f, 36.f, 63.f },	{ 6.f, -43.f, 81.f },  { -17.f, -12.f, 11.f }, { 29.f, 19.f, 30.f },	 { -29.f, -32.f, 48.f },
	{ 17.f, -2.f, 67.f },	{ -6.f, 29.f, 85.f },  { 40.f, -22.f, 15.f },  { -43.f, 9.f, 33.f },
};

// Its block of stone, a metre each way.
struct Block {
	uint32_t seedCount = 8;
	simd_float3 halfCm{ 50.f, 50.f, 50.f };
	simd_float3 stressAxisScale{ 1.5f, 1.f, 1.f };
	float densityKgM3 = 2400.f;
};

struct Ball {
	uint32_t targetTriangles = 600, subdivisions = 4;
	float radiusCm = 50.f;
};

const orra::bench::Bound geometry{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Geometry/MeshProcessor.hpp", "Quadric edge-collapse simplification error" )
		.also( "OrraMetal/Engine/Geometry/RuntimeProceduralGeometry.hpp" )
		.config<MeshProcessorConfig>()
		.input<Ball>()
		.limit( "subdivisions", 0, 5 )
		.limit( "targetTriangles", 4, 20480 )
		.make( []( const Ball& in ) {
			return editable( procedural::makeIcoSphereMesh( {}, in.radiusCm, in.subdivisions ) );
		} )
		.answer( []( const EditableMesh& mesh, const Ball& in, const MeshProcessorConfig& config ) {
			const auto simple =
				simplifyQem( mesh, in.targetTriangles, std::numeric_limits<float>::infinity(), config );
			using Stats = fx::Result<QemSimplifyStats, MeshProcError>;
			return simple ? Stats::success( simple.value().stats ) : Stats::failure( simple.error() );
		} )
		.sweep( "targetTriangles", 20, 5120 );

	bind.at( "OrraMetal/Engine/Geometry/MeshProcessor.hpp", "Voronoi fracture into watertight chunks", "Fracture" )
		.config<MeshProcessorConfig>()
		.input<Block>()
		.limit( "seedCount", 1, 24 )
		.answer( []( const Block& in, const MeshProcessorConfig& config ) {
			const EditableMesh block = editable( procedural::makeBoxMesh(
				{ 0.f, 0.f, in.halfCm.z }, { in.halfCm.x, in.halfCm.y, in.halfCm.z } ) );
			return preFractureVoronoi( block, std::span( sites ).first( in.seedCount ), 1u, in.stressAxisScale,
									   in.densityKgM3, config );
		} )
		.sweep( "seedCount", 1, 24 );
} };

} // namespace
