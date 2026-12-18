// Physics: what touches what, where, how deep and when.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/Collision/Frontier/GpuCollisionPipeline.hpp"
#include "Engine/Physics/Collision/Frontier/SatManifoldClipper.hpp"
#include "Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp"

#include <random>

using namespace engine::physics::collision::frontier;
namespace rigid = engine::physics::rigid;

namespace {

constexpr float radPerDeg = float( M_PI ) / 180.f;

[[nodiscard]] V4 turned( simd_float3 axis, float angleDeg ) {
	return simd_quaternion( angleDeg * radPerDeg, axis ).vector;
}

// Points spread evenly over a ball, as the engine's test makes its hulls.
[[nodiscard]] std::vector<V3> ballPoints( uint32_t points, float radiusCm ) {
	std::vector<V3> out;
	const float golden = float( M_PI ) * ( 3.f - std::sqrt( 5.f ) );
	for ( uint32_t i = 0; i < points; ++i ) {
		const float y = 1.f - 2.f * float( i ) / float( points - 1 ), around = std::sqrt( std::max( 0.f, 1.f - y * y ) );
		out.push_back( V3{ std::cos( golden * float( i ) ) * around, y, std::sin( golden * float( i ) ) * around } * radiusCm );
	}
	return out;
}

// --- Debris ------------------------------------------------------------------------------------------

// The engine test's mixed cloud of spheres, boxes and capsules, made small and as dense as it is there.
struct Debris {
	uint32_t bodies = 72, seed = 7;
	float cloudSizeCm = 80.f, minRadiusCm = 4.f, maxRadiusCm = 11.f;
};

struct Cloud {
	std::vector<GpuColliderProxy> proxies;
};

// GpuContactPair, unpacked.
struct Touch {
	uint32_t bodyA = 0, bodyB = 0;
	simd_float3 pointCm{};
	float depthCm = 0.f;
	simd_float3 normal{};
};

struct Contacts {
	std::vector<Touch> contacts;
	uint32_t hashTableBits = 0;
	float cellSizeCm = 0.f, maxNormalCellRadiusCm = 0.f;
};

// What the kernels count and the host reads back.
struct Counted {
	uint32_t oversizedOverflowCount = 0, candidateOverflowCount = 0, contactOverflowCount = 20000;
};

struct Footprint {
	GpuCollisionMemoryFootprint footprint{};
	GpuCollisionOverflowReport overflow{};
	// The same after the host has grown its buffers for a second dispatch.
	GpuCollisionMemoryFootprint grown{};
};

// --- Manifolds ---------------------------------------------------------------------------------------

// One box on another, as in the engine's test: sunk a centimetre in, and turned about the upright.
struct Boxes {
	simd_float3 halfACm{ 30.f, 30.f, 10.f }, posACm{ 0.f, 0.f, 19.f };
	float yawDeg = 45.f, tiltDeg = 0.f;
	simd_float3 halfBCm{ 30.f, 30.f, 10.f };
};

struct Hulls {
	uint32_t vertices = 32;
	float radiusCm = 20.f;
};
struct Apart {
	simd_float3 posACm{ 34.f, 1.f, -.5f }, rotationRad{ .3f, .5f, .2f };
};
struct TwoHulls {
	FrontierConvexHull a, b;
};
struct HullContact {
	SatManifold manifold;
	SatStats stats{};
	uint64_t hullVertices = 0, hullFaces = 0, hullEdges = 0;
};

// --- Motion ------------------------------------------------------------------------------------------

// A blade that turns where it is, and a rod in its way.
struct Blade {
	simd_float3 bladeHalfCm{ 60.f, 2.f, 1.f }, angularVelRadS{ 0.f, 0.f, 40.f }, linearVelCmS{};
	float rodRadiusCm = 1.f, rodHalfHeightCm = 25.f;
	simd_float3 rodPosCm{ 35.355f, 35.355f, 0.f };
	float dtS = .05f;
};
struct Swept {
	ScrewCcdResult screw{}, linearOnly{};
};

// A walk up two stairs, along a wall that stands at an angle.
struct Walk {
	simd_float3 velocityCmS{ 400.f, 0.f, 0.f };
	float stairHeightCm = 18.f, wallYawDeg = 30.f;
	float radiusCm = 25.f, halfHeightCm = 40.f;
};
struct Walker {
	SceneQueryWorld world;
	CharacterMoveWorkspace space;
	CharacterCapsule capsule{};
	CharacterMoveResult last{};
	std::vector<std::pair<simd_float3, simd_float3>> solids;
	V4 wallRotation = rigid::identity;

	explicit Walker( const ScrewCcdAndSceneQueriesConfig& config ) : world( config ), space( config ) {}
	void solid( simd_float3 atCm, simd_float3 halfCm, V4 rotation = rigid::identity ) {
		solids.emplace_back( atCm, halfCm );
		world.addBox( solids.size(), atCm, rotation, halfCm );
	}
};

// The engine test's archway: two pillars and a lintel, two metres wide, with a way through of a metre.
struct Arch {
	float openingCm = 100.f, pillarCm = 50.f, depthCm = 60.f, openingHeightCm = 180.f, lintelCm = 60.f;
};
struct ArchMesh {
	std::vector<V3> vertices;
	std::vector<MeshTriangle> triangles;

	void box( V3 low, V3 high ) {
		const uint32_t first = uint32_t( vertices.size() );
		for ( const float z : { low.z, high.z } ) {
			vertices.push_back( V3{ low.x, low.y, z } );
			vertices.push_back( V3{ high.x, low.y, z } );
			vertices.push_back( V3{ high.x, high.y, z } );
			vertices.push_back( V3{ low.x, high.y, z } );
		}
		for ( const auto& [a, b, c, d] : std::initializer_list<std::array<uint32_t, 4>>{
				  { 0, 3, 2, 1 }, { 4, 5, 6, 7 }, { 0, 1, 5, 4 }, { 2, 3, 7, 6 }, { 0, 4, 7, 3 }, { 1, 2, 6, 5 } } ) {
			triangles.push_back( { first + a, first + b, first + c } );
			triangles.push_back( { first + a, first + c, first + d } );
		}
	}
};
struct Piece {
	simd_float3 centroidCm{}, localMinCm{}, localMaxCm{};
	float volumeCm3 = 0.f, innerMarginCm = 0.f;
	std::vector<V3> vertices;
};
struct Pieces {
	std::vector<Piece> hulls;
	uint32_t solidVoxelCount = 0;
	float voxelSizeCm = 0.f, maxResidualConcavity = 0.f;
	// A ball of 20 cm radius sent through the opening, and how far it came.
	bool openingBlocked = false;
	float openingT = 1.f;
};

const orra::bench::Bound collision{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/Collision/Frontier/GpuCollisionPipeline.hpp",
			 "Debris contacts by the pipeline's CPU reference" )
		.config<GpuCollisionPipelineConfig>()
		.input<Debris>()
		.limit( "bodies", 2, 160 )
		.limit( "cloudSizeCm", 20., 400. )
		.limit( "minRadiusCm", 1., 16. )
		.limit( "maxRadiusCm", 1., 40. )
		.make( []( const Debris& in ) {
			Cloud made;
			std::mt19937 random( in.seed );
			const auto between = [&]( float low, float high ) {
				return low + ( high - low ) * float( random() ) / float( std::mt19937::max() );
			};
			for ( uint32_t i = 0; i < in.bodies; ++i ) {
				const float half = in.cloudSizeCm / 2.f, size = between( in.minRadiusCm, in.maxRadiusCm );
				const V3 at{ between( -half, half ), between( -half, half ), between( -half, half ) };
				const V4 rotation = turned( simd_normalize( V3{ between( -1.f, 1.f ), between( -1.f, 1.f ), 1.01f } ), between( 0.f, 360.f ) );
				// A box and a capsule take their halves so that each is about as large as a ball would be.
				made.proxies.push_back( i % 3 == 0	 ? makeGpuSphereProxy( at, size )
										: i % 3 == 1 ? makeGpuBoxProxy( at, rotation, V3{ size, size, size } * .6f )
													 : makeGpuCapsuleProxy( at, rotation, size * .4f, size * .6f ) );
			}
			return made;
		} )
		.answer( []( const Cloud& cloud, const GpuCollisionPipelineConfig& config ) {
			const GpuCollisionParams params = makeGpuCollisionParams( config, uint32_t( cloud.proxies.size() ) );
			std::vector<GpuContactPair> found;
			computeCpuReferenceContacts( cloud.proxies, params, found );
			Contacts out{ {}, params.hashTableBits, params.cellSizeCm, params.maxNormalCellRadiusCm };
			for ( const GpuContactPair& each : found )
				out.contacts.push_back( { each.bodyA, each.bodyB, { each.pointX, each.pointY, each.pointZ }, each.depthCm,
										  gpu_detail::unpackNormalSnorm16( each.normalMeta ) } );
			return out;
		} )
		.sweep( "cloudSizeCm", 40., 240. );

	bind.at( "OrraMetal/Engine/Physics/Collision/Frontier/GpuCollisionPipeline.hpp",
			 "VRAM footprint and buffer growth on overflow", "Memory" )
		.config<GpuCollisionPipelineConfig>()
		.input<Counted>()
		.limit( "oversizedOverflowCount", 0, 100000 )
		.limit( "candidateOverflowCount", 0, 1000000 )
		.limit( "contactOverflowCount", 0, 1000000 )
		.answer( []( const Counted& in, const GpuCollisionPipelineConfig& config ) {
			GpuCollisionCounters counters{};
			counters.oversizedOverflowCount = in.oversizedOverflowCount;
			counters.candidateOverflowCount = in.candidateOverflowCount;
			counters.contactOverflowCount = in.contactOverflowCount;
			GpuCollisionPipelineConfig grown = config;
			GpuCollisionParams params = makeGpuCollisionParams( config, config.maxBodies );
			(void)growGpuCollisionConfigOnOverflow( counters, grown, params );
			return Footprint{ computeGpuCollisionMemoryFootprint( config ), evaluateGpuCollisionOverflow( counters, config ),
							  computeGpuCollisionMemoryFootprint( grown ) };
		} )
		.sweep( "config.max_bodies", 4096, 262144 );

	bind.at( "OrraMetal/Engine/Physics/Collision/Frontier/SatManifoldClipper.hpp",
			 "Box contact manifold by separating axes and clipping" )
		.config<SatManifoldClipperConfig>()
		.input<Boxes>()
		.limit( "yawDeg", -180., 180. )
		.limit( "tiltDeg", -90., 90. )
		.limit( "halfACm", .5, 200. )
		.limit( "halfBCm", .5, 200. )
		.make( []( const SatManifoldClipperConfig& config ) { return SatWorkspace( config ); } )
		// The clipper works in what it is handed, so a call has a copy of its own.
		.answer( []( SatWorkspace space, const SatManifoldClipperConfig& config, const Boxes& in ) {
			SatManifold out;
			const V4 rotation = simd_mul( simd_quaternion( in.yawDeg * radPerDeg, V3{ 0.f, 0.f, 1.f } ),
										  simd_quaternion( in.tiltDeg * radPerDeg, V3{ 0.f, 1.f, 0.f } ) )
									.vector;
			collideBoxBox( in.halfACm, Transform{ in.posACm, rotation }, in.halfBCm, Transform{ {}, rigid::identity },
						   config, space, out );
			return out;
		} )
		.figure( []( const Boxes& in ) {
			const V4 rotation = simd_mul( simd_quaternion( in.yawDeg * radPerDeg, V3{ 0.f, 0.f, 1.f } ),
										  simd_quaternion( in.tiltDeg * radPerDeg, V3{ 0.f, 1.f, 0.f } ) )
									.vector;
			orra::bench::Solids out;
			out.box( {}, in.halfBCm, rigid::identity, false ).box( in.posACm, in.halfACm, rotation );
			return out;
		} )
		// From five centimetres in to five clear of the lower box: contact ends where its top is.
		.sweep( "posACm.z", 15., 25. );

	bind.at( "OrraMetal/Engine/Physics/Collision/Frontier/SatManifoldClipper.hpp",
			 "Convex hull contact and Gauss-map edge pruning", "Hulls" )
		.config<SatManifoldClipperConfig>()
		.input<Hulls>()
		.input<Apart>()
		.limit( "vertices", 8, 96 )
		.limit( "radiusCm", 1., 200. )
		.make( []( const SatManifoldClipperConfig& config, const Hulls& in ) {
			TwoHulls made;
			const std::vector<V3> points = ballPoints( in.vertices, in.radiusCm );
			if ( !made.a.buildFromPoints( points, config ) || !made.b.buildFromPoints( points, config ) )
				throw std::runtime_error( "buildFromPoints made no hull of these points" );
			return made;
		} )
		.answer( []( const TwoHulls& hulls, const SatManifoldClipperConfig& config, const Apart& in ) {
			HullContact out;
			SatWorkspace space( config );
			collideConvexHullConvexHull( hulls.a, Transform{ in.posACm, ScrewMotion::axisAngleQuat( in.rotationRad ) }, hulls.b,
										 Transform{ {}, rigid::identity }, config, space, out.manifold, &out.stats );
			out.hullVertices = hulls.a.vertices.size();
			out.hullFaces = hulls.a.faces.size();
			out.hullEdges = hulls.a.uniqueEdges.size();
			return out;
		} )
		.sweep( "posACm.x", 24., 44. );

	bind.at( "OrraMetal/Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp",
			 "Time of impact of a spinning blade" )
		.config<ScrewCcdAndSceneQueriesConfig>()
		.input<Blade>()
		.limit( "dtS", .001, .2 )
		.limit( "rodRadiusCm", .1, 50. )
		.limit( "bladeHalfCm", .1, 200. )
		.answer( []( const Blade& in, const ScrewCcdAndSceneQueriesConfig& config ) {
			const ConvexShape blade = ConvexShape::makeBox( in.bladeHalfCm );
			const ConvexShape rod = ConvexShape::makeCapsule( in.rodRadiusCm, in.rodHalfHeightCm, V3{ 0.f, 0.f, 1.f } );
			const ScrewMotion moving{ Transform{ {}, rigid::identity }, in.linearVelCmS, in.angularVelRadS };
			const ScrewMotion still{ Transform{ in.rodPosCm, rigid::identity }, {}, {} };
			return Swept{ sweepScrewCcd( blade, moving, rod, still, in.dtS, config ),
						  sweepLinearOnlyCcd( blade, moving, rod, still, in.dtS, config ) };
		} )
		.sweep( "angularVelRadS.z", 0., 100. );

	bind.at( "OrraMetal/Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp",
			 "Character collide-and-slide over stairs and a wall", "Character" )
		.config<ScrewCcdAndSceneQueriesConfig>()
		.input<Walk>()
		.limit( "stairHeightCm", 1., 60. )
		.limit( "wallYawDeg", 0., 80. )
		.limit( "radiusCm", 5., 60. )
		.limit( "halfHeightCm", 5., 120. )
		.make( []( const ScrewCcdAndSceneQueriesConfig& config, const Walk& in ) {
			Walker made( config );
			made.solid( { 250.f, 0.f, -10.f }, { 500.f, 400.f, 10.f } );
			made.solid( { 350.f, 0.f, in.stairHeightCm / 2.f }, { 200.f, 400.f, in.stairHeightCm / 2.f } );
			made.solid( { 400.f, 0.f, in.stairHeightCm * 1.5f }, { 150.f, 400.f, in.stairHeightCm / 2.f } );
			made.wallRotation = turned( V3{ 0.f, 0.f, 1.f }, -in.wallYawDeg );
			made.solid( { 460.f, 0.f, 100.f }, { 10.f, 500.f, 200.f }, made.wallRotation );
			made.world.rebuildSpatialIndex();
			made.capsule.radiusCm = in.radiusCm;
			made.capsule.halfHeightCm = in.halfHeightCm;
			made.capsule.centerCm = { 0.f, 0.f, in.radiusCm + in.halfHeightCm + config.characterSkinWidthCm };
			made.last.grounded = true;
			return made;
		} )
		.step( []( Walker& walker, const Walk& in, float dt ) {
			walker.last = walker.world.moveCharacterCapsule( walker.capsule, in.velocityCmS * dt, walker.last.grounded, walker.space );
			walker.capsule.centerCm = walker.last.finalCenterCm;
			return walker.last;
		} )
		.figure( []( const Walker& walker ) {
			orra::bench::Solids out;
			for ( size_t i = 0; i < walker.solids.size(); ++i )
				out.box( walker.solids[i].first, walker.solids[i].second,
						 i + 1 == walker.solids.size() ? walker.wallRotation : rigid::identity, false );
			const CharacterCapsule& capsule = walker.capsule;
			out.box( capsule.centerCm, { capsule.radiusCm, capsule.radiusCm, capsule.radiusCm + capsule.halfHeightCm } );
			return out;
		} )
		.during( 2., 60. );

	bind.at( "OrraMetal/Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp",
			 "V-HACD decomposition of a concave archway", "Decomposition" )
		.config<ScrewCcdAndSceneQueriesConfig>()
		.input<Arch>()
		.limit( "openingCm", 10., 400. )
		.limit( "pillarCm", 10., 200. )
		.limit( "depthCm", 10., 200. )
		.limit( "openingHeightCm", 10., 400. )
		.limit( "lintelCm", 10., 200. )
		.make( []( const Arch& in ) {
			ArchMesh made;
			const float wide = in.openingCm + 2.f * in.pillarCm, high = in.openingHeightCm + in.lintelCm;
			made.box( { 0.f, 0.f, 0.f }, { in.pillarCm, in.depthCm, in.openingHeightCm } );
			made.box( { wide - in.pillarCm, 0.f, 0.f }, { wide, in.depthCm, in.openingHeightCm } );
			made.box( { 0.f, 0.f, in.openingHeightCm }, { wide, in.depthCm, high } );
			return made;
		} )
		.answer( []( const ArchMesh& arch, const ScrewCcdAndSceneQueriesConfig& config, const Arch& in ) {
			VhacdResult found = VhacdDecomposer::decompose( arch.vertices, arch.triangles, config );
			Pieces out{ {}, found.solidVoxelCount, found.voxelSizeCm, found.maxResidualConcavity, false, 1.f };
			SceneQueryWorld world( config );
			for ( size_t i = 0; i < found.hulls.size(); ++i ) {
				const FrontierConvexHull& hull = found.hulls[i];
				out.hulls.push_back( { hull.centroidCm, hull.localMinCm, hull.localMaxCm, hull.volumeCm3,
									   i < found.appliedInnerMarginsCm.size() ? found.appliedInnerMarginsCm[i] : 0.f, hull.vertices } );
				world.addConvexHull( i + 1, {}, rigid::identity, hull );
			}
			world.rebuildSpatialIndex();
			const SceneQueryHit hit =
				world.sphereCastClosest( { in.pillarCm + in.openingCm / 2.f, -50.f, in.openingHeightCm / 2.f }, 20.f,
										 { 0.f, in.depthCm + 100.f, 0.f } );
			out.openingBlocked = hit.hit;
			out.openingT = hit.t;
			return out;
		} )
		.sweep( "config.vhacd_max_convex_hulls", 1, 12 );
} };

} // namespace
