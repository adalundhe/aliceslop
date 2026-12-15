// Numerical controls for moving contact profiles, independent of a camera,
// the loaded character and a producer's sampling of the contact mesh.
namespace movingMount {
using namespace orra;
using applause::ContactSkin;
using applause::Mount;
constexpr V3 up{ 0, 0, 1 };
constexpr Mount base{ {}, up };

struct Track {
	int arm;
	V3 a, b;
	Mount start = base, end = base;
	float skin = .73f;
	float query( float limit = 2.f ) const {
		return ContactSkin::mountEntry( start, end, arm, a, b, skin, limit );
	}

	// Independent scalar evaluation in the rotating orthogonal plane.
	// Promote the actual binary32 coefficients and input tracks.
	double clearance( double t ) const {
		double d[3], n[3];
		for ( int i = 0; i < 3; ++i ) {
			d[i] = std::lerp( double( a[i] ) - start.origin[i], double( b[i] ) - end.origin[i], t );
			n[i] = std::lerp( double( start.axis[i] ), double( end.axis[i] ), t );
		}
		const double length = std::hypot( n[0], n[1], n[2] );
		for ( double& x : n )
			x /= length;
		const double z = n[0] * d[0] + n[1] * d[1] + n[2] * d[2];
		const double r = std::hypot( d[0] - z * n[0], d[1] - z * n[1], d[2] - z * n[2] );
		const double u = std::clamp( ( r - 1.3f ) / ( double( 4.3f ) - 1.3f ), 0., 1. );
		const double f = 6. * std::pow( u, 5 ) - 15. * std::pow( u, 4 ) + 10. * std::pow( u, 3 );
		const double cap = 2.65f - .0146f * r * r + 2.5 * ( 1. - f );
		const double top = arm ? double( 6.61f ) : std::max( double( .15f ), cap );
		const double bottom = arm ? -double( 3.10f ) : cap - 2.95f;
		const double side = std::max( 0., r - ( arm ? 8.16f : 14.51f ) );
		return std::hypot( side, z - std::clamp( z, bottom, top ) ) - skin;
	}
};

void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}

// Each directed interval is chosen to contain one inward crossing.
double againstOracle( const char* label, const Track& track, double lo = 0., double hi = 1. ) {
	check( track.clearance( lo ) > 0. && track.clearance( hi ) < 0., "Invalid oracle bracket" );
	for ( int i = 0; i < 56; ++i ) {
		const double middle = ( lo + hi ) * .5;
		if ( track.clearance( middle ) < 0. )
			hi = middle;
		else
			lo = middle;
	}
	const float actual = track.query();
	std::printf( "%s expected %.10f observed %.10f\n", label, hi, double( actual ) );
	check( std::abs( actual - hi ) < 8.e-8, label );
	check( actual == track.query(), "Repeated query differed" );
	check( track.query( float( hi - .0001 ) ) == 2.f, "Earlier winner displaced" );
	check( std::abs( track.query( float( hi + .0001 ) ) - hi ) < 8.e-8, "Later winner hid contact" );
	return hi;
}

void geometry() {
	const Track dome{ 0, { 3.3f, 0, 4.9f }, { 2.3f, 0, 4.9f } };
	check( dome.clearance( 0. ) > 1., "Regression no longer exercises the travel shortcut" );
	againstOracle( "steep dome", dome );
	const Track edge{ 1, { -.5f, 8.889f, 0 }, { 1.5f, 8.889f, 0 } };
	for ( int i = 0; i <= 3; ++i )
		check( edge.clearance( i / 3. ) > 0., "Old sample grid intersects the edge" );
	const double expected = againstOracle( "brief edge", edge, 0., .25 );
	const double radius = double( 8.16f ) + edge.skin, y = edge.a.y;
	const double exact = ( .5 - std::sqrt( radius * radius - y * y ) ) / 2.;
	check( std::abs( expected - exact ) < 1.e-11, "Oracle disagrees with cylinder root" );
	const Track fast{ 1, { -172.5f, 8.88999f, 0 }, { 212.f, 8.88999f, 0 } };
	againstOracle( "thin fast crossing", fast, 0., 172.5 / 384.5 );
	againstOracle( "rounded corner", { 1, { 10, 0, 8 }, { 8, 0, 6 } } );
	againstOracle( "separate then return", { 0, { -5.5f, 0, 0 }, { 5.5f, 0, 0 } }, .5 );
	const V3 stationary{ 8.95f, 0, 0 };
	const Mount tipped{ {}, { .2f, 0, std::sqrt( .96f ) } };
	againstOracle( "rotation only", { 1, stationary, stationary, base, tipped } );
	const Track moving{ 1, { 12, 0, 0 }, { 14, 0, 0 }, base, { { 6, 0, 0 }, tipped.axis } };
	againstOracle( "translate and rotate", moving );
	const Track shifted{
		1, { 1036, 512, 0 }, { 1038, 512, 0 }, { { 1024, 512, 0 }, up }, { { 1030, 512, 0 }, tipped.axis } };
	check( shifted.query() == moving.query(), "Common translation changed time" );
}

void controls() {
	const float rim = 8.16f + .5f;
	check( Track{ 1, { 8.5f, 0, 0 }, { 8, 0, 0 } }.query() == 0.f, "Closing initial overlap" );
	check( Track{ 1, { 8.5f, 0, 0 }, { 9, 0, 0 } }.query() == 2.f, "Departing overlap" );
	check( Track{ 1, { 8.5f, 0, 0 }, { 8.5f, 0, 0 } }.query() == 2.f, "Resting overlap" );
	check( Track{ 1, { -1, rim, 0 }, { 1, rim, 0 }, base, base, .5f }.query() == 2.f, "Tangent" );
	check( Track{ 1, { 10, 0, 0 }, { rim, 0, 0 }, base, base, .5f }.query() == 1.f, "Closed end" );
	check( Track{ 1, { 10, 0, 0 }, { 8, 0, 0 }, {}, base }.query() == 2.f, "Unbound mount" );
	check( Track{ 1, { -1, 8.891f, 0 }, { 1, 8.891f, 0 } }.query() == 2.f, "Near miss" );
	const V3 at{ 0, rim, 0 };
	const Mount tilted{ {}, { .2f, 0, std::sqrt( .96f ) } };
	check( Track{ 1, at, at, base, tilted, .5f }.query() == 2.f, "Persistent tangent during rotation" );
	bool rejected = false;
	try {
		(void)Track{ 1, { 10, 0, 0 }, { 8, 0, 0 }, base, { {}, -up } }.query();
	} catch ( const std::logic_error& ) {
		rejected = true;
	}
	check( rejected, "Ambiguous reversed axis was interpolated" );
}

// Use the actual gathering order. A small change in a competing body
// station must switch the winner without assigning priority to a mount.
void ownership( float handTime, unsigned station ) {
	Receiver receiver{};
	receiver.gloves.far = base;
	receiver.gloves.body.put( applause::Receipt::Free, { .5f + 2.f * handTime, 8.889f, 0 }, .27f,
							  anatomy::HandL );
	impact::Targets poses;
	poses.sample( receiver, {}, 1.f / 120.f );
	poses.sample( receiver, {}, 1.f / 120.f );
	impact::Crossing winner;
	const impact::Trace track{ { -.5f, 8.889f, 0 }, { 1.5f, 8.889f, 0 } };
	poses.gather( winner, track, .73f, 74 );
	check( winner.arrived() && winner.station == station && winner.probe == 74, "Wrong first receiver" );
}
void rotating() {
	// Neither centre translates. An approaching rim is still moving.
	const V3 point{ 8.95f, 0, 0 };
	const V3 nextAxis{ .2f, 0, std::sqrt( .96f ) };
	const auto turn = simd_quaternion( up, nextAxis );
	const V3 seam{ 1, 0, 0 };
	Receiver r{};
	for ( auto& m : r.frame )
		m = matrix_identity_float4x4;
	r.parryTarget = 17;
	r.gloves.body.put( applause::Receipt::Trunk, { 90, 0, 0 }, 1, anatomy::Thorax );
	r.gloves.far = { {}, up, seam };
	auto tilted = r;
	tilted.gloves.far = { {}, nextAxis, simd_act( turn, seam ) };
	tilted.frame[anatomy::bone( anatomy::CuffR )] = simd_matrix4x4( turn );
	impact::Exchange x;
	x.select( 17 );
	x.begin( r, {}, SimulationTick );
	x.begin( r, {}, SimulationTick );
	x.begin( tilted, {}, SimulationTick );
	impact::Crossing q;
	x.gather( q, { point, point, point, true }, .73f, 2 );
	check( q.arrived() && tilted.part( q.station ) == anatomy::CuffR, "Lost rotating mount" );
	const impact::Shape shape{ impact::Object::Stone, impact::Action::Strike, 2, { 3, 3 } };
	impact::Targets history;
	history.sample( r, {}, SimulationTick );
	history.sample( r, {}, SimulationTick );
	history.sample( tilted, {}, SimulationTick );
	const auto h = history.incoming( 1, 17, tilted, shape, q );
	const auto axis = simd_normalize( applause::lerp( up, nextAxis, q.time ) );
	const auto at = simd_quaternion( up, axis );
	const auto expected = simd_act( at, h.site.bindCm );
	check( simd_distance( expected, h.contact.pointCm ) < .00003f &&
			   simd_distance( simd_act( at, h.site.facing ), -h.contact.normal ) < .00003f,
		   "Rotation lost the local point or normal" );
	check( std::abs( base.gap( h.site.bindCm, 1 ) ) < .00002f &&
			   simd_dot( h.contact.velocityMps, h.contact.normal ) > 0.f &&
			   simd_length( h.contact.accelerationMps2 ) > 0.f,
		   "Motion was reduced to centre displacement" );
	check( x.commit( tilted, shape, q, { {}, { 1, 0, 0 }, 0 }, { impact::Medium::Iron, 10 }, true ) &&
			   x.intercept().confirmed( 17 ) && x.returns().size() == 1 && !x.delivered().count,
		   "Rotating approach did not reach the typed recipient" );
	// Axial spin leaves the normal speed unchanged, but transports the
	// mark and adds a tangential velocity to the moving pair.
	constexpr float radians = .24f;
	const auto spin = simd_quaternion( radians, up );
	auto rolling = r;
	rolling.gloves.far.seam = simd_act( spin, seam );
	rolling.frame[anatomy::bone( anatomy::CuffR )] = simd_matrix4x4( spin );
	impact::Targets wheel;
	wheel.sample( r, {}, SimulationTick );
	wheel.sample( rolling, {}, SimulationTick );
	q = {};
	wheel.gather( q, { { 10, 0, 0 }, { 8, 0, 0 } }, .73f, 0 );
	const auto rolled = wheel.incoming( 2, 17, rolling, shape, q );
	const V3 expectedMps = V3{ -2, -radians * 8.16f, 0 } * ( .01f / SimulationTick );
	check( simd_distance( expectedMps, rolled.contact.velocityMps ) < .0001f &&
			   simd_distance( simd_act( simd_quaternion( q.time * radians, up ), rolled.site.bindCm ),
							  rolled.contact.pointCm ) < .00003f &&
			   !simd_length_squared( rolled.contact.accelerationMps2 ),
		   "Axial rotation or pre-spawn history" );
	const auto dome = Mount::surface( { 2.5f, 0, float( Mount::cap( 2.5 ) + .73 ) }, up, 0 );
	check( std::abs( base.gap( dome.armCm, 0 ) ) < .00002f && dome.outward.x > .5f && dome.outward.z > .25f,
		   "Slope bound to offset shell" );
}

void run() {
	geometry();
	rotating();
	controls();
	ownership( .182f, 0 );
	ownership( .184f, orra::Receiver::equipment + 1 );
	std::puts( "Moving mount entry and receiver ordering passed" );
}
} // namespace movingMount
