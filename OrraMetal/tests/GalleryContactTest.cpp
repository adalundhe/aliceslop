// Live OSS1 source against synthetic moving receiving stations. This
// checks contact math and attachment. The playable rig needs camera tests.
#include "Game/Enemies/GalleryContact.hpp"
#include "Game/City/SurfaceMarks.hpp"
#include <source_location>
#include <cstdio>

using namespace orra;
namespace {
constexpr uint32_t actorID = 540024;
constexpr float dt = 1.f / 120.f;
void require( bool ok, std::source_location line = std::source_location::current() ) {
	if ( !ok )
		throw std::runtime_error( "Balcony assertion line " + std::to_string( line.line() ) );
}
void reject( const auto& f ) {
	try {
		f();
	} catch ( const std::logic_error& ) {
		return;
	} catch ( const std::runtime_error& ) {
		return;
	}
	require( false );
}
float phase( int tick ) {
	const float seconds = dt * tick, release = fall::period - fall::window;
	return std::clamp( seconds < release ? .65f * seconds / release
										 : .65f + .35f * ( seconds - release ) / fall::window,
					   0.f, 1.f );
}
void verify( const Mesh& mesh ) {
	uint32_t visible = 0;
	for ( const auto& v : mesh.vertices ) {
		const auto k = unsigned( v.uv.w );
		require( k < GalleryCount && k == unsigned( fall::site( v ) ) && fall::anatomy( k ).valid() );
		visible |= markBit( int( k ) );
	}
	require( visible == ( 1u << GalleryCount ) - 1 );
	for ( size_t j = 0; j < mesh.indices.size(); j += 3 ) {
		for ( int k = 0; k < 3; ++k ) {
			const auto& v = mesh.vertices[mesh.indices[j + k]];
			const auto& w = mesh.vertices[mesh.indices[j + ( k + 1 ) % 3]];
			if ( v.uv.w == float( GalleryBracelet ) )
				require( v.uv.z == w.uv.z && v.uv.w == w.uv.w );
			const auto digit = []( const Vertex& v ) { return v.p.z < 205.f && v.uv.y >= 200 && v.uv.y < 600; };
			if ( digit( v ) && digit( w ) )
				require( int( v.uv.y ) / 100 == int( w.uv.y ) / 100 );
		}
	}
}
void bindings( Mesh& mesh, fall::Catch& reach ) {
	verify( mesh );
	auto bind = [&] { reach.bind( mesh, 0, 0, mesh.indices.size() ); };
	reject( [&] { fall::anatomy( GalleryCount ); } );
	reject( [&] { fall::source( GallerySole ); } );
	reject( [&] { reach.bind( mesh, 1, 0, mesh.indices.size() ); } );
	reject( [&] { reach.bind( mesh, 0, 0, 3 ); } );
	auto& v = mesh.vertices.at( 20768 );
	const auto original = v;
	v.p.x += .33f;
	reject( bind );
	v = original;
	v.uv.w = float( GalleryRing );
	reject( bind );
	v = original;
	v.n.xyz = -v.n.xyz;
	reject( bind );
	v = original;
	v.uv.x = std::numeric_limits<float>::quiet_NaN();
	reject( bind );
	v = original;
	GalleryLoad bearing;
	impact::Exchange exchange;
	Actor a{};
	reject( [&] { reach.deliver( exchange, {}, bearing, a, false ); } );
	bind();
	auto bad = BodyLoad{};
	bad.loss.w = -1;
	reject( [&] { galleryJoints( bad, 0 ); } );
	weather::Coating rain{};
	rain.water = 2;
	reject( [&] { bearing.advance( dt, 0, 0, false, {}, rain ); } );
	reject( [&] { bearing.advance( -dt, 0, 0, false, {}, {} ); } );
	const auto dry = bearing.digest();
	bearing.advance( 0, .6f, 1, false, {}, rain );
	require( bearing.digest() == dry );
}
struct Result {
	int tick = 0;
	float peak = 0, reach = 0, hem = 0;
	uint64_t replay = 0;
	impact::Hit hit{};
	impact::Event reply{};
	V3 lock{};
};
enum Test { Hit, Left, Right, High, Short, Cross, Lost, Blank, Moving, Passive, Wrong, Turn };
Result play( const fall::Catch& reach, Test route, V3 station, float radius, unsigned part,
			 const impact::Injuries* overrideBody = nullptr, weather::Coating wet = {} ) {
	Receiver r{};
	for ( auto& m : r.frame )
		m = matrix_identity_float4x4;
	if ( route != Blank )
		r.gloves.body.put( part == anatomy::Carried ? applause::Receipt::Edging : applause::Receipt::Trunk,
						   station, radius, uint8_t( part ) );
	if ( route == Turn || route == Wrong )
		r.parryTarget = actorID + ( route == Wrong );
	GalleryLoad bearing;
	impact::Exchange exchange;
	exchange.select( actorID );
	Result result{};
	Actor a{};
	a.instance = actorID;
	a.action = 23;
	a.pos = { 640, 0, 0 };
	V3 prior{};
	for ( int j = 1; j <= 402; ++j ) {
		a.phase = phase( j );
		const V3 root{ route == Short ? -70.f : 0.f,
					   route == Left	 ? -56.01f
					   : route == Right	 ? 56.01f
					   : route == Cross	 ? std::clamp( float( j - 154 ) * 1.12f, 0.f, 78.f )
					   : route == Moving ? std::clamp( float( 242 - j ), 0.f, 54.f )
										 : 0.f,
					   route == High ? 300.f : 0.f };
		exchange.begin( r, root, dt );
		const auto& body = overrideBody ? *overrideBody : exchange.injuries( actorID );
		const bool retreat = route == Lost && j > 190;
		a.load = bearing.advance( dt, a.phase, .69f, retreat, body, wet );
		const bool accepted = reach.deliver( exchange, r, bearing, a, retreat );
		require( accepted == bool( exchange.delivered().count ) );
		if ( accepted || exchange.returns().size() ) {
			require( result.tick == 0 && bearing.contacted() && bearing.struck() == accepted );
			result.tick = j;
			require( !reach.deliver( exchange, r, bearing, a, false ) );
			reject( [&] { bearing.receive( a.phase, {}, {}, false, false ); } );
		}
		if ( accepted ) {
			const auto& h = exchange.delivered().records[0];
			require( h.valid() && h.source == actorID && h.recipient == impact::nell && h.site.part == part );
			require( simd_dot( h.contact.velocityMps, h.contact.normal ) > 0 &&
					 simd_length( h.contact.accelerationMps2 ) > 0 );
			result.hit = h;
		}
		for ( const auto& event : exchange.returns() ) {
			require( event.hit.source == impact::nell && event.hit.recipient == actorID );
			require( event.turned() == ( route == Turn ) );
			const auto& current = exchange.injuries( actorID );
			const auto marks = impact::bindMarks( current );
			require( marks.bounds.x == 1 && marks.bounds.y == markBit( event.hit.site.part ) );
			require( simd_all( marks.rows[0].site.xyz == event.hit.site.bindCm ) );
			require( simd_all( marks.rows[0].axis.xyz == event.hit.site.facing ) );
			require( current.part( event.hit.site.part ).shock > 0 );
			result.reply = event;
		}
		const auto pose = galleryJoints( a.load, a.phase );
		for ( int i = 0; i < 2; ++i ) {
			const float sign = i ? -1.f : 1.f;
			const auto& pad = pose.pad[i];
			const auto cap = moveLink( V3{ 0, 39.f * sign, 422 }, pose.link[7 + 4 * i], false );
			const auto hip = moveLink( V3{ 0, 23.f * sign, 253 }, pose.link[15 + 3 * i], false );
			const auto ankle = moveLink( V3{ 0, 23.f * sign, 18 }, pose.link[17 + 3 * i], false );
			const auto length = []( V3 a, V3 b, float d ) {
				require( std::abs( simd_distance( a, b ) - d ) < .012f );
			};
			length( cap, pad.side.xyz, 98 );
			length( pad.side.xyz, pad.centre.xyz, 97 );
			length( hip, pad.up.xyz, 115 );
			length( pad.up.xyz, ankle, 120 );
			if ( pad.centre.w == 0 )
				require( simd_distance( pad.centre.xyz, fall::targets( a.phase ).palm[i] ) < .01f );
		}
		const auto hand = pose.pad[1].centre.xyz;
		if ( j > 1 )
			require( simd_distance( hand, prior ) < 13.f );
		prior = hand;
		if ( j == 225 ) {
			result.hem = a.load.strain.w;
			result.lock = bearing.locks().point[3][5].xyz;
		}
		result.reach = std::max( result.reach, hand.x );
		result.peak = std::max( result.peak, simd_length( a.load.loss.xyz ) );
		result.replay = std::rotl( result.replay, 11 ) ^ bearing.digest() ^ exchange.digest();
	}
	return result;
}
void paths( const fall::Catch& reach ) {
	auto torso = [&]( Test route, const impact::Injuries* damage = nullptr, weather::Coating wet = {} ) {
		return play( reach, route, V3{ 0, 0, 127 }, 14, anatomy::Thorax, damage, wet );
	};
	const auto body = torso( Hit );
	require( body.tick > 210 && body.tick < 260 && body.hit && !body.reply.hit && body.peak > 15 );
	require( torso( Hit ).replay == body.replay );
	for ( auto route : { Left, Right, High, Short, Cross, Lost, Blank } ) {
		const auto clear = torso( route );
		require( !clear.hit && !clear.reply.hit && clear.peak == 0 && clear.reach > 625 );
	}
	const auto moving = torso( Moving );
	require( moving.hit &&
			 simd_distance( moving.hit.contact.velocityMps, body.hit.contact.velocityMps ) > .3f );
	const auto knee = play( reach, Hit, V3{ 0, 0, 69 }, 5.9f, anatomy::ThighR );
	require( knee.hit && knee.hit.shape.object == impact::Object::Palm &&
			 knee.hit.shape.action == impact::Action::Pin );
	require( knee.tick > body.tick && knee.hit.shape.massKg > body.hit.shape.massKg );
	require( !play( reach, Hit, V3{ 0, 0, 159 }, 5.9f, anatomy::Head ).hit );
	const auto head = play( reach, Hit, V3{ 12, 0, 153 }, 10.f, anatomy::Head );
	require( head.hit && head.tick < body.tick );
	const auto edge = [&]( Test route ) {
		return play( reach, route, V3{ 0, 0, 110 }, 5.9f, anatomy::Carried );
	};
	const auto turn = edge( Turn );
	require( turn.reply.hit && turn.reply.turned() && !turn.hit && turn.reply.hit.site.part == GalleryRing );
	require( turn.reply.response.debris == impact::Debris::Blood );
	for ( auto route : { Passive, Wrong } ) {
		const auto graze = edge( route );
		require( graze.hit && graze.reply.hit && !graze.reply.turned() );
	}
	const auto injury = []( unsigned slot ) {
		impact::Record rec{};
		auto& p = rec.parts.at( slot );
		p.strain = p.inhibition = 1;
		p.disabled = true;
		return impact::Injuries( rec );
	};
	for ( auto slot : { GalleryWrist, GalleryForearm, GallerySupport, GalleryUpper, GalleryPalm } ) {
		const auto compromised = injury( slot );
		const auto shortfall = torso( Hit, &compromised );
		require( !shortfall.hit && shortfall.reach < 595.f );
	}
	const auto ring = injury( GalleryRing );
	const auto pose = galleryJoints( GalleryLoad::parked( ring ), .65f );
	require( pose.sheet[1].x > .9f && pose.sheet[2].x == 0 );
	require( !fall::impairment( ring ).permits( GalleryRing ) &&
			 fall::impairment( ring ).permits( GalleryMiddle ) );
	weather::Coating rain{};
	rain.water = .87f;
	rain.local.windMps = { 1.f, 3.f, 0 };
	const auto wet = torso( Hit, nullptr, rain );
	require( wet.hit && wet.tick == body.tick && std::abs( wet.hem - body.hem ) > .1f &&
			 simd_distance( wet.lock, body.lock ) > .01f );
	std::printf( "Balcony contacts at ticks %d head, %d thorax, %d thigh. Peak wrist check %.2f cm.\n",
				 head.tick, body.tick, knee.tick, body.peak );
}
void split( const Mesh& mesh, const fall::Catch& reach ) {
	const auto metal = play( reach, Turn, V3{ 30, -10, 118 }, 1.4f, anatomy::Carried );
	require( metal.reply.hit && metal.reply.hit.site.part == GalleryBracelet &&
			 metal.reply.response.debris == impact::Debris::Spark );
	const auto soft = play( reach, Turn, V3{ 36, -14, 128 }, 1.4f, anatomy::Carried );
	require( soft.reply.hit && soft.reply.hit.site.part == GalleryForearm &&
			 soft.reply.response.debris == impact::Debris::Blood );
	impact::Record worn{};
	auto& band = worn.parts[GalleryBracelet];
	band.integrityLoss = .835f;
	band.disabled = true;
	impact::Injuries injured( worn );
	impact::Events events;
	GalleryLoad bearing;
	for ( int j = 1; j <= metal.tick; ++j )
		bearing.advance( dt, phase( j ), .69f, false, injured, {} );
	const auto* event = events.apply( injured, metal.reply.hit, fall::anatomy( GalleryBracelet ) );
	require( event && event->separated && injured.part( GalleryBracelet ).detached );
	require( !events.apply( injured, metal.reply.hit, fall::anatomy( GalleryBracelet ) ) );
	bearing.receive( phase( metal.tick ), event->response.transfer.impulseNs, {}, false, true );
	std::vector<size_t> arcs;
	for ( size_t i = 0; i < mesh.vertices.size(); ++i )
		if ( mesh.vertices[i].uv.w == float( GalleryBracelet ) )
			arcs.push_back( i );
	float high = 0, lowest = 1000;
	for ( int j = 0; j <= 166; ++j ) {
		const float t = phase( metal.tick + j );
		if ( j ) {
			injured.advance( dt );
			bearing.advance( dt, t, .69f, false, injured, {} );
		}
		const auto f = galleryJoints( bearing.load(), t );
		require( f.detached == markBit( GalleryBracelet ) && !bearing.available( GalleryBracelet ) );
		const auto& locks = bearing.locks();
		if ( j < 127 ) {
			auto centre = [&]( int k ) {
				const auto& link = locks.silver[k];
				return moveLink( link.pivot.xyz, link, false );
			};
			high = std::max( high, simd_distance( centre( 0 ), centre( 1 ) ) );
			for ( auto i : arcs ) {
				const auto& v = mesh.vertices[i];
				auto p = galleryPoint( v.p.xyz, v.uv, f, locks, false );
				auto n = galleryPoint( v.n.xyz, v.uv, f, locks, true );
				require( std::abs( simd_length_squared( n ) - 1.f ) < .001f );
				lowest = std::min( lowest, p.z );
			}
		}
	}
	require( high > 28.f && lowest >= -.02f && lowest < 3.f );
	require( bearing.locks().silver[0].pivot.w == 0.f && bearing.locks().silver[1].pivot.w == 0.f );
	std::printf( "Two separated arcs, lowest posed edge %.3f cm.\n", lowest );
}
} // namespace

int main() {
	Mesh mesh;
	appendGallery( mesh );
	fall::Catch reach;
	bindings( mesh, reach );
	paths( reach );
	split( mesh, reach );
}
