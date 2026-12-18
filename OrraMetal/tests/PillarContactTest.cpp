// Indexed EFF1 against deliberately small moving receiver sets. Test
// actual disconnection, deformed vertices and the old opening as well as
// event counts. The live rig, lighting and renderer need separate tests.
#include "Game/Enemies/PillarContact.hpp"
#include "Game/Enemies/PillarSurface.hpp"
#include <cstdio>
#include <source_location>

using namespace orra;
namespace {
constexpr float dt = 1.f / 120.f;
constexpr uint32_t id = 240013;
constexpr int ticks = 672;
void check( bool ok, std::source_location at = std::source_location::current() ) {
	if ( !ok )
		throw std::runtime_error( "Broken Pillar contact line " + std::to_string( at.line() ) );
}
void reject( const auto& f ) {
	try {
		f();
	} catch ( const std::exception& ) {
		return;
	}
	check( false );
}
void binding( Mesh& model, pillar::Face& shell ) {
	for ( unsigned j = 0; j < PillarCount; ++j )
		check( pillar::profile( j ).valid() );
	reject( [] { pillar::profile( PillarCount ); } );
	reject( [] { pillar::contactShape( PillarBoot, false ); } );
	unsigned mask = 0;
	for ( const auto& v : model.vertices )
		mask |= 1u << pillarSite( int( v.uv.w ), int( v.uv.x ) );
	check( mask == ( 1u << PillarCount ) - 1 );
	auto bind = [&]() { shell.bind( model, 0, uint32_t( model.indices.size() ) ); };
	auto& pin = model.vertices.at( 50573 );
	auto saved = pin;
	pin.p.x += .4f;
	reject( bind );
	pin = saved;
	pin.uv.w = 5;
	reject( bind );
	pin = saved;
	pin.n.xyz = V3{};
	reject( bind );
	pin = saved;
	auto original = model.indices;
	std::replace( model.indices.begin(), model.indices.end(), 50573u, 50572u );
	reject( bind );
	model.indices = std::move( original );
	bind();
	check( std::abs( shell.support().height( 1.f ) - 14.894f ) < .012f );
	BodyLoad bad{};
	bad.impairment.w = 1.1f;
	reject( [&] { pillar::joints( bad, .3f ); } );
	bad.impairment.w = 0;
	bad.loss.x = .85f;
	reject( [&] { pillar::joints( bad, .3f ); } );
}

struct Pair {
	const pillar::Face& shell;
	pillar::Drive drive;
	pillar::Ruins ruins;
	impact::Exchange exchange;
	Receiver receiver{};
	Actor actor{};
	explicit Pair( const pillar::Face& face ) : shell( face ) {
		actor.pos = V3{ 640, 0, 0 };
		actor.instance = id;
		actor.action = 2;
		exchange.select( id );
		for ( auto& m : receiver.frame )
			m = matrix_identity_float4x4;
	}
	void hand( V3 p, float radius = 3.5f ) {
		receiver.gloves.body.put( applause::Receipt::Edging, p, radius, anatomy::Carried );
		receiver.parryTarget = id;
	}
	void body() { receiver.gloves.body.put( applause::Receipt::Head, V3{ 8, 0, 139 }, 11.f, anatomy::Head ); }
	void step( int i, V3 root = V3{}, bool retreat = false ) {
		exchange.begin( receiver, root, dt );
		ruins.advance( dt, shell.support(), exchange );
		actor.phase = float( i ) / ticks;
		actor.load = drive.advance( dt, actor.phase, exchange.injuries( id ), {}, ruins.pose( id ), retreat );
		const bool landed = shell.deliver( exchange, receiver, drive, actor, ruins, retreat );
		check( landed == ( exchange.delivered().count == 1 ) );
	}
};

enum class Path { Centre, Right, Left, Aloft, Graze, Empty, Retreat, Moving, Jump, Turn, Wrong };
struct Result {
	impact::Hit hit{};
	impact::Event reply{};
	float peak = 0;
	uint64_t digest = 0;
};
Result attempt( const pillar::Face& shell, Path path ) {
	Pair run( shell );
	if ( path == Path::Turn || path == Path::Wrong ) {
		run.hand( V3{ 8, 0, 139 }, 11.f );
		if ( path == Path::Wrong )
			++run.receiver.parryTarget;
	} else if ( path != Path::Empty ) {
		run.body();
		run.receiver.parryTarget = id; // A bare receiver must still take the impact.
	}
	Result r{};
	for ( int i = 333; i <= 509; ++i ) {
		V3 where{};
		if ( path == Path::Left )
			where.y = -56.1f;
		if ( path == Path::Right )
			where.y = 56.1f;
		if ( path == Path::Graze )
			where = V3{ 120, 0, 29 };
		if ( path == Path::Aloft )
			where.z = 250;
		if ( path == Path::Moving )
			where.x = .81f * ( i - 426 );
		if ( path == Path::Jump )
			where.y = i < 425 ? -160.f : 160.f;
		run.step( i, where, path == Path::Retreat );
		if ( run.exchange.delivered().count ) {
			check( !r.hit && run.drive.touching() );
			r.hit = run.exchange.delivered().records[0];
			check( r.hit.valid() && r.hit.shape.object == impact::Object::Steel );
			if ( path == Path::Graze )
				check( run.actor.load.pressure.x == 0 );
			if ( path == Path::Centre )
				check( simd_distance( r.hit.site.bindCm, r.hit.contact.pointCm ) < .001f );
		}
		for ( const auto& e : run.exchange.returns() ) {
			check( !r.reply.hit && e.hit.valid() && e.response.change == impact::Change::Dent &&
				   e.response.debris == impact::Debris::Spark );
			r.reply = e;
		}
		r.peak = std::max( r.peak, run.actor.load.pressure.y );
	}
	check( !run.drive.touching() );
	r.digest = run.drive.digest() ^ run.exchange.digest();
	return r;
}

void contacts( const pillar::Face& face ) {
	const auto centre = attempt( face, Path::Centre );
	check( centre.hit && !centre.reply.hit && centre.hit.site.part == anatomy::Head );
	check( centre.hit.shape.action == impact::Action::Strike && centre.peak > .55f );
	check( simd_length( centre.hit.contact.accelerationMps2 ) > .1f );
	check( centre.digest == attempt( face, Path::Centre ).digest );
	for ( auto path : { Path::Left, Path::Right, Path::Aloft, Path::Retreat, Path::Empty, Path::Jump } ) {
		const auto miss = attempt( face, path );
		check( !miss.hit && !miss.reply.hit );
	}
	const auto glance = attempt( face, Path::Graze );
	check( glance.hit && glance.peak < centre.peak );
	const auto rush = attempt( face, Path::Moving );
	check( rush.hit && rush.peak > centre.peak &&
		   simd_distance( rush.hit.contact.velocityMps, centre.hit.contact.velocityMps ) > .5f );
	const auto turn = attempt( face, Path::Turn ), wrong = attempt( face, Path::Wrong );
	check( !turn.hit && turn.reply.turned() && turn.reply.hit.site.part == PillarCup );
	check( simd_length( turn.reply.hit.slideInBind ) > .15f && turn.peak < centre.peak );
	check( wrong.hit && wrong.reply.hit && !wrong.reply.turned() && wrong.hit.site.part == anatomy::Carried );
	printf( "Pillar cup %.3f, moving %.3f, turned %.3f\n", centre.peak, rush.peak, turn.peak );
}

void organs( const pillar::Face& face ) {
	const auto turn = [&]( V3 p, unsigned part ) {
		Pair run( face );
		run.hand( p, 5.f );
		int events = 0;
		for ( int i = 333; i < 503; ++i ) {
			run.step( i );
			for ( const auto& e : run.exchange.returns() ) {
				++events;
				check( e.hit.site.part == part && e.turned() );
				check( run.exchange.injuries( id ).part( part ).integrityLoss > 0 );
				check( run.exchange.injuries( id + 1 ).part( part ).integrityLoss == 0 );
			}
		}
		check( events == 1 );
		return run.actor.load;
	};
	const auto helmet = turn( V3{ 48, -65, 159 }, PillarHelm );
	const auto shank = turn( V3{ 68, 29, 69 }, PillarShin );
	const auto arm = turn( V3{ 18, 18, 117 }, PillarArm );
	check( helmet.impairment.y == 0 && shank.impairment.z > 0 && shank.impairment.w == 0 );
	check( arm.impairment.y > 0 && shank.impairment.y == 0 );
}

void support() {
	// Isolate a jammed drive at each support. Compare both final foot
	// anchors. A jam after takeoff cannot slide the foot to a closer mark.
	for ( int slot : { PillarShin, PillarCounterShin, PillarCup } ) {
		impact::Record state{};
		auto& q = state.parts[slot];
		q.inhibition = 1;
		q.integrityLoss = .72f;
		q.disabled = true;
		const impact::Injuries broken( state ), intact{};
		pillar::Drive drive, late;
		for ( int i = 0; i <= ticks; ++i ) {
			const auto t = float( i ) / ticks;
			auto load = drive.advance( dt, t, broken, {}, {}, false );
			auto pose = pillar::joints( load, t );
			const auto sudden = late.advance( dt, t, i < 400 ? intact : broken, {}, {}, false );
			const auto delayed = pillar::joints( sudden, t );
			for ( int leg = 0; leg < 2; ++leg ) {
				const V3 anchor = moveLink( V3{ 16, 0, -14 }, pose.link[21 + leg * 3], false );
				check( simd_distance( anchor, pose.link[27 + leg].shift.xyz ) < .001f );
				check( std::abs( simd_distance( pose.link[19 + leg * 3].shift.xyz, pose.pad[leg].up.xyz ) -
								 78.f ) < .001f );
			}
			if ( t > .59f && t < .74f ) {
				check( pose.link[27].shift.x < 490.f && delayed.link[27].shift.x == 531.f );
				check( pose.link[28].shift.x == 422.f );
			}
			if ( t > .65f && t < .699f ) {
				check( std::abs( pose.pad[0].front.z - 8.f ) < .002f );
				check( std::abs( pose.pad[0].front.x - ( 600.f - pillar::shortfall * load.impairment.x ) ) <
					   .002f );
			}
		}
	}
}
void cloth() {
	weather::Coating wet{}, wind{};
	wet.water = 1.f;
	wind.local.windMps = V3{ -12.f, 3.f, 0 };
	impact::Record damage{};
	damage.parts[PillarThread].inhibition = 1.f;
	const impact::Injuries worn( damage );
	pillar::Drive dry, saturated, loose, gust;
	float hide = 0, tape = 0, slip = 0, air = 0;
	for ( int i = 0; i <= ticks; ++i ) {
		const float t = float( i ) / ticks;
		auto a = dry.advance( dt, t, {}, {}, {}, false );
		auto b = saturated.advance( dt, t, {}, wet, {}, false );
		auto c = loose.advance( dt, t, worn, {}, {}, false );
		auto d = gust.advance( dt, t, {}, wind, {}, false );
		hide = std::max( hide, std::abs( b.strain.x - a.strain.x ) );
		tape = std::max( tape, std::abs( b.strain.y - a.strain.y ) );
		slip = std::max( slip, std::abs( c.strain.y - a.strain.y ) );
		air = std::max( air, simd_length( a.strain.xy - d.strain.xy ) );
	}
	check( hide > .001f && tape > .001f && std::abs( hide - tape ) > .001f && slip > .005f && air > .02f );
	printf( "Pillar wet hide %.4f cm, tape %.4f cm, free thread %.4f cm, wind %.4f cm\n", hide, tape, slip,
			air );
}
int separate( const Mesh& mesh, const pillar::Face& shell, float speedCmPerStep ) {
	Pair run( shell );
	run.hand( V3{ 27, 20, 160 } );
	int returns = 0, breaks = 0, stops = 0;
	const V3 axis{ 1, 0, 0 }, lever{ 0, .14f, 0 }, impulse{ 0, 0, 2.8f };
	check( pillar::openingSpeed( 0, lever, impulse, axis ) > pillar::openingSpeed( 0, -lever, impulse, axis ) );
	FingerLink previous{};
	bool tracking = false;
	bool disabled = false;
	V4 still{};
	std::vector<Vertex> arch;
	for ( const auto& v : mesh.vertices )
		if ( v.uv.w == 29 )
			arch.push_back( v );
	const auto step = [&]( int i ) {
		run.receiver.gloves.body.sites[0].x = 27.f + std::clamp( ( i - 424 ) * speedCmPerStep, -24.f, 18.f );
		run.step( i );
	};
	for ( int lap = 0; lap < 25 && !breaks; ++lap ) {
		for ( int i = 0; i <= ticks; ++i ) {
			step( i );
			check( !run.exchange.delivered().count );
			for ( const auto& e : run.exchange.returns() ) {
				++returns;
				check( e.hit.site.part == PillarArch && e.hit.recipient == id && e.turned() );
				disabled |= e.disabled;
				if ( e.separated ) {
					++breaks;
					reject( [&] { run.ruins.releaseArch( e, run.drive, run.actor ); } );
				}
			}
			const auto state = run.actor.load;
			if ( breaks && !tracking ) {
				previous = pillar::joints( state, run.actor.phase ).link[29];
				tracking = true;
			}
			if ( state.loss.x <= 0 )
				continue;
			const auto pose = pillar::joints( state, run.actor.phase );
			check( std::abs( simd_dot( previous.rotation, pose.link[29].rotation ) ) > .997f );
			check( simd_distance( previous.shift.xyz, pose.link[29].shift.xyz ) < 9.f );
			previous = pose.link[29];
			float low = 1.e9f;
			for ( const auto& v : arch )
				low = std::min( low, pillarPoint( v.p.xyz, v.uv, pose, false ).z );
			check( low >= -.001f );
			if ( state.loss.x == 1.f ) {
				check( std::abs( low ) < .001f );
				if ( ++stops == 1 )
					still = state.loss;
				check( simd_all( still == state.loss ) );
			}
		}
	}
	check( returns > 1 && disabled && breaks == 1 && stops > 8 );
	check( !simd_any( run.ruins.pose( id + 1 ) != 0.f ) );
	auto digest = run.ruins.digest();
	// There used to be a sweep at this exact location. Gravity must not
	// teleport the casting back to the shoulder on the next approach.
	for ( int i = 0; i <= ticks; ++i ) {
		step( i );
		check( !run.exchange.delivered().count && run.exchange.returns().empty() );
		check( simd_all( run.actor.load.loss == still ) && run.ruins.digest() == digest );
	}
	const auto& wounds = run.exchange.injuries( id );
	const auto parked = pillar::parked( wounds, still );
	check( simd_all( parked.loss == still ) );
	reject( [&] { pillar::parked( wounds, {} ); } );
	run.receiver.gloves.body = {};
	run.receiver.parryTarget = 0;
	run.body();
	for ( int i = 0; i <= ticks; ++i )
		run.step( i );
	check( run.drive.struck() );
	run.exchange.dismiss( id );
	run.ruins.advance( dt, shell.support(), run.exchange );
	check( run.ruins.digest() == 0 );
	printf( "Pillar arch released after %d turns, centre z %.3f cm, %d sleeping samples\n", returns, still.w,
			stops );
	return returns;
}
} // namespace
int main() {
	try {
		Mesh model;
		pillar::append( model );
		pillar::Face shell;
		binding( model, shell );
		contacts( shell );
		organs( shell );
		support();
		cloth();
		const int fixed = separate( model, shell, 0.f );
		const int approaching = separate( model, shell, 2.3f );
		check( approaching < fixed );
	} catch ( const std::exception& e ) {
		fprintf( stderr, "%s\n", e.what() );
		return 1;
	}
}
