#pragma once

// What the live game's entities are and what their components hold, for a remote client.
//
// The entity registry keeps components by C++ type and has nothing a protocol could send: no type names,
// no field lists, no names for its entities and no list of them. This is the game's half of the engine's
// component catalog. It describes each component type that is attached in play, says what kind of thing
// an entity is from what the game itself knows about it, and registers the three read methods an outliner
// is built from. Nothing here changes the game.

#include "Engine/Core/Entity.hpp"
#include "Engine/Remote/Inspect.hpp"
#include "Game/Characters/Locomotion/FloorCourse.hpp"
#include "Game/Characters/Locomotion/Gear.hpp"
#include "Game/Characters/Locomotion/Traverse.hpp"
#include "Game/Characters/Nell/FacialContact.hpp"
#include "Game/Characters/Nell/PlayerComponents.hpp"
#include "Game/City/City.hpp"
#include "Game/City/Storm.hpp"
#include "Game/City/VariationEffects.hpp"
#include "Game/City/YewWind.hpp"
#include "Game/Combat/CombContact.hpp"
#include "Game/Combat/CombatMotion.hpp"
#include "Game/Combat/Contact.hpp"
#include "Game/Combat/Evasion.hpp"
#include "Game/Combat/Impact.hpp"
#include "Game/Combat/ImpactAudio.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/Environment/GasService.hpp"
#include "Game/Lighting/Response.hpp"
#include "Game/Physics/Driven.hpp"
#include "Game/Physics/FracturePersistence.hpp"
#include "Game/Physics/LightTransfer.hpp"
#include "Game/Physics/Members.hpp"
#include "Game/Physics/Outlets.hpp"
#include "Game/Physics/PassageObserver.hpp"
#include "Game/Physics/Press.hpp"
#include "Game/Physics/RoofDrip.hpp"
#include "Game/Physics/Support.hpp"
#include "Game/Physics/Transfer.hpp"
#include "Game/Runtime/Framing.hpp"
#include "Game/Wildlife/BrownRat.hpp"
#include "Game/Wildlife/RockDoves.hpp"
#include "Lighting/FrontGlass.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace game::orra::runtime {

namespace remote = ::engine::remote;
using remote::Json;

namespace inspect {

namespace schema = remote::schema;
using remote::centimetres;
using remote::rounded;
using remote::uuidText;
using remote::vector;
using remote::wide;

// --- Values and schemas the table repeats ----------------------------------------------------------

[[nodiscard]] inline Json fraction( std::string_view description ) {
	return schema::number( 0., 1., description );
}

[[nodiscard]] inline Json whole( std::string_view description ) {
	return schema::integer( 0, std::numeric_limits<uint32_t>::max(), description );
}

// An enumerator by the name kept for it in a table beside its enumeration. A value past the end of the
// table goes as its bare number, so an enumeration that has grown shows as a number and never as a wrong
// name.
template <size_t N> [[nodiscard]] Json named( const std::array<std::string_view, N>& names, size_t value ) {
	return value < N ? Json( names[value] ) : Json( value );
}

template <size_t N>
[[nodiscard]] Json oneOf( const std::array<std::string_view, N>& names, std::string_view description ) {
	Json options = Json::array();
	for ( const std::string_view name : names )
		options.push( name );
	return schema::described( Json::object().set( "type", "string" ).set( "enum", std::move( options ) ),
							  description );
}

// A resource a component points at without being an instance of it, as the record's UUID.
template <class Data> [[nodiscard]] Json record( const ::orra::Resource<Data>* base ) {
	return base ? Json( uuidText( base->uuid ) ) : Json();
}

// A rigid body keeps its centre relative to the simulation origin. The two are added as doubles: far from
// the world's origin a float sum loses the fraction of a centimetre the local value still had.
[[nodiscard]] inline Json worldCm( ::orra::V3 localCm, ::orra::V3 originCm ) {
	return Json::array()
		.push( rounded( double( localCm.x ) + double( originCm.x ), 100. ) )
		.push( rounded( double( localCm.y ) + double( originCm.y ), 100. ) )
		.push( rounded( double( localCm.z ) + double( originCm.z ), 100. ) );
}

// --- Names for the enumerations the table reads ----------------------------------------------------

// Materials and outlet sources use the names of their records in the Matter and FieldOutlet tables.
inline constexpr auto materials = std::to_array<std::string_view>(
	{ "None", "Blood", "Thread", "Pinion", "Splinter", "Dust", "Chip", "Spark", "Oil", "Smoke", "Spray",
	  "Limestone", "Glass", "Iron", "Wood", "Water", "Residue", "Snow", "Sleet" } );
static_assert( materials.size() == size_t( ::orra::physics::Material::Count ) );

inline constexpr auto outletSources =
	std::to_array<std::string_view>( { "Hearth", "Boiler", "Drain", "Brazier" } );
static_assert( outletSources.size() == size_t( ::orra::City::Source::Brazier ) + 1 &&
			   outletSources.size() == ::orra::physics::field::ports.size() );

inline constexpr auto shapes = std::to_array<std::string_view>( { "box", "sphere" } );
static_assert( shapes.size() == size_t( ::orra::physics::Geometry::Sphere ) + 1 );

inline constexpr auto traversalPhases =
	std::to_array<std::string_view>( { "free", "vault", "catch", "hang", "cross", "pull", "lower", "mount",
									   "onRungs", "climb", "over", "board", "leave", "fall", "receive" } );
static_assert( traversalPhases.size() == size_t( ::orra::Traversal::Phase::Receive ) + 1 );

inline constexpr auto surfaceForms = std::to_array<std::string_view>( { "cap", "lip", "ladder" } );
static_assert( surfaceForms.size() == size_t( ::orra::TravelSurface::Form::Ladder ) + 1 );

inline constexpr auto passageFaults =
	std::to_array<std::string_view>( { "none", "invalid", "duplicate", "capacity", "unbound", "mismatched" } );
static_assert( passageFaults.size() == size_t( ::orra::physics::passage::Fault::Mismatched ) + 1 );

inline constexpr auto passageEdges = std::to_array<std::string_view>( { "exit", "enter", "cross" } );
static_assert( passageEdges.size() == size_t( ::orra::physics::passage::Edge::Cross ) + 1 );

inline constexpr auto passageReasons =
	std::to_array<std::string_view>( { "travel", "placement", "retired", "interrupted" } );
static_assert( passageReasons.size() == size_t( ::orra::physics::passage::Reason::Interrupted ) + 1 );

inline constexpr auto doveStations = std::to_array<std::string_view>( { "west", "grain", "east" } );
static_assert( doveStations.size() == size_t( ::orra::doves::East ) + 1 );

inline constexpr auto ratModes = std::to_array<std::string_view>( { "feed", "dart", "watch", "return" } );
static_assert( ratModes.size() == size_t( ::orra::rats::Mode::Return ) + 1 );

// --- The structs the table reads, and how many members each had ------------------------------------

// A description is written by hand and nothing else ties it to its struct. With ORRA_INSPECT_PINS defined,
// each line here stops compiling when its struct gains or loses a member, and the error gives the new
// count; the editor's own check builds that way. An ordinary build leaves them out, so adding a member to
// a component never stops the game from building: the editor simply does not show the new member until
// its entry in describe() is brought up to date. Structs that describe() only summarises are left out:
// the large simulation states, and everything in the lens file, which belongs to its own author.
#if defined( ORRA_INSPECT_PINS )
static_assert( remote::hasMembers<::orra::Instance<::orra::resources::Follow::Data, float>, 4> );
static_assert( remote::hasMembers<::orra::Placement, 3> );
static_assert( remote::hasMembers<::orra::impact::ContactBody, 1> );
static_assert( remote::hasMembers<::orra::physics::ReceiverChart, 1> );
static_assert( remote::hasMembers<::orra::physics::ParticleSource, 2> );
static_assert( remote::hasMembers<::orra::physics::light_transfer::Sink, 1> );
static_assert( remote::hasMembers<::orra::physics::light_transfer::Credit, 4> );
static_assert( remote::hasMembers<::orra::physics::Driven, 1> );
static_assert( remote::hasMembers<::orra::physics::DriverAddress, 3> );
static_assert( remote::hasMembers<::orra::physics::PassageObserver, 1> );
static_assert( remote::hasMembers<::orra::physics::passage::Listener, 4> );
static_assert( remote::hasMembers<::orra::physics::passage::Totals, 6> );
static_assert( remote::hasMembers<::orra::physics::passage::Change, 5> );
static_assert( remote::hasMembers<::orra::physics::passage::Site, 4> );
static_assert( remote::hasMembers<::orra::TraversalComponent, 1> );
static_assert( remote::hasMembers<::orra::combat::Repertoire, 1> &&
			   std::tuple_size_v<decltype( ::orra::combat::Repertoire::selections )> == 5 );
static_assert( remote::hasMembers<::orra::combat::Footwork, 2> );
static_assert( remote::hasMembers<::orra::player::Footing, 2> );
static_assert( remote::hasMembers<::orra::player::Fitting, 1> );
static_assert( remote::hasMembers<::orra::player::Gear, 4> );
static_assert( remote::hasMembers<::orra::physics::SupportMotion, 4> );
static_assert( remote::hasMembers<::orra::physics::traction::Interval, 2> );
static_assert( remote::hasMembers<::orra::physics::traction::Pair, 1> );
static_assert( remote::hasMembers<::orra::physics::traction::Contact, 2> );
static_assert( remote::hasMembers<::orra::player::Eye, 1> );
static_assert( remote::hasMembers<::orra::player::Iris, 6> );
static_assert( remote::hasMembers<::orra::physics::tread::Outsole, 1> );
static_assert( remote::hasMembers<::orra::physics::tread::Pair, 1> );
static_assert( remote::hasMembers<::orra::physics::tread::Panel, 4> );
static_assert( remote::hasMembers<::orra::lighting::LightProbe, 1> );
static_assert( remote::hasMembers<::orra::lighting::ProbeState, 2> );
static_assert( remote::hasMembers<::orra::player::CameraMount, 1> );
static_assert( remote::hasMembers<::orra::player::Viewfinder, 1> );
static_assert( remote::hasMembers<::orra::player::Framing, 5> );
static_assert( remote::hasMembers<::orra::player::Pairing, 2> );
static_assert( remote::hasMembers<::orra::lighting::CameraMeter, 1> );
static_assert( remote::hasMembers<::orra::lighting::MeterState, 3> );
static_assert( remote::hasMembers<::orra::lighting::Daylight, 6> );
static_assert( remote::hasMembers<::orra::gas::Regulator, 1> );
static_assert( remote::hasMembers<::orra::gas::Supply, 3> );
static_assert( remote::hasMembers<::orra::gas::Lantern, 1> );
static_assert( remote::hasMembers<::orra::gas::Fettle, 2> );
static_assert( remote::hasMembers<::orra::gas::Housing, 1> );
static_assert( remote::hasMembers<::orra::yew::Crown, 1> );
static_assert( remote::hasMembers<::orra::yew::Crown::State, 3> );
static_assert( remote::hasMembers<::orra::yew::Tree::Habit, 1> );
static_assert( remote::hasMembers<::orra::yew::Tree::Winter, 2> );
static_assert( remote::hasMembers<::orra::doves::Memory, 1> );
static_assert( remote::hasMembers<::orra::doves::Morph, 4> );
static_assert( remote::hasMembers<::orra::doves::PlumageHistory, 2> );
static_assert( remote::hasMembers<::orra::doves::Feathering, 1> );
static_assert( remote::hasMembers<::orra::rats::Memory, 1> );
static_assert( remote::hasMembers<::orra::rats::Motion, 7> );
static_assert( remote::hasMembers<::orra::rats::Track, 2> );
static_assert( remote::hasMembers<::orra::rats::Traits, 5> );
static_assert( remote::hasMembers<::orra::rats::Wear, 2> );
static_assert( remote::hasMembers<::orra::physics::Mechanical, 1> );
static_assert( remote::hasMembers<::orra::physics::MemberState, 2> );
static_assert( remote::hasMembers<::orra::physics::Shape, 2> );
static_assert( remote::hasMembers<::orra::physics::Fastening, 2> );
static_assert( remote::hasMembers<::orra::physics::Motion, 2> );
static_assert( remote::hasMembers<::orra::physics::Body, 16> );
static_assert( remote::hasMembers<::orra::physics::porous::Layer, 1> );
static_assert( remote::hasMembers<::orra::physics::detached::Layer, 2> );
static_assert( remote::hasMembers<::orra::physics::field::Vent, 1> );
static_assert( remote::hasMembers<::orra::physics::field::Mouth, 4> );
static_assert( remote::hasMembers<::orra::physics::field::PortVariant, 3> );
static_assert( remote::hasMembers<::orra::physics::field::PortMutation, 2> );
static_assert( remote::hasMembers<::orra::physics::roof::Drip, 1> );
static_assert( remote::hasMembers<::orra::physics::roof::Lip, 10> );
static_assert( remote::hasMembers<::orra::physics::roof::Traits, 6> );
static_assert( remote::hasMembers<::orra::physics::roof::Storage, 10> );
static_assert( remote::hasMembers<::orra::weather::Outflow, 1> );
static_assert( remote::hasMembers<::orra::weather::Track, 4> );
#endif

// --- The component types attached in play ----------------------------------------------------------

// One entry for every component type the game attaches, grouped by what carries it. A type with no data
// is a tag. For a component made from a resource the entry names the resource's table, and the fields are
// the state that belongs to the one instance.
inline void describe( remote::ComponentCatalog& catalog ) {
	// Identity, on everything that is placed in the world.

	catalog
		.add<::orra::Placement>(
			"Placement",
			"The authored identity an entity keeps as it streams in and out: a world seed, an owner, and a key "
			"within that owner. The variation of its resources is drawn from these three numbers." )
		.field( "seed", schema::wide( "The world seed it was placed under." ),
				[]( const auto& part ) { return wide( part.seed ); } )
		.field( "owner",
				schema::wide( "What the key is unique within: a parcel, a tile, a character's instance number, "
							  "or a tag shared by one family of things." ),
				[]( const auto& part ) { return wide( part.owner ); } )
		.field( "authoredKey", schema::wide( "The authored key within the owner." ),
				[]( const auto& part ) { return wide( part.authoredKey ); } );

	// Every character: the player, the cast and the apparitions.

	catalog
		.add<::orra::impact::ContactBody>( "impact::ContactBody",
										   "The body that receives hits, on every character. It answers only "
										   "to the instance number its entity is bound to." )
		.field( "instance", whole( "The instance number the entity is bound to." ),
				[]( const auto& part ) { return Json( part.instance ); } );

	catalog.tag<::orra::impact::Protection>(
		"impact::Protection",
		"Present on a body whose armour counts when a hit is resolved. It holds no data." );

	catalog
		.add<::orra::physics::ReceiverChart>(
			"physics::ReceiverChart",
			"Admits a particle transfer only when it is addressed to this character." )
		.field( "instance", whole( "The instance number a transfer must be addressed to." ),
				[]( const auto& part ) { return Json( part.instance ); } );

	catalog
		.add<::orra::physics::ParticleSource>( "physics::ParticleSource",
											   "Remembers the last contact this character released particles "
											   "for, so no contact releases them twice." )
		.field( "consumed", schema::wide( "Serial of the last contact consumed." ),
				[]( const auto& part ) { return wide( part.consumed ); } )
		.field( "session",
				schema::wide(
					"The encounter session the serial belongs to. It advances when the station changes." ),
				[]( const auto& part ) { return wide( part.session ); } );

	catalog
		.add<::orra::physics::light_transfer::Sink>(
			"physics::light_transfer::Sink",
			"Takes up the light left over from a hit on this character, once for each contact." )
		.resource( "Afterglow", []( const auto& part ) { return part.instance.base; } )
		.field( "owner", whole( "The instance number a hit must name." ),
				[]( const auto& part ) { return Json( part.instance.state.owner ); } )
		.field( "serial", schema::wide( "The highest contact serial accepted." ),
				[]( const auto& part ) { return wide( part.instance.state.serial ); } )
		.field( "session", schema::wide( "The encounter session the serial belongs to." ),
				[]( const auto& part ) { return wide( part.instance.state.session ); } );

	catalog
		.add<::orra::physics::Driven>( "physics::Driven",
									   "Names the contact pattern that places this character's collision "
									   "probes, and the address its probe sites are filed under." )
		.resource( "ContactPattern", []( const auto& part ) { return part.shape.base; } )
		.field( "root", schema::wide( "The base address of this character's probe sites." ),
				[]( const auto& part ) { return wide( part.shape.state.root ); } )
		.field( "instance", whole( "The instance number the probes belong to." ),
				[]( const auto& part ) { return Json( part.shape.state.instance ); } )
		.field( "observePassage",
				schema::boolean( "Whether the probes are watched entering and leaving water." ),
				[]( const auto& part ) { return Json( part.shape.state.observePassage ); } );

	catalog
		.add<::orra::physics::PassageObserver>(
			"physics::PassageObserver", "Counts this character's entries into and exits from water. Only "
										"characters whose contact pattern watches water carry it." )
		.resource( "PassageProfile", []( const auto& part ) { return part.policy.base; } )
		.field( "root", schema::wide( "The base address of the probe sites it watches." ),
				[]( const auto& part ) { return wide( part.policy.state.root ); } )
		.field( "instance", whole( "The instance number the probes belong to." ),
				[]( const auto& part ) { return Json( part.policy.state.instance ); } )
		.field( "entered", schema::wide( "Entries into water so far." ),
				[]( const auto& part ) { return wide( part.policy.state.total.entered ); } )
		.field( "exited", schema::wide( "Exits from water so far." ),
				[]( const auto& part ) { return wide( part.policy.state.total.exited ); } )
		.field( "crossed", schema::wide( "Crossings from one water to another so far." ),
				[]( const auto& part ) { return wide( part.policy.state.total.crossed ); } )
		.field( "rejected", schema::wide( "Changes refused so far." ),
				[]( const auto& part ) { return wide( part.policy.state.total.rejected ); } )
		.field( "occupied", whole( "Probe sites in water now." ),
				[]( const auto& part ) { return Json( part.policy.state.total.occupied ); } )
		.field(
			"fault", oneOf( passageFaults, "The last fault of the count, none when it is sound." ),
			[]( const auto& part ) { return named( passageFaults, size_t( part.policy.state.total.fault ) ); } )
		.field(
			"lastEdge", oneOf( passageEdges, "What the last change was." ),
			[]( const auto& part ) { return named( passageEdges, size_t( part.policy.state.last.edge ) ); } )
		.field( "lastReason", oneOf( passageReasons, "Why the last change happened." ),
				[]( const auto& part ) {
					return named( passageReasons, size_t( part.policy.state.last.reason ) );
				} )
		.field( "lastStation", schema::wide( "The probe site of the last change." ),
				[]( const auto& part ) { return wide( part.policy.state.last.site.station ); } )
		.field( "lastReach", schema::wide( "The water the last change was in." ),
				[]( const auto& part ) { return wide( part.policy.state.last.site.reach ); } )
		.field( "lastPart", schema::integer( 0, 255, "The body part of the last change. 255 is none." ),
				[]( const auto& part ) { return Json( part.policy.state.last.site.part ); } )
		.field( "lastBegin", fraction( "Where in its simulation interval the last change began." ),
				[]( const auto& part ) { return rounded( part.policy.state.last.begin ); } )
		.field( "lastEnd", fraction( "Where in its simulation interval the last change ended." ),
				[]( const auto& part ) { return rounded( part.policy.state.last.end ); } );

	// The player only.

	catalog
		.add<::orra::TraversalComponent>( "TraversalComponent",
										  "The player's vaulting, hanging and climbing. While the phase is "
										  "free the other values are left over from the last traversal." )
		.resource( "NellTraversal", []( const auto& part ) { return part.actor.base; } )
		.field( "phase", oneOf( traversalPhases, "The part of a traversal under way. free means none." ),
				[]( const auto& part ) { return named( traversalPhases, size_t( part.actor.state.phase ) ); } )
		.field( "rootCm",
				schema::vector( 3, "Where the traversal holds the body's root, in world centimetres." ),
				[]( const auto& part ) { return centimetres( part.actor.state.position ); } )
		.field( "velocityCmps", schema::vector( 3, "How fast the traversal is moving the root." ),
				[]( const auto& part ) { return vector( part.actor.state.velocity, 100. ); } )
		.field( "yawRad", schema::anyNumber( "The heading the traversal holds." ),
				[]( const auto& part ) { return rounded( part.actor.state.yaw ); } )
		.field( "crouch", fraction( "How far the body is lowered. 1 is the full crouch." ),
				[]( const auto& part ) { return rounded( part.actor.state.low ); } )
		.field( "landingSpeedCmps",
				schema::anyNumber( "The speed of a landing, on the step it lands. Zero on every other step." ),
				[]( const auto& part ) { return rounded( part.actor.state.landingSpeed, 100. ); } )
		.field( "entered", schema::boolean( "Set on the step a traversal began." ),
				[]( const auto& part ) { return Json( part.actor.state.entered ); } )
		.field( "landed", schema::boolean( "Set on the step a traversal reached the ground." ),
				[]( const auto& part ) { return Json( part.actor.state.landed ); } )
		.field( "launched", schema::boolean( "Set on the step the body left the ground for a traversal." ),
				[]( const auto& part ) { return Json( part.actor.state.launched ); } )
		.field( "surfaceId", schema::wide( "The ledge, lip or ladder in use." ),
				[]( const auto& part ) { return wide( part.actor.state.site.id ); } )
		.field( "surfaceForm", oneOf( surfaceForms, "What sort of surface that is." ), []( const auto& part ) {
			return named( surfaceForms, size_t( part.actor.state.site.form ) );
		} );

	catalog
		.add<::orra::combat::Repertoire>( "combat::Repertoire",
										  "Which authored motion the player uses for each of the five directed "
										  "sword moves. The records are in the NellMotion table." )
		.field( "cut", schema::uuid( "The motion for a cut." ),
				[]( const auto& part ) { return Json( uuidText( part.selections[0] ) ); } )
		.field( "backCut", schema::uuid( "The motion for a back cut." ),
				[]( const auto& part ) { return Json( uuidText( part.selections[1] ) ); } )
		.field( "sweep", schema::uuid( "The motion for a sweep." ),
				[]( const auto& part ) { return Json( uuidText( part.selections[2] ) ); } )
		.field( "lunge", schema::uuid( "The motion for a lunge." ),
				[]( const auto& part ) { return Json( uuidText( part.selections[3] ) ); } )
		.field( "point", schema::uuid( "The motion for a precision stab." ),
				[]( const auto& part ) { return Json( uuidText( part.selections[4] ) ); } );

	catalog
		.add<::orra::combat::Footwork>( "combat::Footwork",
										"Which evasion profiles set the cost and the length of the player's "
										"sidestep and roll. The records are in the CombatEvasion table." )
		.field( "step", schema::uuid( "The profile for a sidestep or backstep." ),
				[]( const auto& part ) { return Json( uuidText( part.step ) ); } )
		.field( "roll", schema::uuid( "The profile for a roll." ),
				[]( const auto& part ) { return Json( uuidText( part.roll ) ); } );

	catalog
		.add<::orra::player::Footing>( "player::Footing",
									   "Which low-travel profiles carry the player's sidestep and roll across "
									   "the floor. The records are in the LowTravel table." )
		.field( "step", schema::uuid( "The profile for a sidestep or backstep." ),
				[]( const auto& part ) { return record( part.step ); } )
		.field( "roll", schema::uuid( "The profile for a roll." ),
				[]( const auto& part ) { return record( part.roll ); } );

	catalog
		.add<::orra::player::Fitting>( "player::Fitting",
									   "Whether the player's carried gear is in the hand or stowed on the "
									   "belt, and how far through a change it is." )
		.resource( "NellFitting", []( const auto& part ) { return part.item.base; } )
		.field( "onBelt", schema::boolean( "True while the gear is stowed." ),
				[]( const auto& part ) { return Json( part.item.state.onBelt ); } )
		.field( "busy", schema::boolean( "True while a draw or a stow is under way." ),
				[]( const auto& part ) { return Json( part.item.state.busy() ); } )
		.field( "ageTicks", whole( "Ticks into the change under way." ),
				[]( const auto& part ) { return Json( part.item.state.age ); } )
		.field( "durationTicks", whole( "Length of the change under way, zero when there is none." ),
				[]( const auto& part ) { return Json( part.item.state.duration ); } )
		.field( "progress", fraction( "How far through the change it is." ),
				[]( const auto& part ) { return rounded( part.item.state.phase() ); } );

	catalog
		.add<::orra::physics::SupportMotion>(
			"physics::SupportMotion",
			"The footing materials of the player's soles, palms and rolling body, and the ground each sole "
			"stands on now. The materials are records in the Footing table." )
		.field( "sole", schema::uuid( "The material of the soles." ),
				[]( const auto& part ) { return record( part.sole ); } )
		.field( "palm", schema::uuid( "The material of the palms." ),
				[]( const auto& part ) { return record( part.palm ); } )
		.field( "rolling", schema::uuid( "The material that meets the floor in a roll." ),
				[]( const auto& part ) { return record( part.rolling ); } )
		.field( "activeReceivers",
				schema::list( schema::wide(),
							  "The surface under each of the two soles, zero where a sole has none." ),
				[]( const auto& part ) {
					return Json::array()
						.push( wide( part.ground.active.foot[0].receiver ) )
						.push( wide( part.ground.active.foot[1].receiver ) );
				} )
		.field( "activeRatios",
				schema::vector( 2, "The grip of each of those surfaces, as a multiple of the sole's own." ),
				[]( const auto& part ) {
					return Json::array()
						.push( rounded( part.ground.active.foot[0].ratio ) )
						.push( rounded( part.ground.active.foot[1].ratio ) );
				} );

	catalog.tag<::orra::player::Locomotion>(
		"player::Locomotion", "Accepts the movement half of the player's command. It holds no data." );

	catalog.tag<::orra::player::Interaction>(
		"player::Interaction", "Accepts the action half of the player's command. It holds no data." );

	catalog
		.add<::orra::player::Eye>( "player::Eye", "The player's pupil adapting to light: its size now, the "
												  "size it is moving to, and the changes still on their way." )
		.resource( "Adaptation", []( const auto& part ) { return part.iris.base; } )
		.field( "value", schema::anyNumber( "The pupil's scale now." ),
				[]( const auto& part ) { return rounded( part.iris.state.value ); } )
		.field( "target", schema::anyNumber( "The scale it is moving to." ),
				[]( const auto& part ) { return rounded( part.iris.state.target ); } )
		.field( "previous", schema::anyNumber( "The scale last asked for." ),
				[]( const auto& part ) { return rounded( part.iris.state.previous ); } )
		.field( "pending", whole( "Changes asked for that the eye has not yet begun to follow." ),
				[]( const auto& part ) { return Json( part.iris.state.count ); } );

	catalog
		.add<::orra::physics::tread::Outsole>(
			"physics::tread::Outsole",
			"The fitted underside of the player's two boots, used where they press into standing water." )
		.resource( "TreadResponse", []( const auto& part ) { return part.shape.base; } )
		.field( "faces", schema::vector( 2, "Triangles fitted under each boot." ),
				[]( const auto& part ) {
					Json out = Json::array();
					if ( part.shape.state ) {
						for ( const auto& sole : part.shape.state->sole )
							out.push( sole.faces );
					}
					return out;
				} )
		.field( "samples", schema::vector( 2, "Contact samples under each boot." ), []( const auto& part ) {
			Json out = Json::array();
			if ( part.shape.state ) {
				for ( const auto& sole : part.shape.state->sole )
					out.push( sole.points.size() );
			}
			return out;
		} );

	catalog
		.add<::orra::lighting::LightProbe>(
			"lighting::LightProbe",
			"Where the light falling on the player is sampled. Written while a frame is drawn." )
		.resource( "SkyResponse", []( const auto& part ) { return part.probe.base; } )
		.field( "localCm", schema::vector( 3, "The sample point, in centimetres from the render origin." ),
				[]( const auto& part ) { return centimetres( part.probe.state.localCm ); } )
		.field( "changes", schema::wide( "How many times the point has moved." ),
				[]( const auto& part ) { return wide( part.probe.state.changes ); } );

	catalog.tag<::orra::FacialContact>(
		"FacialContact",
		"Seats the player's lips and the margins of the face against each other. It holds no data." );

	catalog.tag<::orra::CombContact>( "CombContact",
									  "Gathers where the player's fingers touch the hair. It holds no data." );

	// The camera.

	catalog
		.add<::orra::player::CameraMount>( "player::CameraMount",
										   "The height the camera follows the player at." )
		.resource( "Follow", []( const auto& part ) { return part.level.base; } )
		.field( "levelCm", schema::anyNumber( "The followed height, in world centimetres." ),
				[]( const auto& part ) { return rounded( part.level.state, 100. ); } );

	catalog
		.add<::orra::player::Viewfinder>( "player::Viewfinder",
										  "How the camera makes room for an opponent: the framing it is easing "
										  "toward and the framing it has now." )
		.resource( "Composition", []( const auto& part ) { return part.pair.base; } )
		.field( "active", schema::boolean( "True while the framing is in use or still settling." ),
				[]( const auto& part ) { return Json( part.pair.state.active() ); } )
		.field( "moving", schema::boolean( "True while the framing is easing toward its goal." ),
				[]( const auto& part ) { return Json( part.pair.state.moving ); } )
		.field( "graceTicks",
				whole( "Ticks the framing is still held after the opponent was lost from sight." ),
				[]( const auto& part ) { return Json( part.pair.state.grace ); } )
		.field( "goalDirection",
				schema::vector( 2, "The world direction toward the opponent it is easing to." ),
				[]( const auto& part ) { return vector( part.pair.state.goal.direction ); } )
		.field(
			"goalRoom",
			schema::vector( 3, "The room it is easing to: participation, height and breadth, each 0 to 1." ),
			[]( const auto& part ) { return vector( part.pair.state.goal.room ); } )
		.field( "currentDirection", schema::vector( 2, "The world direction toward the opponent now." ),
				[]( const auto& part ) { return vector( part.pair.state.current.direction ); } )
		.field( "currentRoom",
				schema::vector( 3, "The room given now: participation, height and breadth, each 0 to 1." ),
				[]( const auto& part ) { return vector( part.pair.state.current.room ); } );

	catalog
		.add<::orra::lighting::CameraMeter>( "lighting::CameraMeter",
											 "The camera's reading of the sky: exposure, direct light and the "
											 "weather it was taken in. Written while a frame is drawn." )
		.resource( "SkyResponse", []( const auto& part ) { return part.meter.base; } )
		.field( "gain", schema::anyNumber( "The exposure compensation the reading was taken with." ),
				[]( const auto& part ) { return rounded( part.meter.state.gain ); } )
		.field( "exposure", schema::anyNumber( "The exposure the sky calls for." ),
				[]( const auto& part ) { return rounded( part.meter.state.light.exposure ); } )
		.field( "changes", schema::wide( "How many times the reading has changed." ),
				[]( const auto& part ) { return wide( part.meter.state.changes ); } )
		.field( "lightDirection", schema::vector( 3, "The unit direction toward the sun or moon." ),
				[]( const auto& part ) { return vector( part.meter.state.light.source.xyz ); } )
		.field( "directRgb", schema::vector( 3, "The direct light, in linear red, green and blue." ),
				[]( const auto& part ) { return vector( part.meter.state.light.direct.xyz ); } )
		.field( "cloud", fraction( "How overcast the sky is." ),
				[]( const auto& part ) { return rounded( part.meter.state.light.direct.w ); } )
		.field( "daylight", fraction( "How much of the day's light there is." ),
				[]( const auto& part ) { return rounded( part.meter.state.light.climate.x ); } )
		.field( "fog", fraction( "Fog." ),
				[]( const auto& part ) { return rounded( part.meter.state.light.climate.y ); } )
		.field( "wetness", fraction( "How wet the ground is." ),
				[]( const auto& part ) { return rounded( part.meter.state.light.climate.z ); } )
		.field( "snowCover", fraction( "How much snow lies." ),
				[]( const auto& part ) { return rounded( part.meter.state.light.climate.w ); } )
		.field( "precipitation", fraction( "Rain, sleet and snow falling, together." ),
				[]( const auto& part ) { return rounded( part.meter.state.light.source.w ); } )
		.field( "windMps", schema::vector( 2, "The horizontal wind." ),
				[]( const auto& part ) { return vector( part.meter.state.light.weather.xy, 100. ); } )
		.field( "sleet", fraction( "Sleet falling." ),
				[]( const auto& part ) { return rounded( part.meter.state.light.weather.z ); } )
		.field( "snow", fraction( "Snow falling." ),
				[]( const auto& part ) { return rounded( part.meter.state.light.weather.w ); } )
		.field( "lightning", fraction( "The brightness of a lightning flash, zero between flashes." ),
				[]( const auto& part ) { return rounded( part.meter.state.light.discharge.level ); } )
		.field( "storm", fraction( "The strength of the storm overhead." ),
				[]( const auto& part ) { return rounded( part.meter.state.light.discharge.storm ); } );

	catalog
		.add<::orra::wet_lens::Filter>(
			"wet_lens::Filter",
			"The glass in front of the lens and the rain on it: beads, trails, and the water caught and lost." )
		.resource( "CoverGlass", []( const auto& part ) { return part.glass.base; } )
		.field( "beads", whole( "Drops on the glass." ),
				[]( const auto& part ) { return Json( part.film().count ); } )
		.field( "rills", whole( "Trails left behind by drops that have run." ),
				[]( const auto& part ) { return Json( part.film().trail.used ); } )
		.field( "storedMm3", schema::anyNumber( "Water on the glass, in cubic millimetres." ),
				[]( const auto& part ) { return rounded( part.film().storedMm3(), 1.e6 ); } )
		.field( "tracking", schema::boolean( "True while the glass is following the camera's motion." ),
				[]( const auto& part ) { return Json( part.film().tracking ); } )
		.field( "revision", schema::wide( "How many times the film has been advanced." ),
				[]( const auto& part ) { return wide( part.film().revision ); } )
		.field( "lastCentreCm", schema::vector( 3, "Where the glass last was, in world centimetres." ),
				[]( const auto& part ) { return centimetres( part.film().lastCentreCm ); } )
		.field( "filteredMps", schema::vector( 3, "The camera's motion as the water on the glass feels it." ),
				[]( const auto& part ) { return vector( part.film().filteredMps ); } )
		.field( "impacts", schema::wide( "Drops that have struck the glass." ),
				[]( const auto& part ) { return wide( part.film().sum.impacts ); } )
		.field( "merges", schema::wide( "Drops that have joined another." ),
				[]( const auto& part ) { return wide( part.film().sum.merges ); } )
		.field( "departures", schema::wide( "Drops that have run off the edge." ),
				[]( const auto& part ) { return wide( part.film().sum.departures ); } )
		.field( "evaporated", schema::wide( "Drops that have dried away." ),
				[]( const auto& part ) { return wide( part.film().sum.evaporated ); } )
		.field( "caughtMm3", schema::anyNumber( "Water caught so far, in cubic millimetres." ),
				[]( const auto& part ) { return rounded( part.film().sum.caughtMm3, 1.e6 ); } )
		.field( "lostMm3", schema::anyNumber( "Water run off so far, in cubic millimetres." ),
				[]( const auto& part ) { return rounded( part.film().sum.lostMm3, 1.e6 ); } )
		.field( "dryMm3", schema::anyNumber( "Water dried away so far, in cubic millimetres." ),
				[]( const auto& part ) { return rounded( part.film().sum.dryMm3, 1.e6 ); } )
		.field( "mountSeed", schema::wide( "The world seed the glass varies by." ),
				[]( const auto& part ) { return wide( part.glass.variant.seed ); } )
		.field( "mountOwner", schema::wide( "The owner the glass varies by." ),
				[]( const auto& part ) { return wide( part.glass.variant.owner ); } )
		.field( "mountKey", schema::wide( "The authored key the glass varies by." ),
				[]( const auto& part ) { return wide( part.glass.variant.key ); } );

	catalog.tag<::orra::combat::ImpactListener>( "combat::ImpactListener",
												 "Hears impacts from where the camera is. It holds no data." );

	// A gas lamp.

	catalog
		.add<::orra::gas::Regulator>(
			"gas::Regulator",
			"A gas lamp's supply: how far its valve is open and how much of its mantle is left." )
		.field( "valve", fraction( "How far the valve is open." ),
				[]( const auto& part ) { return rounded( part.state.valve ); } )
		.field( "retained", fraction( "How much of the mantle is left." ),
				[]( const auto& part ) { return rounded( part.state.retained ); } )
		.field( "lastEvent", schema::wide( "The last service order applied." ),
				[]( const auto& part ) { return wide( part.state.last ); } );

	catalog
		.add<::orra::gas::Lantern>( "gas::Lantern", "A gas lamp's head: where it stands, how its flame answers "
													"the wind, and whether it is under cover." )
		.resource( "Governor", []( const auto& part ) { return part.mount.base; } )
		.field( "worldCm", schema::vector( 3, "Where the flame is, in world centimetres." ),
				[]( const auto& part ) { return centimetres( part.mount.state ); } )
		.field( "vibration", fraction( "How much this head's flame shakes in a gust. Older heads shake more." ),
				[]( const auto& part ) { return rounded( part.mount.variant.vibration ); } )
		.field( "lagTicks", whole( "How many ticks this head answers a gust after the gust arrives." ),
				[]( const auto& part ) { return Json( part.mount.variant.lag ); } )
		.field( "underCover", schema::boolean( "True where a roof shelters the head from the wind." ),
				[]( const auto& part ) { return Json( part.mount.mutation.underCover ); } );

	// A tree.

	catalog
		.add<::orra::yew::Crown>(
			"yew::Crown",
			"A tree's crown: where the tree stands and how its four outer sprays bend in the wind." )
		.resource( "Yew", []( const auto& part ) { return part.site.base; } )
		.field( "worldCm", schema::vector( 3, "The foot of the tree, in world centimetres." ),
				[]( const auto& part ) { return centimetres( part.site.state.world ); } )
		.field( "airAtCm", schema::vector( 3, "Where its wind is read, in world centimetres." ),
				[]( const auto& part ) { return centimetres( part.site.state.airAt ); } )
		.field( "flexibility", fraction( "How readily this tree's sprays bend." ),
				[]( const auto& part ) { return rounded( part.site.variant.flexibility ); } )
		.field( "wornLeader", schema::integer( 0, 3, "Which of the four sprays last winter wore." ),
				[]( const auto& part ) { return Json( part.site.mutation.wornLeader ); } )
		.field( "bronze", fraction( "How bronzed that spray is." ),
				[]( const auto& part ) { return rounded( part.site.mutation.bronze ); } );

	// The wildlife.

	catalog
		.add<::orra::doves::Memory>(
			"doves::Memory",
			"A rock dove: where it is, which perch it is on or flying to, and how wary it is." )
		.resource( "Bird", []( const auto& part ) { return part.instance.base; } )
		.field( "id", whole( "The bird's number. Its territory and which of the pair it is." ),
				[]( const auto& part ) { return Json( part.instance.state.id ); } )
		.field( "from", oneOf( doveStations, "The perch it is on, or left." ),
				[]( const auto& part ) { return named( doveStations, size_t( part.instance.state.from ) ); } )
		.field( "to", oneOf( doveStations, "The perch it is flying to. The same as from while it is settled." ),
				[]( const auto& part ) { return named( doveStations, size_t( part.instance.state.to ) ); } )
		.field( "flying", schema::boolean( "True between perches." ),
				[]( const auto& part ) { return Json( part.instance.state.active() ); } )
		.field( "positionCm", schema::vector( 3, "Where the bird is, in world centimetres." ),
				[]( const auto& part ) { return centimetres( part.instance.state.root() ); } )
		.field( "yawRad", schema::anyNumber( "The way it faces." ),
				[]( const auto& part ) { return rounded( part.instance.state.yaw() ); } )
		.field( "altitudeCm", schema::anyNumber( "Its height above the line between the two perches." ),
				[]( const auto& part ) { return rounded( part.instance.state.altitude(), 100. ); } )
		.field( "ageTicks", whole( "Ticks into the flight under way." ),
				[]( const auto& part ) { return Json( part.instance.state.age ); } )
		.field( "durationTicks", whole( "Length of the flight under way." ),
				[]( const auto& part ) { return Json( part.instance.state.duration ); } )
		.field( "quietTicks", whole( "Ticks it has been left undisturbed." ),
				[]( const auto& part ) { return Json( part.instance.state.quiet ); } )
		.field( "alert", fraction( "How wary it is of the player." ),
				[]( const auto& part ) { return rounded( part.instance.state.alert ); } )
		.field( "feed", fraction( "How far its head is down to feed." ),
				[]( const auto& part ) { return rounded( part.instance.state.feed ); } )
		.field( "roostLight",
				fraction( "The daylight below which it goes to roost. Zero for a bird that feeds under the "
						  "street lamps." ),
				[]( const auto& part ) { return rounded( part.instance.state.roostLight ); } )
		.field(
			"westCm", schema::vector( 3, "Its west perch, in world centimetres." ),
			[]( const auto& part ) { return centimetres( part.instance.state.site[::orra::doves::West] ); } )
		.field(
			"grainCm", schema::vector( 3, "Its feeding mark, in world centimetres." ),
			[]( const auto& part ) { return centimetres( part.instance.state.site[::orra::doves::Grain] ); } )
		.field(
			"eastCm", schema::vector( 3, "Its east perch, in world centimetres." ),
			[]( const auto& part ) { return centimetres( part.instance.state.site[::orra::doves::East] ); } )
		.field( "scale", schema::anyNumber( "This bird's size, as a multiple of the species." ),
				[]( const auto& part ) { return rounded( part.instance.variant.scale ); } )
		.field( "blue", schema::anyNumber( "How blue its plumage is." ),
				[]( const auto& part ) { return rounded( part.instance.variant.blue ); } )
		.field( "warm", schema::anyNumber( "How warm its plumage is." ),
				[]( const auto& part ) { return rounded( part.instance.variant.warm ); } )
		.field( "density", schema::anyNumber( "How dense its plumage is." ),
				[]( const auto& part ) { return rounded( part.instance.variant.density ); } )
		.field( "landings", whole( "Landings it has made." ),
				[]( const auto& part ) { return Json( part.instance.mutation.landings ); } )
		.field( "soil", fraction( "How soiled its feet are." ),
				[]( const auto& part ) { return rounded( part.instance.mutation.soil ); } );

	catalog.tag<::orra::doves::Instinct>(
		"doves::Instinct", "Decides when a dove feeds, steps aside or flies. It holds no data." );

	catalog
		.add<::orra::doves::Feathering>( "doves::Feathering", "Has a dove drawn with its articulated plumage." )
		.field( "extent",
				schema::anyNumber(
					"The plumage extent kept for the bird. Drawing checks only that the component is there." ),
				[]( const auto& part ) { return rounded( part.extent ); } );

	catalog
		.add<::orra::rats::Memory>(
			"rats::Memory",
			"The brown rat: where it is on its run between food and refuge, and what it is doing." )
		.resource( "Rodent", []( const auto& part ) { return part.animal.base; } )
		.field( "mode", oneOf( ratModes, "What it is doing." ),
				[]( const auto& part ) { return named( ratModes, size_t( part.animal.state.mode ) ); } )
		.field( "positionCm", schema::vector( 3, "Where the rat is, in world centimetres." ),
				[]( const auto& part ) {
					const auto& rat = part.animal.state;
					return centimetres( rat.track.food + rat.root().point );
				} )
		.field( "yawRad", schema::anyNumber( "The way it faces." ),
				[]( const auto& part ) { return rounded( part.animal.state.root().yaw ); } )
		.field( "foodCm", schema::vector( 3, "Its food, in world centimetres." ),
				[]( const auto& part ) { return centimetres( part.animal.state.track.food ); } )
		.field( "runCm", schema::anyNumber( "The length of the straight along the wall." ),
				[]( const auto& part ) { return rounded( part.animal.state.track.run, 100. ); } )
		.field( "stepPhase", schema::anyNumber( "Steps taken along the run under way." ),
				[]( const auto& part ) { return rounded( part.animal.state.phase ); } )
		.field( "quietTicks", whole( "Ticks it has been left undisturbed." ),
				[]( const auto& part ) { return Json( part.animal.state.quiet ); } )
		.field( "lowCm", schema::anyNumber( "How far it is crouched." ),
				[]( const auto& part ) { return rounded( part.animal.state.lowCm, 100. ); } )
		.field( "drive", fraction( "How hard it is moving." ),
				[]( const auto& part ) { return rounded( part.animal.state.drive ); } )
		.field( "size", schema::anyNumber( "This rat's size, as a multiple of the species." ),
				[]( const auto& part ) { return rounded( part.animal.variant.size ); } )
		.field( "umber", schema::anyNumber( "How brown its coat is." ),
				[]( const auto& part ) { return rounded( part.animal.variant.umber ); } )
		.field( "lead", schema::anyNumber( "How early it startles, as a multiple of the species." ),
				[]( const auto& part ) { return rounded( part.animal.variant.lead ); } )
		.field( "delay",
				schema::anyNumber( "How long it waits before coming back, as a multiple of the species." ),
				[]( const auto& part ) { return rounded( part.animal.variant.delay ); } )
		.field( "nosePhaseRad", schema::anyNumber( "Where in its cycle this rat's sniffing starts." ),
				[]( const auto& part ) { return rounded( part.animal.variant.nose ); } )
		.field( "damp", fraction( "How wet its coat is." ),
				[]( const auto& part ) { return rounded( part.animal.mutation.damp ); } )
		.field( "visits", whole( "Times it has come back to the food." ),
				[]( const auto& part ) { return Json( part.animal.mutation.visits ); } );

	catalog.tag<::orra::rats::Instinct>(
		"rats::Instinct", "Decides when the rat feeds, darts, watches or returns. It holds no data." );

	// A physics member: a piece of the street that can break away.

	catalog
		.add<::orra::physics::Mechanical>( "physics::Mechanical",
										   "What a physics member is made of and what shape it is. It stays "
										   "with the member whether it is fastened or free." )
		.resource( "Matter", []( const auto& part ) { return part.matter.base; } )
		.field( "id", schema::wide( "The member's identity in the physics world." ),
				[]( const auto& part ) { return wide( part.matter.state.id ); } )
		.field( "material", oneOf( materials, "What it is made of." ),
				[]( const auto& part ) { return named( materials, part.matter.base->data.materialSlot ); } )
		.field( "shape", oneOf( shapes, "Its collision shape." ),
				[]( const auto& part ) { return named( shapes, size_t( part.matter.state.shape.kind ) ); } )
		.field( "halfExtentCm",
				schema::vector( 3, "Half its size along each axis. A sphere's radius is the first." ),
				[]( const auto& part ) { return centimetres( part.matter.state.shape.halfCm ); } );

	catalog
		.add<::orra::physics::Fastening>( "physics::Fastening",
										  "Where a physics member sits while it is still part of the "
										  "structure. Rebuilt from the city as it streams." )
		.field( "worldCm", schema::vector( 3, "Its centre, in world centimetres." ),
				[]( const auto& part ) { return centimetres( part.worldCm ); } )
		.field( "orientation", schema::vector( 4, "Its rotation, as a unit quaternion x, y, z, w." ),
				[]( const auto& part ) { return vector( part.orientation ); } );

	catalog
		.add<::orra::physics::Motion>( "physics::Motion",
									   "A free physics member's body, copied from the rigid solver after each "
									   "step. The solver holds the original." )
		.field( "id", schema::wide( "The member's identity in the physics world." ),
				[]( const auto& part ) { return wide( part.state.id ); } )
		.field( "worldCm", schema::vector( 3, "Its centre, in world centimetres." ),
				[]( const auto& part ) { return worldCm( part.state.positionCm, part.originCm ); } )
		.field( "originCm", schema::vector( 3, "The simulation origin its centre is kept relative to." ),
				[]( const auto& part ) { return centimetres( part.originCm ); } )
		.field( "rotation", schema::vector( 4, "Its rotation, as a unit quaternion x, y, z, w." ),
				[]( const auto& part ) { return vector( part.state.rotation ); } )
		.field( "velocityMps", schema::vector( 3, "Its velocity." ),
				[]( const auto& part ) { return vector( part.state.velocityMps ); } )
		.field( "angularRadPerSecond", schema::vector( 3, "Its spin about each world axis." ),
				[]( const auto& part ) { return vector( part.state.angularRadS ); } )
		.field( "material", oneOf( materials, "What it is made of." ),
				[]( const auto& part ) { return named( materials, size_t( part.state.material ) ); } )
		.field( "shape", oneOf( shapes, "Its collision shape." ),
				[]( const auto& part ) { return named( shapes, size_t( part.state.shape.kind ) ); } )
		.field( "halfExtentCm",
				schema::vector( 3, "Half its size along each axis. A sphere's radius is the first." ),
				[]( const auto& part ) { return centimetres( part.state.shape.halfCm ); } )
		.field( "densityKgM3", schema::anyNumber( "Its density, in kilograms per cubic metre." ),
				[]( const auto& part ) { return rounded( part.state.densityKgM3, 100. ); } )
		.field( "friction", schema::anyNumber( "Its friction coefficient." ),
				[]( const auto& part ) { return rounded( part.state.friction ); } )
		.field( "restitution", fraction( "How much of an impact's speed it gives back." ),
				[]( const auto& part ) { return rounded( part.state.restitution ); } )
		.field( "group", whole( "The collision group it belongs to, as a bit mask." ),
				[]( const auto& part ) { return Json( part.state.group ); } )
		.field( "mask", whole( "The collision groups it meets, as a bit mask." ),
				[]( const auto& part ) { return Json( part.state.mask ); } )
		.field( "sleepTicks", whole( "Ticks it has been still." ),
				[]( const auto& part ) { return Json( part.state.sleepTicks ); } )
		.field( "asleep", schema::boolean( "True while the solver has put it to sleep." ),
				[]( const auto& part ) { return Json( part.state.asleep ); } )
		.field( "wetness", fraction( "How wet its surface is." ),
				[]( const auto& part ) { return rounded( part.state.wetness ); } )
		.field( "poreKg", schema::anyNumber( "Water held inside it, in kilograms." ),
				[]( const auto& part ) { return rounded( part.state.poreKg, 1.e6 ); } );

	catalog.tag<::orra::physics::surface::Layer>( "physics::surface::Layer",
												  "Lets a surface take wear and deposits. The physics world "
												  "keeps the record itself, so this holds no data." );

	catalog
		.add<::orra::physics::porous::Layer>( "physics::porous::Layer",
											  "Lets a member's material soak up and give back water." )
		.resource( "Porosity", []( const auto& part ) { return part.member.base; } )
		.field( "member", schema::wide( "The member it belongs to." ),
				[]( const auto& part ) { return wide( part.member.state ); } );

	catalog
		.add<::orra::physics::detached::Layer>(
			"physics::detached::Layer", "Ties a member that has broken away to the construction it came from." )
		.resource( "Breakable", []( const auto& part ) { return part.member.base; } )
		.field( "member", schema::wide( "The member it belongs to." ),
				[]( const auto& part ) { return wide( part.member.state ); } )
		.field( "structural",
				schema::boolean( "True while it is welded to other broken-off pieces and can break again." ),
				[]( const auto& part ) { return Json( part.structural ); } );

	// What gives off smoke, steam and water, and the weather.

	catalog
		.add<::orra::physics::field::Vent>(
			"physics::field::Vent",
			"A working chimney, boiler, drain or brazier mouth, and what it has given off." )
		.resource( "FieldOutlet", []( const auto& part ) { return part.outlet.base; } )
		.field( "id", whole( "The mouth's number in the city." ),
				[]( const auto& part ) { return Json( part.outlet.state.id ); } )
		.field( "source", oneOf( outletSources, "What sort of mouth it is." ),
				[]( const auto& part ) { return named( outletSources, size_t( part.outlet.state.type ) ); } )
		.field( "worldCm", schema::vector( 3, "The mouth, in world centimetres." ),
				[]( const auto& part ) { return centimetres( part.outlet.state.worldCm ); } )
		.field( "radiusCm", schema::anyNumber( "The radius of the mouth." ),
				[]( const auto& part ) { return rounded( part.outlet.state.radiusCm, 100. ); } )
		.field( "draw", schema::anyNumber( "How strongly this mouth draws, as a multiple of its kind." ),
				[]( const auto& part ) { return rounded( part.outlet.variant.draw ); } )
		.field( "spread", schema::anyNumber( "How widely its jet opens." ),
				[]( const auto& part ) { return rounded( part.outlet.variant.spread ); } )
		.field( "seed", whole( "The seed its plume varies by." ),
				[]( const auto& part ) { return Json( part.outlet.variant.seed ); } )
		.field( "lastSerial", schema::wide( "The serial of its last release." ),
				[]( const auto& part ) { return wide( part.outlet.mutation.last ); } )
		.field( "dischargedKg", schema::anyNumber( "Everything it has given off, in kilograms." ),
				[]( const auto& part ) { return rounded( part.outlet.mutation.dischargedKg, 1.e9 ); } );

	catalog
		.add<::orra::physics::roof::Drip>( "physics::roof::Drip",
										   "A roof and its lower edge: the water lying on the roof and "
										   "gathered at the lip, and when it next lets some go." )
		.resource( "RoofRunoff", []( const auto& part ) { return part.lip.base; } )
		.field( "id", whole( "The roof's number in the city." ),
				[]( const auto& part ) { return Json( part.lip.state.id ); } )
		.field( "lipStartCm", schema::vector( 3, "One end of the lip, in world centimetres." ),
				[]( const auto& part ) { return centimetres( part.lip.state.a ); } )
		.field( "lipEndCm", schema::vector( 3, "The other end of the lip, in world centimetres." ),
				[]( const auto& part ) { return centimetres( part.lip.state.b ); } )
		.field( "topCm",
				schema::vector( 3, "The lowest corner of the roof's upper skin, in world centimetres." ),
				[]( const auto& part ) { return centimetres( part.lip.state.top ); } )
		.field( "spanCm", schema::vector( 3, "From that corner along the eaves." ),
				[]( const auto& part ) { return centimetres( part.lip.state.span ); } )
		.field( "uphillCm", schema::vector( 3, "From that corner up to the ridge." ),
				[]( const auto& part ) { return centimetres( part.lip.state.uphill ); } )
		.field( "rainCm", schema::vector( 3, "Where its rain is read, in world centimetres." ),
				[]( const auto& part ) { return centimetres( part.lip.state.rainCm ); } )
		.field( "areaM2", schema::anyNumber( "The area open to the sky, in square metres." ),
				[]( const auto& part ) { return rounded( part.lip.state.areaM2 ); } )
		.field( "projectedReach",
				schema::wide( "The water its outlet is expected to fall into, zero for none." ),
				[]( const auto& part ) { return wide( part.lip.state.projectedReach ); } )
		.field( "outlet",
				schema::vector( 3, "The direction water leaves a channelled outlet, zero for an open lip." ),
				[]( const auto& part ) { return vector( part.lip.state.outlet ); } )
		.field( "retentionM3", schema::anyNumber( "Water this roof holds before any runs, in cubic metres." ),
				[]( const auto& part ) { return rounded( part.lip.variant.retentionM3, 1.e9 ); } )
		.field( "edgeM", schema::anyNumber( "The diameter of this roof's drip edge, in metres." ),
				[]( const auto& part ) { return rounded( part.lip.variant.edgeM, 1.e6 ); } )
		.field( "phaseSeconds",
				schema::anyNumber(
					"The offset of this roof's first turn, so that roofs do not all drip together." ),
				[]( const auto& part ) { return rounded( part.lip.variant.phaseS, 1.e6 ); } )
		.field( "anchor", fraction( "Where along the lip a runnel forms." ),
				[]( const auto& part ) { return rounded( part.lip.variant.anchor ); } )
		.field( "roofM3", schema::anyNumber( "Water lying on the roof, in cubic metres." ),
				[]( const auto& part ) { return rounded( part.lip.mutation.roofM3, 1.e9 ); } )
		.field( "lipM3", schema::anyNumber( "Water gathered at the lip, in cubic metres." ),
				[]( const auto& part ) { return rounded( part.lip.mutation.lipM3, 1.e9 ); } )
		.field( "delayedM3",
				schema::anyNumber(
					"Water that has left the lip and waits to be taken up as falling drops, in cubic metres." ),
				[]( const auto& part ) { return rounded( part.lip.mutation.delayed.volumeM3, 1.e9 ); } )
		.field( "totalM3", schema::anyNumber( "All of that water together, in cubic metres." ),
				[]( const auto& part ) { return rounded( part.lip.mutation.total(), 1.e9 ); } )
		.field( "iceKg", schema::anyNumber( "Ice on the roof and at the lip, in kilograms." ),
				[]( const auto& part ) { return rounded( part.lip.mutation.iceKg(), 1.e6 ); } )
		.field( "remainingSeconds", schema::anyNumber( "Time until this roof's next turn." ),
				[]( const auto& part ) { return rounded( part.lip.mutation.remainingS, 1.e6 ); } )
		.field( "elapsedSeconds", schema::anyNumber( "Time gathered since its last turn." ),
				[]( const auto& part ) { return rounded( part.lip.mutation.elapsedS, 1.e6 ); } )
		.field( "version", schema::wide( "How many times its store has changed." ),
				[]( const auto& part ) { return wide( part.lip.mutation.version ); } )
		.field( "issued", schema::wide( "The serial of the last release it issued." ),
				[]( const auto& part ) { return wide( part.lip.mutation.issued ); } )
		.field( "seeded", schema::boolean( "True once its first turn has been set." ),
				[]( const auto& part ) { return Json( part.lip.mutation.seeded ); } )
		.field( "running",
				schema::boolean( "True while water leaves the lip as a steady runnel and not as drops." ),
				[]( const auto& part ) { return Json( part.lip.mutation.running ); } );

	catalog
		.add<::orra::weather::Outflow>(
			"weather::Outflow",
			"A storm front crossing the city: where its track starts, which way it runs and when." )
		.resource( "Storm", []( const auto& part ) { return part.track.base; } )
		.field( "serial", whole( "The front's number in the day's weather." ),
				[]( const auto& part ) { return Json( part.track.state.serial ); } )
		.field( "anchorCm",
				schema::vector( 3, "Where the front is at its first strike, in world centimetres." ),
				[]( const auto& part ) { return centimetres( part.track.state.anchorCm ); } )
		.field( "axis", schema::vector( 2, "The unit direction it travels." ),
				[]( const auto& part ) { return vector( part.track.state.axis ); } )
		.field( "firstSeconds", schema::anyNumber( "When in the weather loop its first strike falls." ),
				[]( const auto& part ) { return rounded( part.track.state.firstSeconds, 100. ); } )
		.field( "openingSeconds", schema::anyNumber( "When in the weather loop it arrives." ),
				[]( const auto& part ) { return rounded( part.track.state.opening(), 100. ); } )
		.field( "closingSeconds", schema::anyNumber( "When in the weather loop it has passed." ),
				[]( const auto& part ) { return rounded( part.track.state.closing(), 100. ); } );
}

// --- What an entity is ------------------------------------------------------------------------------

// The registry gives an entity no name and no kind. The game knows both, in different places: it holds
// the player's and the camera's entities itself, a character is tied to the actor the cast or the
// apparitions publish by the instance number both carry, and everything else is known by the component
// only that kind of thing has.
enum class Kind : uint8_t {
	Player,
	Camera,
	Cast,
	Apparition,
	Lamp,
	Tree,
	Dove,
	Rat,
	Member,
	Vent,
	RoofLip,
	Storm,
	Other
};

inline constexpr auto kinds =
	std::to_array<std::string_view>( { "player", "camera", "cast", "apparition", "lamp", "tree", "dove", "rat",
									   "physics member", "vent", "roof lip", "storm", "other" } );
static_assert( kinds.size() == size_t( Kind::Other ) + 1 );

// What the game says an entity is. The position is null where the game has no place for it.
struct Subject {
	Kind kind = Kind::Other;
	std::string name;
	uint32_t instance = 0;
	Json position;
};

// The cast and the apparitions each publish the actors present this tick, and at most one more that is
// leaving and is still drawn. The pointer is into the game's own list and is good for this call only.
template <class Troupe> [[nodiscard]] const ::orra::Actor* actorIn( const Troupe& troupe, uint32_t instance ) {
	for ( const ::orra::Actor& actor : troupe.visible ) {
		if ( actor.instance == instance )
			return &actor;
	}
	const ::orra::Afterimage* leaving = troupe.afterimage();
	return leaving && leaving->actor.instance == instance ? &leaving->actor : nullptr;
}

// Cheap enough to ask of every entity when a list is filtered by kind: it builds no name and no position.
template <class Game> [[nodiscard]] Kind kindOf( const Game& g, ::orra::Entity e ) {
	const ::orra::Registry& world = g.entities;
	if ( e == g.playerEntity )
		return Kind::Player;
	if ( e == g.cameraEntity )
		return Kind::Camera;
	if ( const auto* body = world.get<::orra::impact::ContactBody>( e ) ) {
		if ( actorIn( g.cast, body->instance ) )
			return Kind::Cast;
		if ( actorIn( g.procession, body->instance ) )
			return Kind::Apparition;
		return Kind::Other;
	}
	if ( world.has<::orra::gas::Lantern>( e ) )
		return Kind::Lamp;
	if ( world.has<::orra::yew::Crown>( e ) )
		return Kind::Tree;
	if ( world.has<::orra::doves::Memory>( e ) )
		return Kind::Dove;
	if ( world.has<::orra::rats::Memory>( e ) )
		return Kind::Rat;
	if ( world.has<::orra::physics::Mechanical>( e ) )
		return Kind::Member;
	if ( world.has<::orra::physics::field::Vent>( e ) )
		return Kind::Vent;
	if ( world.has<::orra::physics::roof::Drip>( e ) )
		return Kind::RoofLip;
	if ( world.has<::orra::weather::Outflow>( e ) )
		return Kind::Storm;
	return Kind::Other;
}

// A character's name and place are its actor's. The instance number is reported only when the registry
// agrees that it names this entity.
template <class Troupe>
void resident( Subject& out, const ::orra::Registry& world, ::orra::Entity e, const Troupe& troupe ) {
	const auto* body = world.get<::orra::impact::ContactBody>( e );
	if ( !body )
		return;
	if ( world.resolve( body->instance ) == e )
		out.instance = body->instance;
	if ( const ::orra::Actor* actor = actorIn( troupe, body->instance ) ) {
		out.name.assign( actor->name );
		out.position = centimetres( actor->pos );
	}
}

template <class Game> [[nodiscard]] Subject subject( const Game& g, ::orra::Entity e ) {
	const ::orra::Registry& world = g.entities;
	Subject out;
	out.kind = kindOf( g, e );
	switch ( out.kind ) {
		case Kind::Player:
			out.name = "Nell";
			out.instance = ::orra::impact::nell;
			out.position = centimetres( g.rig.position );
			break;
		case Kind::Camera:
			out.name = "Camera";
			// No component says where the camera is. The eye of the last drawn frame is kept relative to
			// that frame's render origin, and until a frame has been drawn there is no eye to report.
			if ( g.view.now.eyes.w > 0.f )
				out.position = centimetres( g.view.now.eyes.xyz + g.renderedOrigin );
			break;
		case Kind::Cast:
			resident( out, world, e, g.cast );
			break;
		case Kind::Apparition:
			resident( out, world, e, g.procession );
			break;
		case Kind::Lamp:
			out.name = "Gas lamp";
			if ( const auto* lamp = world.get<::orra::gas::Lantern>( e ) )
				out.position = centimetres( lamp->mount.state );
			break;
		case Kind::Tree:
			if ( const auto* crown = world.get<::orra::yew::Crown>( e ) ) {
				out.name = crown->site.base == &::orra::resources::Yew::StreetPlane ? "Plane tree" : "Yew";
				out.position = centimetres( crown->site.state.world );
			}
			break;
		case Kind::Dove:
			if ( const auto* memory = world.get<::orra::doves::Memory>( e ) ) {
				out.name = "Rock dove " + std::to_string( memory->instance.state.id );
				out.position = centimetres( memory->instance.state.root() );
			}
			break;
		case Kind::Rat:
			out.name = "Brown rat";
			if ( const auto* memory = world.get<::orra::rats::Memory>( e ) ) {
				const auto& rat = memory->animal.state;
				out.position = centimetres( rat.track.food + rat.root().point );
			}
			break;
		case Kind::Member:
			if ( const auto* made = world.get<::orra::physics::Mechanical>( e ) ) {
				const size_t slot = made->matter.base->data.materialSlot;
				out.name = std::string( slot < materials.size() ? materials[slot] : "Unknown" ) + " member";
			}
			// A member is fastened or free, never both.
			if ( const auto* fixed = world.get<::orra::physics::Fastening>( e ) )
				out.position = centimetres( fixed->worldCm );
			else if ( const auto* loose = world.get<::orra::physics::Motion>( e ) )
				out.position = worldCm( loose->state.positionCm, loose->originCm );
			break;
		case Kind::Vent:
			if ( const auto* vent = world.get<::orra::physics::field::Vent>( e ) ) {
				const auto& mouth = vent->outlet.state;
				const size_t source = size_t( mouth.type );
				out.name = std::string( source < outletSources.size() ? outletSources[source] : "Unknown" ) +
						   " vent " + std::to_string( mouth.id );
				out.position = centimetres( mouth.worldCm );
			}
			break;
		case Kind::RoofLip:
			if ( const auto* roof = world.get<::orra::physics::roof::Drip>( e ) ) {
				const auto& lip = roof->lip.state;
				out.name = "Roof lip " + std::to_string( lip.id );
				out.position = centimetres( .5f * ( lip.a + lip.b ) );
			}
			break;
		case Kind::Storm:
			if ( const auto* front = world.get<::orra::weather::Outflow>( e ) ) {
				const auto& track = front->track.state;
				out.name = "Storm front " + std::to_string( track.serial );
				// The component holds the track. Where the front is on it follows from the weather clock,
				// read the way the weather itself reads it.
				out.position = centimetres( track.sample( g.city.sky.time, front->track.base->data ).centreCm );
			}
			break;
		case Kind::Other:
			if ( const auto* body = world.get<::orra::impact::ContactBody>( e ) ) {
				// A character neither list holds at this moment.
				out.name = "Resident " + std::to_string( body->instance );
				if ( world.resolve( body->instance ) == e )
					out.instance = body->instance;
			} else if ( world.has<::orra::physics::surface::Layer>( e ) ) {
				// The one entity that stands for every fixed street surface that takes deposits.
				out.name = "Street surface deposits";
			}
			break;
	}
	if ( out.name.empty() )
		out.name = "Entity";
	return out;
}

// One row of entity.list.
template <class Game>
[[nodiscard]] Json listed( const Game& g, const remote::ComponentCatalog& catalog, ::orra::Entity e ) {
	Subject what = subject( g, e );
	Json out = Json::object().set( "id", remote::entityId( e ) );
	if ( what.instance )
		out.set( "instance", what.instance );
	out.set( "kind", kinds[size_t( what.kind )] );
	out.set( "name", std::move( what.name ) );
	out.set( "components", catalog.names( g.entities, e ) );
	if ( !what.position.isNull() )
		out.set( "position", std::move( what.position ) );
	return out;
}

// A page is built on the game's main thread between two frames, so its size is bounded. The largest is
// what the Studio outliner asks for in one call.
inline constexpr int64_t defaultPage = 100, largestPage = 500;

} // namespace inspect

// Registers the read methods for entities and their components. g must outlive the method table, as it
// does for every other binding.
template <class Game> void bindEntities( remote::Registry& methods, Game* g ) {
	namespace schema = remote::schema;
	using remote::Access;
	using remote::Call;
	using remote::Method;

	// Handlers are copied into the method table, so they share one catalog.
	const auto made = std::make_shared<remote::ComponentCatalog>();
	inspect::describe( *made );
	const std::shared_ptr<const remote::ComponentCatalog> catalog = made;

	const auto entityIdText = []( std::string_view description ) {
		return schema::string( description ).set( "maxLength", 24 );
	};

	methods.add( Method{
		"component.types",
		"Lists the component types the game describes: each with a sentence saying what it is, how many "
		"entities carry it now, and its fields with their schemas. A type with no fields holds no data, and "
		"being attached is all it means.",
		Access::Read, schema::nothing(), schema::any( "types, each with name, summary, count and fields." ),
		[g, catalog]( const Json&, Call& ) { return remote::ok( catalog->describe( g->entities ) ); } } );

	methods.add( Method{
		"entity.list",
		"Lists live entities a page at a time, lowest index first: each with its id, what kind of thing it is, "
		"the game's name for it, the components it carries and where it is. Only an entity that carries at "
		"least one type from component.types appears, because the registry keeps no list of its entities.",
		Access::Read,
		schema::object(
			{ { "component",
				schema::string( "Only entities that carry this type. A name from component.types." ), false },
			  { "kind", inspect::oneOf( inspect::kinds, "Only entities of this kind." ), false },
			  { "limit",
				schema::integer( 1, inspect::largestPage, "How many entities to return. 100 when left out." ),
				false },
			  { "after",
				entityIdText( "The last id of the page before. This page starts at the next entity after it." ),
				false } } ),
		schema::any(
			"tick, total, and entities, each with id, instance, kind, name, components and position." ),
		[g, catalog]( const Json& params, Call& ) {
			const ::orra::Registry& world = g->entities;
			const remote::ComponentCatalog::Type* only = nullptr;
			if ( params.has( "component" ) ) {
				const std::string_view wanted = params.at( "component" ).string();
				only = catalog->find( wanted );
				if ( !only )
					return remote::fail( remote::code::invalidParams,
										 "No component type is named " + std::string( wanted ) +
											 ". Call component.types for the names." );
			}
			::orra::Entity after{};
			if ( params.has( "after" ) ) {
				after = remote::parseEntityId( params.at( "after" ).string() );
				if ( !after )
					return remote::fail( remote::code::invalidParams,
										 "after must be an id from the page before, such as 12:3." );
			}
			std::vector<::orra::Entity> found = catalog->entities( world, only );
			if ( params.has( "kind" ) ) {
				const std::string_view wanted = params.at( "kind" ).string();
				std::erase_if( found, [g, wanted]( ::orra::Entity e ) {
					return inspect::kinds[size_t( inspect::kindOf( *g, e ) )] != wanted;
				} );
			}
			// The entities are in index order, so the next page starts at the first index past the last
			// one sent, whether or not that entity is still alive.
			auto at = found.begin();
			if ( after )
				at = std::upper_bound( found.begin(), found.end(), after.index,
									   []( uint32_t index, ::orra::Entity e ) { return index < e.index; } );
			const size_t limit = size_t( params.at( "limit" ).integer( inspect::defaultPage ) );
			Json page = Json::array();
			for ( ; at != found.end() && page.size() < limit; ++at )
				page.push( inspect::listed( *g, *catalog, *at ) );
			return remote::ok( Json::object()
								   .set( "tick", g->ticks )
								   .set( "total", found.size() )
								   .set( "entities", std::move( page ) ) );
		} } );

	methods.add( Method{
		"entity.get",
		"Reads one entity by an id from entity.list: what it is, where it is, and every described component "
		"with its fields and the resource it was made from. Once the entity is gone it answers alive false, "
		"with an empty kind, name and component list.",
		Access::Read,
		schema::object( { { "id", entityIdText( "An id from entity.list, as index:generation." ) } } ),
		schema::any(
			"alive, kind, name, instance, position, and components, each with type, resource and fields." ),
		[g, catalog]( const Json& params, Call& ) {
			const ::orra::Registry& world = g->entities;
			const ::orra::Entity e = remote::parseEntityId( params.at( "id" ).string() );
			if ( !e )
				return remote::fail(
					remote::code::invalidParams,
					"id must be an index and a generation, such as 12:3. Call entity.list for the ids." );
			if ( !world.alive( e ) )
				return remote::ok( Json::object()
									   .set( "alive", false )
									   .set( "kind", "" )
									   .set( "name", "" )
									   .set( "components", Json::array() ) );
			inspect::Subject what = inspect::subject( *g, e );
			Json out = Json::object()
						   .set( "alive", true )
						   .set( "kind", inspect::kinds[size_t( what.kind )] )
						   .set( "name", std::move( what.name ) );
			if ( what.instance )
				out.set( "instance", what.instance );
			if ( !what.position.isNull() )
				out.set( "position", std::move( what.position ) );
			out.set( "components", catalog->components( world, e ) );
			return remote::ok( std::move( out ) );
		} } );
}

} // namespace game::orra::runtime
