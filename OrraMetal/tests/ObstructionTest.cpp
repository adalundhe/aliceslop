#include "Game/Physics/Obstruction.hpp"
#include <cstdio>

namespace {
using namespace orra;
using namespace orra::physics;
using obstruction::travel;
using Index = std::optional<RigidIndex>;
void check( bool pass, const char* reason ) {
	if ( !pass )
		throw std::logic_error( reason );
}
void reject( auto run ) {
	try {
		run();
	} catch ( const std::invalid_argument& ) {
		return;
	}
	throw std::logic_error( "Malformed fixture accepted" );
}
Collider wall( uint64_t id = 1 ) {
	Collider c;
	c.id = id;
	c.positionCm = V3{ 100, 0, 85 };
	c.shape = { Geometry::Box, V3{ 5, 60, 85 } };
	return c;
}
V3 travel( V3 from, V3 to, float radius, std::span<const Collider> boxes, V3 origin ) {
	Index active;
	obstruction::bind( active, boxes, origin, from );
	return obstruction::travel( from, to, radius, active, origin );
}
V3 walk( const Collider& c, V3 from, V3 to, float r = 28 ) {
	return travel( from, to, r, { &c, 1 }, {} );
}
void control() {
	const Collider c = wall();
	const V3 stop = walk( c, {}, V3{ 200, 0, 0 } );
	check( std::abs( stop.x - 66.988f ) < .001f && !stop.y && !stop.z, "Upright control" );
	check( simd_distance( stop, walk( c, stop, V3{ 200, 0, 0 } ) ) < .0001f,
		   "Outward drift on repeated pressure" );
	check( simd_distance( walk( c, stop, V3{ 98, 35, 0 } ), stop + V3{ 0, 35, 0 } ) < .001f, "Wall slide" );
	check( simd_all( walk( c, stop, {} ) == V3{} ), "Could not leave wall" );
	check( std::abs( walk( c, {}, V3{ 200, 0, 0 }, 0 ).x - 94.988f ) < .001f, "Zero-radius centre line" );

	const V3 trapped{ 103, 0, 0 };
	const V3 free{ 150, 0, 0 };
	check( simd_all( walk( c, trapped, free ) == free ), "Outward travel impeded" );
	const auto exit = walk( c, trapped, trapped );
	check( std::abs( exit.x - 133.012f ) < .001f && exit.y == 0, "Embedded recovery" );
	check( simd_all( walk( c, exit, exit ) == exit ), "Recovery drift" );
	for ( float x : { 103.f, 104.f } ) {
		const V3 step = walk( c, trapped, V3{ x, 25, 0 } );
		check( std::abs( step.x - exit.x ) < .001f && step.y == 25, "Short escape remained embedded" );
	}
	check( walk( c, trapped, V3{ 90, 0, 0 } ).x >= 133.f, "Initial overlap pushed deeper" );

	const V3 origin{ 750000, -550000, 0 };
	const auto far = travel( origin, origin + V3{ 200, 0, 0 }, 28, { &c, 1 }, origin );
	check( far.x - origin.x <= 67.f && far.x - origin.x >= 66.85f, "Remote crossing rounded inside" );
	check( simd_all( travel( far, origin + V3{ 200, 0, 0 }, 28, { &c, 1 }, origin ) == far ),
		   "Remote wall jitter" );
}

void extents() {
	Index boxes;
	auto panel = wall();
	panel.positionCm.y = 500;
	panel.shape.halfCm.y = 550;
	obstruction::bind( boxes, { &panel, 1 }, {}, {} );
	check( travel( {}, V3{ 200, 0, 0 }, 28, boxes, {} ).x < 67, "Centre culled long wall" );
	panel.positionCm = V3{ 100, 0, 505 };
	panel.shape.halfCm = V3{ 5, 50, 496 };
	obstruction::bind( boxes, { &panel, 1 }, {}, {} );
	check( travel( {}, V3{ 200, 0, 0 }, 28, boxes, {} ).x < 67, "Centre culled tall panel" );
	panel.positionCm = V3{ 993, 0, 85 };
	panel.shape.halfCm = { .01f, 10, 85 };
	check( std::abs( walk( panel, V3{ -2000, 0, 0 }, V3{ 2000, 0, 0 } ).x - 964.978f ) < .002f,
		   "Fast sweep through a thin panel" );
	panel.positionCm.z = 65;
	panel.velocityMps.y = 1;
	reject( [&] { obstruction::bind( boxes, { &panel, 1 }, {}, {} ); } );
	panel.velocityMps = {};
	panel.shape = { Geometry::Sphere, V3{ 4, 4, 4 } };
	reject( [&] { obstruction::bind( boxes, { &panel, 1 }, {}, {} ); } );
	std::array<Collider, 2> duplicate{ wall(), wall() };
	reject( [&] { obstruction::bind( boxes, duplicate, {}, {} ); } );
	check( travel( {}, V3{ 200, 0, 0 }, 28, boxes, {} ).x < 67, "Invalid snapshot replaced active fixtures" );
	obstruction::bind( boxes, {}, {}, {} );
	check( travel( {}, V3{ 200, 0, 0 }, 28, boxes, {} ).x == 200, "Cleared index remained solid" );
}

void caps() {
	auto c = wall();
	auto span = [&]( float low, float high, float z ) {
		c.positionCm.z = .5f * ( low + high );
		c.shape.halfCm.z = .5f * ( high - low );
		const auto end = walk( c, V3{ 0, 0, z }, V3{ 200, 0, z } );
		check( end.z == z, "Fixture took over support height" );
		return end.x;
	};
	check( span( 0, 16, 0 ) == 200 && span( 0, 18, 0 ) == 200 && span( 16, 32, 16 ) == 200,
		   "Step or stair blocked" );
	check( span( 165, 200, 0 ) == 200 && span( 181, 204, 16 ) == 200, "Overhead obstruction" );
	const float rounded = 95 - std::sqrt( 28.f * 28 - 24.f * 24 ) - rigid::skinCm;
	check( std::abs( span( 0, 22, 0 ) - rounded ) < .002f && std::abs( span( 161, 190, 0 ) - rounded ) < .002f,
		   "Cap contact treated as full-height cylinder" );
	c = wall();
	c.shape.halfCm.y = 10;
	const V3 end{ 200, 38, 0 };
	check( simd_all( walk( c, V3{ 0, 38, 0 }, end ) == end ), "Exact edge tangent deflected" );
	const auto corner = obstruction::Sweep( rigid::path( c ).initial, obstruction::Capsule( 28 ),
											V3{ 0, 30, 0 }, V3{ 200, 0, 0 } )
							.cast();
	check( std::abs( 200 * corner.fraction - ( 95 - std::sqrt( 28.f * 28 - 20.f * 20 ) ) ) < .002f,
		   "Rounded side edge" );
}

void tilt() {
	auto c = wall();
	c.shape.halfCm.z = 140;
	Index boxes;
	for ( const float angle : { .42f, -.42f } ) {
		c.rotation = simd_quaternion( angle, V3{ 0, 1, 0 } ).vector;
		obstruction::bind( boxes, { &c, 1 }, {}, {} );
		// The long face spans the entire capsule. Tilt towards the
		// feet and then towards the head. The nearer end controls TOI.
		const float dz = angle > 0 ? 85.f - 46.f : 137.f - 85.f;
		const float expected = 100.f - ( 5.f + 28.f + dz * std::abs( sinf( angle ) ) ) / cosf( angle );
		const auto p = travel( {}, V3{ 200, 0, 0 }, 28, boxes, {} );
		check( std::abs( p.x - ( expected - rigid::skinCm ) ) < .002f && p.y == 0, "Tilted wall distance" );
		check( simd_all( travel( p, V3{ 0, 0, 0 }, 28, boxes, {} ) == V3{} ), "Tilted wall trapped actor" );
	}
	c.shape.halfCm = V3{ 5, 90, 85 };
	const auto q = simd_quaternion( .65f, V3{ 0, 0, 1 } );
	c.rotation = q.vector;
	c.positionCm = simd_act( q, V3{ 100, 0, 85 } );
	const auto p = walk( c, {}, simd_act( q, V3{ 200, 45, 0 } ) );
	check( simd_distance( p, simd_act( q, V3{ 66.988f, 45, 0 } ) ) < .003f, "Yaw changed slide distance" );
}

void corner() {
	std::array<Collider, 2> walls{ wall(), wall( 2 ) };
	walls[0].shape.halfCm.y = 240;
	walls[1].positionCm = V3{ 0, 100, 85 };
	walls[1].shape.halfCm = V3{ 240, 5, 85 };
	const auto go = [&]( V3 from, V3 to ) { return travel( from, to, 28, walls, {} ); };
	auto p = go( {}, V3{ 200, 200, 0 } );
	check( simd_distance( p, V3{ 66.988f, 66.988f, 0 } ) < .002f, "Two-plane corner" );
	std::swap( walls[0], walls[1] );
	check( simd_all( go( {}, V3{ 200, 200, 0 } ) == p ), "Input order affected corner" );
	check( simd_distance( go( p, V3{ 200, 200, 0 } ), p ) < .001f, "Corner jitter" );
	check( simd_all( go( p, {} ) == V3{} ), "Corner did not release" );
	walls[0].rotation = simd_quaternion( .38f, V3{ 0, 0, 1 } ).vector;
	const auto wedge = go( {}, V3{ 200, 270, 0 } );
	for ( const auto& c : walls ) {
		const auto g =
			obstruction::Sweep( rigid::path( c ).initial, obstruction::Capsule( 28 ), wedge, {} ).sample( 0 );
		check( g.cm >= -.0005f && g.cm < .05f, "Skipping a wall at an acute corner" );
	}
}
void neighbourhood() {
	// Many remote members, with one long tilted panel spanning the
	// query despite its distant centre. Neither input order nor copies
	// can change which member blocks this movement.
	std::array<Collider, 256> cells;
	for ( unsigned i = 0; i < cells.size(); ++i ) {
		auto c = wall( i + 1 );
		c.positionCm.x = 500 + 50 * i;
		cells[i] = c;
	}
	auto& panel = cells[172];
	panel.positionCm = { 100, 500, 85 };
	panel.shape.halfCm = { 5, 580, 140 };
	panel.rotation = simd_quaternion( .42f, V3{ 0, 1, 0 } ).vector;
	const V3 destination{ 200, 0, 0 };
	const V3 expected = walk( panel, {}, destination );
	Index set;
	obstruction::bind( set, cells, {}, {} );
	check( simd_all( travel( {}, destination, 28, set, {} ) == expected ), "Indexed distant panel" );
	const auto saved = set;
	std::reverse( cells.begin(), cells.end() );
	obstruction::bind( set, cells, {}, {} );
	check( simd_all( travel( {}, destination, 28, set, {} ) == expected ), "Input order changed query" );
	obstruction::bind( set, {}, {}, {} );
	check( simd_all( travel( {}, destination, 28, set, {} ) == destination ) &&
			   simd_all( travel( {}, destination, 28, saved, {} ) == expected ),
		   "Snapshot alias" );
}
} // namespace
int main() {
	control();
	extents();
	caps();
	tilt();
	corner();
	neighbourhood();
	std::puts( "Walk fixtures passed upright, swept, overlap, cap, tilted, slide and corner checks" );
}
