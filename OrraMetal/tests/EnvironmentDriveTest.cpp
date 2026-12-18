// A real free body, a driven pose and the same barriers used during play.
// No fitted mesh is loaded. Only a signed body load may reach the actor.
#include "Game/Runtime/Observe.hpp"
#include "Game/Physics/DriveFrame.hpp"
#include "Game/Physics/Matter.hpp"
#include "Game/Physics/RigidMass.hpp"
#include "Game/Runtime/Residency.hpp"
#include <cmath>
#include <memory>
#include <stdexcept>

using namespace orra;
namespace {
using physics::Arrival;
using physics::Material;
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}
// One measured station isolates a single receiver pair. Keep the actual
// wrist and ground samples. No change to the evaluator or to the rig.
Receiver isolated( const Rig& rig ) {
	auto r = receiver( rig );
	auto& body = r.gloves.body;
	for ( unsigned i = 0; i < body.start[applause::Receipt::Count]; ++i ) {
		if ( body.parts[i] != anatomy::Ribs )
			continue;
		const auto point = body.sites[i];
		body = {};
		body.put( applause::Receipt::Trunk, point.xyz, point.w, anatomy::Ribs );
		return r;
	}
	throw std::logic_error( "Missing measured body station" );
}
// Repeat only while the solved pose is still current. A span from the
// old solve must never be looked up through a subsequent world step.
struct Replay {
	const Arrival& value;
	std::span<const physics::Probe> pose;
	auto drivenSites() const { return pose; }
	void deliver( auto&& f ) const { f( value ); }
};
struct SceneTest {
	Registry entities;
	Entity player{}, camera{};
	Residency live;
	City city;
	Cast cast;
	Rig rig;
	Procession game;
	physics::World world;

	void move( const Perception& cue = {} ) {
		rig.stepTick( {}, false, city, cast, false, false, cue, false, {}, &entities );
	}
	SceneTest() {
		live.initialize( entities, player, camera );
		city.stream( rig.position );
		move();
		world.stream( city, rig.position, entities );
	}
	void solve( const Receiver& r ) {
		game.step( SimulationTick, rig.position, r, nullptr, &city, nullptr, &entities );
		live.publish( entities, cast, game );
		world.step( city, rig, r, cast, game, entities );
	}
	bool admitted( const Arrival& a ) const {
		if ( !impact::currentSite( entities, player, a, world.drivenSites() ) )
			return false;
		const auto decision =
			player.send( impact::EnvironmentRequest{ a } )
				.run( Context<impact::EnvironmentServices>{ entities, { rig.injuries(), 0 } } );
		return decision && decision.value().accepted;
	}
	Arrival deliver( const Receiver& r, bool miss = false ) {
		// Read a copy for the independent checks. Production consumption
		// still goes directly through the world's own delivery cursor.
		auto snapshot = world;
		Arrival actual;
		const auto n = snapshot.deliver( [&]( const Arrival& a ) { actual = a; } );
		check( n == unsigned( !miss ), "Unexpected physical pair count" );
		const auto digest = world.digest();
		game.resolveEnvironment( entities, world, r, rig.position, rig.injuries() );
		check( !world.deliver( []( const Arrival& ) {} ) && digest == world.digest(),
			   "Consumption replayed a receipt or changed the solver" );
		const auto& b = game.incoming();
		if ( miss ) {
			check( !b.loaded(), "Clearance created a combat load" );
			return {};
		}
		check( admitted( actual ) && b.valid() && b.addressed == player && !b.count && b.support.active() &&
				   b.support.count == 1 && b.support.recipient == impact::nell &&
				   simd_all( b.support.impulseNs == ( actual.appliedToRecipient ? V3{} : actual.impulseNs ) ),
			   "Uncharted transfer changed owner, impulse or journal" );
		const auto payment = b.digest();
		Replay duplicate{ actual, world.drivenSites() };
		game.resolveEnvironment( entities, duplicate, r, rig.position, rig.injuries() );
		check( b.digest() == payment, "Consumer charged a repeated solver serial" );
		return actual;
	}
	void fallback( const Arrival& landing ) const {
		constexpr auto prefix = 0x1fffULL << 48;
		const auto outside = float( StaticTile::halfWidth * StaticTile::centimetres );
		for ( float x : { -1.f, outside } ) {
			auto hit = rig.touchdown();
			hit.pointCm = { x, 100.f, 0.f };
			const auto tile = StaticTile::at( hit.pointCm.xy );
			const auto source = prefix | ( tile.inside() ? tile.index() + 1u : 0u );
			auto arrivals = std::make_unique<physics::Arrivals>();
			arrivals->landing( impact::nell, landing.site, source, Material::None, hit );
			Arrival actual;
			check( arrivals->deliver( [&]( const Arrival& a ) { actual = a; } ) == 1 && admitted( actual ),
				   "Valid chartless terrain fallback was discarded" );
			auto bad = actual;
			bad.source = source + 1;
			check( !admitted( bad ), "Wrong terrain tile accepted" );
			if ( tile.inside() ) {
				bad.source = prefix;
				check( !admitted( bad ), "Zero terrain tile inside the atlas" );
			}
		}
		auto bad = landing;
		bad.appliedToRecipient = false;
		check( !admitted( bad ), "Unapplied support accepted" );
		bad = landing;
		bad.part = anatomy::FootL;
		check( !admitted( bad ), "Root landing claimed a foot" );
		bad = landing;
		bad.site += 1ull << 16;
		check( !admitted( bad ), "Stale landing placement accepted" );
		bad = landing;
		bad.site = ( bad.site & ~0xffffULL ) | 0x3000u;
		check( !admitted( bad ), "Root landing claimed a tread station" );
		bad = landing;
		bad.chart = true;
		bad.patchAreaCm2 = 1;
		bad.bindNormal = { 0, 0, -1 };
		check( !admitted( bad ), "Root landing claimed a chart" );
	}
	void exercise( bool miss ) {
		// Isolate the free body's momentum change over the one solved
		// interval. Rig gravity remains live for the entire flight.
		world.setGravity( {} );
		const auto r = isolated( rig );
		const auto pose = physics::observePose( entities, impact::nell,
												physics::WornFrame{ rig, r, rig.position - world.originCm() } );
		check( pose && pose.value().count && pose.value().points[0].part == anatomy::Ribs,
			   "Failed to sample the registered wearer" );
		const auto target = pose.value().points[0];
		physics::Body b;
		b.id = ( 5ull << 60 ) | 119;
		b.material = Material::Iron;
		b.shape = { physics::Geometry::Sphere, { 5, 5, 5 } };
		b.densityKgM3 = physics::substance( b.material ).densityKgM3;
		b.velocityMps = { 0, 0, 12 };
		b.friction = 0;
		b.restitution = .3f;
		const float travel = 100 * SimulationTick * b.velocityMps.z;
		const float radius = target.radiusCm + b.shape.halfCm.x;
		b.positionCm = target.localCm - V3{ 0, 0, radius + travel * .5f };
		if ( miss ) {
			const float dz = radius - travel * .5f, clearance = radius + .25f;
			b.positionCm.x += std::sqrt( clearance * clearance - dz * dz );
		}
		world.add( b, entities );
		solve( r );
		const auto actual = deliver( r, miss );
		const auto cue = perceive( rig, city, cast, game );
		if ( miss ) {
			move( cue );
			check( !rig.airborne() && !rig.injuryEvents().loaded(), "Near miss moved the receiver" );
			return;
		}
		check( actual.cause == Arrival::Cause::Dynamic && !actual.chart && !actual.appliedToRecipient &&
				   actual.source == b.id && actual.site == target.id && actual.part == target.part &&
				   actual.instance == impact::nell && actual.material == b.material && actual.impulseNs.z > 0 &&
				   std::abs( actual.fraction - .5f ) < .001f && actual.recipientJ > 0,
			   "Missing or misaddressed solved contact" );
		check( world.bodies().size() == 1 && world.bodies().front().id == b.id &&
				   simd_length( actual.impulseNs + physics::massKg( b ) * ( world.bodies().front().velocityMps -
																			b.velocityMps ) ) < .002f,
			   "Signed impulse disagrees with source momentum change" );
		auto invalid = actual;
		invalid.material = Material::None;
		check( !admitted( invalid ), "Dynamic source borrowed the terrain fallback" );
		check( !impact::currentSite( entities, player, actual, std::span<const physics::Probe>{} ),
			   "Dynamic station accepted without the solved pose" );
		const float dv = 100 * actual.impulseNs.z / float( rig.supportedMassKg() );
		move( cue );
		const auto& events = rig.injuryEvents();
		check( !events.size() && !rig.injuries().active() &&
				   events.load().digest() == game.incoming().support.digest() && rig.airborne() &&
				   std::abs( rig.verticalCmps() - ( dv - SimulationTick * physics::gravityCm ) ) < .001,
			   "First physical load failed to reach the owner once" );
		move( cue );
		check( !events.loaded(), "Replayed support was republished" );
		check( std::abs( rig.verticalCmps() - ( dv - 2 * SimulationTick * physics::gravityCm ) ) < .001,
			   "Repeated perception changed the flight" );
		for ( unsigned i = 0; i < 240 && rig.airborne(); ++i )
			move();
		check( !rig.airborne() && rig.touchdown(), "No observed return to support" );

		// Retire the fixture body before resuming the rigid world. A new
		// solve still owes the same owner one support receipt in sequence.
		world.reset( city, rig.position, cast, entities );
		const auto grounded = receiver( rig );
		solve( grounded );
		const auto landing = deliver( grounded );
		check( landing.cause == Arrival::Cause::Landing && landing.serial > actual.serial &&
				   landing.appliedToRecipient && landing.impulseNs.z > 0 && !landing.chart &&
				   landing.part == UINT8_MAX && landing.site == ( actual.site | 0xffffULL ) &&
				   simd_all( landing.worldCm == rig.touchdown().pointCm ),
			   "Missing support or false material attribution" );
		fallback( landing );
		world.step( city, rig, grounded, cast, game, entities );
		check( !world.deliver( []( const Arrival& ) {} ), "Frozen touchdown published twice" );
		move( perceive( rig, city, cast, game ) );
		check( !rig.airborne() && !rig.touchdown() && !rig.verticalCmps() && !rig.injuries().active() &&
				   !events.size() && events.load().digest() == game.incoming().support.digest(),
			   "Landing applied an impulse twice or created a material event" );
	}
};
} // namespace
int main() {
	std::make_unique<SceneTest>()->exercise( true );
	std::make_unique<SceneTest>()->exercise( false );
}
