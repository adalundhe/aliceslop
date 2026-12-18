// Physics: what floats and how it rights itself, and floors and craters without false edges.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/Rigid/Frontier/MeshSdfBuoyancyCollider.hpp"

using namespace engine::physics::rigid::frontier;
using engine::core::V3;
using engine::core::V4;

namespace {

// The engine test's wooden hull, two metres by 1.6 by 0.8, heeled over as it is there. The first chart lowers it
// from clear of the water to wholly under it.
struct Hull {
	simd_float3 halfExtentsM{ 1.f, .8f, .4f }, posM{};
	float rollDeg = 22.f, pitchDeg = 0.f;
	simd_float3 velMps{}, angVelRadS{}, comLocalM{};
	float timeS = 0.f;
};

// A ball on a floor of two triangles to the metre, where every seam is one a ball could trip over.
struct Rolling {
	simd_float3 centreM{ 5.02f, 0.f, .248f };
	float radiusM = .25f;
};
struct Floor {
	ActiveEdgeTriMesh mesh;
};
struct Touched {
	uint32_t contacts = 0;
	simd_float3 normal{};
	float depthM = 0.f;
};
struct Seam {
	Touched clamped{}, unclamped{};
	std::vector<MeshContactPoint> contacts;
	uint64_t triangles = 0, bvhNodes = 0, memoryBytes = 0;
};

// The engine test's ground with a bowl blown out of it, under a ceiling.
struct Crater {
	float craterRadiusM = 1.5f, voxelSizeM = .2f, ceilingM = 2.2f;
};
struct Ball {
	simd_float3 centreM{ .7f, 0.f, -.9f };
	float radiusM = .25f;
};
struct Ground {
	float distanceM = 0.f;
	simd_float3 gradient{};
	uint64_t memoryBytes = 0;
	std::vector<SdfContactPoint> contacts;
};

[[nodiscard]] Touched firstOf( const MeshContactManifold& found ) {
	return found.count ? Touched{ found.count, found[0].normal, found[0].depthM } : Touched{};
}

const orra::bench::Bound rigid{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/Rigid/Frontier/MeshSdfBuoyancyCollider.hpp", "Buoyancy, righting torque and drag of a hull" )
		.config<MeshSdfBuoyancyColliderConfig>()
		.input<Hull>()
		.input<DynamicWaveField>( "water" )
		.limit( "halfExtentsM", .05, 20. )
		.limit( "posM", -20., 20. )
		.limit( "rollDeg", -180., 180. )
		.limit( "pitchDeg", -180., 180. )
		.limit( "water.waveAmplitudeM", 0., 3. )
		.answer( []( const Hull& in, const DynamicWaveField& water, const MeshSdfBuoyancyColliderConfig& config ) {
			constexpr float radPerDeg = float( M_PI ) / 180.f;
			const V4 rotation = simd_mul( simd_quaternion( in.pitchDeg * radPerDeg, V3{ 0.f, 1.f, 0.f } ),
										  simd_quaternion( in.rollDeg * radPerDeg, V3{ 1.f, 0.f, 0.f } ) )
									.vector;
			return computePolyhedralBuoyancy( PolyhedronHull::makeBox( in.halfExtentsM ), in.posM, rotation, in.velMps, in.angVelRadS,
											  in.comLocalM, water, in.timeS, config );
		} )
		.sweep( "posM.z", -.7, .7 );

	bind.at( "OrraMetal/Engine/Physics/Rigid/Frontier/MeshSdfBuoyancyCollider.hpp", "Ghost collisions on seams, clamped and not", "Mesh" )
		.config<MeshSdfBuoyancyColliderConfig>()
		.input<Rolling>()
		.limit( "centreM", -3., 20. )
		.limit( "radiusM", .05, 2. )
		.make( []( const MeshSdfBuoyancyColliderConfig& config ) {
			std::vector<V3> vertices;
			std::vector<uint32_t> indices;
			for ( uint32_t i = 0; i <= 20; ++i ) {
				vertices.push_back( V3{ float( i ), -2.f, 0.f } );
				vertices.push_back( V3{ float( i ), 2.f, 0.f } );
			}
			for ( uint32_t i = 0; i < 40; i += 2 )
				for ( const uint32_t each : { i, i + 2, i + 3, i, i + 3, i + 1 } )
					indices.push_back( each );
			Floor made{ ActiveEdgeTriMesh( config ) };
			made.mesh.cook( vertices, indices );
			return made;
		} )
		.answer( []( const Floor& floor, const Rolling& in ) {
			const MeshContactManifold clamped = floor.mesh.collideSphere( in.centreM, in.radiusM, true );
			Seam out{ firstOf( clamped ), firstOf( floor.mesh.collideSphere( in.centreM, in.radiusM, false ) ), {},
					  floor.mesh.triangleCount(), floor.mesh.bvhNodeCount(), floor.mesh.activeMemoryBytes() };
			for ( uint32_t i = 0; i < clamped.count; ++i )
				out.contacts.push_back( clamped[i] );
			return out;
		} )
		.sweep( "centreM.x", 4.5, 6.5 );

	bind.at( "OrraMetal/Engine/Physics/Rigid/Frontier/MeshSdfBuoyancyCollider.hpp", "Ball in a carved crater, by distance field", "Crater" )
		.config<MeshSdfBuoyancyColliderConfig>()
		.input<Crater>()
		.input<Ball>()
		.limit( "craterRadiusM", 0., 3. )
		.limit( "voxelSizeM", .1, .5 )
		.limit( "ceilingM", .5, 3.5 )
		.limit( "centreM", -4., 4. )
		.limit( "radiusM", .05, 1. )
		.make( []( const MeshSdfBuoyancyColliderConfig& config, const Crater& in ) {
			VolumetricSdfField made( config );
			const uint32_t side = uint32_t( std::lround( 8.f / in.voxelSizeM ) ) + 1, high = uint32_t( std::lround( 7.f / in.voxelSizeM ) ) + 1;
			made.allocate( { -4.f, -4.f, -3.f }, in.voxelSizeM, side, side, high );
			made.fillPlane( 0.f );
			made.unionBox( { -3.f, -3.f, in.ceilingM }, { 3.f, 3.f, in.ceilingM + .8f } );
			made.carveSphere( { 0.f, 0.f, 0.f }, in.craterRadiusM );
			return made;
		} )
		.answer( []( const VolumetricSdfField& field, const Ball& in ) {
			Ground out;
			field.sampleDistanceAndGradient( in.centreM, out.distanceM, out.gradient );
			out.memoryBytes = field.memoryBytes();
			const SdfContactManifold found = field.collideSphere( in.centreM, in.radiusM );
			for ( uint32_t i = 0; i < found.count; ++i )
				out.contacts.push_back( found[i] );
			return out;
		} )
		.sweep( "centreM.x", -3., 3. );
} };

} // namespace
