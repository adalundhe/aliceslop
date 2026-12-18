#pragma once

// Read-outs and review controls for the running game, published beside the bindings in Remote.hpp.
//
// Clients draw whatever the game publishes. A read that takes nothing becomes a panel which Orra Studio
// refreshes every second or two, so those stay small and cheap. Lists and costly statistics take a
// parameter instead, which makes them something a client asks for. Every method runs on the main thread
// between frames, reads the game where it keeps its state, and copies what it reports.

#import <Foundation/Foundation.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Engine/Physics/Rigid/Gravity.hpp"
#include "Engine/Physics/Rigid/Types.hpp"
#include "Engine/Remote/Protocol.hpp"
#include "Engine/Telemetry/Profiler.hpp"
#include "Game/Characters/Locomotion/Guidance.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Characters/Nell/WearerSites.hpp"
#include "Game/City/City.hpp"
#include "Game/City/Tape.hpp"
#include "Game/Combat/Vitality.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/Enemies/Procession.hpp"
#include "Game/Environment/GasService.hpp"
#include "Game/Lighting/FixturePlacement.hpp"
#include "Game/Lighting/Updates.hpp"
#include "Game/Physics/Matter.hpp"
#include "Game/Physics/RigidMass.hpp"
#include "Game/Physics/World.hpp"
#include "Game/Runtime/Controls.hpp"
#include "Game/Runtime/Framing.hpp"
#include "Game/Runtime/RemoteSession.hpp"
#include "Game/Runtime/RemoteValues.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <mach/mach.h>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace game::orra::runtime {

using remote::Reply;

// The weather publishes its sky at a date counted in simulation ticks. This is the length of one day of it.
inline constexpr uint64_t dayTicks =
	uint64_t( ::orra::weather::Sky::daySeconds ) * ::engine::core::SimulationHz;

// Where the published sky stands in its day, from 0 to Sky::daySeconds. Sky::time is a different clock: the
// place within one weather front, which repeats several times a day.
[[nodiscard]] inline double dayPhaseSeconds( const ::orra::City& city ) {
	return static_cast<double>( city.weatherDate() % dayTicks ) / ::engine::core::SimulationHz;
}

// The weather at one point, in the form every method that samples it reports.
[[nodiscard]] inline Json climateAt( const ::orra::weather::Climate& air ) {
	return Json::object()
		.set( "rain", rounded( air.rain ) )
		.set( "sleet", rounded( air.sleet ) )
		.set( "snow", rounded( air.snow ) )
		.set( "fog", rounded( air.fog ) )
		.set( "wetness", rounded( air.wetness ) )
		.set( "snowCover", rounded( air.snowCover ) )
		.set( "airC", rounded( air.airC, 100. ) )
		.set( "relativeHumidity", rounded( air.relativeHumidity ) )
		.set( "windMps", xyz( air.windMps, 100. ) )
		.set( "daylight", rounded( air.daylight ) )
		.set( "storm", rounded( air.storm ) )
		.set( "lightning", rounded( air.lightning ) )
		.set( "sheltered", air.sheltered );
}

namespace detail {

namespace schema = remote::schema;
using remote::Access;
using remote::Call;
using remote::Method;

// A list is cut to this many entries unless the caller asks for more, so one reply stays small enough for
// an agent to read whole.
inline constexpr int64_t usualListed = 32, mostListed = 256;

// The optional cap every list takes. Taking a parameter also keeps a client from polling the list.
[[nodiscard]] inline Json limitOf( std::string_view things, int64_t most = mostListed ) {
	return schema::integer( 1, most,
							"How many " + std::string( things ) + " to list. " + std::to_string( usualListed ) +
								" when left out." );
}

// The physics world accepts any gravity up to 1000 metres per second squared, but its roof catchments and
// street film reject more than 100 on the next tick, and a faint pull multiplies the drops the same
// rainfall needs in the air. A band around Earth's, straight down, keeps every part of it on the path it
// ordinarily runs.
inline constexpr double leastGravityMps2 = 1., mostGravityMps2 = 30.;

// The solver keeps no speed limit of its own and rejects any body above ten kilometres per second on its
// next tick, which would end the session. A push may leave a body no faster than this, far below that.
inline constexpr float mostPushedMps = 50.f, mostPushedRadS = 100.f;

// Nell's contact sites in the order of ::orra::anatomy::Site. The first eighteen are also the rig's joints.
inline constexpr std::array siteNames{
	"pelvis",		"thorax",	 "head",	  "armLeft",  "forearmLeft", "handLeft",   "armRight",
	"forearmRight", "handRight", "thighLeft", "calfLeft", "footLeft",	 "thighRight", "calfRight",
	"footRight",	"neck",		 "lumbar",	  "ribs",	  "cuffLeft",	 "cuffRight",  "carried" };
static_assert( siteNames.size() == ::orra::anatomy::Count && ::orra::anatomy::Head == 2 &&
				   ::orra::anatomy::HandL == 5 && ::orra::anatomy::HandR == 8 && ::orra::anatomy::FootL == 11 &&
				   ::orra::anatomy::FootR == 14 && ::orra::anatomy::Ribs == 17 &&
				   ::orra::anatomy::Carried == 20,
			   "siteNames must follow anatomy::Site" );
static_assert( sizeof( ::orra::Rig::bones ) == ::orra::anatomy::joints * sizeof( simd_float4x4 ),
			   "the rig publishes one frame per joint" );

[[nodiscard]] constexpr const char* afflictionName( ::orra::combat::Effect effect ) {
	using enum ::orra::combat::Effect;
	switch ( effect ) {
		case Poison:
			return "poison";
		case Vampirism:
			return "vampirism";
		case Curse:
			return "curse";
		case Chill:
			return "chill";
		case None:
		case Count:
			break;
	}
	return "none";
}

[[nodiscard]] constexpr const char* roleName( ::orra::fixture::Role role ) {
	using enum ::orra::fixture::Role;
	switch ( role ) {
		case Street:
			return "street";
		case Threshold:
			return "threshold";
		case Beacon:
			return "beacon";
		case Passage:
			return "passage";
		case Work:
			return "work";
		case Warning:
			return "warning";
		case Lure:
			return "lure";
	}
	return "unknown";
}

[[nodiscard]] constexpr const char* shapeName( ::engine::physics::rigid::Geometry kind ) {
	using enum ::engine::physics::rigid::Geometry;
	switch ( kind ) {
		case Box:
			return "box";
		case Sphere:
			return "sphere";
	}
	return "unknown";
}

// A resource's identity as its JSON source writes it, so a client can look the resource up by name.
using remote::uuidText;

// Identities are 64 bits wide, more than a JSON number holds exactly, so they travel as digits.
[[nodiscard]] inline bool parseId( std::string_view text, uint64_t& out ) {
	const char* const end = text.data() + text.size();
	const auto [stop, problem] = std::from_chars( text.data(), end, out );
	return !text.empty() && problem == std::errc() && stop == end;
}

// A lamp's ordinal changes whenever the district streams. Its owner and key do not, so those name it.
[[nodiscard]] inline std::string lampId( const ::orra::fixture::Placement& lamp ) {
	return std::to_string( lamp.owner ) + ":" + std::to_string( lamp.key );
}

[[nodiscard]] inline bool parseLamp( std::string_view text, ::orra::gas::Identity& out ) {
	const size_t colon = text.find( ':' );
	return colon != std::string_view::npos && parseId( text.substr( 0, colon ), out.first ) &&
		   parseId( text.substr( colon + 1 ), out.second );
}

// A number as it reads inside a sentence.
[[nodiscard]] inline std::string spoken( double value, double scale = 100. ) {
	return rounded( value, scale ).text();
}

// The process's physical footprint, the figure Activity Monitor shows. Zero when the kernel will not say.
[[nodiscard]] inline uint64_t processBytes() {
	task_vm_info_data_t info{};
	mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
	const kern_return_t answered =
		::task_info( mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>( &info ), &count );
	return answered == KERN_SUCCESS ? info.phys_footprint : 0;
}

// The entries nearest a place, closest first, each with its squared distance. Capped lists keep these: they
// are the ones a caller standing there most likely means.
template <class Place>
[[nodiscard]] std::vector<std::pair<float, uint32_t>> nearest( size_t count, size_t limit, simd_float3 from,
															   const Place& place ) {
	std::vector<std::pair<float, uint32_t>> order;
	order.reserve( count );
	for ( uint32_t i = 0; i < count; ++i )
		order.emplace_back( simd_distance_squared( place( i ), from ), i );
	const size_t kept = std::min( limit, order.size() );
	std::partial_sort( order.begin(), order.begin() + static_cast<std::ptrdiff_t>( kept ), order.end() );
	order.resize( kept );
	return order;
}

// What a caller tried to do, worded to finish either refusal below.
struct Change {
	const char* verb;  // after "cannot" and after "--review to"
	const char* doing; // before "would break its replay"
};

// A recording's replay check covers the whole simulation, and a campaign saves it. So state the simulation
// owns may change from here only in a review session, and never while a take is running.
template <class Game> [[nodiscard]] bool adjustable( const Game* g ) {
	return g->review && !g->checkpoint.enabled() && !g->log;
}

template <class Game> [[nodiscard]] Reply permitted( const Game* g, Change change ) {
	if ( !g->review || g->checkpoint.enabled() )
		return remote::fail( remote::code::unavailable,
							 std::string( "This is a campaign session, which cannot " ) + change.verb +
								 ". Relaunch the game with --review to " + change.verb + "." );
	if ( g->log )
		return remote::fail( remote::code::refused, std::string( "A recording is running and " ) +
														change.doing +
														" would break its replay. Stop it first." );
	return remote::ok();
}

template <class Game>
[[nodiscard]] std::optional<::engine::physics::rigid::Body> freeBody( const Game* g, uint64_t id ) {
	for ( const auto& body : g->dynamics.bodies() )
		if ( body.id == id )
			return body;
	return std::nullopt;
}

template <class Game> [[nodiscard]] Json physicsState( const Game* g ) {
	return Json::object()
		.set( "gravityMps2", rounded( -g->dynamics.gravity().z, 1000. ) )
		.set( "originCm", centimetres( g->dynamics.originCm() ) )
		.set( "step", g->dynamics.report().step )
		.set( "editable", adjustable( g ) );
}

template <class Game> void cameraMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"camera.optics",
		"Reads the lens the orbit camera resolves to: eye and target in world centimetres, focal length in "
		"millimetres, focus distance, the iris, the lock-on target and how far the framing leans toward a "
		"watched character. focalPx and aperturePxCm are what the last drawn frame used.",
		Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
			const auto* optics = g->cameraRig.mark();
			if ( !optics )
				return remote::fail( remote::code::unavailable, "No solved camera pose" );
			const auto& lens = *optics;
			const auto& applied = g->cameraRig.current().lens;
			const ::orra::player::Framing framing =
				::orra::player::Viewfinder::read( g->entities, g->cameraEntity ).pair.state;
			return remote::ok(
				Json::object()
					.set( "eyeCm", centimetres( lens.eyeCm + g->origin ) )
					.set( "targetCm", centimetres( lens.subjectCm + g->origin ) )
					.set( "lensMm", rounded( lens.focalMm, 100. ) )
					.set( "focusCm", rounded( lens.focusCm, 100. ) )
					.set( "travel", rounded( lens.wide ) )
					.set( "cinemaFrontier", g->cameraRig.frontierMode() )
					.set( "nearCm", applied.nearPlaneCm )
					.set( "farCm", applied.farPlaneCm )
					.set( "apertureFStop", applied.apertureFStop )
					.set( "pupil", rounded( g->pupil ) )
					.set( "lockOn", g->focusId )
					.set( "focalPx", rounded( g->view.now.eyes.w, 100. ) )
					.set( "aperturePxCm", rounded( g->view.viewport.w, 100. ) )
					.set( "framing", Json::object()
										 .set( "active", framing.active() )
										 .set( "presence", rounded( framing.current.room.x ) )
										 .set( "height", rounded( framing.current.room.y ) )
										 .set( "breadth", rounded( framing.current.room.z ) ) ) );
		} } );
}

template <class Game> void weatherMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"weather.get",
		"Reads the sky the whole city shares: the time of day as clockSeconds out of daySeconds, the place in "
		"the repeating weather front, daylight, the light's direction, precipitation, chill and wind in metres "
		"per second at the reference mast, the storm cell and the thunder the player hears. world.here gives "
		"the weather where the player stands.",
		Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
			const ::orra::weather::Sky sky = g->city.sky;
			const ::orra::weather::Thunder thunder = g->city.thunder( g->rig.position );
			return remote::ok(
				Json::object()
					.set( "clockSeconds", rounded( dayPhaseSeconds( g->city ), 100. ) )
					.set( "daySeconds", ::orra::weather::Sky::daySeconds )
					.set( "loopPhaseSeconds", rounded( sky.time, 100. ) )
					.set( "loopSeconds", ::orra::weather::Sky::loopSeconds )
					.set( "days", g->city.weatherDate() / dayTicks )
					.set( "revision", g->city.weatherRevision() )
					.set( "trial", sky.trial )
					.set( "daylight", rounded( sky.daylight ) )
					.set( "sunAltitudeSine", rounded( sky.sineAltitude ) )
					.set( "lightDirection", xyz( sky.lightDirection ) )
					.set( "precipitation", rounded( sky.precipitation ) )
					.set( "cold", rounded( sky.cold ) )
					.set( "heatC", rounded( sky.heatC, 100. ) )
					.set( "windMps", xyz( sky.airMps, 100. ) )
					.set( "storm", Json::object()
									   .set( "strength", rounded( sky.cell.strength ) )
									   .set( "centreCm", centimetres( sky.cell.centreCm ) )
									   .set( "strike", sky.cell.strikeId )
									   .set( "strikeCm", centimetres( sky.cell.strikeCm ) )
									   .set( "strikeAgeSeconds", rounded( sky.cell.ageSeconds, 1000. ) )
									   .set( "flash", rounded( sky.cell.flash ) ) )
					.set( "thunder", Json::object()
										 .set( "strike", thunder.id )
										 .set( "ageSeconds", rounded( thunder.ageSeconds, 1000. ) )
										 .set( "distanceM", rounded( thunder.distanceM, 10. ) )
										 .set( "strength", rounded( thunder.strength ) ) ) );
		} } );
}

template <class Game> void encounterMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"encounter.get",
		"Reads the campaign's progress and the encounter in front of the player: the next witness to "
		"silence, the ones already cleared, the prompt and reply window on screen, the apparition's rite, "
		"and the guidance line the window title shows. objectivePlace is the number world.goto takes.",
		Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
			const ::orra::Cast& cast = g->cast;
			const ::orra::Procession& procession = g->procession;
			const int objective = cast.objective();
			Json cleared = Json::array();
			for ( int i = 0; i < ::orra::Cast::encounters; ++i )
				if ( cast.cleared( i ) )
					cleared.push( i );
			const bool apparition = procession.current() >= 0;
			const ::orra::EncounterCue cue = apparition ? procession.prompt() : cast.prompt();
			const ::orra::ReplyCue reply = apparition ? procession.replyCue() : cast.replyCue();
			const ::orra::Procession::ReplayState rite = procession.Snapshot();
			// The title is worded from the feet's support level, which differs from the root in flight.
			simd_float3 feet = g->rig.position;
			feet.z = g->rig.supportZ();
			const ::orra::GuidanceText guidance = ::orra::guidanceText(
				::orra::guidanceKey( cast, procession, feet, g->review, g->log != nullptr ) );
			return remote::ok(
				Json::object()
					.set( "objective", objective < 0 ? Json() : Json( objective ) )
					.set( "objectiveName", objective < 0 ? "" : ::orra::Cast::title( objective ) )
					.set( "objectivePlace", objective < 0 ? Json() : Json( 10 + objective ) )
					.set( "cleared", std::move( cleared ) )
					.set( "encounters", ::orra::Cast::encounters )
					.set( "activeSeconds", rounded( cast.activeSeconds(), 10. ) )
					.set( "guidance", guidance.view() )
					.set( "prompt", Json::object()
										.set( "name", cue.name )
										.set( "instruction", cue.instruction )
										.set( "count", cue.count )
										.set( "total", cue.total )
										.set( "apparition", cue.apparition ) )
					.set( "reply", Json::object()
									   .set( "instance", reply.instance )
									   .set( "open", reply.open )
									   .set( "eligible", reply.eligible )
									   .set( "sourceCm", xy( reply.sourceCm, 100. ) ) )
					.set( "rite", Json::object()
									  .set( "type", rite.type < 0 ? Json() : Json( int( rite.type ) ) )
									  .set( "name", rite.type < 0 ? "" : ::orra::Procession::name( rite.type ) )
									  .set( "summoned", rite.isolated >= 0 )
									  .set( "beat", int( rite.beat ) )
									  .set( "beatSeconds", rounded( rite.beatSeconds, 1000. ) )
									  .set( "pauseSeconds", rounded( rite.pauseSeconds, 1000. ) )
									  .set( "pressure", rounded( rite.pressure ) )
									  .set( "eligible", rite.eligible )
									  .set( "victories", procession.victories() ) ) );
		} } );
}

template <class Game> void playerMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"player.body",
		"Reads the player's condition beyond movement: life out of lifeFull, afflictions, disabled and "
		"detached parts, how wet and soiled the skin and each band of the dress are, the air around her, "
		"gear, any landing or guarded blow in the latest tick, and the exertion values player.get leaves out. "
		"Fractions run from 0 to 1.",
		Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
			const ::orra::Rig& rig = g->rig;
			const ::orra::impact::Injuries& wounds = rig.injuries();
			const ::orra::combat::Vitality vitals = wounds.vitals();
			const ::orra::weather::Coating skin = rig.surface();
			const simd_float4 cloth = rig.clothWater();
			const ::orra::physics::Touchdown landing = rig.touchdown();
			const ::orra::combat::GuardImpact guard = rig.guardImpact();
			const ::orra::combat::Sample fence = rig.combatSample();
			const ::orra::Recovery effort = rig.recovery();
			Json afflictions = Json::array();
			for ( unsigned i = 1; i < unsigned( ::orra::combat::Effect::Count ); ++i )
				if ( vitals.affected( ::orra::combat::Effect( i ) ) )
					afflictions.push( afflictionName( ::orra::combat::Effect( i ) ) );
			const auto parts = []( uint32_t mask ) {
				Json out = Json::array();
				for ( size_t i = 0; i < siteNames.size(); ++i )
					if ( mask & ( 1u << i ) )
						out.push( siteNames[i] );
				return out;
			};
			return remote::ok(
				Json::object()
					.set( "life", vitals.life )
					.set( "lifeFull", ::orra::combat::Vitality::full )
					.set( "recoverable", vitals.usableCredit() )
					.set( "afflictions", std::move( afflictions ) )
					.set( "disabled", parts( wounds.disabled() ) )
					.set( "detached", parts( wounds.detached() ) )
					.set( "wounded", wounds.physical() )
					.set( "resting", wounds.atRest() )
					.set( "gearReady", rig.gearReady() )
					.set( "gearStowed", rig.gearStowed() )
					.set( "changingGear", rig.changingGear() )
					.set( "longJump", rig.longJump() )
					.set( "guardLeft", ( fence.guard & 1 ) != 0 )
					.set( "guardRight", ( fence.guard & 2 ) != 0 )
					.set( "stroke", fence.stroke )
					.set( "strokeContact", fence.contact )
					.set( "supportedMassKg", rounded( rig.supportedMassKg(), 100. ) )
					.set( "supportActivation", rounded( rig.supportActivation() ) )
					.set( "bodyLevelCm", rounded( rig.bodyLevelCm(), 100. ) )
					.set( "landing", landing ? Json::object()
												   .set( "sequence", std::to_string( landing.sequence ) )
												   .set( "pointCm", centimetres( landing.pointCm ) )
												   .set( "relativeMps", xyz( landing.relativeMps, 1000. ) )
												   .set( "massKg", rounded( landing.massKg, 100. ) )
											 : Json() )
					.set( "guard",
						  guard.serial ? Json::object()
											 .set( "serial", std::to_string( guard.serial ) )
											 .set( "site", static_cast<size_t>( guard.site ) < siteNames.size()
															   ? siteNames[guard.site]
															   : "unknown" )
											 .set( "load", rounded( guard.load ) )
											 .set( "broken", guard.broken )
											 .set( "impulseNewtonSeconds", xyz( guard.impulseNs, 1000. ) )
									   : Json() )
					.set( "coating", Json::object()
										 .set( "water", rounded( skin.water ) )
										 .set( "sediment", rounded( skin.sediment ) )
										 .set( "drops", rounded( skin.drops ) )
										 .set( "exertion", rounded( skin.exertion ) )
										 .set( "bootWater", rounded( skin.bootWater ) ) )
					.set( "clothWater", Json::object()
											.set( "upper", rounded( cloth.x ) )
											.set( "waist", rounded( cloth.y ) )
											.set( "middle", rounded( cloth.z ) )
											.set( "hem", rounded( cloth.w ) ) )
					.set( "air", Json::object()
									 .set( "rain", rounded( skin.local.rain ) )
									 .set( "spray", rounded( skin.local.spray ) )
									 .set( "immersion", rounded( skin.local.immersion ) )
									 .set( "dirt", rounded( skin.local.dirt ) )
									 .set( "airC", rounded( skin.local.airC, 100. ) )
									 .set( "relativeHumidity", rounded( skin.local.relativeHumidity ) )
									 .set( "windMps", xyz( skin.local.windMps, 100. ) )
									 .set( "sheltered", skin.local.sheltered ) )
					.set( "effort",
						  Json::object()
							  .set( "legCue", rounded( effort.legCue ) )
							  .set( "balanceCue", rounded( effort.balanceCue ) )
							  .set( "refillDelaySeconds", rounded( effort.refillDelay ) )
							  .set( "skinFlush", rounded( effort.skinFlush ) )
							  .set( "recoveryOxygen", rounded( effort.recoveryOxygen ) ) ) );
		} } );

	methods.add( Method{
		"player.pose",
		"Reads the solved skeleton in the body's own frame, before heading and position: for each of " +
			std::to_string( ::orra::anatomy::joints ) +
			" joints the rotation (quaternion x, y, z, w) and offset in centimetres that carry its bind pose "
			"into the pose. Also the activation of every muscle path in the rig's order and four facial "
			"stresses, each from 0 to 1.",
		Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
			const ::orra::Rig& rig = g->rig;
			Json joints = Json::array();
			for ( size_t i = 0; i < std::size( rig.bones ); ++i ) {
				const simd_float4x4 frame = rig.bones[i];
				const simd_float4 turn = simd_quaternion( frame ).vector;
				joints.push( Json::object()
								 .set( "name", siteNames[i] )
								 .set( "rotation", Json::array()
													   .push( rounded( turn.x ) )
													   .push( rounded( turn.y ) )
													   .push( rounded( turn.z ) )
													   .push( rounded( turn.w ) ) )
								 .set( "offsetCm", centimetres( frame.columns[3].xyz ) ) );
			}
			Json muscles = Json::array();
			for ( const simd_float4 group : rig.muscles )
				for ( int lane = 0; lane < 4; ++lane )
					muscles.push( rounded( group[lane], 1000. ) );
			const simd_float4 stress = rig.face.stress;
			return remote::ok( Json::object()
								   .set( "tick", g->ticks )
								   .set( "positionCm", centimetres( rig.position ) )
								   .set( "yawRad", rounded( rig.yaw ) )
								   .set( "joints", std::move( joints ) )
								   .set( "muscles", std::move( muscles ) )
								   .set( "face", Json::object()
													 .set( "brow", rounded( stress.x ) )
													 .set( "orbitLeft", rounded( stress.y ) )
													 .set( "orbitRight", rounded( stress.z ) )
													 .set( "lips", rounded( stress.w ) ) ) );
		} } );
}

template <class Game> void lightingMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"lighting.get",
		"Reads the light the last drawn frame put on the player: the direction and colour of the moon or sun, "
		"the sky's state, exposure, the gas lamps chosen for her with their weights, the lit window and any "
		"lightning bolt. Positions are world centimetres; mode is hybrid when indirect light is baked.",
		Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
			const auto& view = g->view;
			const auto& shadows = g->localShadows;
			const simd_float3 origin = g->renderedOrigin;
			// Lamp ordinals belong to the district that frame drew. After a move they point into another
			// district's table until the next frame, so identities are given only while it is the same one.
			const bool current = simd_equal( g->origin, g->renderedOrigin );
			Json lamps = Json::array();
			for ( size_t i = 0; i < std::size( view.light ); ++i ) {
				const simd_float4 lamp = view.light[i];
				if ( !( lamp.w > 0.f ) )
					continue;
				const uint32_t slot = shadows.lampIDs[i];
				const bool known = current && slot < g->city.placement.size();
				lamps.push( Json::object()
								.set( "slot", slot )
								.set( "id", known ? Json( lampId( g->city.placement[slot] ) ) : Json() )
								.set( "positionCm", centimetres( lamp.xyz + origin ) )
								.set( "weight", rounded( lamp.w ) )
								.set( "shadow", rounded( i < 2 ? shadows.weights[i] : 0.f ) ) );
			}
			return remote::ok(
				Json::object()
					.set( "mode", g->baked ? "hybrid" : "dynamic" )
					.set( "rays", g->rayBackend() )
					.set( "exposure", rounded( view.focus.z ) )
					.set( "skyLightDirection", xyz( view.moonDirection.xyz ) )
					.set( "skyLight", xyz( view.direct.xyz ) )
					.set( "overcast", rounded( view.direct.w ) )
					.set( "daylight", rounded( view.climate.x ) )
					.set( "fog", rounded( view.climate.y ) )
					.set( "wetness", rounded( view.climate.z ) )
					.set( "snowCover", rounded( view.climate.w ) )
					.set( "precipitation", rounded( view.moonDirection.w ) )
					.set( "districtLamps", shadows.fixtureCount )
					.set( "lamps", std::move( lamps ) )
					.set( "window", Json::object()
										.set( "strength", rounded( view.windowSource.w ) )
										.set( "shadow", rounded( shadows.weights.w ) )
										.set( "positionCm", centimetres( view.windowSource.xyz + origin ) )
										.set( "tint", xyz( view.windowTint.xyz ) )
										.set( "halfWidthCm", rounded( view.windowTint.w, 100. ) ) )
					.set( "bolt", Json::object()
									  .set( "radiance", rounded( view.bolt.w ) )
									  .set( "direction", xyz( view.bolt.xyz ) ) ) );
		} } );

	methods.add( Method{
		"lighting.lamps",
		"Lists the gas lamps of the streamed district, nearest the player first: id, world position in "
		"centimetres, authored intensity, the gain the gas service applies now and, for lamps it can adjust, "
		"the valve and mantle. total counts every lamp and omitted those left out.",
		Access::Read, schema::object( { { "limit", limitOf( "lamps" ), false } } ), schema::any(),
		[g]( const Json& params, Call& ) {
			const auto& lights = g->city.lights;
			const auto& placement = g->city.placement;
			const auto& fixtures = g->city.fixtures;
			const size_t total = std::min( { lights.size(), placement.size(), fixtures.size() } );
			const ::orra::gas::View service = g->gasService.view();
			const auto order = nearest(
				total, static_cast<size_t>( params.at( "limit" ).integer( usualListed ) ), g->rig.position,
				[&lights]( uint32_t slot ) -> simd_float3 { return lights[slot].xyz; } );
			Json list = Json::array();
			for ( const auto& [squared, slot] : order ) {
				const ::orra::fixture::Placement& where = placement[slot];
				// Only lamps on the gas service have a seat to look up; the rest burn as authored.
				const ::engine::ecs::Entity head =
					where.transfer == ::orra::fixture::Transfer::Dynamic
						? g->gasService.subscriber( ::orra::gas::Identity{ where.owner, where.key } )
						: ::engine::ecs::Entity{};
				const auto* regulator = g->entities.template get<::orra::gas::Regulator>( head );
				const auto* lantern = g->entities.template get<::orra::gas::Lantern>( head );
				list.push(
					Json::object()
						.set( "id", lampId( where ) )
						.set( "slot", slot )
						.set( "positionCm", centimetres( lights[slot].xyz ) )
						.set( "distanceCm", rounded( std::sqrt( squared ), 1. ) )
						.set( "role", roleName( where.role ) )
						.set( "fixture", fixtures[slot] ? Json( uuidText( fixtures[slot]->uuid ) ) : Json() )
						.set( "intensity", rounded( lights[slot].w ) )
						.set( "gain", rounded( service.gain( slot ) ) )
						.set( "adjustable", regulator != nullptr )
						.set( "valve", regulator ? rounded( regulator->state.valve ) : Json() )
						.set( "mantle", regulator ? rounded( regulator->state.retained ) : Json() )
						.set( "underCover", lantern ? Json( lantern->mount.mutation.underCover ) : Json() ) );
			}
			return remote::ok( Json::object()
								   .set( "total", total )
								   .set( "adjustableTotal", service.gains.size() )
								   .set( "omitted", total - order.size() )
								   .set( "editable", adjustable( g ) )
								   .set( "lamps", std::move( list ) ) );
		} } );

	methods.add( Method{
		"lighting.lamp.set",
		"Turns one adjustable gas lamp's valve for the rest of the session, from 0 for shut to 1 for fully "
		"open; wind and the mantle still shape the light that results. Only a review session allows it, and "
		"not while a recording is running.",
		Access::Write,
		schema::object(
			{ { "id", schema::string( "The lamp's id from lighting.lamps." ).set( "maxLength", 41 ) },
			  { "valve", schema::number( 0., 1., "How far open the gas valve is." ) } } ),
		schema::any(), [g]( const Json& params, Call& ) {
			if ( Reply gate = permitted( g, { "adjust a lamp", "adjusting a lamp" } ); !gate )
				return gate;
			::orra::gas::Identity name{};
			if ( !parseLamp( params.at( "id" ).string(), name ) )
				return remote::fail( remote::code::invalidParams,
									 "params.id must be a lamp id as lighting.lamps writes it: two whole "
									 "numbers joined by a colon." );
			const ::engine::ecs::Entity head = g->gasService.subscriber( name );
			const auto* regulator = g->entities.template get<::orra::gas::Regulator>( head );
			if ( !regulator )
				return remote::fail( remote::code::unavailable,
									 "No adjustable lamp in the streamed district has that id. Lamps come and "
									 "go as the player moves, and fixed ones have no valve. Call "
									 "lighting.lamps for the ones here now." );
			// The service takes numbered orders and a regulator refuses one that is not newer than its last.
			// The number is read before the order, which replaces the component it came from.
			const ::orra::gas::Order order{ ::orra::gas::Order::Work::SetSupply, regulator->state.last + 1,
											static_cast<float>( params.at( "valve" ).number() ) };
			const auto taken = g->gasService.order( g->entities, name, order, g->city.weatherDate() );
			if ( !taken )
				return remote::fail( remote::code::refused,
									 "The gas service did not accept the order, so the lamp is unchanged. "
									 "Call lighting.lamps and try again." );
			const ::orra::gas::Adjustment result = taken.value();
			return remote::ok( Json::object()
								   .set( "id", params.at( "id" ).string() )
								   .set( "valve", rounded( result.line.valve ) )
								   .set( "mantle", rounded( result.line.retained ) )
								   .set( "gain", rounded( result.gain ) ) );
		} } );
}

template <class Game> void physicsMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"physics.get",
		"Reads the physics world's settings: gravity as a downward acceleration in metres per second squared, "
		"the origin its coordinates are measured from in world centimetres, its step count, and whether this "
		"session may change it.",
		Access::Read, schema::nothing(), schema::any(),
		[g]( const Json&, Call& ) { return remote::ok( physicsState( g ) ); } } );

	methods.add( Method{
		"physics.set",
		"Changes gravity, straight down, for loose props, debris, rain, spray and standing water; characters "
		"move as before, and world.goto or world.summon restores the starting value. Only a review session "
		"allows it, and not while a recording is running.",
		Access::Write,
		schema::object(
			{ { "gravityMps2",
				schema::number( leastGravityMps2, mostGravityMps2,
								"Downward acceleration in metres per second squared. The game starts at " +
									spoken( bound( ::engine::physics::rigid::gravityMps2 ) ) + "." ),
				false } } ),
		schema::any(), [g]( const Json& params, Call& ) {
			if ( params.has( "gravityMps2" ) ) {
				if ( Reply gate = permitted( g, { "change gravity", "changing gravity" } ); !gate )
					return gate;
				g->dynamics.setGravity(
					simd_float3{ 0.f, 0.f, -static_cast<float>( params.at( "gravityMps2" ).number() ) } );
			}
			return remote::ok( physicsState( g ) );
		} } );

	methods.add( Method{
		"physics.stats",
		"Reports the physics world's load: the static, driven, linked and free bodies and particles it holds, "
		"contacts and rebuilds counted since world.goto last reset it, this session's peaks, and the "
		"milliseconds spent on each tick, on packing for the renderer and on waiting for a render page.",
		Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
			const ::orra::physics::Report scene = g->dynamics.report();
			const auto cost = []( const auto& spent ) {
				const bool any = spent.count != 0;
				return Json::object()
					.set( "samples", spent.count )
					.set( "meanMs", rounded( any ? spent.sum / static_cast<double>( spent.count ) : 0. ) )
					.set( "medianMs", rounded( any ? spent.percentile( .5 ) : 0., 100. ) )
					.set( "p95Ms", rounded( any ? spent.percentile( .95 ) : 0., 100. ) )
					.set( "peakMs", rounded( spent.peak ) )
					.set( "worstTick", spent.worst );
			};
			const auto foot = []( const ::orra::physics::Support& sole ) {
				return Json::object()
					.set( "onGround", sole.onGround )
					.set( "gapCm", rounded( sole.gapCm, 100. ) )
					.set( "downMps", rounded( sole.downMps, 1000. ) )
					.set( "waterCm", rounded( sole.waterCm, 100. ) );
			};
			return remote::ok( Json::object()
								   .set( "step", scene.step )
								   .set( "gravity", xyz( g->dynamics.gravity(), 1000. ) )
								   .set( "static", scene.scenery )
								   .set( "driven", scene.moving )
								   .set( "linked", scene.fixed )
								   .set( "free", scene.free )
								   .set( "released", scene.broken )
								   .set( "parked", scene.parked )
								   .set( "particles", scene.particles )
								   .set( "births", scene.births )
								   .set( "solidContacts", scene.contacts )
								   .set( "waterContacts", scene.wetContacts )
								   .set( "refusedReleases", scene.rejected )
								   .set( "deniedEmissions", g->dynamics.particles().denied() )
								   .set( "marks", scene.marks )
								   .set( "blockedMarks", scene.blockedMarks )
								   .set( "rigidSteps", scene.rigidSteps )
								   .set( "waterSteps", scene.waterSteps )
								   .set( "fixedBuilds", scene.fixedBuilds )
								   .set( "dynamicBuilds", scene.dynamicBuilds )
								   .set( "drawnOpaque", g->particleCounts.opaque )
								   .set( "drawnTransparent", g->particleCounts.transparent )
								   .set( "tick", cost( g->stepCost ) )
								   .set( "pack", cost( g->packingCost ) )
								   .set( "pageWait", cost( g->pageWaitCost ) )
								   .set( "peak", Json::object()
													 .set( "free", g->maxFree )
													 .set( "particles", g->maxParticles )
													 .set( "waterWords", g->maxWater )
													 .set( "fieldBlocks", g->maxFieldBlocks )
													 .set( "surfaceRows", g->maxSurfaceRows )
													 .set( "surfaceRefs", g->maxSurfaceRefs )
													 .set( "hiddenMarks", g->maxHiddenMarks )
													 .set( "clippedMarks", g->maxClippedMarks )
													 .set( "unboundMarks", g->maxUnboundMarks ) )
								   .set( "leftFoot", foot( scene.feet[0] ) )
								   .set( "rightFoot", foot( scene.feet[1] ) ) );
		} } );

	methods.add( Method{
		"physics.bodies",
		"Lists the free rigid bodies, nearest the player first: id, shape, half size and world position in "
		"centimetres, velocity in metres per second, mass in kilograms, the material's resource id and "
		"whether it sleeps. total counts every body and omitted those left out.",
		Access::Read,
		schema::object( { { "limit", limitOf( "bodies", ::engine::physics::rigid::maxBodies ), false } } ),
		schema::any(), [g]( const Json& params, Call& ) {
			const auto bodies = g->dynamics.bodies();
			const simd_float3 origin = g->dynamics.originCm();
			const auto order =
				nearest( bodies.size(), static_cast<size_t>( params.at( "limit" ).integer( usualListed ) ),
						 g->rig.position - origin,
						 [&bodies]( uint32_t i ) -> simd_float3 { return bodies[i].positionCm; } );
			Json list = Json::array();
			for ( const auto& [squared, index] : order ) {
				const ::engine::physics::rigid::Body& body = bodies[index];
				const bool made = body.material != ::engine::physics::rigid::Material::None &&
								  body.material < ::engine::physics::rigid::Material::Count;
				list.push(
					Json::object()
						.set( "id", std::to_string( body.id ) )
						.set( "shape", shapeName( body.shape.kind ) )
						.set( "halfCm", centimetres( body.shape.halfCm ) )
						.set( "positionCm", centimetres( body.positionCm + origin ) )
						.set( "distanceCm", rounded( std::sqrt( squared ), 1. ) )
						.set( "velocityMps", xyz( body.velocityMps, 1000. ) )
						.set( "massKg", rounded( ::orra::physics::massKg( body ), 1000. ) )
						.set( "matter",
							  made ? Json( uuidText( ::orra::physics::matterResource( body.material ).uuid ) )
								   : Json() )
						.set( "asleep", body.asleep ) );
			}
			return remote::ok( Json::object()
								   .set( "total", bodies.size() )
								   .set( "omitted", bodies.size() - order.size() )
								   .set( "editable", adjustable( g ) )
								   .set( "bodies", std::move( list ) ) );
		} } );

	methods.add( Method{
		"physics.push",
		"Strikes one free rigid body from physics.bodies through its centre with an impulse in "
		"newton-seconds along the world axes, and refuses one that would leave it faster than " +
			spoken( mostPushedMps ) +
			" metres per second. Only a review session allows it, and not while a recording is running.",
		Access::Write,
		schema::object(
			{ { "id", schema::string( "The body's id from physics.bodies." ).set( "maxLength", 20 ) },
			  { "impulseX", schema::number( -1.e6, 1.e6, "Newton-seconds along world X." ) },
			  { "impulseY", schema::number( -1.e6, 1.e6, "Newton-seconds along world Y." ) },
			  { "impulseZ", schema::number( -1.e6, 1.e6, "Newton-seconds along world Z, which is up." ) } } ),
		schema::any(), [g]( const Json& params, Call& ) {
			if ( Reply gate = permitted( g, { "push a body", "pushing a body" } ); !gate )
				return gate;
			uint64_t id = 0;
			if ( !parseId( params.at( "id" ).string(), id ) )
				return remote::fail( remote::code::invalidParams,
									 "params.id must be a body id as physics.bodies writes it: digits only." );
			const auto before = freeBody( g, id );
			if ( !before )
				return remote::fail( remote::code::unavailable,
									 "No free body has that id. Bodies come and go as the player moves. Call "
									 "physics.bodies for the ones here now." );
			const simd_float3 impulse{ static_cast<float>( params.at( "impulseX" ).number() ),
									   static_cast<float>( params.at( "impulseY" ).number() ),
									   static_cast<float>( params.at( "impulseZ" ).number() ) };
			// The same arithmetic the solver applies to a body on its own, so this is the speed it will have.
			const float mass = ::orra::physics::massKg( *before );
			if ( !( simd_length( before->velocityMps + impulse / mass ) <= mostPushedMps ) )
				return remote::fail( remote::code::invalidParams,
									 "That push would leave the body faster than " + spoken( mostPushedMps ) +
										 " metres per second, the most this method allows. It weighs " +
										 spoken( mass, 1000. ) + " kilograms, so from rest use at most " +
										 spoken( mass * mostPushedMps, 1000. ) + " newton-seconds." );
			if ( !g->dynamics.push( id, impulse, before->positionCm, g->entities ) )
				return remote::fail( remote::code::refused,
									 "The solver did not accept that push, so nothing changed. Call "
									 "physics.bodies and try again." );
			// Pieces still joined to others answer as one group about its own centre, which can turn the
			// push into a spin the single body above does not show. Such a result is taken back with the
			// opposite impulse, which the solver resolves through the same group.
			const auto after = freeBody( g, id );
			const bool spun = after && simd_any( after->angularRadS != before->angularRadS );
			if ( !after || simd_length( after->velocityMps ) > mostPushedMps * 1.01f ||
				 ( spun && simd_length( after->angularRadS ) > mostPushedRadS ) ) {
				const bool undone = g->dynamics.push( id, -impulse, before->positionCm, g->entities );
				return remote::fail( remote::code::refused,
									 undone
										 ? "That body is joined to others, and the push would have thrown or "
										   "spun the group too fast, so it was taken back. Use a smaller "
										   "impulse."
										 : "That body is joined to others and the push moved the group "
										   "faster than this method allows. It could not be taken back. "
										   "Call world.goto to reset the physics world." );
			}
			return remote::ok( Json::object()
								   .set( "id", params.at( "id" ).string() )
								   .set( "massKg", rounded( mass, 1000. ) )
								   .set( "velocityMps", xyz( after->velocityMps, 1000. ) )
								   .set( "speedMps", rounded( simd_length( after->velocityMps ), 1000. ) )
								   .set( "spinRadS", rounded( simd_length( after->angularRadS ), 1000. ) ) );
		} } );
}

template <class Game>
void timingMethods( remote::Registry& methods, Game* g, const ::orra::Controls* controls ) {
	methods.add( Method{
		"frame.pacing",
		"Reports launch budgets, completed live GPU submissions, slow frames, missing evidence, "
		"simulation drift, input backlog and memory. Summed command durations in milliseconds "
		"can overlap. Display intervals measure presentation separately.",
		Access::Read, schema::nothing(), schema::any(), [g, controls]( const Json&, Call& ) {
			const auto totals = g->stats->snapshot();
			const auto input = controls->stats();
			return remote::ok(
				session::framePacing( totals )
					.set( "processBytes", processBytes() )
					.set( "metalBytes", static_cast<uint64_t>( g->gpu.currentAllocatedSize ) )
					.set( "input", Json::object()
									   .set( "consumed", input.consumed )
									   .set( "late", input.late )
									   .set( "superseded", input.superseded )
									   .set( "invalid", input.invalid )
									   .set( "overflow", input.overflow )
									   .set( "cappedDraws", input.cappedDraws )
									   .set( "outstandingTicks", input.outstandingTicks )
									   .set( "peakDeferredTicks", input.peakDeferredTicks )
									   .set( "peakPending", input.peakPending )
									   .set( "pausedSeconds", rounded( input.pausedSeconds, 1000. ) ) ) );
		} } );

	methods.add( Method{
		"profiler.scopes",
		"Reports the time spent in each profiled scope over the samples each thread has kept, costliest "
		"first: calls, and mean, median, 95th and 99th percentile, peak and total in milliseconds. Ask for "
		"it when needed and not on a timer: it sorts every kept sample.",
		Access::Read, schema::object( { { "limit", limitOf( "scopes" ), false } } ), schema::any(),
		[g]( const Json& params, Call& ) {
			const auto limit = static_cast<size_t>( params.at( "limit" ).integer( usualListed ) );
			return remote::ok( session::profileScopes( *g->profiler, limit ) );
		} } );
}

template <class Game> void worldMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"world.streaming",
		"Reports what is loaded around the player and what drawing it costs: the render origin, parcels by "
		"detail level, bytes of mesh and lighting uploaded, street triangles submitted to each view since "
		"launch, how often visibility plans were rebuilt, and the ray-tracing structures.",
		Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
			using ::orra::lighting::LightView;
			std::array<uint32_t, 4> detail{};
			for ( const auto& parcel : g->city.parcels() )
				if ( parcel.lod >= 0 && static_cast<size_t>( parcel.lod ) < detail.size() )
					++detail[static_cast<size_t>( parcel.lod )];
			Json byDetail = Json::array();
			for ( const uint32_t count : detail )
				byDetail.push( count );
			const auto& plans = g->visiblePages;
			uint64_t shadowBuilds = 0, shadowUses = 0;
			for ( unsigned i = 0; i < unsigned( LightView::Camera ); ++i ) {
				shadowBuilds += plans.builds( LightView( i ) );
				shadowUses += plans.uses( LightView( i ) );
			}
			return remote::ok(
				Json::object()
					.set( "originCm", centimetres( g->origin ) )
					.set( "districtChanges", g->streamChanges )
					.set( "worstStreamMs", rounded( g->worstStreamMs, 100. ) )
					.set( "parcels", g->city.parcels().size() )
					.set( "parcelsByDetail", std::move( byDetail ) )
					.set( "parcelBuilds", g->newParcels )
					.set( "meshBytes", g->uploadBytes )
					.set( "lightBytes", g->lightBytes )
					.set( "streetTriangles", g->streetIndices / 3 )
					.set( "lamps", g->city.lights.size() )
					.set( "frames", g->frame )
					.set( "drawn", Json::object()
									   .set( "gasShadowTriangles", g->submittedTriangles[0] )
									   .set( "skyShadowTriangles", g->submittedTriangles[1] )
									   .set( "cameraTriangles", g->submittedTriangles[2] )
									   .set( "windowShadowTriangles", g->submittedTriangles[3] )
									   .set( "materialCalls", g->materialBatches )
									   .set( "plainTriangles", g->plainIndices / 3 )
									   .set( "queryTriangles", g->queryIndices / 3 ) )
					.set( "visibility", Json::object()
											.set( "cameraBuilds", plans.builds( LightView::Camera ) )
											.set( "cameraUses", plans.uses( LightView::Camera ) )
											.set( "shadowBuilds", shadowBuilds )
											.set( "shadowUses", shadowUses )
											.set( "batches", plans.batches )
											.set( "jobs", plans.chunks )
											.set( "testedViews", plans.testedViews )
											.set( "maskedViews", plans.maskedViews )
											.set( "receiverChanges", g->receiverChanges ) )
					.set( "rays", Json::object()
									  .set( "backend", g->rayBackend() )
									  .set( "triangles", g->rays.triangles() )
									  .set( "residentBytes", g->rays.bytes() )
									  .set( "uploadBytes", g->rays.uploadBytes() )
									  .set( "parcelBuilds", g->rays.builds() )
									  .set( "movingBuilds", g->rays.rigidBuilds() )
									  .set( "movingParts", g->rays.rigidCount() ) ) );
		} } );

	const double halfWidth = ::orra::City::width * .5, halfDepth = ::orra::City::depth * .5;
	methods.add( Method{
		"world.probe",
		"Samples the world at one point in centimetres: the floor under it and the ceiling over it, whether "
		"the player could stand on that floor, the district, the weather there and the water lying on the "
		"street. Ceiling and standing are only known inside the streamed district, where parcelDetail is "
		"not null.",
		Access::Read,
		schema::object(
			{ { "x",
				schema::number( -halfWidth, halfWidth, "World X in centimetres from the city's centre." ) },
			  { "y",
				schema::number( -halfDepth, halfDepth, "World Y in centimetres from the city's centre." ) },
			  { "z", schema::number( -2000., 50000., "Height in centimetres. Street level is 0." ) } } ),
		schema::any(), [g]( const Json& params, Call& ) {
			const simd_float3 at{ static_cast<float>( params.at( "x" ).number() ),
								  static_cast<float>( params.at( "y" ).number() ),
								  static_cast<float>( params.at( "z" ).number() ) };
			simd_float3 ground = at;
			ground.z = g->city.floor( at );
			// Walls and roofs exist only where a parcel is streamed, and their detail falls with distance.
			const int column = static_cast<int>( std::floor( at.x / ::orra::City::block ) );
			const int row = static_cast<int>( std::floor( at.y / ::orra::City::block ) );
			Json parcelDetail;
			for ( const auto& parcel : g->city.parcels() )
				if ( parcel.x == column && parcel.y == row )
					parcelDetail = Json( parcel.lod );
			// Street water lies on the paving, so it is read at the floor and not at the height asked about.
			const auto water = g->dynamics.streetWater( ground );
			return remote::ok(
				Json::object()
					.set( "positionCm", centimetres( at ) )
					.set( "district", ::orra::City::district( at ) )
					.set( "parcelDetail", std::move( parcelDetail ) )
					.set( "floorCm", rounded( ground.z, 100. ) )
					.set( "ceilingCm", rounded( g->city.ceiling( at ), 100. ) )
					.set( "standable", g->city.canStand( ground ) )
					.set( "climate", climateAt( g->city.climate( at ) ) )
					.set( "streetWater", water.valid
											 ? Json::object()
												   .set( "depthCm", rounded( water.depthCm, 1000. ) )
												   .set( "retainedMm", rounded( water.retainedMm, 1000. ) )
												   .set( "wetness", rounded( water.wetness ) )
												   .set( "coverage", rounded( water.coverage ) )
												   .set( "foam", rounded( water.foam ) )
												   .set( "levelCm", rounded( water.levelCm, 100. ) )
												   .set( "velocityMps", xy( water.velocityMps, 1000. ) )
											 : Json() ) );
		} } );

	methods.add(
		Method{ "world.apparitions",
				"Lists the apparitions a review session can summon, each with its number, name and height in "
				"centimetres, and which one is summoned now.",
				Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
					Json list = Json::array();
					for ( int type = 0; type < ::orra::Procession::types; ++type )
						list.push( Json::object()
									   .set( "type", type )
									   .set( "name", ::orra::Procession::name( type ) )
									   .set( "heightCm", rounded( g->procession.heightCm( type ), 10. ) ) );
					const int alone = g->procession.Snapshot().isolated;
					return remote::ok( Json::object()
										   .set( "summoned", alone < 0 ? Json() : Json( alone ) )
										   .set( "summonable", adjustable( g ) )
										   .set( "apparitions", std::move( list ) ) );
				} } );

	methods.add( Method{
		"world.summon",
		"Moves the player to an apparition's review ground and calls that apparition alone, as launching "
		"with --creature does; world.goto returns to an ordinary place. Only a review session allows it, and "
		"not while a recording is running.",
		Access::Write,
		schema::object( { { "type", schema::integer( 0, ::orra::Procession::types - 1,
													 "The apparition's number from world.apparitions." ) } } ),
		schema::any(), [g]( const Json& params, Call& ) {
			if ( Reply gate = permitted( g, { "summon an apparition", "summoning one" } ); !gate )
				return gate;
			const int type = static_cast<int>( params.at( "type" ).integer() );
			g->creature( type );
			return remote::ok( Json::object()
								   .set( "type", type )
								   .set( "name", ::orra::Procession::name( type ) )
								   .set( "place", g->place )
								   .set( "positionCm", centimetres( g->rig.position ) ) );
		} } );
}

template <class Game> void configMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"config.status",
		"Reports the loaded keys requested, ordered preset IDs, project overrides and session roots. "
		"Use registry keys such as Game/Runtime/FrameStats. Relaunch to apply changes. "
		"Play and recording keep the settings used to identify this session.",
		Access::Read,
		schema::object( { { "keys",
							schema::list( schema::string( "A registry key." ).set( "maxLength", 160 ),
										  "The keys to ask about. Up to 512." )
								.set( "maxItems", 512 ),
							false } } ),
		schema::any(), [g]( const Json& params, Call& ) {
			if ( !g->configRegistry )
				return remote::fail( remote::code::unavailable, "This session has no config registry." );
			return remote::ok( session::configStatus( *g->configRegistry, params ) );
		} } );
}

template <class Game> void engineMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"engine.info",
		"Reports what this launch is and cannot change while it runs: the build and shot receipt, the digest "
		"of the loaded assets, the GPU, antialiasing samples, lighting and ray-tracing modes, the kind of "
		"session, and the longest recording it will take.",
		Access::Read, schema::nothing(), schema::any(), [g]( const Json&, Call& ) {
			NSString* receipt = g->receipt;
			NSString* gpu = g->gpu.name;
			return remote::ok(
				Json::object()
					.set( "receipt", receipt ? std::string( receipt.UTF8String ) : std::string() )
					.set( "assetDigest", g->assetDigest )
					.set( "gpu", gpu ? std::string( gpu.UTF8String ) : std::string() )
					.set( "samples", g->samples )
					.set( "lighting", g->baked ? "hybrid" : "dynamic" )
					.set( "bakedAtlas", static_cast<bool>( g->atlas ) )
					.set( "rays", g->rayBackend() )
					.set( "session", g->review ? "review" : "campaign" )
					.set( "saving", g->checkpoint.enabled() )
					.set( "inspection", g->inspectMaterials )
					.set( "rainTest", g->rainTest )
					.set( "simulationHz", ::engine::core::SimulationHz )
					.set( "recordingLimitSeconds", ::orra::maxTicks / ::engine::core::SimulationHz ) );
		} } );
}

} // namespace detail

// Registers every method in this file. Called once, when the game first serves remote calls.
template <class Game> void bindViews( remote::Registry& methods, Game* g, const ::orra::Controls* controls ) {
	detail::cameraMethods( methods, g );
	detail::weatherMethods( methods, g );
	detail::encounterMethods( methods, g );
	detail::playerMethods( methods, g );
	detail::lightingMethods( methods, g );
	detail::physicsMethods( methods, g );
	detail::timingMethods( methods, g, controls );
	detail::worldMethods( methods, g );
	detail::configMethods( methods, g );
	detail::engineMethods( methods, g );
}

} // namespace game::orra::runtime
