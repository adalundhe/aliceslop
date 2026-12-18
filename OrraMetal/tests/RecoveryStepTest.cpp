// Actual opposed exchange plus independent, identically shaped loads at
// different points in a step. Measure both ends of the last loaded interval.
#include "tests/FootSupport.hpp"
#include "Game/Combat/Combat.hpp"
#include "Game/Characters/Nell/Groom.hpp"
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Characters/Garments/DressMotion.hpp"
#include "Game/City/Tape.hpp"
#include "Game/Runtime/Observe.hpp"
#include "Game/Combat/ParryRoute.hpp"
#include "Game/Physics/FlightCourse.hpp"
#include "Game/Runtime/Residency.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

namespace {
using namespace orra;
constexpr double dt = SimulationTick;
void require( bool ok, const char* what ) {
	if ( !ok )
		throw std::logic_error( what );
}
V3 point( const Rig& r, int joint, V3 rest ) {
	auto p = simd_mul( r.bones[joint], simd_make_float4( rest, 1.f ) ).xyz;
	const float c = std::cos( r.yaw ), s = std::sin( r.yaw );
	return r.position + V3{ c * p.x - s * p.y, s * p.x + c * p.y, p.z };
}
struct Reading {
	test::FootSupport foot[2];
	V3 root{}, knee[2]{};
	float grade = 0, travel = 0, kneeChange = 0, relative = 0, slide = 0, socket = 0, under = 0;
	float roller = 0, freeStep = 0, catchKnee = 0, firstFloor = 0;
	bool priorAir = false;
	int released = 0, landings = 0, linked = 0, raised = 0;
	void sample( const Rig& r ) {
		const float floor = r.supportZ();
		const bool air = r.airborne();
		const auto& touchdown = r.touchdown();
		const auto delta = r.position - root;
		if ( air && !priorAir )
			++released;
		if ( touchdown ) {
			++landings;
			require( !air && touchdown.fraction >= 0 && touchdown.fraction <= 1, "Invalid floor fraction" );
			firstFloor = std::max(
				firstFloor, simd_distance( touchdown.pointCm.xy, root.xy + delta.xy * touchdown.fraction ) );
		}
		bool support = false;
		for ( int i : { 0, 1 } ) {
			const int shin = 10 + 3 * i;
			const float side = i ? 8.8f : -8.8f;
			const V3 a{ -.8f, side, 10.f }, k{ 1.2f, side, 49.3f };
			const auto pos = point( r, shin, k );
			const auto change = pos - knee[i];
			require( std::isfinite( simd_length( pos ) ), "Non-finite knee" );
			socket = std::max( { socket, simd_distance( pos, point( r, shin - 1, k ) ),
								 simd_distance( point( r, shin + 1, a ), point( r, shin, a ) ) } );
			auto& observer = foot[i];
			const bool valid = observer.valid;
			const auto old = observer.prior;
			const auto pads = test::tread( r, i );
			const auto s = observer.observe( pads, floor );
			support |= s.down;
			under = std::max( under, -s.gapCm );
			if ( valid ) {
				kneeChange = std::max( kneeChange, simd_length( change ) );
				if ( touchdown )
					catchKnee = std::max( catchKnee, simd_length( change ) );
				// Free travel is visible motion. Compare a pad against the
				// same point rather than whichever happens to be lowest now.
				if ( s.linked && !priorAir && !air ) {
					++linked;
					roller = std::max( roller, s.driftCm );
				}
				if ( !s.down ) {
					++raised;
					freeStep = std::max( freeStep, s.travelCm );
				}
				for ( size_t j = 0; j < pads.size(); ++j ) {
					const auto shift = pads[j] - old[j];
					travel = std::max( travel, simd_length( shift ) );
					// These passive transfers have no commanded yaw or flight
					// action. Compare to the solved translation, not zero.
					if ( air || ( touchdown && priorAir ) ) {
						const auto dx = touchdown ? touchdown.pointCm - root : delta;
						relative = std::max( relative, simd_length( shift - dx ) );
					}
					if ( !air && !priorAir && !touchdown && std::abs( pads[j].z - floor ) < .01f &&
						 std::abs( old[j].z - grade ) < .01f )
						slide = std::max( slide, simd_length( shift.xy ) );
				}
			}
			knee[i] = pos;
		}
		require( air || support, "Both tread patches missing on flat support" );
		grade = floor;
		priorAir = air;
		root = r.position;
	}
	bool report( const std::string& name ) const {
		std::printf(
			"%s flights %d landings %d floorError %.6f foot %.5f free %.5f raised %d knee %.5f landingKnee "
			"%.5f relativeKick %.5f linked %d roll %.5f slide %.5f joints %.6f below %.5f\n",
			name.c_str(), released, landings, firstFloor, travel, freeStep, raised, kneeChange, catchKnee,
			relative, linked, roller, slide, socket, under );
		// Existing rig tolerances are in cm. Gross arc length remains visible.
		// Limit only the residuals and the discontinuity at first support.
		return released == landings && linked && !priorAir && firstFloor < .001f && socket < .01f &&
			   under < .016f && slide < .12f && relative < .01f && catchKnee < 5.2f;
	}
};
PlayerIntent input( int age, ActionKey action ) {
	PlayerIntent intent{};
	if ( age == 0 )
		intent.pressed = PlayerIntent::bit( action );
	if ( age == 0 || age == 1 )
		intent.held = PlayerIntent::bit( action );
	return intent;
}
// Use the same incoming boundary as LiftTest. These values are synthetic
// controls for the movement solver, independent of any encounter.
Perception arrival( V3 root, V3 normal, uint64_t serial ) {
	impact::Hit h{};
	h.serial = serial;
	h.source = 75;
	h.recipient = impact::nell;
	h.shape = { impact::Object::Stone, impact::Action::Strike, 13.f, { 19, 16 } };
	const V3 p = V3{ 0, 0, 112 } - 10.f * normal;
	h.contact = { root + p, normal, 6.f * normal, {}, .5f };
	h.site = { p, -normal, anatomy::Thorax };
	Perception q;
	q.damage.add( h );
	return q;
}
bool independent( const City& city, const Cast& cast, const std::string& label, ActionKey key, int at,
				  V3 normal, bool again = false, bool resume = false ) {
	Rig r;
	Reading reading;
	const auto full = r.injuries().vitals().life;
	unsigned hits = 0, lost = 0;
	const bool loaded = simd_length_squared( normal ) > 0;
	for ( int t = -2; t < 210; ++t ) {
		const bool due = loaded && ( t == at || ( again && t == at + 4 ) );
		auto cue = due ? arrival( r.position, normal, hits + 1 ) : Perception{};
		const V2 wish = resume && t > at + 6 && t < at + 76 ? V2{ .3f, 0 } : V2{};
		const float z = r.position.z, up = r.verticalCmps();
		r.stepTick( wish, false, city, cast, false, false, cue, false, input( t, key ) );
		if ( t == 0 )
			require( r.combatSample().stroke && r.burstReserve() < 1.f, "Missing active command" );
		require( r.injuryEvents().size() == unsigned( due ), "Missed or duplicated load" );
		if ( due ) {
			const auto& e = *r.injuryEvents().begin();
			++hits;
			lost += e.response.outcome.lost;
			const auto change = e.response.transfer.impulseNs * ( 100.f / float( r.supportedMassKg() ) );
			if ( r.airborne() ) {
				const double initial = up + change.z, g = physics::gravityCm;
				require( std::abs( r.verticalCmps() - ( initial - g * dt ) ) < .001,
						 "Wrong velocity after payment" );
				require( std::abs( ( r.position.z - z ) - ( initial - .5 * g * dt ) * dt ) < .001,
						 "Wrong vertical travel" );
			}
		}
		require( full == r.injuries().vitals().life + lost, "Loss differs from receipt" );
		reading.sample( r );
	}
	require( hits == unsigned( loaded ) + unsigned( again ) && reading.released == int( normal.z > 0 ) &&
				 !r.combatSample().active() && r.speed < .01f,
			 "Unfinished recovery" );
	return reading.report( label );
}

// The same complete character, opposed opening and input timing as a take.
// A second rig receives the same messages, with extra render samples only.
struct Encounter {
	City city;
	Cast cast;
	Procession procession;
	Rig ready;
	Encounter() {
		auto actor = std::make_shared<Nell>();
		actor->load();
		auto eyes = std::make_shared<EyeStudy>();
		eyes->baseline = actor->prepareEyes( eyes.get() );
		auto skin = combat::ReceivingSkin::fit( actor );
		Groom groom;
		groom.load( actor->mesh );
		ready.attachEyes( eyes );
		ready.attachSurfaces( skin );
		ready.attachDress( actor->dress );
		ready.attachSettings( actor->settings );
		ready.attachStrands( groom.study );
		city.stream( {} );
		cast.load();
		procession.load();
		procession.prepareContact( *skin );
	}
	bool play( const char* label, int at, ActionKey key ) {
		auto r = ready;
		Registry world;
		Residency residents;
		Entity owner, camera;
		residents.initialize( world, owner, camera );
		procession.review( 21 );
		procession.step( 0, r.position );
		cast.step( 0, r.position, city );
		procession.RegisterContact( cast );
		residents.publish( world, cast, procession );
		std::optional<Rig> earlier;
		std::optional<Registry> shadow;
		Reading reading;
		uint64_t last = 0;
		unsigned turns = 0, hits = 0, confirmed = 0;
		uint16_t committed = 0;
		for ( int i = 0; i < 360; ++i ) {
			auto q = perceive( r, city, cast, procession );
			require( q.valid() && procession.visible.size() == 1 && procession.current() == 21,
					 "Lost encounter" );
			const auto id = procession.visible.front().instance;
			const auto life = r.injuries().vitals().life;
			if ( i == 185 ) {
				earlier.emplace( r );
				shadow.emplace( world );
			}
			const bool tap = uint64_t( i ) == ParryRoute::taps.front();
			auto tick = [&]( Rig& actor, Registry& set ) {
				actor.stepTick( {}, false, city, cast, false, false, q, tap, input( i - at, key ), &set );
			};
			tick( r, world );
			if ( earlier ) {
				tick( *earlier, *shadow );
				if ( !( i % 3 ) )
					earlier->pose( earlier->listeningSample() / 120.f );
				require( earlier->digest() == r.digest() &&
							 earlier->injuries().vitals().life == r.injuries().vitals().life,
						 "Copy or redraw divergence" );
			}
			if ( auto g = r.guardImpact(); g.serial ) {
				require( g.serial > last && q.reply.returnedBy( id ) && g.serial == q.reply.serial() &&
							 life == r.injuries().vitals().life,
						 "Parry mismatch" );
				last = g.serial;
				std::printf( "%s turn %d serial %llu site %u load %.6f\n", label, i, (unsigned long long)last,
							 unsigned( g.site ), g.load );
				++turns;
			}
			committed |= r.actions();
			if ( i >= 183 )
				reading.sample( r );
			for ( const auto& evt : r.injuryEvents() ) {
				const auto& h = evt.hit;
				const auto impulse = evt.response.transfer.impulseNs;
				require( h.serial > last && h.recipient == impact::nell && h.source == id &&
							 q.damage.addressed == owner,
						 "Receipt mismatch" );
				require( life == r.injuries().vitals().life + evt.response.outcome.lost, "Loss mismatch" );
				last = h.serial;
				++hits;
				std::printf( "%s received %d serial %llu site %u lost %u at %u Ns %.5f %.5f %.5f speed %.5f dz "
							 "%.5f air %d\n",
							 label, i, (unsigned long long)last, unsigned( h.site.part ),
							 unsigned( evt.response.outcome.lost ), unsigned( life ), impulse.x, impulse.y,
							 impulse.z, r.speed, r.verticalCmps(), int( r.airborne() ) );
			}
			procession.step( SimulationTick, r.position, receiver( r, r.parryTarget() ), nullptr, &city,
							 nullptr, &world );
			if ( procession.intercept().emitter ) {
				const auto actual = procession.settlement( world );
				require( procession.intercept().confirmed( id ) && actual && actual->owner == owner &&
							 !procession.incoming().count,
						 "Invalid contact" );
				++confirmed;
			}
			cast.step( SimulationTick, r.position, city );
			residents.publish( world, cast, procession );
			procession.RegisterContact( cast );
		}
		std::printf( "%s life %u committed %03x root %.5f %.5f %.5f reserve %.6f digest %llu\n", label,
					 unsigned( r.injuries().vitals().life ), unsigned( committed ), r.position.x, r.position.y,
					 r.position.z, r.burstReserve(), (unsigned long long)r.digest() );
		require( turns == confirmed && turns == 1 && hits == 1, "Expected opposed exchange missing" );
		require( at >= 360 ? !committed : committed == PlayerIntent::bit( key ), "Input outcome changed" );
		return reading.report( label );
	}
};
} // namespace
int main() {
	auto e = std::make_unique<Encounter>();
	const auto key = ActionKey::Cut;
	bool ok = e->play( "recall", 187, key );
	ok &= e->play( "rest", 360, key );
	ok &= e->play( "other", 194, ActionKey::BackCut );
	const Cast empty;
	auto trial = [&]( const std::string& name, ActionKey choice, int age, V3 direction, bool twice = false,
					  bool resume = false ) {
		ok &= independent( e->city, empty, name, choice, age, direction, twice, resume );
	};
	const V3 diag{ .6f, 0, .8f };
	trial( "clean", key, 32, {} );
	trial( "vertical", key, 32, V3{ 0, 0, 1 } );
	trial( "diagonal", key, 32, diag );
	trial( "down", key, 32, V3{ 0, 0, -1 } );
	trial( "lateral", key, 32, V3{ 0, 1, 0 } );
	trial( "second", key, 32, diag, true );
	trial( "resume", key, 32, diag, false, true );
	for ( int i : { 4, 12, 20, 30, 40, 55, 65 } )
		for ( auto command : { key, ActionKey::BackCut, ActionKey::Sweep, ActionKey::Lunge, ActionKey::Point } )
			trial( std::to_string( int( command ) ) + "-" + std::to_string( i ), command, i, diag );
	return ok ? 0 : 1;
}
