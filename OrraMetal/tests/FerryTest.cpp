#include "Game/Enemies/FerryLook.hpp"
#include "Game/Enemies/FerrySurface.hpp"
#include "Game/Combat/ImpactSpray.hpp"
#include <cstdio>
#include <limits>

namespace {
using namespace orra;
constexpr float dt = 1.f / 120.f;
constexpr V3 mark{ 640, 0, 57 };
void require( bool test, const char* what ) {
	if ( !test )
		throw std::runtime_error( what );
}
float timeAt( int tick ) {
	const float t = tick * dt;
	return t < 3.5f ? .65f * t / 3.5f : std::min( 1.f, .65f + .35f * ( t - 3.5f ) / 1.7f );
}
BodyLoad output( const FerryDrive& d ) {
	return d.deformation();
}
void same( V3 a, V3 b, const char* what ) {
	require( simd_distance( a, b ) < .002f, what );
}
void bearings( const Fingers& f, float t ) {
	const auto& b = f.link;
	for ( int i = 0; i < 30; ++i )
		require( std::abs( simd_length_squared( b[i].rotation ) - 1.f ) < .0001f &&
					 std::isfinite( simd_length_squared( b[i].shift ) ),
				 "bad ferry palette" );
	const auto at = [&]( int i, V3 p ) { return moveLink( p, b[i], false ); };
	for ( int i = 0; i < 2; ++i ) {
		const int leg = 6 + i * 3, arm = 12 + i * 3;
		const float s = i ? -1.f : 1.f;
		const auto check = [&]( int a, int child, V3 p ) {
			same( at( a, p ), at( child, p ), "separated limb joint" );
		};
		check( 1, leg, V3{ 0, 18 * s, 160 } );
		check( leg, leg + 1, V3{ 0, 18 * s, 87 } );
		check( leg + 1, leg + 2, V3{ 0, 18 * s, 14 } );
		check( arm, arm + 1, V3{ 0, 31 * s, 185 } );
		same( at( arm + 1, V3{ 0, 31 * s, 138 } ), at( arm + 2, V3{ -12, 0, 5.85f } ), "wrist lost its cuff" );
		same( at( leg + 2, V3{ 0, 18 * s, 0 } ), at( 0, i ? V3{ -164, -34, 33 } : V3{ -94, -7, 33 } ),
			  "boot skated" );
		if ( i || f.pad[0].side.w == 0.f )
			same( at( 18, V3{ 0, 0, f.pad[i].centre.w } ), at( arm + 2, V3{} ), "palm left the shaft" );
	}
	if ( t >= .281f && t <= .416f )
		same( at( 18, V3{} ), ferryWaterline( V3{ -133, -105, -89 } ), "planted ferrule slid" );
	same( at( 0, V3{ 237, 0, 143 } ), at( 28, V3{ 237, 0, 143 } ), "detached lantern" );
	if ( f.sheet[7].w >= .99999f )
		same( at( 27, V3{} ), f.sheet[7].xyz, "unseated obol" );
}
void surface( const Mesh& m, const Fingers& pose ) {
	int marked = 0;
	for ( const auto& v : m.vertices ) {
		const auto p = ferryPoint( v.p.xyz, v.uv, pose, false );
		const auto n = ferryPoint( v.n.xyz, v.uv, pose, true );
		require( std::isfinite( simd_length_squared( p ) ) &&
					 std::abs( simd_length_squared( n ) - 1.f ) < .001f,
				 "invalid posed ferry point or normal" );
		if ( v.p.w == 42 && v.p.x == 0 && v.p.z == 143 )
			++marked;
		if ( v.p.w == 42 || v.p.w == 43 || v.p.w == 45 )
			continue;
		require( p.x >= -1055.f && p.x < 438.f && std::abs( p.y ) < 785.f, "skiff outside Lily Quay" );
	}
	require( marked == 81, "missing wave contact sites" );
}

constexpr uint32_t crossing = 495063;
constexpr V3 anchor = quay::berth + V3{ 10000, 0, 0 };
Receiver subject( bool shield = false ) {
	using R = applause::Receipt;
	Receiver out{};
	for ( auto& f : out.frame )
		f = matrix_identity_float4x4;
	if ( shield )
		out.gloves.near = { V3{ 37, 0, 83 }, V3{ 1, 0, 0 } };
	auto& body = out.gloves.body;
	body.put( R::Head, V3{ 1, 0, 155 }, 10.f, anatomy::Head );
	body.put( R::Trunk, V3{ 0, 0, 112 }, 12.f, anatomy::Thorax );
	body.put( R::Trunk, V3{ 0, 0, 86 }, 14.f, anatomy::Pelvis );
	body.put( R::Legs, V3{ 7, 7, 48 }, 9.f, anatomy::ThighL );
	body.put( R::Legs, V3{ 4, -7, 24 }, 7.f, anatomy::CalfR );
	return out;
}
struct Crossing {
	FerryDrive drive{};
	impact::Exchange events{};
	Actor actor{};
	quay::Crest crest;
	int strikes = 0, returns = 0;
	explicit Crossing( const quay::Crest& source ) : crest( source ) {
		actor.instance = crossing;
		actor.action = 30;
		actor.pos = anchor;
		actor.yaw = 3.14159265f;
		events.select( actor.instance );
	}
	bool advance( int tick, const Receiver& receiver, V3 local = mark, bool retreat = false, bool basin = true,
				  const weather::Coating& coat = {}, float seconds = dt ) {
		const auto player = anchor + quay::world( local );
		events.begin( receiver, player, seconds );
		actor.phase = timeAt( tick );
		drive.sight( local );
		actor.load = drive.advance( seconds, actor.phase, 0, retreat, events.injuries( actor.instance ), coat );
		const bool struck = crest.deliver( events, receiver, drive, actor, player, seconds, retreat, basin );
		require( struck == ( events.delivered().count == 1 ), "unpaired water contact" );
		strikes += struck;
		returns += int( events.returns().size() );
		return struck;
	}
	uint64_t signature() const {
		return drive.digest() ^ std::rotl( crest.digest(), 3 ) ^ std::rotl( events.digest(), 7 );
	}
};
// Check the full adjacent poses at early and late payment. The obol
// has a separately authored spin and does not constrain shoulder speed.
float turnBetween( const Fingers& a, const Fingers& b ) {
	float largest = 0.f;
	for ( int i = 0; i < 30; ++i ) {
		if ( i == 27 )
			continue;
		const auto& one = a.link[i];
		const auto& two = b.link[i];
		const float dot = std::abs( simd_dot( one.rotation, two.rotation ) );
		largest = std::max( largest, 2.f * std::acos( std::min( 1.f, dot ) ) );
		const V3 site = one.pivot.xyz;
		require( simd_distance( moveLink( site, one, false ), moveLink( site, two, false ) ) < 7.f,
				 "attachment jumped during transfer" );
	}
	return largest;
}
void flight( const Mesh& m, const quay::Crest& source ) {
	surface( m, ferryJoints( {}, 0 ) );
	Crossing d( source ), repeat( source ), avoid( source ), retreat( source ), counter( source ),
		passive( source );
	const auto body = subject();
	auto turn = subject( true );
	turn.parryTarget = crossing;
	const auto held = subject( true );
	float travel = 0, heave = 0, heel = 0, counterFall = 0, reflected = 0;
	auto previous = ferryJoints( {}, 0 );
	float largestTurn = 0;
	int answer = 0;
	for ( int tick = 1; tick <= 624; ++tick ) {
		const float phase = timeAt( tick );
		const V3 evader = mark + V3{ 0, 190.f * quay::ramp( phase, .324f, .481f ), 0 };
		if ( d.advance( tick, body ) ) {
			const auto& h = d.events.delivered().records[0];
			require( phase > .4f && phase < .65f && h.valid() && h.shape.object == impact::Object::Water &&
						 h.shape.action == impact::Action::Sweep && h.contact.velocityMps.x < -4.f &&
						 h.contact.normal.x < -.45f && simd_length( h.contact.accelerationMps2 ) > .05f &&
						 h.shape.massKg > 5.f && h.shape.diameterCm.x > 23.f,
					 "invalid moving water impact" );
			std::printf(
				"Bridge tick %d %.3f s site %d mass %.2f kg patch %.1f × %.1f cm, vx %.3f m/s, |a| %.3f m/s²\n",
				tick, double( tick * dt ), h.site.part, double( h.shape.massKg ),
				double( h.shape.diameterCm.x ), double( h.shape.diameterCm.y ),
				double( h.contact.velocityMps.x ), double( simd_length( h.contact.accelerationMps2 ) ) );
		}
		repeat.advance( tick, body );
		require( d.signature() == repeat.signature(), "fixed-step divergence" );
		avoid.advance( tick, body, evader );
		retreat.advance( tick, body, mark, phase > .32f );
		counter.advance( tick, turn );
		passive.advance( tick, held );
		if ( counter.events.returns().size() ) {
			const auto& e = *counter.events.returns().begin();
			answer = tick;
			require( e.turned() && e.response.change == impact::Change::Disperse &&
						 e.response.debris == impact::Debris::Spray && e.hit.site.part == 3 &&
						 e.hit.site.facing.x > .3f && e.hit.site.bindCm.z > 30 &&
						 simd_length( e.hit.slideInBind ) > .01f && !counter.drive.struck(),
					 "misbound wave deflection" );
			std::printf( "Deflection tick %d bind y %.2f z %.2f strain %.3f loss %.3f\n", tick,
						 double( e.hit.site.bindCm.y ), double( e.hit.site.bindCm.z ),
						 double( e.response.strain ), double( e.response.fracture ) );
		}
		if ( passive.events.returns().size() )
			require( !passive.events.returns().begin()->turned() && passive.drive.struck(),
					 "passive contact counted as a turn" );
		const auto load = d.actor.load;
		travel = std::max( travel, load.pressure.x );
		heave = std::max( heave, std::abs( load.pressure.y ) );
		heel = std::max( heel, std::abs( load.pressure.z ) );
		counterFall = std::max( counterFall, counter.actor.load.impairment.w );
		reflected = std::max( reflected, counter.actor.load.loss.w );
		if ( !answer || tick < answer + 45 )
			require( reflected == 0.f, "backwash arrived before travelling to skiff" );
		require( d.actor.load.loss.w == 0.f && passive.actor.load.loss.w == 0.f, "fabricated return pulse" );
		const auto f = ferryJoints( load, phase );
		bearings( f, phase );
		largestTurn = std::max( largestTurn, turnBetween( previous, f ) );
		previous = f;
		bearings( ferryJoints( counter.actor.load, phase ), phase );
		if ( tick == 127 || tick == 213 || tick == 335 || tick == 422 || tick == 624 )
			surface( m, f );
		if ( tick == 421 || tick == 431 || tick == 621 ) {
			FerryDrive fare = d.drive;
			fare.accept( mark );
			auto prior = f;
			require( !fare.available() && !fare.live(), "active contact after payment" );
			for ( int n = 0; n < 264; ++n ) {
				fare.advance( dt, phase, 0, false, {}, {} );
				const auto paid = ferryJoints( output( fare ), phase );
				bearings( paid, phase );
				largestTurn = std::max( largestTurn, turnBetween( prior, paid ) );
				prior = paid;
				if ( n == 69 || n == 163 || n == 263 )
					surface( m, paid );
			}
			require( fare.strain().y < -1.f, "incomplete ferry payment" );
			const auto pose = ferryJoints( output( fare ), phase );
			float top = -1000.f;
			for ( const auto& v : m.vertices )
				top = std::max( top, ferryPoint( v.p.xyz, v.uv, pose, false ).z );
			require( top < -.5f, "paid skiff popped out in mid-air" );
			if ( tick == 421 )
				std::printf( "Paid passage highest terminal surface %.2f cm below water\n", double( -top ) );
		}
	}
	require( largestTurn < .12f, "unstable angular transfer on late payment" );
	std::printf( "Largest adjacent pose rotation on call and payment %.4f rad\n", double( largestTurn ) );
	require( d.strikes == 1 && d.returns == 0 && !avoid.strikes && !retreat.strikes && !counter.strikes &&
				 counter.returns == 1 && passive.strikes == 1 && passive.returns == 1,
			 "missed or repeated hit, redirected crest, or failed retreat" );
	require( travel > 40 && heave > 1.f && heel > .028f && reflected > .12f && counterFall > .45f,
			 "unresponsive ferry" );
	std::printf(
		"Lily Quay %zu vertices, travel %.2f cm, heave %.2f cm, heel %.3f rad, counter %.3f, recoil %.3f\n",
		m.vertices.size(), double( travel ), double( heave ), double( heel ), double( counterFall ),
		double( reflected ) );
}

template <class F> void reject( const F& function, const char* what ) {
	try {
		function();
	} catch ( const std::exception& ) {
		return;
	}
	throw std::runtime_error( what );
}
void binding( Mesh& mesh, const quay::Crest& source ) {
	auto id = std::find_if( mesh.vertices.begin(), mesh.vertices.end(), []( const Vertex& v ) {
		return v.p.w == 42.f && v.uv.w == 1.f && v.uv.z == -2.f && v.p.y == 0.f;
	} );
	require( id != mesh.vertices.end(), "missing station in R5" );
	const auto n = uint32_t( id - mesh.vertices.begin() );
	auto bad = source;
	reject( [&] { bad.bind( mesh, 0, mesh.indices.size() - 1 ); }, "accepted incomplete face interval" );
	const auto tmp = id->uv;
	id->uv.z = -3;
	reject( [&] { bad.bind( mesh, 0, mesh.indices.size() ); }, "accepted duplicate course" );
	id->uv = tmp;
	// Remove all incident triangles without deleting the named vertex.
	// An unindexed position must never remain available as an impact.
	std::vector<size_t> fix;
	for ( size_t i = 0; i < mesh.indices.size(); ++i )
		if ( mesh.indices[i] == n ) {
			fix.push_back( i );
			mesh.indices[i] = n + 1;
		}
	require( fix.size() == 6, "missing adjacent triangles" );
	reject( [&] { bad.bind( mesh, 0, mesh.indices.size() ); }, "accepted dangling course" );
	for ( auto i : fix )
		mesh.indices[i] = n;
	auto mid = std::find_if( mesh.vertices.begin(), mesh.vertices.end(), []( const Vertex& v ) {
		return v.p.w == 42 && v.uv.w == 1 && v.uv.z == 0 && v.uv.x == 0;
	} );
	require( mid != mesh.vertices.end() && mid->n.x > .98f, "reversed advancing front" );
	const auto saved = mid->n;
	mid->n.xyz = -mid->n.xyz;
	reject( [&] { bad.bind( mesh, 0, mesh.indices.size() ); }, "accepted inward facing course" );
	mid->n = saved;
	const auto centre = uint32_t( mid - mesh.vertices.begin() );
	int checked = 0;
	for ( size_t k = 0; k < mesh.indices.size(); k += 3 ) {
		const auto i = mesh.indices[k], j = mesh.indices[k + 1], h = mesh.indices[k + 2];
		if ( i != centre && j != centre && h != centre )
			continue;
		const auto a = mesh.vertices[i].p.xyz, b = mesh.vertices[j].p.xyz, c = mesh.vertices[h].p.xyz;
		const auto normal = simd_normalize( simd_cross( b - a, c - a ) );
		require( simd_dot( normal, mid->n.xyz ) > .95f, "inverted wave winding" );
		++checked;
	}
	require( checked == 6, "missing face winding checks" );
	Mesh untouched;
	untouched.vertices.push_back( {} );
	reject( [&] { appendFerry( untouched, "missing-ferry-must-fail.orra" ); }, "loaded missing ferry" );
	require( untouched.vertices.size() == 1 && untouched.indices.empty(), "failed load mutated caller" );
}
void adverse( const quay::Crest& source ) {
	const auto body = subject();
	Crossing dry( source ), street( source ), under( source ), roof( source ), backwards( source ),
		empty( source ), leap( source ), skipped( source );
	backwards.actor.yaw = 0;
	street.actor.pos.y += 1;
	under.actor.pos.z = -1024;
	for ( int t = 1; t <= 422; ++t ) {
		dry.advance( t, body, mark, false, false );
		street.advance( t, body );
		under.advance( t, body );
		roof.advance( t, body, V3{ 640, 0, 301 } );
		backwards.advance( t, body );
		empty.advance( t, {} );
		leap.advance( t, body, V3{ t < 335 ? 810.f : 475.f, 0, 57 } );
		skipped.advance( t, body, mark, false, true, {}, t >= 310 && t < 390 ? dt * 2 : dt );
	}
	for ( auto* c : { &dry, &street, &under, &roof, &backwards, &empty, &leap, &skipped } )
		require( c->strikes == 0 && c->returns == 0, "water crossed a missing or discontinuous pair" );
	FerryDrive d;
	reject( [&] { d.step( 2 * dt, 0, 0, false ); }, "accepted oversized fixed step" );
	reject( [&] { d.advance( -dt, 0, 0, false, {}, {} ); }, "accepted negative time" );
	reject( [&] { d.sight( V3{ INFINITY, 0, 0 } ); }, "accepted nonfinite sight" );
	reject( [&] { d.receive( 1, {}, false, 0 ); }, "accepted spurious contact" );
	weather::Coating invalid{};
	invalid.water = 1.01f;
	reject( [&] { d.advance( dt, 0, 0, false, {}, invalid ); }, "accepted invalid film" );
	auto hold = d.digest();
	d.advance( 0, 0, 0, false, {}, {} );
	require( hold == d.digest(), "advanced while paused" );
	d.accept( mark );
	reject( [&] { d.accept( mark ); }, "accepted duplicate fare" );
	require( !quay::onDeck( V3{ 430, 0, 57 } ) && !quay::onDeck( V3{ 640, 791, 57 } ) &&
				 !quay::onDeck( V3{ 640, 0, -1024 } ),
			 "bridge extends to open water" );
}
void visible( const quay::Crest& source ) {
	Crossing call( source );
	const auto receiver = subject();
	int visible = 0;
	auto yes = []( V3, float, float ) { return true; };
	auto no = []( V3, float, float ) { return false; };
	auto onlyHead = []( V3, float x, float ) { return x == 15.f; };
	const auto player = anchor + quay::world( mark );
	for ( int t = 1; t <= 420; ++t ) {
		call.advance( t, receiver );
		const auto& a = call.actor;
		const auto open = call.drive.available();
		const auto cue = quay::look( a, player, 0, open, yes );
		for ( float across : { -186.f, 0.f, 194.f } ) {
			auto edge = quay::look( a, player + V3{ across, 0, 0 }, 0, true, yes );
			for ( float strength : { edge.near, edge.active, edge.breadth } )
				require( strength >= 0.f && strength <= 1.f, "Ferry perception outside unit range" );
		}
		const auto missed = quay::look( a, player + V3{ 0, 199, 0 }, 0, open, yes );
		const auto blocked = quay::look( a, player, 1u << 3, open, yes );
		const auto blind = quay::look( a, player, 0, open, no );
		const auto rail = quay::look( a, player, 0, open, onlyHead );
		require( !missed.active && !blocked.active && !blind.active && !rail.active, "invisible warning" );
		if ( cue.active > .05f ) {
			require( !call.strikes && cue.aim.x > player.x && cue.near > .7f && cue.breadth > .6f,
					 "bad direction or continuous brace" );
			++visible;
		}
	}
	require( visible > 24 && visible < 77, "bad visual preparation window" );
	std::printf( "Visible central course supplied %.3f s of possible preparation\n", double( visible * dt ) );
}
void chart( const Mesh& mesh ) {
	BodyLoad load{};
	load.strain.y = .59f;
	load.impairment = V4{ .06f, .12f, .76f, .31f };
	load.loss = V4{ .38f, .62f, .04f, .08f };
	const auto pose = ferryJoints( load, .51f );
	const float angle = 3.14159265f;
	const float c = cosf( angle ), s = sinf( angle );
	const auto draw = [=]( V3 v ) { return V3{ c * v.x - s * v.y, s * v.x + c * v.y, v.z }; };
	int charted = 0;
	float error = 0;
	for ( const auto& v : mesh.vertices ) {
		if ( v.p.w != 42 || v.uv.w != 1 || std::abs( v.uv.z ) > 9 )
			continue;
		const auto p = v.p.xyz;
		const auto local = ferryPoint( p, v.uv, pose, false );
		same( draw( local ), quay::world( local ), "gameplay and draw heading disagree" );
		const auto project = [&]( V3 u ) {
			return draw( ferryPoint( u, V4{ u.y, u.z, v.uv.z, 1 }, pose, false ) );
		};
		const auto inv = impact::inverseChart( p, project );
		const auto n = simd_normalize( simd_mul( simd_transpose( inv ), v.n.xyz ) );
		const auto actual = draw( ferryPoint( v.n.xyz, v.uv, pose, true ) );
		error = std::max( error, simd_distance( n, actual ) );
		if ( v.p.y == 0 && v.uv.z == 0 ) {
			auto later = load;
			later.strain.y += dt / 1.56f;
			const auto next = draw( ferryPoint( p, v.uv, ferryJoints( later, .51f ), false ) );
			const auto travel = simd_normalize( next - project( p ) );
			require( actual.x < -.8f && travel.x < -.86f && simd_dot( actual, travel ) > .67f,
					 "crest retreats or faces backwards in world" );
		}
		++charted;
	}
	std::printf( "Verified %d working face stations, largest finite-difference normal error %.6f\n", charted,
				 double( error ) );
	require( charted == 81 * 19 && error < .025f, "breaking sheet lost its inverse-transpose normals" );
}

void channels( const quay::Crest& source ) {
	Crossing returning( source );
	auto guard = subject( true );
	guard.parryTarget = crossing;
	impact::Hit answer{};
	for ( int tick = 1; tick <= 624; ++tick ) {
		returning.advance( tick, guard );
		if ( returning.events.returns().size() )
			answer = returning.events.returns().begin()->hit;
	}
	require( answer && answer.site.part == 3, "no returning course" );
	// The receiver took a clean, timed return. A second pass of the
	// same longitudinal course must be shorter, thinner and lower.
	require( returning.actor.load.impairment.w > .35f && returning.actor.load.loss.z < .015f,
			 "wrong branch lost pressure" );
	auto markAt = []( BodyLoad l, int i ) {
		l.strain.y = .56f;
		const auto p = quay::surfaceMark( i );
		return ferryPoint( p, V4{ p.y, p.z, 0, 1 }, ferryJoints( l, .52f ), false );
	};
	const auto original = markAt( {}, 40 ), lowered = markAt( returning.actor.load, 40 );
	require( original.z - lowered.z > 38.f && original.x - lowered.x > 8.f &&
				 simd_distance( markAt( {}, 71 ), markAt( returning.actor.load, 71 ) ) < .35f,
			 "contact left no local deformation" );
	std::printf( "Following call centre loss %.3f, fall %.2f cm, rollback %.2f cm\n",
				 double( returning.actor.load.impairment.w ), double( original.z - lowered.z ),
				 double( original.x - lowered.x ) );

	impact::Injuries state;
	impact::Events log;
	const uint32_t mask = 1u << 3;
	auto send = [&] {
		++answer.serial;
		auto* event = log.apply( state, answer, quay::anatomy( 3 ) );
		require( event && event->hit.site.part == 3 && event->response.change == impact::Change::Disperse &&
					 event->response.debris == impact::Debris::Spray && !event->response.cut &&
					 !event->response.stain && !event->separated,
				 "water tore or bled" );
		const auto digest = state.digest();
		require( !log.apply( state, answer, quay::anatomy( 3 ) ) && state.digest() == digest,
				 "replayed a wet return" );
	};
	send();
	send();
	require( state.disabled() == mask && !state.detached() && state.part( 3 ).integrityLoss < .64f,
			 "did not lose a single course temporarily" );
	log.begin( state, 60.f );
	require( !state.disabled() && log.recovered() == mask && state.part( 3 ).integrityLoss > 0.f,
			 "inhibition cannot recover separately from structural loss" );
	send();
	send();
	log.begin( state, 180.f );
	require( state.disabled() == mask && !log.recovered() && !state.detached() &&
				 state.part( 3 ).integrityLoss >= .64f && state.snapshot().valid(),
			 "a permanently dispersed branch returned" );
	require( state.part( 2 ) == impact::Condition{} && state.part( 4 ) == impact::Condition{},
			 "loss escaped its course" );
	// Recreate this condition in one real exchange. Lower the receiving
	// mount to meet the already weakened centre on the next call.
	auto low = subject( true );
	low.gloves.near.origin.z = 27.f;
	low.parryTarget = crossing;
	for ( int tick = 1; tick <= 624; ++tick )
		returning.advance( tick, low );
	const auto& injury = returning.events.injuries( crossing );
	std::printf( "Second response count %d, disabled 0x%x, strain %.3f, loss %.3f\n", returning.returns,
				 injury.disabled(), double( injury.part( 3 ).strain ),
				 double( injury.part( 3 ).integrityLoss ) );
	require( injury.disabled() == mask, "real exchange did not suppress the central branch" );
	Receiver narrow{};
	narrow.frame[anatomy::CalfL] = matrix_identity_float4x4;
	narrow.gloves.body.put( applause::Receipt::Legs, V3{ 0, 0, 23 }, 6, anatomy::CalfL );
	auto offset = narrow;
	offset.gloves.body.sites[0].y = 64.f;
	Crossing adjacent = returning, intact( source );
	for ( int tick = 1; tick <= 424; ++tick ) {
		returning.advance( tick, narrow );
		adjacent.advance( tick, offset );
		intact.advance( tick, narrow );
	}
	require( returning.strikes == 0 && intact.strikes == 1 && adjacent.strikes == 1,
			 "extinguished course still struck or adjacent course went dead" );
	returning.events.dismiss( crossing );
	require( !returning.events.injuries( crossing ).active(), "dismissed current left an injury case" );
}
void wetting( const quay::Crest& source ) {
	Crossing call( source ), driven( source );
	const auto body = subject();
	weather::Coating storm{};
	storm.water = .83f;
	storm.drops = .63f;
	storm.local.windMps = V3{ 0, 4, 0 };
	impact::Hit hit{};
	float wind{}, travel{};
	for ( int t = 1; t <= 403; ++t ) {
		if ( call.advance( t, body ) )
			hit = call.events.delivered().records[0];
		driven.advance( t, body, mark, false, true, storm );
		wind = std::max( wind, std::abs( driven.actor.load.strain.z - call.actor.load.strain.z ) );
		travel = std::max( travel, std::abs( driven.actor.load.pressure.x - call.actor.load.pressure.x ) );
		bearings( ferryJoints( driven.actor.load, driven.actor.phase ), driven.actor.phase );
	}
	require( hit && wind > 14.f && travel > .01f && driven.strikes == 1,
			 "coating did not affect drive and mark" );
	const auto event = [&]( uint8_t part ) {
		auto local = hit;
		local.site.part = part;
		return impact::Event{ local, impact::evaluate( local, anatomy::tissue( part ) ), false, false };
	};
	for ( auto part : { anatomy::Thorax, anatomy::FootL, anatomy::Pelvis, anatomy::CuffL, anatomy::Carried } ) {
		const auto drop = event( part );
		const auto& r = drop.response;
		require( r.effective() && r.transfer.moving() && r.body > 0 && r.strain > 0 && !r.cut && !r.stain &&
					 !r.fracture && r.change == impact::Change::Disperse && r.debris == impact::Debris::Spray,
				 "water tore cloth, sparked, stained or lost impulse" );
		weather::Coating skin{};
		FOrraMoisture dress;
		const float retained = impact::wetNell( drop, skin, dress );
		require( retained > 0 && retained <= .0631f * hit.shape.massKg && skin.water > 0 && skin.drops > 0 &&
					 skin.bootWater > 0 && skin.sediment < .34f &&
					 std::abs( retained - dress.WaterKg() ) < 1.e-5f,
				 "splash mass or film mismatch" );
		if ( part == anatomy::FootL )
			require( !dress.Upper && !dress.Waist && !dress.Middle && dress.Hem > 0 &&
						 skin.bootWater > skin.water,
					 "splash jumped from boot to bodice" );
		if ( part == anatomy::Pelvis )
			require( !dress.Upper && dress.Waist > 0 && dress.Hem > 0, "waist uptake skipped seams" );
		if ( part == anatomy::Thorax ) {
			require( dress.Upper > 0 && dress.Waist > 0 && dress.Middle > 0 && dress.Hem > 0,
					 "water failed to drain toward hem" );
			std::printf( "Bridge wetting %.3f kg, initial skin film %.3f, wind shift %.2f cm\n",
						 double( retained ), double( skin.water ), double( wind ) );
		}
		const float film = skin.water;
		skin.advance( {}, .5f, 0.f );
		dress.Step( .5f, 0.f, 0.f, 0.f, 0.f );
		require( skin.water < film && dress.WaterKg() < retained, "splash became a perpetual source" );
		dress.Saturate( 1 );
		require( impact::wetNell( drop, skin, dress ) == 0.f && dress.WaterKg() == FOrraMoisture::FullKg,
				 "full fabric retained runoff" );
	}
	auto dry = event( anatomy::Thorax );
	dry.hit.shape.object = impact::Object::Guard;
	weather::Coating skin{};
	FOrraMoisture dress;
	require( !impact::wetNell( dry, skin, dress ) && !dress.WaterKg() && !skin.water,
			 "nonfluid contact soaked clothes" );
	auto separating = event( anatomy::Thorax );
	separating.hit.contact.velocityMps *= -1;
	separating.response = impact::evaluate( separating.hit, anatomy::tissue( anatomy::Thorax ) );
	require( !impact::wetNell( separating, skin, dress ) && !dress.WaterKg(), "separating splash replayed" );
}

void run() {
	Mesh m;
	appendFerry( m );
	quay::Crest crest;
	crest.bind( m, 0, m.indices.size() );
	flight( m, crest );
	binding( m, crest );
	adverse( crest );
	visible( crest );
	chart( m );
	channels( crest );
	wetting( crest );
}
} // namespace
int main() {
	try {
		run();
		return 0;
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "%s\n", e.what() );
		return 1;
	}
}
