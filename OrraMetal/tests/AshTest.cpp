// Fixed 120 Hz flight, contact, replies and the actual indexed anatomy.
#include "Game/Enemies/AshContact.hpp"
#include "Game/Enemies/AshSurface.hpp"
#include "Game/Enemies/Procession.hpp"
#include <cstdio>
#include <source_location>

namespace {
using namespace orra;
constexpr float dt = 1.f / 120.f;
void check( bool ok, int tick = -1, std::source_location loc = std::source_location::current() ) {
	if ( !ok )
		throw std::runtime_error( "Ashmouth check, line " + std::to_string( loc.line() ) + " tick " +
								  std::to_string( tick ) );
}
template <class F> void reject( F op, std::source_location loc = std::source_location::current() ) {
	try {
		op();
	} catch ( const std::runtime_error& ) {
		return;
	} catch ( const std::invalid_argument& ) {
		return;
	}
	check( false, -1, loc );
}
void omissions( Mesh& mesh ) {
	reject( [&] { appendAshmouth( mesh, "Art/Anatomy/Ashmouth/Absent.orra" ); } );
	check( mesh.vertices.empty() && mesh.indices.empty() );
	appendAshmouth( mesh );
	// Preserve the count, reachable rows and group assignments, replacing
	// the entire lead left membrane with vein material. One wing remains.
	std::vector<size_t> rows;
	for ( size_t i = 0; i < mesh.vertices.size(); ++i ) {
		auto& v = mesh.vertices[i];
		if ( v.uv.z == 0 && v.uv.w == 2 && v.c.w < 0 && v.p.w == 52 ) {
			rows.push_back( i );
			v.p.w = 53;
		}
	}
	check( !rows.empty() );
	reject( [&] { carrion::checkSurface( mesh, 0, 0 ); } );
	carrion::Contacts contacts;
	reject( [&] { contacts.bind( mesh, 0, mesh.indices.size() ); } );
	for ( auto i : rows )
		mesh.vertices[i].p.w = 52;
	const auto old = mesh.indices;
	std::erase_if( mesh.indices, [&]( auto i ) {
		const auto& v = mesh.vertices[i];
		return v.uv.z == 0 && v.uv.w == 3 && v.c.w == 9;
	} );
	check( old.size() > mesh.indices.size() && mesh.indices.size() % 3 == 0 );
	reject( [&] { carrion::checkSurface( mesh, 0, 0 ); } );
	mesh.indices = old;
	carrion::checkSurface( mesh, 0, 0 );
}
void sockets( const Fingers& pose, int tick ) {
	for ( int id = 0; id < carrion::seats * carrion::companies; ++id ) {
		auto site = [&]( V3 p, float group = 0, float link = 0 ) {
			V3 n{ 0, 0, 1 };
			const V3 now = ashPoint( p, V4{ 0, 0, float( id ), group }, link, pose, true, n );
			check( now.z > 0 && std::abs( simd_length( n ) - 1.f ) < .0001f, tick );
			return now;
		};
		auto same = [&]( V3 a, V3 b ) { check( simd_distance( a, b ) < .00019f, tick ); };
		for ( float side : { 1.f, -1.f } ) {
			same( site( ashHinge( side ) ), site( ashHinge( side ), 2, side ) );
			same( site( ashHalter( side ) ), site( ashHalter( side ), 0, side ) );
			for ( int row = 0; row < 3; ++row ) {
				float segment = side * float( row * 3 + 1 );
				V3 hip = ashHip( row, side ), knee = ashKnee( row, side ), ankle = ashAnkle( row, side );
				same( site( hip ), site( hip, 3, segment ) );
				same( site( knee, 3, segment ), site( knee, 3, segment + side ) );
				same( site( ankle, 3, segment + side ), site( ankle, 3, segment + 2.f * side ) );
			}
		}
		same( site( ashNeck() ), site( ashNeck(), 1 ) );
		same( site( ashPetiole() ), site( ashPetiole(), 4 ) );
	}
}
float aperture( const Mesh& mesh, const Fingers& pose, bool second, int tick ) {
	float bottom = 0, top = 999;
	for ( const auto& v : mesh.vertices ) {
		V3 n = v.n.xyz;
		const V3 p = ashPoint( v.p.xyz, v.uv, v.c.w, pose, true, n );
		check( p.z > 0 && std::abs( simd_length( n ) - 1 ) < .0001f, tick );
		if ( carrion::upper( int( v.uv.z ) / carrion::seats ) != second )
			top = std::min( top, p.z );
		else
			bottom = std::max( bottom, p.z );
	}
	return top - bottom;
}
void proveCycle( const Mesh& mesh ) {
	const auto start = ashJoints( {}, 0 ), wrap = ashJoints( {}, 2 );
	for ( const auto& v : mesh.vertices ) {
		V3 n{};
		const V3 a = ashPoint( v.p.xyz, v.uv, v.c.w, start, false, n );
		const V3 b = ashPoint( v.p.xyz, v.uv, v.c.w, wrap, false, n );
		check( a.z > 0 && simd_distance( a, b ) < .005f );
	}
	// No shared stroke plane with the hard thorax. Compare wingtip
	// displacement to thoracic displacement under one motor change.
	const V3 tip = ashHinge( 1.f ) + V3{ 0, 8, 0 };
	auto motion = [&]( float part, float tag ) {
		V3 n{};
		auto advanced = start;
		advanced.link[0].shift.w += .913f;
		const V4 uv{ 0, 0, 0, part };
		const auto a = ashPoint( tip, uv, tag, start, false, n );
		const auto b = ashPoint( tip, uv, tag, advanced, false, n );
		return simd_distance( a, b );
	};
	check( motion( 2, 1 ) > 4.f && motion( 0, 0 ) < .07f );
}
constexpr uint32_t instance = 540005;
Receiver standing() {
	Receiver r{};
	for ( auto& m : r.frame )
		m = matrix_identity_float4x4;
	auto& body = r.gloves.body;
	using enum applause::Receipt::Region;
	body.put( Head, { 0, 0, 160 }, 8.1f, anatomy::Head );
	body.put( Trunk, { 0, 0, 112 }, 15.f, anatomy::Thorax );
	body.put( Legs, { 0, 8, 75 }, 9.f, anatomy::ThighL );
	body.put( Legs, { 0, -8, 75 }, 9.f, anatomy::ThighR );
	body.put( Legs, { 0, 8, 38 }, 6.8f, anatomy::CalfL );
	body.put( Legs, { 0, -8, 38 }, 6.8f, anatomy::CalfR );
	return r;
}
float phase( float age ) {
	return std::min( 1.f, age < 1.61f ? .65f * age / 1.61f : .65f + .35f * ( age - 1.61f ) / .89f );
}
Actor subject( V3 p ) {
	Actor a{};
	a.action = 4;
	a.instance = instance;
	a.yaw = .5f * carrion::turn;
	a.pos = p;
	return a;
}

void run( const Mesh& mesh, const carrion::Contacts& bound, float yaw, bool second, bool dodge,
		  bool geometry ) {
	AshDrive drive, copy;
	auto contacts = bound, replay = bound;
	impact::Exchange exchange, shadow;
	exchange.select( instance );
	shadow.select( instance );
	const auto r = standing();
	const V3 direction{ cosf( yaw ), sinf( yaw ), 0 };
	auto actor = subject( direction * 640.f );
	int hits = 0, latched = 0, hit = 0, samples = 0;
	float opening = 999;
	for ( int tick = 1; tick <= 300; ++tick ) {
		const float age = tick * dt;
		const float t = actor.phase = phase( age );
		const auto root = -direction * ( dodge ? std::clamp( ( age - .78f ) * 476.f, 0.f, 180.f ) : 0.f );
		auto advance = [&]( AshDrive& d, impact::Exchange& e, carrion::Contacts& flight ) {
			e.begin( r, root, dt );
			d.sight( actor.pos - root, age, second );
			d.bind( e.injuries( instance ), {}, actor.yaw );
			d.step( dt, t, .125f, false );
			actor.load = d.deformation();
			return flight.deliver( e, r, d, actor, root, dt, false );
		};
		const bool contact = advance( drive, exchange, contacts );
		check( advance( copy, shadow, replay ) == contact && copy.digest() == drive.digest() &&
				   contacts.digest() == replay.digest() && exchange.digest() == shadow.digest(),
			   tick );
		check( exchange.delivered().count == size_t( contact ) && exchange.returns().empty(), tick );
		if ( contact ) {
			++hits;
			hit = tick;
			const auto& h = exchange.delivered().records[0];
			check( h.valid() && h.source == instance && h.recipient == impact::nell, tick );
			check( h.shape.object == impact::Object::Swarm || h.shape.object == impact::Object::Wing, tick );
			check( simd_dot( h.contact.normal, h.contact.velocityMps ) > 0 &&
					   simd_length_squared( h.contact.accelerationMps2 ) > 0,
				   tick );
			check( !contacts.deliver( exchange, r, drive, actor, root, dt, false ), tick );
		}
		if ( drive.touching() )
			++latched;
		if ( t > .32f && t < .79f )
			check( simd_distance( drive.pressure().xyz, direction * 640.f ) < .0001f, tick );
		if ( !geometry )
			continue;
		const auto pose = ashJoints( actor.load, t );
		if ( tick % 15 == 0 )
			sockets( pose, tick );
		if ( tick >= 108 && tick <= 198 && ( tick - 108 ) % 15 == 0 ) {
			const float separation = aperture( mesh, pose, second, tick );
			check( separation > 22.f, tick );
			opening = std::min( opening, separation );
			++samples;
		}
	}
	check( hits == int( !dodge ) && latched == ( dodge ? 0 : 10 ) );
	if ( geometry ) {
		check( samples == 7 );
		printf( "Ashmouth pass %d, contact tick %d, smallest sampled opening %.2f cm across %.2f seconds\n",
				second ? 2 : 1, hit, opening, 90.f * dt );
	}
}
void stress( const Mesh& mesh ) {
	// Same wing-command history, different inertia. Both angular
	// responses must settle by the last tick of an interrupted call.
	AshDrive drive;
	float split = 0;
	V3 mark{ 640, 0, 0 };
	for ( int tick = 1; tick <= 157; ++tick ) {
		drive.sight( mark, tick * dt );
		drive.step( dt, float( tick ) * .55f / 157.f, .1f, false );
		split = std::max( split, std::abs( drive.strain().y - drive.strain().z ) );
	}
	check( split > .012f );
	for ( int tick = 1; tick <= 64; ++tick ) {
		const float t = .55f * ( 64 - tick ) / 64.f;
		drive.sight( mark, ( 157 + tick ) * dt );
		drive.step( dt, t, 0, true );
		check( !drive.available() && !drive.touching(), tick );
	}
	check( simd_length_squared( drive.strain().xyz ) == 0 );
	// Lower the target by a full admissible street-level separation.
	auto skim = ashJoints( { V4{ 640, 0, -94, 0 }, V4{ .86f, -.64f, -.43f, 1.49f } }, .55f );
	auto flat = ashJoints( { V4{ 640, 0, 0, 0 }, V4{ .86f, -.64f, -.43f, 1.49f } }, .55f );
	check( skim.link[0].shift.z > 0 && skim.link[0].shift.z < flat.link[0].shift.z );
	check( skim.link[0].pivot.y >= flat.link[0].pivot.y );
	for ( const auto& v : mesh.vertices ) {
		V3 n{};
		auto p = ashPoint( v.p.xyz, v.uv, v.c.w, skim, false, n );
		check( p.z > 0 );
	}
}
// The half-centimetre receiving sphere starts and ends clear of the
// leading thorax. Translate both together, then cross in less than one
// step. Only a relative sweep detects the intermediate entry.
void relativeSweep( const carrion::Contacts& bound ) {
	enum class Motion { Crossing, Accompany, Recede, Rebind };
	using enum Motion;
	for ( const auto motion : { Crossing, Accompany, Recede, Rebind } ) {
		auto contacts = bound;
		auto actor = subject( V3{ 640, 0, 0 } );
		impact::Exchange exchange;
		exchange.select( instance );
		AshDrive drive;
		Receiver receiver{};
		for ( auto& m : receiver.frame )
			m = matrix_identity_float4x4;
		receiver.gloves.body.put( applause::Receipt::Head, {}, .5f, anatomy::Head );
		for ( int tick = 143; tick <= 146; ++tick ) {
			const auto age = tick * dt;
			actor.phase = phase( age );
			drive.sight( actor.pos, age );
			drive.step( dt, actor.phase, .125f, false );
			actor.load = drive.deformation();
			const auto pose = ashJoints( actor.load, actor.phase );
			V3 unused{};
			const auto thorax = ashPoint( V3{ -.17f, 0, .2f }, {}, 0, pose, false, unused );
			auto& body = receiver.gloves.body;
			const float last = motion == Accompany ? 7.f : motion == Recede ? 15.f : -7.f;
			const float height = tick == 146 ? last : 7.f + 8.f * float( 145 - tick );
			body.sites[0].xyz = actor.pos + ashYaw( thorax, actor.yaw ) + V3{ 0, 0, height };
			if ( motion == Rebind && tick == 146 )
				body.parts[0] = anatomy::HandR;
			exchange.begin( receiver, {}, dt );
			const bool hit = contacts.deliver( exchange, receiver, drive, actor, {}, dt, false );
			check( hit == ( motion == Crossing && tick == 146 ) && exchange.delivered().count == size_t( hit ),
				   tick );
			if ( !hit )
				continue;
			const auto& h = exchange.delivered().records[0];
			check( h.shape.action == impact::Action::Strike && h.site.part == anatomy::Head );
			const auto& c = h.contact;
			check( c.fraction > .15f && c.fraction < .25f && c.normal.z > .99f );
			check( simd_distance( c.velocityMps, V3{ 0, 0, 16.8f } ) < .001f );
			check( std::abs( c.accelerationMps2.z - 864.f ) < .1f );
		}
	}
}

enum class Route { Absence, Retreat, Edge, Passive, Wrong, Wet, Change, Cut, Jump };
void crossings( const Mesh& mesh, const carrion::Contacts& bound ) {
	using enum Route;
	bool faceSeen = false, wingSeen = false;
	for ( const auto route : { Absence, Retreat, Edge, Passive, Wrong, Wet, Change, Cut, Jump } ) {
		AshDrive drive;
		auto contacts = bound;
		impact::Exchange exchange;
		exchange.select( instance );
		auto actor = subject( V3{ 640, 0, 0 } );
		Receiver r{};
		for ( auto& m : r.frame )
			m = matrix_identity_float4x4;
		r.carried = matrix_identity_float4x4;
		const bool omit = route == Absence || route == Retreat;
		if ( route != Absence )
			r.gloves.body.put( applause::Receipt::Edging, { 36, 0, route == Passive ? 75.f : 85.f }, 4.5f,
							   anatomy::Carried );
		r.parryTarget = route == Passive ? 0 : instance + unsigned( route == Wrong );
		weather::Coating coat;
		if ( route == Wet ) {
			coat.local.windMps = { 0, 2.7f, .2f };
			coat.water = .83f;
			coat.drops = .43f;
		}
		int incoming = 0, returned = 0;
		for ( int tick = 1; tick <= 240; ++tick ) {
			const auto age = tick * dt;
			const bool retreat = route == Retreat && tick >= 145;
			const bool jump = route == Jump && tick >= 150;
			if ( route == Change && tick == 150 )
				r.gloves.body.parts[0] = anatomy::HandR;
			const float beat = age + ( route == Cut && tick >= 150 ? .94f : 0.f );
			if ( jump )
				actor.pos.x = 840;
			exchange.begin( r, {}, dt );
			drive.sight( actor.pos, beat );
			drive.bind( exchange.injuries( instance ), coat, actor.yaw );
			actor.phase = phase( age );
			drive.step( dt, actor.phase, .125f, retreat );
			actor.load = drive.deformation();
			const bool contact = contacts.deliver( exchange, r, drive, actor, {}, dt, retreat );
			check( contact == ( exchange.delivered().count == 1 ), tick );
			if ( ( route == Change || route == Cut || route == Jump ) && tick == 150 )
				check( !contact && exchange.returns().empty(), tick );
			if ( route == Wet && tick == 133 ) {
				const auto wet = ashJoints( actor.load, actor.phase );
				auto dry = actor.load;
				dry.loss = {};
				const auto other = ashJoints( dry, actor.phase );
				check( wet.link[0].shift.y < other.link[0].shift.y &&
					   wet.link[0].shift.z < other.link[0].shift.z );
				check( wet.sheet[6].w > .5f && wet.link[0].pivot.y < other.link[0].pivot.y );
				sockets( wet, tick );
			}
			incoming += int( exchange.delivered().count );
			for ( const auto& event : exchange.returns() ) {
				check( event.hit.valid() && event.hit.source == impact::nell &&
					   event.hit.recipient == instance );
				check( event.turned() == ( r.parryTarget == instance ) );
				check( event.response.effective() && event.response.transfer.normalNs > 0 );
				check( !drive.available() && drive.touching() == contact, tick );
				const auto& body = exchange.injuries( instance );
				const auto site = event.hit.site.part;
				check( body.part( site ).strain > 0.f && !body.part( ( site + AshRegions ) % 20 ).strain );
				const auto id = int( roundf( event.hit.site.bindCm.x / carrion::chartStrideCm ) );
				check( id >= 0 && id < carrion::companies * carrion::seats &&
					   ashGroup( id / carrion::seats ) == int( site ) / AshRegions );
				if ( route == Edge ) {
					check( event.disabled && event.turned() && site % AshRegions == AshRight );
					check( event.response.change == impact::Change::Disperse );
					check( !carrion::available( body.disabled(), id / carrion::seats, AshRight ) &&
						   carrion::available( body.disabled(), id / carrion::seats, AshLeft ) );
					wingSeen = true;
				}
				if ( route == Passive ) {
					check( !event.turned() && site % AshRegions == AshFace );
					check( event.response.change == impact::Change::Crack );
					faceSeen = true;
				}
				++returned;
			}
			if ( route == Edge && tick == 178 ) {
				const auto& body = exchange.injuries( instance );
				const auto wet = carrion::resting( body, coat, actor.yaw );
				check( simd_all( wet.impairment == actor.load.impairment ) );
				const auto pose = ashJoints( actor.load, actor.phase );
				const auto slot = body.snapshot().surface[0].site;
				const auto id = int( roundf( slot.bindCm.x / carrion::chartStrideCm ) );
				unsigned missing = 0, kept = 0;
				for ( const auto& v : mesh.vertices ) {
					const bool hit = int( v.uv.z ) == id && v.uv.w == 2.f && v.c.w > 0.f;
					check( ( ashInjury( v.uv, v.c.w, pose ) > 0.f ) == hit );
					if ( ashRetained( v.p.xyz, v.uv, v.c.w, pose ) < 0.f ) {
						check( hit );
						++missing;
					} else if ( hit )
						++kept;
				}
				check( missing && kept );
				sockets( pose, tick );
			}
		}
		if ( omit )
			check( !incoming && !returned );
		if ( route == Edge )
			check( !incoming && returned == 1 );
		if ( route == Passive || route == Wrong )
			check( incoming == 1 && returned == 1 );
		check( incoming <= 1 && returned <= 1 );
	}
	check( faceSeen && wingSeen );
}
void gameEncounter() {
	Procession sim;
	sim.load();
	sim.review( 4 );
	sim.step( 0, {} );
	check( sim.current() == 4 && sim.visible.size() == 1 && sim.heightCm( 4 ) > 130 );
	V3 p{};
	int answers = 0;
	for ( int tick = 1; tick <= 560; ++tick ) {
		p.x -= .333f;
		sim.step( dt, p );
		if ( !sim.Snapshot().eligible )
			continue;
		check( sim.interact( p ), tick );
		if ( ++answers == 2 )
			break;
	}
	check( answers == 2 && sim.victories() == 1 && sim.visible.empty() && sim.afterimage() );
	uint64_t prior = sim.dismissalDigest();
	for ( int tick = 1; tick <= Procession::dismissalTicks; ++tick ) {
		sim.step( dt, p );
		const auto* ghost = sim.afterimage();
		check( sim.current() == -1 && !sim.struckPlayer() && !sim.interact( p ) && sim.visible.empty(), tick );
		check( bool( ghost ) == ( tick < Procession::dismissalTicks ) && sim.dismissalDigest() != prior, tick );
		prior = sim.dismissalDigest();
		if ( ghost && tick % 24 == 0 ) {
			const auto& a = ghost->actor;
			const auto pose = ashJoints( a.load, a.phase, ghost->elapsed );
			sockets( pose, tick );
		}
	}
}
} // namespace
int main() {
	try {
		using namespace orra;
		AshDrive test;
		reject( [&] { test.sight( V3{ NAN, 0, 0 }, 0 ); } );
		reject( [&] { test.step( dt * 2.f, .3f, 0, false ); } );
		reject( [&] { test.bind( {}, {}, NAN ); } );
		reject( [] { ashJoints( { {}, {}, { -1, 0, 0, 0 } }, .5f ); } );
		reject( [] { ashJoints( { {}, {}, {}, { 0, 0, NAN, 0 } }, .5f ); } );
		reject( [] { ashJoints( {}, NAN ); } );
		Mesh mesh;
		omissions( mesh );
		proveCycle( mesh );
		stress( mesh );
		carrion::Contacts contacts;
		contacts.bind( mesh, 0, mesh.indices.size() );
		crossings( mesh, contacts );
		relativeSweep( contacts );
		for ( bool second : { false, true } ) {
			for ( float yaw : { 0.f, .61f, -.61f, 2.973f } ) {
				run( mesh, contacts, yaw, second, false, yaw == 0 );
				run( mesh, contacts, yaw, second, true, false );
			}
		}
		gameEncounter();
		return 0;
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "%s\n", e.what() );
		return 1;
	}
}
