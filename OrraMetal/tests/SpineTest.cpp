#include "Game/Physics/DriveFrame.hpp"
#include "Game/Physics/Rigid.hpp"
#include "Game/Physics/Surface.hpp"
#include <cstdio>

using namespace orra;
using namespace orra::physics;
namespace {
void check( bool ok, const char* reason ) {
	if ( !ok )
		throw std::runtime_error( reason );
}
Collider link( V3 centre, float radius, float half ) {
	Collider c{};
	c.id = 23493;
	c.group = drivenGroup;
	c.positionCm = centre;
	c.shape = { Geometry::Sphere, V3{} + radius };
	c.halfSpineCm = half;
	c.material = Material::None;
	c.restitution = 0;
	c.friction = 0;
	return c;
}
void transfer() {
	Registry receiver;
	DriveBindings binding;
	Entity e = receiver.create();
	check( receiver.bind( 97, e ), "No bound entity" );
	binding.attach( receiver, e, 97, patterns::Transport );
	constexpr V3 origin{ 2500, -2500, 0 };
	const auto result = observePose( receiver, 97, BoundFrame{ 14, origin + V3{ 0, 0, 90 }, { 12, 12, 90 } } );
	check( result && result.value().count == 1, "Disconnected transport" );
	const auto b = result.value().points[0];
	check( b.halfSpineCm == 78 && b.radiusCm == 12, "Incorrect transport size" );
	const auto repeat =
		observePose( receiver, 97, BoundFrame{ 14, b.localCm + V3{ 2, 0, 0 }, { 12, 12, 90 } } );
	check( repeat && repeat.value().points[0].id == b.id, "Lost support identity" );
	auto shape = link( b.localCm, b.radiusCm, b.halfSpineCm );
	shape.id = b.id;
	auto old = std::array{ shape, shape, shape };
	for ( int i = 0; i < 3; ++i ) {
		old[i].positionCm.z += float( i - 1 ) * b.halfSpineCm;
		old[i].id += i;
		old[i].halfSpineCm = 0;
	}
	const V3 a = b.localCm + V3{ -50, 0, 39 }, c = a + V3{ 100, 0, 0 };
	check( !sweepSphere( a, c, 1, old ).b, "Failed to reproduce the inter-ball miss" );
	const auto target = std::array{ shape };
	const auto hit = sweepSphere( a, c, 1, target );
	check( hit.b == b.id && std::abs( hit.fraction - .37f ) < 1.e-6f && hit.normal.x < -.999f, "Flank miss" );
	check( !sweepSphere( a, c, 1, target, {}, sceneryGroup ).b &&
			   !sweepSphere( a, c, 1, target, {}, ~0u, b.id ).b,
		   "Collision query mask leaked" );
	check( !sweepSphere( a + V3{ 0, 13.05f, 0 }, c + V3{ 0, 13.05f, 0 }, 1, target ).b,
		   "Phantom rounded corner" );
	auto site =
		surface::site( shape.id, Material::Wood, rigid::path( shape ).initial, hit.pointCm, hit.normal );
	check( site.receiver == b.id && std::abs( site.pointCm.z - 39.f ) < .001f && site.normal.x < -.999f,
		   "Wrong local surface" );
	for ( const auto kind : { Geometry::Box, Geometry::Sphere } ) {
		RigidWorld scene;
		Body loose{};
		loose.id = 22;
		loose.positionCm = b.localCm + V3{ -25, 0, 39 };
		loose.velocityMps = { 30, 0, 0 };
		loose.restitution = 0;
		loose.friction = 0;
		loose.shape = { kind, { 1, 1, 1 } };
		scene.add( loose );
		scene.step( target, V3{} );
		check( scene.contacts().size() == 1, "Missing or duplicate rigid contact" );
		auto impulse = scene.contacts().front();
		check( impulse.b == b.id && std::abs( impulse.fraction - .48f ) < .001f && impulse.impulseNs.x < 0,
			   "Rigid entry" );
		check( std::abs( scene.find( 22 )->positionCm.x - ( b.localCm.x - 13 ) ) < .01f &&
				   simd_length( scene.find( 22 )->angularRadS ) < .001f,
			   "Artificial torque" );
		struct Contacts {
			const Probe& p;
			const Probe* get( uint64_t id ) const { return p.id == id ? &p : nullptr; }
		};
		Arrivals notices;
		notices.contact( impulse, Contacts{ b }, scene, -origin, {}, 0 );
		check( notices.deliver( [&]( const Arrival& n ) {
			check( n.site == b.id && n.instance == 97 && n.impulseNs.x > 0 && n.receiverRadiusCm == 12 &&
					   std::abs( n.receiverCentreCm.z - n.worldCm.z ) < .0001f &&
					   std::abs( simd_length( n.worldCm - n.receiverCentreCm ) - 12 ) < .002f,
				   "Off-axis recipient charge" );
		} ) == 1 && notices.sequence() == 1,
			   "Lost payment" );
	}
	printf( "Rounded bound entry 0.37 vs old miss, one receipt from each body type\n" );
}
void rays() {
	float peak = 0;
	unsigned total = 0, outside = 0;
	RigidIndex index;
	for ( unsigned rot = 0; rot < 8; ++rot ) {
		auto shape = link( V3{ 0, 0, 0 }, 12, 78 );
		const auto q = simd_quaternion( .336f * rot, simd_normalize( V3{ .3f, 1, -.1f } ) );
		shape.rotation = q.vector;
		shape.velocityMps = { 1.2f, -.7f, .5f };
		const auto target = std::array{ shape };
		index.build( target );
		for ( int height = -105; height <= 105; ++height )
			for ( int lateral = -18; lateral <= 18; lateral += 2 )
				for ( const float r : { 0.f, 1.57f } ) {
					const V3 p = simd_act( q, V3{ -50.f, float( lateral ) + .13f, float( height ) + .17f } );
					const auto end =
						p + simd_act( q, V3{ 100, 0, 0 } ) + ( 100.f * SimulationTick ) * shape.velocityMps;
					const auto measured = index.sweepSphere( p, end, r );
					const auto direct = sweepSphere( p, end, r, target );
					check( measured.b == direct.b && direct.fraction == measured.fraction,
						   "Index disagreement" );
					const double excess = std::max( 0., std::abs( height + .17 ) - 78. );
					const double inside =
						( 12. + r ) * ( 12. + r ) - excess * excess - ( lateral + .13 ) * ( lateral + .13 );
					++total;
					if ( inside < 0 ) {
						++outside;
						check( !measured.b, "Indexed capsule false positive" );
					} else {
						check( measured.b == shape.id, "Indexed capsule false negative" );
						peak = std::max( peak, float( std::abs( measured.fraction -
																( 50. - std::sqrt( inside ) ) * .01 ) ) );
					}
				}
	}
	printf( "Rounded sweep %u cases %u misses, worst fraction %.8g\n", total, outside, peak );
	check( peak < 2.e-5f && total > 60000 && outside > 10000, "Rounded cap precision" );
}

void shell() {
	const auto c = link( V3{}, 2, 8 );
	auto a = rigid::path( c ).initial;
	auto b = rigid::frame( { 3, 0, 0 }, { Geometry::Box, { 1, 2, 3 } }, identity );
	auto g = rigid::distance( a, b );
	auto patch = rigid::manifold( a, b, g );
	check( g.cm == 0 && patch.count == 2 &&
			   std::abs( patch.spots[1].point.z - patch.spots[0].point.z - 6 ) < 1.e-6f,
		   "Parallel face support collapsed" );
	auto reverse = rigid::distance( b, a );
	check( simd_all( reverse.n == -g.n ) && reverse.cm == g.cm, "Reversed normal" );
	b.centre = { .25f, 0, 0 };
	g = rigid::distance( a, b );
	check( std::abs( g.cm + 2.75f ) < 1.e-6f && g.n.x < -.999f, "Interior spine wrong escape" );
	auto rotated = c;
	rotated.angularRadS = { 0, float( .5 * std::numbers::pi * SimulationHz ), 0 };
	const V3 p{ 7, 0, 0 };
	auto swept = sweepSphere( p, p, .5f, std::array{ rotated } );
	const double wanted = std::acos( 2.5 / 7 ) * 2. / std::numbers::pi;
	check( swept.b && std::abs( swept.fraction - wanted ) < .00015, "Rotating spine missed" );
	float peak = 0;
	for ( unsigned k = 1; k <= 8192; ++k ) {
		const auto x = k * .00271f;
		auto rod = link( V3{ 17 * cosf( x ), 11 * sinf( 3 * x ), 5 * cosf( 5 * x ) }, 1.47f, 10 );
		rod.rotation = simd_quaternion( x, simd_normalize( V3{ 1, 2, 3 } ) ).vector;
		auto r = rigid::path( rod ).initial;
		const auto hit = rigid::distance( r, b );
		const auto flip = rigid::distance( b, r );
		check( hit.cm == flip.cm && simd_all( hit.n == -flip.n ) &&
				   std::abs( simd_length( hit.n ) - 1 ) < 2.e-6f,
			   "Contact direction changed" );
		// Independent convex scalar search for the closest point on
		// the centreline. Overlap with the box core has a signed MTV.
		auto d = [&]( float t ) {
			const V3 q = b.local( r.centre - b.centre + t * r.axis( 2 ) );
			return simd_length( q - simd_clamp( q, -b.half, b.half ) );
		};
		float l = -10, h = 10;
		for ( unsigned j = 0; j < 45; ++j ) {
			const float u = l + ( h - l ) / 3.f, v = h - ( h - l ) / 3.f;
			if ( d( u ) < d( v ) )
				h = v;
			else
				l = u;
		}
		const float error = std::abs( std::max( 0.f, hit.cm + 1.47f ) - d( .5f * ( l + h ) ) );
		peak = std::max( peak, error );
		if ( hit.cm < 0 ) {
			r.centre -= hit.cm * hit.n;
			check( std::abs( rigid::distance( r, b ).cm ) < .0001f, "Spine failed minimum translation" );
		}
	}
	printf( "Moving support t=%.8g oracle %.8g, 8192 box axes peak %.8g cm\n", swept.fraction, wanted, peak );
	check( peak < .00008f, "Box oracle disagreement" );
	for ( unsigned i = 0; i < 3; ++i ) {
		auto q = c;
		if ( !i )
			q.halfSpineCm = -.1f;
		if ( i == 1 )
			q.halfSpineCm = NAN;
		if ( i == 2 )
			q.shape.kind = Geometry::Box;
		try {
			(void)sweepSphere( V3{}, p, 0, std::array{ q } );
		} catch ( const std::invalid_argument& ) {
			continue;
		}
		throw std::logic_error( "Invalid spine accepted" );
	}
}
} // namespace
int main() {
	try {
		transfer();
		rays();
		shell();
		puts( "Rounded controls passed" );
	} catch ( const std::exception& e ) {
		fprintf( stderr, "Rounded support %s\n", e.what() );
		return 1;
	}
}
