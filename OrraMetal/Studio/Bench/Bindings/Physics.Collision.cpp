// Physics: which shapes touch, where, how deep and when.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Physics/Collision/GjkEpa.hpp"
#include "Engine/Physics/Collision/QBVH4.hpp"
#include "Engine/Physics/Collision/RigidGeometry.hpp"
#include "Engine/Physics/Collision/StaticQBVH4.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>
#include <vector>

using namespace engine::physics;
using namespace engine::physics::collision;
using orra::bench::Figure;

namespace {

constexpr float radPerDeg = std::numbers::pi_v<float> / 180.f;

// --- GjkEpa --------------------------------------------------------------------------------------------

// The engine's shapes by the numbers they are made from. A sphere takes x for its radius, a capsule x for its
// radius and y for half its height, and a hull is the crystal of the engine's own test made this large: the
// corners of a box, and six points half as far out again.
[[nodiscard]] ConvexShape shapeOf( ConvexKind kind, V3 halfCm, const GjkEpaConfig& config ) {
	switch ( kind ) {
		case ConvexKind::Sphere:
			return ConvexShape::makeSphere( halfCm.x );
		case ConvexKind::DynamicCapsule:
			return ConvexShape::makeCapsule( halfCm.x, halfCm.y );
		case ConvexKind::ConvexHull: {
			std::vector<V3> corners;
			for ( const float x : { -1.f, 1.f } )
				for ( const float y : { -1.f, 1.f } )
					for ( const float z : { -1.f, 1.f } )
						corners.push_back( V3{ x, y, z } * halfCm );
			for ( const float side : { 1.5f, -1.5f } ) {
				corners.push_back( V3{ side * halfCm.x, 0.f, 0.f } );
				corners.push_back( V3{ 0.f, side * halfCm.y, 0.f } );
				corners.push_back( V3{ 0.f, 0.f, side * halfCm.z } );
			}
			return ConvexShape::makeHull( corners, config );
		}
		default:
			return ConvexShape::makeBox( halfCm );
	}
}

// The rotation is about its own direction, as many degrees as it is long.
struct Convex {
	ConvexKind kind = ConvexKind::Box;
	V3 halfExtentsCm{ 10.f, 10.f, 10.f };
	V3 posCm{};
	V3 rotationDeg{};

	[[nodiscard]] Transform placed() const { return { posCm, rotate( rigid::identity, rotationDeg * radPerDeg ) }; }
};

struct ConvexPair {
	Convex a{ ConvexKind::DynamicCapsule, { 6.f, 8.f, 6.f }, { 17.f, 4.f, 0.f }, { 0.f, 60.f, 0.f } };
	Convex b{};
};

// How far a shape reaches each way across the ground, as the solver asks it: its outline from above.
[[nodiscard]] std::vector<orra::bench::Point> outline( const ConvexShape& shape, const Transform& at ) {
	std::vector<orra::bench::Point> out;
	uint32_t hint = 0;
	for ( int i = 0; i < 96; ++i ) {
		const float angle = float( i ) * 2.f * std::numbers::pi_v<float> / 96.f;
		const V3 far = shape.supportWorld( at, { std::cos( angle ), std::sin( angle ), 0.f }, hint );
		out.push_back( { far.x, far.y } );
	}
	return out;
}

// A shape on its way past a fixed one. The engine's own test: 43 cm to the wall.
struct Shot {
	ConvexKind kind = ConvexKind::Sphere;
	V3 halfExtentsCm{ 2.f, 8.f, 2.f };
	V3 startCm{ -50.f, 0.f, 0.f }, endCm{ 50.f, 0.f, 0.f };
	V3 turnDeg{};
	V3 wallHalfCm{ 5.f, 50.f, 50.f };
};

struct Substance {
	ConvexKind kind = ConvexKind::DynamicCapsule;
	V3 halfExtentsCm{ 10.f, 20.f, 10.f };
	float densityKgM3 = 1000.f;
};

// Its moments about the three axes through its centre of mass.
struct Mass {
	float massKg = 0.f, volumeM3 = 0.f;
	V3 comCm{}, inertiaKgM2{};
};

// --- RigidGeometry ---------------------------------------------------------------------------------------

// A rigid::Collider, as much of it as its contact geometry reads. A half spine makes a rounded rod of a sphere.
struct Solid {
	rigid::Geometry kind = rigid::Geometry::Box;
	V3 halfCm{ 10.f, 10.f, 10.f };
	V3 positionCm{};
	V3 rotationDeg{};
	float halfSpineCm = 0.f;

	[[nodiscard]] Frame placed() const {
		const rigid::Shape shape{ kind, kind == rigid::Geometry::Sphere ? V3( halfCm.x ) : halfCm };
		validate( shape );
		return frame( positionCm, shape, rotate( rigid::identity, rotationDeg * radPerDeg ), halfSpineCm );
	}
};

// A box tipping over the edge of a slab.
struct SolidPair {
	Solid a{ rigid::Geometry::Box, { 12.f, 12.f, 6.f }, { 0.f, 0.f, 11.5f }, { 0.f, 8.f, 0.f } };
	Solid b{ rigid::Geometry::Box, { 40.f, 40.f, 5.f } };
};

struct ContactPoint {
	V3 posCm{};
	float depthCm = 0.f;
};

// The gap is along the normal, from B into A. A feature of 0 to 2 is a face of A, 3 to 5 one of B, 6 to 14 a pair
// of edges, and below 0 a round shape.
struct ContactPatch {
	float gapCm = 0.f;
	V3 normal{};
	int feature = 0;
	std::vector<ContactPoint> points;
};

// A long box thrown past a post, turning.
struct Throw {
	V3 halfCm{ 60.f, 3.f, 2.f };
	V3 startCm{ 0.f, -40.f, 0.f }, velocityMps{ 0.f, 12.f, 0.f };
	V3 angularRadS{ 0.f, 0.f, 20.f };
	V3 postCm{ 45.f, 0.f, 0.f };
	float postRadiusCm = 4.f;
	float seconds = .1f;
};

// When it arrives, as a share of the time it is given, and against what.
struct Arrival {
	bool hit = false;
	float share01 = 1.f, gapCm = 0.f;
	V3 normal{}, boxCm{};
};

// --- The broadphase --------------------------------------------------------------------------------------

// Bodies dropped into a cube of this size. The same seed is the same heap.
struct Heap {
	uint32_t bodies = 160, seed = 20260401;
	float sideCm = 400.f;
	V3 halfCm{ 12.f, 12.f, 12.f };
};

struct Candidate {
	uint64_t a = 0, b = 0;
};

struct Broadphase {
	QBVH4 tree;
	std::vector<rigid::Body> bodies;

	Broadphase( const Qbvh4Config& config, uint32_t count ) : tree( config ), bodies( count ) {}
};

struct Candidates {
	std::vector<Candidate> pairs;
	uint64_t rebuilds = 0, refits = 0;
};

// A ground full of blocks to look through, with a clearing in the middle.
struct Blocks {
	uint32_t blocks = 512, seed = 20260401;
	float reachCm = 4000.f, clearingCm = 300.f, halfCm = 90.f;
};

struct Look {
	float yawDeg = 30.f, pitchDeg = 0.f, radiusCm = 0.f, maxDistanceCm = 4000.f;
	V3 originCm{ 0.f, 0.f, 60.f };
	// Off, every block along the ray is told, and not only each one nearer than the last.
	bool nearestOnly = true;
};

// What was seen, in the order the tree handed it over.
struct Hit {
	uint64_t id = 0;
	float tEnter = 0.f, tExit = 0.f;
	V3 minCm{}, maxCm{};
};

struct Seen {
	float nearestCm = 0.f;
	std::vector<Hit> hits;
	size_t nodeCount = 0, leafCount = 0;
};

struct District {
	StaticQBVH4 tree;
	std::vector<BroadphaseBody> leaves;
};

const orra::bench::Bound collision{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/Collision/GjkEpa.hpp", "Convex pair distance, penetration depth and contact normal" )
		.config<GjkEpaConfig>()
		.input<ConvexPair>()
		.limit( "a.halfExtentsCm", .5, 60. )
		.limit( "b.halfExtentsCm", .5, 60. )
		.limit( "a.posCm", -60., 60. )
		.limit( "b.posCm", -60., 60. )
		.limit( "a.rotationDeg", -180., 180. )
		.limit( "b.rotationDeg", -180., 180. )
		.answer( []( const ConvexPair& in, const GjkEpaConfig& config ) {
			return gjkEpaCollide( shapeOf( in.a.kind, in.a.halfExtentsCm, config ), in.a.placed(),
								  shapeOf( in.b.kind, in.b.halfExtentsCm, config ), in.b.placed(), config );
		} )
		.figure( []( const ConvexPair& in, const GjkEpaConfig& config ) {
			const ConvexShape a = shapeOf( in.a.kind, in.a.halfExtentsCm, config );
			const ConvexShape b = shapeOf( in.b.kind, in.b.halfExtentsCm, config );
			const NarrowphaseContact contact = gjkEpaCollide( a, in.a.placed(), b, in.b.placed(), config );
			Figure out( "cm" );
			out.area( "first", outline( a, in.a.placed() ), "A" ).area( "second", outline( b, in.b.placed() ), "B" );
			out.line( "third", { { contact.pointACm.x, contact.pointACm.y }, { contact.pointBCm.x, contact.pointBCm.y } } );
			out.dot( "first", { contact.pointACm.x, contact.pointACm.y }, "pointA" );
			out.dot( "second", { contact.pointBCm.x, contact.pointBCm.y }, "pointB" );
			return out;
		} )
		.sweep( "a.posCm.x", -40., 40. );

	bind.at( "OrraMetal/Engine/Physics/Collision/GjkEpa.hpp", "Swept time of impact by conservative advancement", "Cast" )
		.config<GjkEpaConfig>()
		.input<Shot>()
		.limit( "halfExtentsCm", .5, 60. )
		.limit( "wallHalfCm", .1, 100. )
		.limit( "turnDeg", -179., 179. )
		.answer( []( const Shot& in, const GjkEpaConfig& config ) {
			const Transform still{};
			return gjkCast( shapeOf( in.kind, in.halfExtentsCm, config ), { in.startCm, rigid::identity },
							{ in.endCm, rotate( rigid::identity, in.turnDeg * radPerDeg ) },
							ConvexShape::makeBox( in.wallHalfCm ), still, still, config );
		} )
		.sweep( "endCm.x", -40., 150. );

	bind.at( "OrraMetal/Engine/Physics/Collision/GjkEpa.hpp", "Mass and inertia tensor by convex shape", "Mass" )
		.config<GjkEpaConfig>()
		.input<Substance>()
		.limit( "halfExtentsCm", .5, 200. )
		.limit( "densityKgM3", 1., 20000. )
		.answer( []( const Substance& in, const GjkEpaConfig& config ) {
			const ConvexShape shape = shapeOf( in.kind, in.halfExtentsCm, config );
			const MassProperties made = shape.computeMassProperties( in.densityKgM3 );
			const simd_float3x3& inertia = made.inertiaKgM2;
			return Mass{ made.massKg, shape.volumeM3(), made.comCm,
						 { inertia.columns[0].x, inertia.columns[1].y, inertia.columns[2].z } };
		} )
		.sweep( "halfExtentsCm.y", 1., 60. );

	bind.at( "OrraMetal/Engine/Physics/Collision/RigidGeometry.hpp", "Separating axis and clipped contact manifold" )
		.input<SolidPair>()
		.limit( "a.halfCm", .5, 100. )
		.limit( "b.halfCm", .5, 100. )
		.limit( "a.positionCm", -100., 100. )
		.limit( "b.positionCm", -100., 100. )
		.limit( "a.rotationDeg", -180., 180. )
		.limit( "b.rotationDeg", -180., 180. )
		.limit( "a.halfSpineCm", 0., 60. )
		.limit( "b.halfSpineCm", 0., 60. )
		.answer( []( const SolidPair& in ) {
			const Frame a = in.a.placed(), b = in.b.placed();
			const Gap gap = distance( a, b );
			ContactPatch out{ gap.cm, gap.n, gap.feature, {} };
			const Patch patch = manifold( a, b, gap );
			for ( unsigned i = 0; i < patch.count; ++i )
				out.points.push_back( { patch.spots[i].point, patch.spots[i].depth } );
			return out;
		} )
		.sweep( "a.rotationDeg.y", -90., 90. );

	bind.at( "OrraMetal/Engine/Physics/Collision/RigidGeometry.hpp", "Arrival of a spinning box at a post", "Arrival" )
		.input<Throw>()
		.limit( "halfCm", .5, 200. )
		.limit( "postRadiusCm", .5, 50. )
		.limit( "seconds", .001, 1. )
		.answer( []( const Throw& in ) {
			const Path box = path( frame( in.startCm, { rigid::Geometry::Box, in.halfCm }, rigid::identity ), in.velocityMps,
								   in.angularRadS, in.seconds );
			const Path post = path( frame( in.postCm, { rigid::Geometry::Sphere, V3( in.postRadiusCm ) }, rigid::identity ),
									V3{}, V3{}, in.seconds );
			Gap gap{};
			const float at = arrival( box, post, 1.f, gap );
			const bool hit = at <= 1.f;
			return Arrival{ hit, hit ? at : 1.f, gap.cm, gap.n, box.at( hit ? at : 1.f ).centre };
		} )
		.sweep( "angularRadS.z", -60., 60. );

	bind.at( "OrraMetal/Engine/Physics/Collision/QBVH4.hpp", "Broadphase candidate pairs by leaf margin" )
		.config<Qbvh4Config>()
		.input<Heap>()
		.limit( "bodies", 1, 1024 )
		.limit( "sideCm", 50., 4000. )
		.limit( "halfCm", 1., 100. )
		.make( []( const Heap& in, const Qbvh4Config& config ) {
			auto made = std::make_unique<Broadphase>( config, in.bodies );
			std::mt19937 random( in.seed );
			const auto place = [&] { return ( float( random() >> 8 ) / 16777216.f - .5f ) * in.sideCm; };
			for ( uint32_t i = 0; i < in.bodies; ++i ) {
				rigid::Body& body = made->bodies[i];
				body.id = i + 1;
				body.shape.halfCm = in.halfCm;
				body.positionCm = { place(), place(), place() };
			}
			made->tree.buildDynamic( made->bodies );
			return made;
		} )
		.answer( []( const Broadphase& made ) {
			Candidates out;
			for ( const rigid::Body& body : made.bodies ) {
				const V3 extent = frame( body.positionCm, body.shape, body.rotation ).extent();
				made.tree.queryBox( body.positionCm - extent, body.positionCm + extent, body.mask,
									[&]( const BroadphaseBody& other ) {
										if ( other.id > body.id )
											out.pairs.push_back( { body.id, other.id } );
									} );
			}
			out.rebuilds = made.tree.dynamicRebuildCount();
			out.refits = made.tree.dynamicRefitCount();
			return out;
		} )
		.sweep( "config.default_leaf_margin_cm", 0., 30. );

	bind.at( "OrraMetal/Engine/Physics/Collision/StaticQBVH4.hpp", "Front-to-back ray and sphere casts through static geometry" )
		.input<Blocks>()
		.input<Look>()
		.limit( "blocks", 1, 8192 )
		.limit( "yawDeg", -180., 180. )
		.limit( "pitchDeg", -90., 90. )
		.limit( "radiusCm", 0., 200. )
		.limit( "maxDistanceCm", 1., 10000. )
		.make( []( const Blocks& in ) {
			District made;
			std::mt19937 random( in.seed );
			const auto share = [&] { return float( random() >> 8 ) / 16777216.f; };
			for ( uint32_t i = 0; i < in.blocks; ++i ) {
				const float angle = share() * 2.f * std::numbers::pi_v<float>;
				const float away = std::lerp( in.clearingCm + 2.f * in.halfCm, in.reachCm, std::sqrt( share() ) );
				const V3 half{ in.halfCm, in.halfCm, in.halfCm * ( .5f + 2.f * share() ) };
				const V3 at{ away * std::cos( angle ), away * std::sin( angle ), half.z };
				made.leaves.push_back( { i + 1, at - half, at + half, rigid::sceneryGroup, i } );
			}
			made.tree.build( made.leaves );
			return made;
		} )
		.answer( []( const District& made, const Look& in ) {
			const float yaw = in.yawDeg * radPerDeg, pitch = in.pitchDeg * radPerDeg;
			const V3 way{ std::cos( pitch ) * std::cos( yaw ), std::cos( pitch ) * std::sin( yaw ), std::sin( pitch ) };
			Seen out;
			float reach = in.maxDistanceCm;
			made.tree.queryRayOrSphere( in.originCm, way, reach, in.radiusCm, rigid::sceneryGroup,
										[&]( const BroadphaseRayHit& hit, float& most ) {
											const BroadphaseBody& leaf = made.leaves[hit.userIndex];
											out.hits.push_back( { hit.id, hit.tEnter, hit.tExit, leaf.minCm, leaf.maxCm } );
											if ( in.nearestOnly )
												most = std::min( most, hit.tEnter );
										} );
			out.nearestCm = in.nearestOnly ? reach : in.maxDistanceCm;
			out.nodeCount = made.tree.nodeCount();
			out.leafCount = made.tree.size();
			return out;
		} )
		.sweep( "yawDeg", -180., 180. );
} };

} // namespace
