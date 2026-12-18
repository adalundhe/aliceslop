#include "Game/Runtime/Observe.hpp"
#include <stdexcept>
#include "OrraTissueData.h"
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Characters/Nell/Groom.hpp"
#include "Game/Runtime/Residency.hpp"
#include "Game/Combat/ArrestSurface.hpp"
#include "Game/Physics/TravelCapture.hpp"
#include "Game/Combat/Exchange.hpp"
#include "Game/Combat/ForcePath.hpp"
#include "Game/Enemies/Procession.hpp"
#include "Game/Combat/EncounterContact.hpp"
namespace {
using namespace orra;
using namespace orra::impact;
constexpr auto caller = 17u;
constexpr Part source{ Medium::Iron, 10 };
constexpr Location tip{ {}, { 1, 0, 0 }, 0 };
void check( bool ok, const char* message ) {
	if ( !ok )
		throw std::logic_error( message );
}
struct EmptyEnvironment {
	std::span<const physics::Probe> drivenSites() const { return {}; }
	void deliver( auto&& ) const {}
};
} // namespace
using namespace orra;
namespace study {
using namespace combat;
using namespace impact;
using physics::travel::Trace;
struct Span {
	V3 old{}, end{};
	physics::travel::Stops stops{};
};
// First real wall reached in the loaded district. No target name or
// authored address is used in the contact or work rules.
Span paid( const City& city, float speed, float kg ) {
	check( speed < 0, "Horizontal transfer" );
	constexpr double dt = 1. / SimulationHz;
	for ( auto p : city.parcels() ) {
		const auto list = city.boundaries( p );
		for ( const auto& b : list ) {
			auto c = physics::boundaryCentre( p, b );
			if ( b.matter == City::Matter::Water || b.half.y < 55 || c.z + b.half.z < 155 ||
				 c.z - b.half.z > 65 )
				continue;
			auto start = c;
			start.x += b.half.x + 28.f - .58f * speed * dt;
			start.z = 0;
			auto goal = start;
			goal.x += speed * dt;
			Trace t;
			t.old = start;
			t.afterCast = t.proposed = goal;
			t.dt = dt;
			t.kg = kg;
			t.afterTravel = city.measuredTravel( start, goal, 28, 165, t );
			const double clipped = std::clamp( ( t.afterTravel.x - start.x ) / dt, double( speed ), 0. );
			t.record( 0, t.afterTravel, {}, speed, 0, clipped );
			if ( t.settled.count == 1 && t.settled.axes[0].axisFraction > .1 &&
				 t.settled.axes[0].axisFraction < .9 && arrest::backing( t.settled.axes[0].face.material ) &&
				 simd_all( city.travel( start, goal, 28, 165 ) == t.afterTravel ) )
				return { start, t.afterTravel, t.settled };
		}
	}
	return {};
}
struct Scene {
	City city, level;
	Cast cast;
	std::unique_ptr<Procession> game = std::make_unique<Procession>();
	EmptyEnvironment none;
	std::shared_ptr<Nell> model = std::make_shared<Nell>();
	std::shared_ptr<EyeStudy> eyes = std::make_shared<EyeStudy>();
	std::shared_ptr<const StrandStudy> strands;
	std::shared_ptr<const ReceivingSkin> skin;
	float kg = OrraTissue::BodyKg + OrraTissue::CarriedKg;
	Scene() {
		model->load();
		eyes->baseline = model->prepareEyes( eyes.get() );
		skin = ReceivingSkin::fit( model );
		Groom groom;
		groom.load( model->mesh );
		strands = groom.study;
		city.stream( {} );
		cast.load();
		game->load();
		game->prepareContact( *skin );
	}
	struct Result {
		int contact = -1, station = -1, guard = -1, wall = -1, secondary = -1, firstLoss = -1;
		unsigned externalCount = 0, charged = 0, life = 10000;
		V3 push{};
		float delta = 0, fraction = -1;
		bool broken = false, linkedWall = false;
		uint64_t loadSerial = 0;
	};
	Result sample( V3 start, float heading, bool approachLeft, bool removeDistrict ) {
		constexpr float approach = 21.f, weight = 226.79619f;
		constexpr int reach = 16, limit = 76;
		// Both fixtures see the same paid contact. Only the space
		// available afterwards differs. A second empty journal checks
		// that a stale event cannot injure an already updated body.
		Registry world;
		Residency resident;
		Entity player, camera;
		resident.initialize( world, player, camera );
		const auto who = ArrestBinding::read( world, nell );
		check( bool( who ), "Missing receiver" );
		auto id = world.create();
		check( world.bind( caller, id ), "Caller identity" );
		attachContact( world, id, caller );
		game->review( -1 );
		Exchange ex;
		auto scope = ex.bind( &world );
		ex.select( caller );
		Rig r;
		r.attachEyes( eyes );
		r.attachSurfaces( skin );
		r.attachDress( model->dress );
		r.attachSettings( model->settings );
		r.attachStrands( strands );
		r.position = start;
		r.yaw = heading;
		constexpr int request = 12;
		const int begin = request + reach;
		// Before release both endpoints see the same normally timed warning.
		// A measured start on the offered side defines the controlled line.
		// After the anchor sample the source moves in a straight line. It
		// never homes on a later pose and cannot correct a missed contact.
		const V3 step = { -approach, 0, 0 };
		V3 path{};
		Result out;
		for ( int i = 0; i < limit; ++i ) {
			Perception cue{};
			if ( i < begin + 7 ) {
				cue.target = cue.challenger = caller;
				cue.arrival = approachLeft ? -1 : 1;
				cue.markCm = start + V3{ 195, approachLeft ? -60.f : 60.f, 147 };
				cue.interest = .96f;
				cue.warning = .90f;
				cue.breadth = .68f;
			}
			if ( i ) {
				for ( const auto& e : ex.returns() )
					cue.confirm( e );
				const auto& answer = ex.intercept();
				if ( answer.confirmed( caller ) ) {
					cue.reply = answer.reply;
					cue.target = caller;
					cue.landedStroke = 0;
					cue.serial = uint8_t( 64u | ( cue.reply.serial() & 15u ) );
				}
				cue.damage = ex.delivered();
				for ( const auto& h : cue.damage ) {
					check( h.external.serial && h.external.appliedToRecipient && h.serial > out.loadSerial,
						   "Direct loss, stale receipt or duplicate impulse" );
					out.secondary = i;
					++out.externalCount;
					cue.react( h, evaluate( h, anatomy::tissue( h.site.part ) ) );
				}
			}
			check( cue.valid(), "Invalid projection" );
			r.stepTick( V2{}, false, ( removeDistrict && out.guard >= 0 ) ? level : city, cast, false, false,
						cue, i == request, {}, &world );
			const auto load = r.guardImpact();
			if ( load.serial ) {
				check( out.guard < 0 && r.injuries().vitals().life == 10000,
					   "Duplicate or direct turn damage" );
				out.loadSerial = load.serial;
				out.guard = i;
				out.push = load.impulseNs;
				out.broken = load.broken;
			}
			auto current = receiver( r, r.parryTarget() );
			out.delta = std::max( out.delta, start.x - r.position.x );
			ex.begin( current, r.position, SimulationTick );
			if ( i == begin - 1 )
				path = r.position + ( approachLeft ? current.gloves.near : current.gloves.far ).origin -
					   2.5f * step;
			if ( i >= begin && i < begin + 7 && out.contact < 0 ) {
				Crossing w;
				const auto a = path + step * float( i - begin );
				// The first span has no preceding sample.
				ex.gather( w, { a, a + step, a - step, i > begin }, 5.5f, 1 );
				if ( w.arrived() ) {
					const Shape item{ impact::Object::Palm, impact::Action::Strike, weight, { 11, 11 } };
					if ( ex.commit( current, item, ex.palm( w, 0 ), tip, source, true ) ) {
						out.contact = i;
						out.station = current.part( w.station );
						out.fraction = w.time;
					}
				}
			}
			ex.finishFlights();
			game->step( SimulationTick, r.position, current, nullptr, nullptr, nullptr, &world );
			const auto& stopped = r.wallStops();
			const auto& path = r.forcePath().trace();
			if ( path.active() ) {
				check( path.subject == who && path.interval == stopped.interval, "Stale external motion" );
			}
			for ( unsigned n = 0; n < stopped.count; ++n ) {
				if ( path.wall( n ) ) {
					check( path.active() && path.first <= path.interval, "Stale wall origin" );
					for ( const auto& entry : path.origin.entries() ) {
						if ( entry.kind == MotionOrigin::Kind::Return ) {
							check( entry.serial == out.loadSerial && entry.actor == caller,
								   "Wrong origin for turn" );
							out.linkedWall = true;
						}
					}
				}
				if ( out.wall < 0 )
					out.wall = i;
			}
			ex.resolveStops( world, stopped, current, r.position, r.injuries(),
							 [&]( uint32_t, const ArrestBill& evaluated ) {
								 check( evaluated.consistent(), "Invalid secondary work" );
								 if ( evaluated.loaded() )
									 ++out.charged;
							 } );
			const auto state = ex.delivered().digest();
			ex.resolveStops( world, stopped, current, r.position, r.injuries(),
							 []( uint32_t, const auto& ) { check( false, "Repeated wall interval" ); } );
			check( ex.delivered().digest() == state, "Repeated interval changed the grant" );
			game->resolveEnvironment( world, none, current, r.position, r.injuries(), stopped );
			const auto& issued = game->incoming();
			check( issued.valid() && issued.addressed == who.entity, "Lost the recipient" );
			if ( out.guard >= 0 )
				check( !issued.count, "Separate stale journal duplicated the earlier serial" );
			out.life = r.injuries().vitals().life;
			if ( out.life < 10000 && out.firstLoss < 0 )
				out.firstLoss = i;
		}
		return out;
	}
	void run() {
		const auto station = paid( city, -420.f, kg );
		check( station.stops.count, "Missing real station" );
		V3 start = station.end + V3{ 8, 0, 0 };
		start.z = city.floor( start );
		check( level.floor( start ) == start.z, "Unmatched support" );
		unsigned paidSites = 0, sheltered = 0;
		for ( bool left : { true, false } )
			for ( float heading : { float( M_PI / 12. ), float( M_PI / 4. ) } ) {
				const auto close = sample( start, heading, left, false ),
						   clear = sample( start, heading, left, true );
				check( close.contact >= 0 && close.fraction == clear.fraction &&
						   close.contact == clear.contact && close.station == clear.station &&
						   close.guard == clear.guard && close.broken == clear.broken &&
						   simd_all( close.push == clear.push ) && close.loadSerial == clear.loadSerial,
					   "Different first contact in open district" );
				check( close.guard > close.contact && close.broken && close.wall > close.guard &&
						   close.linkedWall,
					   "Missing guard to wall transfer" );
				check( clear.wall < 0 && clear.firstLoss == -1 && clear.life == 10000 && !clear.externalCount &&
						   clear.delta > close.delta,
					   "Open path lost health or momentum" );
				if ( close.life < 10000 ) {
					check( close.externalCount == 1 && close.firstLoss == close.wall + 1 &&
							   close.secondary == close.firstLoss && close.charged == 1,
						   "Wall loss did not follow exactly one accepted contact" );
					++paidSites;
				} else {
					check( !close.externalCount, "Ineffective wall event" );
					++sheltered;
				}
				std::printf(
					"Guard side %u yaw %.3f serial %llu at %d stop %d travel %.3f vs %.3f cm loss %u vs %u\n",
					unsigned( left ), heading, (unsigned long long)close.loadSerial, close.guard, close.wall,
					close.delta, clear.delta, 10000 - close.life, 10000 - clear.life );
			}
		check( paidSites && sheltered, "Missing either paid or protected fitted contact" );
	}
};

} // namespace study
int main() {
	try {
		std::make_unique<study::Scene>()->run();
		std::puts( "GuardWallTest passed" );
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "GuardWallTest failed %s\n", e.what() );
		return 1;
	}
}
