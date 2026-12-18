// Optional differential narrow-phase harness. The game has no Jolt dependency.
// Run through Tools/Physics/CompareCasts.py. Both indices see static immutable
// geometry. Compare with an independent distance-minimization oracle first.
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Game/Physics/RigidQuery.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <numbers>
#include <stdexcept>
#include <vector>
namespace {
using namespace orra;
using namespace orra::physics;
namespace jp = JPH;
using D = simd_double3;
using Boxes = std::array<Collider, 257>;
constexpr std::array<float, 4> radii = { .056f, .192f, 2.5f, 16.f };
struct Request {
	V3 a, b;
	unsigned scale;
};
struct Result {
	double t = 2;
	unsigned id = 0;
};
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}
jp::Vec3 metres( V3 cm ) {
	return jp::Vec3( cm.x * .01f, cm.y * .01f, cm.z * .01f );
}
D dbl( V3 a ) {
	return { a.x, a.y, a.z };
}
struct StaticLayer final : jp::BroadPhaseLayerInterface {
	jp::uint GetNumBroadPhaseLayers() const override { return 1; }
	jp::BroadPhaseLayer GetBroadPhaseLayer( jp::ObjectLayer ) const override {
		return jp::BroadPhaseLayer( 0 );
	}
#if defined( JPH_EXTERNAL_PROFILE ) || defined( JPH_PROFILE_ENABLED )
	const char* GetBroadPhaseLayerName( jp::BroadPhaseLayer ) const override { return "Static"; }
#endif
};
struct AllPairs final : jp::ObjectLayerPairFilter {
	bool ShouldCollide( jp::ObjectLayer, jp::ObjectLayer ) const override { return true; }
};
struct Reference {
	StaticLayer layer;
	jp::ObjectVsBroadPhaseLayerFilter accept;
	AllPairs pairs;
	jp::PhysicsSystem system;
	std::array<unsigned, 512> ids{};
	std::array<jp::RefConst<jp::Shape>, radii.size()> spheres;
	jp::ShapeCastSettings standard, fine;
	explicit Reference( const Boxes& boxes ) {
		system.Init( unsigned( ids.size() ), 1, 1024, 2048, layer, accept, pairs );
		for ( unsigned i = 0; i < spheres.size(); ++i )
			spheres[i] = new jp::SphereShape( .01f * radii[i] );
		for ( const auto& b : boxes ) {
			auto q = b.rotation;
			const jp::Quat rot( q.x, q.y, q.z, q.w );
			jp::BodyCreationSettings shape( new jp::BoxShape( metres( b.shape.halfCm ), 0 ),
											metres( b.positionCm ), rot, jp::EMotionType::Static, 0 );
			auto id = system.GetBodyInterface().CreateAndAddBody( shape, jp::EActivation::DontActivate );
			check( !id.IsInvalid(), "Jolt static allocation" );
			ids.at( id.GetIndex() ) = unsigned( b.id );
		}
		system.OptimizeBroadPhase();
		fine.mCollisionTolerance = .000001f;
		fine.mUseShrunkenShapeAndConvexRadius = true;
	}
	Result operator()( const Request& req, bool strict ) const {
		const jp::RShapeCast cast( spheres[req.scale], jp::Vec3::sOne(),
								   jp::RMat44::sTranslation( metres( req.a ) ), metres( req.b - req.a ) );
		jp::ClosestHitCollisionCollector<jp::CastShapeCollector> found;
		system.GetNarrowPhaseQueryNoLock().CastShape( cast, strict ? fine : standard, jp::RVec3::sZero(),
													  found );
		if ( !found.HadHit() )
			return {};
		return { found.mHit.mFraction, ids[found.mHit.mBodyID2.GetIndex()] };
	}
};
// Convex squared distance along a line has a monotonically increasing
// derivative. Minimize it in double precision, then bisect the leading
// root. This uses no feature transitions or cast tolerances from either engine.
struct OracleBox {
	D centre, half;
	double c, s, range;
	unsigned id;
	explicit OracleBox( const Collider& b )
		: centre( dbl( b.positionCm ) ), half( dbl( b.shape.halfCm ) ), id( unsigned( b.id ) ) {
		const double z = b.rotation.z, w = b.rotation.w, inv = 1. / ( w * w + z * z );
		c = ( w * w - z * z ) * inv;
		s = 2 * w * z * inv;
		range = std::hypot( half.x, half.y );
	}
	D local( D v ) const { return { c * v.x + s * v.y, -s * v.x + c * v.y, v.z }; }
	double sweep( D a, D v, double radius ) const {
		D p = local( a - centre );
		v = local( v );
		auto gap = [&]( double t ) {
			auto x = p + v * t;
			return x - simd_clamp( x, -half, half );
		};
		const double r2 = radius * radius;
		auto penetrating = [&]( double t ) {
			D d = gap( t );
			return simd_dot( d, d ) <= r2;
		};
		check( !penetrating( 0 ), "Control starts interpenetrating" );
		double lo = 0., hi = 1.;
		for ( int k = 0; k < 51; ++k ) {
			const double m = ( lo + hi ) * .5;
			if ( simd_dot( gap( m ), v ) < 0 )
				lo = m;
			else
				hi = m;
		}
		if ( !penetrating( hi ) )
			return 2.;
		lo = 0.;
		for ( int k = 0; k < 51; ++k ) {
			const double m = ( lo + hi ) * .5;
			if ( penetrating( m ) )
				hi = m;
			else
				lo = m;
		}
		return hi;
	}
};
Result oracle( const Request& q, const std::vector<OracleBox>& boxes ) {
	Result hit;
	const double radius = radii[q.scale];
	D a = dbl( q.a ), b = dbl( q.b );
	D low = simd_min( a, b ) - radius, high = simd_max( a, b ) + radius;
	for ( const auto& box : boxes ) {
		auto p = box.centre;
		if ( p.z + box.half.z < low.z || p.z - box.half.z > high.z || p.x + box.range < low.x ||
			 p.x - box.range > high.x || p.y + box.range < low.y || p.y - box.range > high.y )
			continue;
		double f = box.sweep( a, b - a, radius );
		if ( f < hit.t )
			hit = { f, box.id };
	}
	return hit;
}
Boxes fixture() {
	Boxes boxes{};
	boxes[0] = { .id = 1, .shape = { Geometry::Box, { 1500, 1500, 5 } }, .positionCm = { 0, 0, -5 } };
	for ( unsigned i = 0; i < 256; ++i ) {
		float x = float( i % 16 ) * 134 - 1005, y = float( i / 16 ) * 134 - 1005,
			  h = 18.f + float( 37 * i % 137 );
		auto& c = boxes[i + 1];
		c = { .id = i + 2,
			  .shape = { Geometry::Box, { 20.f + float( i % 17 ), 12.f + float( i % 11 ), h * .5f } },
			  .positionCm = { x, y, h * .5f } };
		c.rotation = simd_quaternion( float( i ) * .5343f, V3{ 0, 0, 1 } ).vector;
	}
	return boxes;
}
std::vector<Request> cases( const Boxes& boxes ) {
	std::vector<Request> rows;
	rows.reserve( 65536 );
	unsigned seed = 899363u;
	auto random = [&]() {
		seed = seed * 1664525u + 1013904223u;
		return float( seed >> 8 ) / 16777216.f;
	};
	for ( unsigned i = 0; i < 32768; ++i ) {
		const V3 a = { ( random() - .5f ) * 2096.f, ( random() - .5f ) * 2096.f, 180.f + 100.f * random() };
		const V3 b = a + V3{ ( random() - .5f ) * 360.f, ( random() - .5f ) * 360.f,
							 -a.z + ( i & 4u ? -80.f : random() * 210.f ) };
		rows.push_back( { a, b, i & 3u } );
	}
	// Pass the rounded vertical corner of a rotated box. Stop above the
	// floor, so false positive and false negative edges are both visible.
	for ( unsigned i = 0; i < 32768; ++i ) {
		const auto& b = boxes[1u + ( i >> 4u ) % 256u];
		const int x = i & 4u ? 1 : -1, y = i & 8u ? 1 : -1;
		const auto h = b.shape.halfCm;
		const float angle = .09f + random() * 1.39f;
		const float inset = ( random() - .5f ) * .064f;
		const float r = radii[i & 3u];
		V3 local = { x * ( h.x + std::cos( angle ) * ( r + inset ) ),
					 y * ( h.y + std::sin( angle ) * ( r + inset ) ), 0 };
		auto a = b.positionCm + simd_act( simd_quaternion( b.rotation ), local );
		a.z = 2 * h.z + 40.f;
		auto dest = a;
		dest.z = h.z + 8.f;
		rows.push_back( { a, dest, i & 3u } );
	}
	return rows;
}

struct Score {
	unsigned missed = 0, falseHit = 0, wrongBody = 0, within = 0;
	std::vector<double> errors;
	void compare( const char* name, unsigned i, const Request& query, Result want, Result got ) {
		check( std::isfinite( got.t ) && ( !got.id || ( got.t >= 0 && got.t <= 1 ) ), "Invalid impact time" );
		if ( want.id && !got.id )
			++missed;
		if ( !want.id && got.id )
			++falseHit;
		if ( want.id && got.id && want.id != got.id )
			++wrongBody;
		double distance = std::abs( want.t - got.t ) * simd_distance( dbl( query.a ), dbl( query.b ) ) * 10;
		if ( got.id && got.id == want.id ) {
			errors.push_back( distance );
			within += distance <= .1;
		}
		if ( want.id != got.id && missed + falseHit + wrongBody <= 3 )
			std::printf( "%s first mismatch row %u radius %.6f expected %u@%.9f got %u@%.9f\n", name, i,
						 radii[query.scale], want.id, want.t, got.id, got.t );
	}
	void show( const char* name, const char* domain ) {
		check( !errors.empty(), "No common impact" );
		std::sort( errors.begin(), errors.end() );
		std::printf( "%s %s misses %u false %u other %u common %zu within 0.1 mm %u. Absolute TOI error mm "
					 "p50/p95/max %.8f %.8f %.8f\n",
					 name, domain, missed, falseHit, wrongBody, errors.size(), within,
					 errors[errors.size() / 2], errors[errors.size() * 95 / 100], errors.back() );
	}
};
void compare() {
	const auto boxes = fixture();
	const auto input = cases( boxes );
	RigidIndex scene;
	scene.build( boxes );
	Reference jolt( boxes );
	std::printf( "Same static poses and zero box bevel. Jolt default tolerance %.9g m. Custom tolerance %.9g m "
				 "and shrunk core.\n",
				 double( jolt.standard.mCollisionTolerance ), double( jolt.fine.mCollisionTolerance ) );
	std::vector<OracleBox> shapes;
	for ( const auto& b : boxes )
		shapes.emplace_back( b );
	std::vector<Result> expected;
	expected.reserve( input.size() );
	for ( const auto& q : input )
		expected.push_back( oracle( q, shapes ) );
	std::array<const char*, 3> names = { "Orra", "Jolt-default", "Jolt-fine" };
	std::array<std::vector<double>, 3> elapsed;
	std::array<std::vector<Result>, 3> out;
	unsigned hits = 0;
	for ( const auto& goal : expected )
		hits += goal.id != 0;
	std::printf(
		"Oracle inputs %zu, hits %u, clear %zu. Single thread warm index, setup and oracle excluded.\n",
		input.size(), hits, input.size() - hits );
	for ( auto& v : out )
		v.resize( input.size() );
	for ( unsigned round = 0; round <= 6; ++round )
		for ( unsigned j = 0; j < names.size(); ++j ) {
			unsigned k = ( round + j ) % names.size();
			using Clock = std::chrono::steady_clock;
			auto start = Clock::now();
			if ( !k ) {
				for ( size_t i = 0; i < input.size(); ++i ) {
					auto q = input[i];
					auto h = scene.sweepSphere( q.a, q.b, radii[q.scale] );
					out[k][i] = { h.b ? h.fraction : 2., unsigned( h.b ) };
				}
			} else {
				for ( size_t i = 0; i < input.size(); ++i )
					out[k][i] = jolt( input[i], k == 2 );
			}
			auto dt = std::chrono::duration<double, std::milli>( Clock::now() - start ).count();
			if ( round )
				elapsed[k].push_back( dt );
			uint64_t sum = 0;
			for ( auto h : out[k] )
				sum = ( sum ^ h.id ^ std::bit_cast<uint64_t>( h.t ) ) * 1099511628211ull;
			std::printf( "Batch %d %s %.4f ms digest %016llx\n", int( round ), names[k], dt,
						 (unsigned long long)sum );
		}
	for ( unsigned k = 0; k < names.size(); ++k ) {
		auto& ms = elapsed[k];
		std::sort( ms.begin(), ms.end() );
		std::printf( "%s min/median/max %.4f %.4f %.4f ms\n", names[k], ms.front(), .5 * ( ms[2] + ms[3] ),
					 ms.back() );
		Score regular, edge;
		for ( unsigned i = 0; i < input.size(); ++i ) {
			auto& score = i < input.size() / 2 ? regular : edge;
			score.compare( names[k], i, input[i], expected[i], out[k][i] );
		}
		regular.show( names[k], "oblique" );
		edge.show( names[k], "near-corner" );
	}
}
} // namespace
int main() {
	jp::RegisterDefaultAllocator();
	jp::Factory::sInstance = new jp::Factory();
	jp::RegisterTypes();
	compare();
	jp::UnregisterTypes();
	delete jp::Factory::sInstance;
	jp::Factory::sInstance = nullptr;
	return 0;
}
