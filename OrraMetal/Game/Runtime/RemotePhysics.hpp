#pragma once

// The physics world, the water in it and the sound of it, published beside the read-outs in RemoteViews.hpp.
//
// Colliders and water are read where the last tick left them. The physics world measures positions from an
// origin that follows the player. Everything here is sent in world centimetres.

#include "Engine/Physics/Collision/RigidGeometry.hpp"
#include "Engine/Physics/Rigid/Types.hpp"
#include "Engine/Remote/Inspect.hpp"
#include "Engine/Remote/Protocol.hpp"
#include "Engine/Remote/Values.hpp"
#include "Game/Audio/Sound.hpp"
#include "Game/City/City.hpp"
#include "Game/Combat/Damage.hpp"
#include "Game/Combat/ImpactAudio.hpp"
#include "Game/Physics/AirCargo.hpp"
#include "Game/Physics/RigidQuery.hpp"
#include "Game/Physics/RoofFlight.hpp"
#include "Game/Physics/RoofRelease.hpp"
#include "Game/Physics/StreetFilm.hpp"
#include "Game/Physics/World.hpp"
#include "Game/Runtime/Inspect.hpp"
#include "Game/Runtime/RemoteValues.hpp"
#include "Game/Runtime/RemoteViews.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace game::orra::runtime {

namespace detail::physical {

namespace collision = ::engine::physics::collision;
namespace solver = ::engine::physics::rigid;

// The four lists the physics world keeps its colliders in. physics.stats counts them as free, linked, driven
// and static.
enum class Solid : uint8_t { Body, Fixture, Driven, Static };
inline constexpr auto solidNames = std::to_array<std::string_view>( { "body", "fixture", "driven", "static" } );
static_assert( solidNames.size() == size_t( Solid::Static ) + 1 );

// What struck and what was struck, by the names of their records in the ImpactTone table.
inline constexpr auto mediumNames =
	std::to_array<std::string_view>( { "Skin", "Textile", "Hide", "Feather", "Wood", "Stone", "Porcelain",
									   "Iron", "Glass", "Cable", "Mist", "Brood", "Water", "Horn" } );
static_assert( mediumNames.size() == size_t( ::orra::impact::Medium::Count ) );

// A world point from three parameters, in the physics world's own coordinates. The origin comes off before the
// value is narrowed, because at the city's edge a float moves in steps of a sixteenth of a centimetre.
[[nodiscard]] inline simd_float3 localPoint( const Json& params, std::string_view x, std::string_view y,
											 std::string_view z, simd_float3 originCm ) {
	return simd_float3{ static_cast<float>( params.at( x ).number() - originCm.x ),
						static_cast<float>( params.at( y ).number() - originCm.y ),
						static_cast<float>( params.at( z ).number() - originCm.z ) };
}

// A character's contact site as the collider the solver meets: upright, and of no material.
[[nodiscard]] inline solver::Collider siteCollider( const ::orra::physics::Probe& site ) {
	solver::Collider out;
	out.id = site.id;
	out.shape = { solver::Geometry::Sphere, { site.radiusCm, site.radiusCm, site.radiusCm } };
	out.positionCm = site.localCm;
	out.material = solver::Material::None;
	out.group = solver::drivenGroup;
	out.halfSpineCm = site.halfSpineCm;
	return out;
}

// A prescribed sphere may be swept this far each way along its own z axis, which makes it a capsule.
template <class Shaped> [[nodiscard]] float spineCm( const Shaped& solid ) {
	if constexpr ( requires { solid.halfSpineCm; } )
		return solid.halfSpineCm;
	else
		return 0.f;
}

// How far a point is from the nearest part of a shape, zero inside it. Someone leaning on a long wall can be
// twenty metres from its centre.
template <class Shaped> [[nodiscard]] float clearanceCm( simd_float3 point, const Shaped& solid ) {
	const collision::Frame at =
		collision::frame( point, { solver::Geometry::Sphere, simd_float3{} }, solver::identity );
	const collision::Frame shape =
		collision::frame( solid.positionCm, solid.shape, solid.rotation, spineCm( solid ) );
	return std::max( 0.f, collision::ballGap( at, shape ).cm );
}

[[nodiscard]] inline Json entityOf( ::orra::Entity owner ) {
	return owner ? Json( remote::entityId( owner ) ) : Json();
}

// The material's record name in the Matter table.
[[nodiscard]] inline Json materialOf( solver::Material material ) {
	return material == solver::Material::None ? Json()
											  : inspect::named( inspect::materials, size_t( material ) );
}

// The entity a collider belongs to: the character for a contact site, the piece itself for a fixture or a loose
// body. The city's own surfaces belong to none.
template <class Game> [[nodiscard]] ::orra::Entity ownerOf( const Game* g, uint64_t id ) {
	if ( const ::orra::Entity piece = g->dynamics.member( id ) )
		return piece;
	for ( const ::orra::physics::Probe& site : g->dynamics.drivenSites() )
		if ( site.id == id )
			return g->entities.resolve( site.instance );
	return {};
}

// One collider as an editor draws it.
template <class Shaped>
[[nodiscard]] Json outline( Solid kind, const Shaped& solid, ::orra::Entity owner, float distanceCm,
							simd_float3 originCm ) {
	const float spine = spineCm( solid );
	Json asleep;
	if constexpr ( requires { solid.asleep; } )
		asleep = Json( solid.asleep );
	return Json::object()
		.set( "kind", solidNames[size_t( kind )] )
		.set( "id", std::to_string( solid.id ) )
		.set( "entity", entityOf( owner ) )
		.set( "shape", spine > 0.f ? "capsule" : shapeName( solid.shape.kind ) )
		.set( "positionCm", inspect::worldCm( solid.positionCm, originCm ) )
		.set( "halfCm", centimetres( solid.shape.halfCm + simd_float3{ 0.f, 0.f, spine } ) )
		.set( "rotation", remote::vector( solid.rotation ) )
		.set( "distanceCm", rounded( distanceCm, 1. ) )
		.set( "material", materialOf( solid.material ) )
		.set( "asleep", std::move( asleep ) );
}

template <class Game> void solidMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"physics.shapes",
		"Lists the collision shapes round the player, nearest first, for drawing over the picture: centre and "
		"half size in world centimetres, rotation (quaternion x, y, z, w), material and the entity each "
		"belongs to. A body is loose, a fixture is a piece still fastened to the street, a driven shape is a "
		"character's contact site and a static one is the city itself. A capsule lies along its own z axis. "
		"distanceCm is to the shape's nearest part.",
		Access::Read,
		schema::object(
			{ { "limit", limitOf( "shapes" ), false },
			  { "radiusCm",
				schema::number( 1., 10000.,
								"Only shapes with some part this close to the player. All that are loaded when "
								"left out." ),
				false },
			  { "kind",
				inspect::oneOf( solidNames,
								"Only shapes of this kind. Most driven ones are the player's own body." ),
				false } } ),
		schema::any(
			"total, omitted, and shapes, each with kind, id, entity, shape, positionCm, halfCm, rotation, "
			"distanceCm, material and asleep. Only a body can be asleep." ),
		[g]( const Json& params, Call& ) {
			const ::orra::physics::World& world = g->dynamics;
			const simd_float3 origin = world.originCm();
			const simd_float3 player = g->rig.position - origin;
			const auto bodies = world.bodies();
			const auto fixtures = world.fixtures();
			const auto driven = world.drivenSites();
			const auto surfaces = world.surfaces();
			const double reach = params.at( "radiusCm" ).number( std::numeric_limits<double>::infinity() );
			const std::string_view wanted = params.at( "kind" ).string();

			struct Near {
				float cm;
				Solid kind;
				uint32_t index;
			};
			std::vector<Near> found;
			found.reserve( bodies.size() + fixtures.size() + driven.size() + surfaces.size() );
			const auto gather = [&]( Solid kind, const auto& list, const auto& distance ) {
				if ( !wanted.empty() && wanted != solidNames[size_t( kind )] )
					return;
				for ( uint32_t i = 0; i < list.size(); ++i ) {
					const float cm = distance( list[i] );
					if ( cm <= reach )
						found.push_back( { cm, kind, i } );
				}
			};
			const auto toSolid = [player]( const auto& solid ) { return clearanceCm( player, solid ); };
			gather( Solid::Body, bodies, toSolid );
			gather( Solid::Fixture, fixtures, toSolid );
			gather( Solid::Driven, driven, [player]( const ::orra::physics::Probe& site ) {
				return clearanceCm( player, siteCollider( site ) );
			} );
			gather( Solid::Static, surfaces, toSolid );

			const size_t kept =
				std::min( found.size(), static_cast<size_t>( params.at( "limit" ).integer( usualListed ) ) );
			std::partial_sort( found.begin(), found.begin() + static_cast<std::ptrdiff_t>( kept ), found.end(),
							   []( const Near& a, const Near& b ) {
								   return std::tie( a.cm, a.kind, a.index ) < std::tie( b.cm, b.kind, b.index );
							   } );
			Json list = Json::array();
			for ( size_t i = 0; i < kept; ++i ) {
				const Near& near = found[i];
				switch ( near.kind ) {
					case Solid::Body: {
						const solver::Body& body = bodies[near.index];
						list.push( outline( near.kind, body, world.member( body.id ), near.cm, origin ) );
						break;
					}
					case Solid::Fixture: {
						const solver::Collider& piece = fixtures[near.index];
						list.push( outline( near.kind, piece, world.member( piece.id ), near.cm, origin ) );
						break;
					}
					case Solid::Driven: {
						const ::orra::physics::Probe& site = driven[near.index];
						list.push( outline( near.kind, siteCollider( site ),
											g->entities.resolve( site.instance ), near.cm, origin ) );
						break;
					}
					case Solid::Static:
						list.push( outline( near.kind, surfaces[near.index], {}, near.cm, origin ) );
						break;
				}
			}
			return remote::ok( Json::object()
								   .set( "total", found.size() )
								   .set( "omitted", found.size() - kept )
								   .set( "shapes", std::move( list ) ) );
		} } );

	// A ray may leave the city. Both ends stay well inside the hundred kilometres the solver accepts.
	const double edge = ::orra::City::width;
	methods.add( Method{
		"physics.pick",
		"Casts a ray between two points in world centimetres and reports the first collision shape it meets: "
		"where, the surface's outward normal, how far along, its kind as physics.shapes gives it, its material "
		"and the entity it belongs to. It meets the shapes the solver uses and not the visible mesh, and only "
		"those loaded round the player, about 40 metres out. A ray that starts inside a shape can meet it at "
		"distance 0.",
		Access::Read,
		schema::object(
			{ { "fromX", schema::number( -edge, edge, "Where the ray starts, along world X." ) },
			  { "fromY", schema::number( -edge, edge, "Where the ray starts, along world Y." ) },
			  { "fromZ", schema::number( -edge, edge, "The height it starts at. Street level is 0." ) },
			  { "toX", schema::number( -edge, edge, "Where the ray ends, along world X." ) },
			  { "toY", schema::number( -edge, edge, "Where the ray ends, along world Y." ) },
			  { "toZ", schema::number( -edge, edge, "The height it ends at." ) } } ),
		schema::any(
			"hit, and when it is true kind, id, entity, name, material, pointCm, normal and distanceCm." ),
		[g]( const Json& params, Call& ) {
			const ::orra::physics::World& world = g->dynamics;
			const simd_float3 origin = world.originCm();
			const simd_float3 from = localPoint( params, "fromX", "fromY", "fromZ", origin );
			const simd_float3 to = localPoint( params, "toX", "toY", "toZ", origin );
			if ( simd_all( from == to ) )
				return remote::fail( remote::code::invalidParams,
									 "The ray starts and ends at the same point. Move one of its ends." );
			::orra::physics::rigid::Cast ray( from, to, 0.f, ~0u, 0, 0.f, 1.f );
			Solid met = Solid::Static;
			const auto offer = [&ray, &met]( Solid kind, const auto& solid ) {
				ray.object( solid );
				if ( ray.hit.b == solid.id )
					met = kind;
			};
			for ( const solver::Collider& surface : world.surfaces() )
				offer( Solid::Static, surface );
			for ( const solver::Collider& piece : world.fixtures() )
				offer( Solid::Fixture, piece );
			// A cast carries its targets through one tick of motion. Held still, a falling body is met where it
			// is drawn.
			for ( solver::Body body : world.bodies() ) {
				body.velocityMps = {};
				body.angularRadS = {};
				offer( Solid::Body, body );
			}
			for ( const ::orra::physics::Probe& site : world.drivenSites() )
				offer( Solid::Driven, siteCollider( site ) );

			const solver::Collision& hit = ray.hit;
			if ( !hit.b )
				return remote::ok( Json::object().set( "hit", false ) );
			const ::orra::Entity owner = ownerOf( g, hit.b );
			return remote::ok(
				Json::object()
					.set( "hit", true )
					.set( "kind", solidNames[size_t( met )] )
					.set( "id", std::to_string( hit.b ) )
					.set( "entity", entityOf( owner ) )
					.set( "name", owner ? Json( inspect::subject( *g, owner ).name ) : Json() )
					.set( "material", materialOf( hit.materialB ) )
					.set( "pointCm", inspect::worldCm( hit.pointCm, origin ) )
					.set( "normal", xyz( hit.normal ) )
					.set( "distanceCm", rounded( hit.fraction * simd_distance( from, to ), 100. ) ) );
		} } );

	methods.add( Method{
		"physics.contacts",
		"Lists the contacts the rigid solver settled in the last tick, nearest the player first: the two "
		"colliders, where they met in world centimetres, the normal from b into a, the impulse on a in "
		"newton-seconds and the energy lost in joules. a is always a loose body and b whatever it touched. "
		"Nothing is listed while every body sleeps.",
		Access::Read, schema::object( { { "limit", limitOf( "contacts" ), false } } ),
		schema::any(
			"total, omitted, and contacts, each with a, aEntity, b, bEntity, material, pointCm, distanceCm, "
			"normal, impulseNewtonSeconds and lostJ. material is b's." ),
		[g]( const Json& params, Call& ) {
			const auto contacts = g->dynamics.contacts();
			const simd_float3 origin = g->dynamics.originCm();
			const auto order =
				nearest( contacts.size(), static_cast<size_t>( params.at( "limit" ).integer( usualListed ) ),
						 g->rig.position - origin,
						 [&contacts]( uint32_t i ) -> simd_float3 { return contacts[i].pointCm; } );
			Json list = Json::array();
			for ( const auto& [squared, index] : order ) {
				const solver::Collision& met = contacts[index];
				list.push( Json::object()
							   .set( "a", std::to_string( met.a ) )
							   .set( "aEntity", entityOf( ownerOf( g, met.a ) ) )
							   .set( "b", std::to_string( met.b ) )
							   .set( "bEntity", entityOf( ownerOf( g, met.b ) ) )
							   .set( "material", materialOf( met.materialB ) )
							   .set( "pointCm", inspect::worldCm( met.pointCm, origin ) )
							   .set( "distanceCm", rounded( std::sqrt( squared ), 1. ) )
							   .set( "normal", xyz( met.normal ) )
							   .set( "impulseNewtonSeconds", xyz( met.impulseNs, 1.e6 ) )
							   .set( "lostJ", rounded( met.dissipatedJ, 1.e6 ) ) );
			}
			return remote::ok( Json::object()
								   .set( "total", contacts.size() )
								   .set( "omitted", contacts.size() - order.size() )
								   .set( "contacts", std::move( list ) ) );
		} } );
}

template <class Game> void waterMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"fluid.balance",
		"Reads the ledgers that account for water and for what the air carries, counted since world.goto last "
		"reset the physics world: the film on the paving, water falling from the roofs, the roofs themselves, "
		"and the smoke, steam and grit in the air. Each gives what came in, what is stored, what left by each "
		"path and the error left over, which stays near zero while nothing is lost. M3 is cubic metres.",
		Access::Read, schema::nothing(),
		schema::any(
			"In each, error is what came in less what is stored and what left. paving: initial, rain, drip and "
			"change came in, change being volume gained or lost to heat and ice; mobile, pore and coat are the "
			"parts of stored. runoff: fromRoofs and fromPaving came in and airborne is stored. catchments: "
			"initial, rain, received and change came in. air: offered came in, airborne is stored, and retired "
			"has faded or left the area." ),
		[g]( const Json&, Call& ) {
			const ::orra::physics::World& world = g->dynamics;
			const ::orra::physics::street_film::Balance paving = world.filmBalance();
			const ::orra::physics::roof::Account& runoff = world.runoffAccount();
			const ::orra::physics::roof::Balance roofs = world.catchmentBalance();
			const ::orra::physics::field::Balance& air = world.airBalance();
			double airborneKg = 0.;
			for ( const ::orra::physics::field::Carrier& carrier : world.airborne() )
				airborneKg += carrier.kg;
			// A cubic millimetre of water and a microgram of soot. An error is far smaller than either.
			const auto amount = []( double value ) { return rounded( value, 1.e9 ); };
			const auto error = []( double value ) { return rounded( value, 1.e15 ); };
			return remote::ok( Json::object()
								   .set( "paving", Json::object()
													   .set( "exposedM2", rounded( paving.exposedM2, 100. ) )
													   .set( "initialM3", amount( paving.initialM3 ) )
													   .set( "rainM3", amount( paving.incidentM3 ) )
													   .set( "dripM3", amount( paving.dripM3 ) )
													   .set( "changeM3", amount( paving.changeM3 ) )
													   .set( "storedM3", amount( paving.storedM3 ) )
													   .set( "mobileM3", amount( paving.mobileM3 ) )
													   .set( "poreM3", amount( paving.poreM3 ) )
													   .set( "coatM3", amount( paving.surfaceCoatM3() ) )
													   .set( "evaporatedM3", amount( paving.evaporatedM3 ) )
													   .set( "percolatedM3", amount( paving.infiltratedM3 ) )
													   .set( "drainedM3", amount( paving.drainedM3 ) )
													   .set( "overflowM3", amount( paving.overflowM3 ) )
													   .set( "ejectedM3", amount( paving.ejectedM3 ) )
													   .set( "departedM3", amount( paving.departedM3 ) )
													   .set( "errorM3", error( paving.errorM3() ) ) )
								   .set( "runoff", Json::object()
													   .set( "fromRoofsM3", amount( runoff.admittedM3 ) )
													   .set( "fromPavingM3", amount( runoff.fromFilmM3 ) )
													   .set( "airborneM3", amount( runoff.transitM3 ) )
													   .set( "ontoPavingM3", amount( runoff.filmM3 ) )
													   .set( "intoWaterM3", amount( runoff.waterM3 ) )
													   .set( "ontoRoofsM3", amount( runoff.roofM3 ) )
													   .set( "ontoSolidsM3", amount( runoff.solidM3 ) )
													   .set( "departedM3", amount( runoff.departedM3 ) )
													   .set( "errorM3", error( runoff.errorM3() ) ) )
								   .set( "catchments", Json::object()
														   .set( "exposedM2", rounded( roofs.exposedM2, 100. ) )
														   .set( "initialM3", amount( roofs.initialM3 ) )
														   .set( "rainM3", amount( roofs.incidentM3 ) )
														   .set( "receivedM3", amount( roofs.receivedM3 ) )
														   .set( "changeM3", amount( roofs.changeM3 ) )
														   .set( "storedM3", amount( roofs.storedM3 ) )
														   .set( "evaporatedM3", amount( roofs.evaporatedM3 ) )
														   .set( "shedM3", amount( roofs.shedM3 ) )
														   .set( "departedM3", amount( roofs.departedM3 ) )
														   .set( "errorM3", error( roofs.errorM3() ) ) )
								   .set( "air", Json::object()
													.set( "carriers", world.airborne().size() )
													.set( "offeredKg", amount( air.offered.kg ) )
													.set( "airborneKg", amount( airborneKg ) )
													.set( "refusedKg", amount( air.refused.kg ) )
													.set( "settledKg", amount( air.settled.kg ) )
													.set( "retiredKg", amount( air.retired.kg ) )
													.set( "errorKg", error( air.offered.kg - air.refused.kg -
																			air.settled.kg - air.retired.kg -
																			airborneKg ) ) ) );
		} } );

	const double halfWidth = ::orra::City::width * .5, halfDepth = ::orra::City::depth * .5;
	methods.add( Method{
		"fluid.at",
		"Reads the water at one point in world centimetres: the height of its surface, how far the point is "
		"below that (negative above it), the depth of the water from surface to bed, its current, its "
		"temperature and salinity, the pressure at the point and the share of it that is ice. found is false "
		"where there is none, or none near enough to the player to be loaded. The thin film on the paving is "
		"streetWater in world.probe.",
		Access::Read,
		schema::object(
			{ { "x",
				schema::number( -halfWidth, halfWidth, "World X in centimetres from the city's centre." ) },
			  { "y",
				schema::number( -halfDepth, halfDepth, "World Y in centimetres from the city's centre." ) },
			  { "z", schema::number( -2000., 50000., "Height in centimetres. Street level is 0." ) } } ),
		schema::any(
			"found, and when it is true levelCm, depthCm, columnCm, currentMps, speedMps, temperatureC, "
			"salinityGkg in grams per kilogram, gaugePa, pressurePa, ice and liquid, the UUID of its "
			"LiquidMaterial record. ice is null where the game does not track it." ),
		[g]( const Json& params, Call& ) {
			const simd_float3 origin = g->dynamics.originCm();
			const solver::FluidSample water = g->dynamics.fluid( localPoint( params, "x", "y", "z", origin ) );
			if ( !water.valid )
				return remote::ok( Json::object().set( "found", false ) );
			return remote::ok(
				Json::object()
					.set( "found", true )
					.set( "levelCm", rounded( water.surfaceCm + origin.z, 100. ) )
					.set( "depthCm", rounded( water.depthCm, 100. ) )
					.set( "columnCm", rounded( water.mobileDepthM * 100., 100. ) )
					.set( "currentMps", xyz( water.currentMps, 1000. ) )
					.set( "speedMps", rounded( simd_length( water.currentMps ), 1000. ) )
					.set( "temperatureC",
						  water.temperatureK > 0. ? rounded( water.temperatureK - 273.15, 100. ) : Json() )
					.set( "salinityGkg", rounded( water.salinityGkg, 1000. ) )
					.set( "gaugePa", rounded( water.gaugePa, 10. ) )
					.set( "pressurePa", rounded( water.pressurePa, 10. ) )
					.set( "ice", water.hasTransport ? rounded( water.iceFraction ) : Json() )
					.set( "liquid", water.material ? Json( uuidText( water.material ) ) : Json() ) );
		} } );
}

// What the mixer is told each frame, worked out by a listener of its own. Asking works with no sound running,
// and takes nothing from the sound that is.
template <class Game>
[[nodiscard]] Json heard( const Game* g, const ::orra::Sound* sound, bool opening = false ) {
	::orra::SoundListener ear( g->chime, g->impacts, g->filterTrack, g->soundConfig );
	const ::orra::SoundMix mix =
		ear.Scene( g->city, g->rig.position, g->yaw, g->chime, g->impacts, g->filterTrack );
	const auto& acoustics = g->soundConfig.game.rooms[mix.room];
	const ::orra::ambience::RainCue& rain = mix.rain;
	const ::orra::ambience::ThunderCue& thunder = mix.thunder;
	constexpr double samplesPerSecond = ::orra::ambience::ThunderCue::sampleRate;
	// The mixer takes its levels as small whole numbers.
	const auto level = []( double code, double full ) { return rounded( code / full, 1000. ); };
	Json out =
		Json::object()
			.set( "district", ::orra::ambience::rooms[mix.room].name )
			.set( "sheltered", mix.sheltered != 0 )
			.set( "windMps", mix.windMps )
			.set( "room", Json::object()
							  .set( "wind", rounded( acoustics.wind ) )
							  .set( "resonanceHz", rounded( acoustics.resonanceHz, 10. ) )
							  .set( "reflection", rounded( acoustics.reflection ) ) )
			.set( "lamp", Json::object()
							  .set( "left", level( mix.lampLeft, 255. ) )
							  .set( "right", level( mix.lampRight, 255. ) ) )
			.set( "rain",
				  Json::object()
					  .set( "level", level( rain.level, 255. ) )
					  .set( "density", level( rain.rate, 255. ) )
					  .set( "onRoof", rain.roof != 0 )
					  .set( "waterLeft", level( rain.rightWetter ? rain.otherWater : rain.water, 255. ) )
					  .set( "waterRight", level( rain.rightWetter ? rain.water : rain.otherWater, 255. ) )
					  .set( "blockedLeft", level( rain.leftLoss, 127. ) )
					  .set( "blockedRight", level( rain.rightLoss, 127. ) ) )
			.set( "thunder", Json::object()
								 .set( "strike", thunder.id )
								 .set( "ageSeconds", rounded( thunder.sample / samplesPerSecond, 1000. ) )
								 .set( "lengthSeconds", rounded( thunder.length / samplesPerSecond, 1000. ) )
								 .set( "left", rounded( thunder.left ) )
								 .set( "right", rounded( thunder.right ) ) );
	const ::orra::SoundDSP::Output* made = sound ? sound->Totals() : nullptr;
	out.set( "on", made != nullptr );
	out.set( "opening", opening );
	out.set( "editable", adjustable( g ) );
	out.set( "output", made ? Json::object()
								  .set( "frames", made->frames.load() )
								  .set( "peak", rounded( made->peak.load(), 1.e6 ) )
								  .set( "failed", made->failed.load() )
							: Json() );
	return out;
}

// A sound output on its way. The device is opened by a thread of its own, since one that sleeps can keep it
// waiting for a minute and more, and the game goes on meanwhile.
struct SoundDoor {
	std::atomic<bool> answered{ false }; // Set by that thread, after output.
	::orra::Sound::Opened output;
	// The rest belongs to the main thread.
	bool opening = false, wanted = false, refused = false;
};

template <class Game, class Desk>
void soundMethods( remote::Registry& methods, Game* g, ::orra::Sound* sound, Desk* desk ) {
	const auto door = std::make_shared<SoundDoor>();
	methods.add( Method{
		"audio.get",
		"Reads what reaches the player's ears now: the district and its room, whether a roof is close "
		"overhead, the wind in whole metres per second (none under cover, 15 at most), the hiss of the loudest "
		"gas lamp, the rain and the thunder. Levels run from 0 to 1, and left and right are as the camera "
		"faces. It is worked out from the game, so it answers in a review session, which launches without "
		"sound until audio.set starts it.",
		Access::Read, schema::nothing(),
		schema::any(
			"on (whether the sound is playing), opening (whether its device is still being opened), editable, "
			"output (what it has played since it started, or null), "
			"district, sheltered, windMps, room (the district's authored acoustics), lamp, rain and thunder. "
			"In rain, water is how much of that side is open water and blocked how much of it a wall or roof "
			"hides. thunder.strike is 0 when none is rolling, and its left and right are mixer gains, which "
			"stay below .25." ),
		[g, sound, door]( const Json&, Call& ) {
			return remote::ok( heard( g, sound, door->opening ) );
		} } );

	methods.add( Method{
		"audio.set",
		"Starts or stops the sound of a review session, which launches silent, and answers as audio.get "
		"does: on says whether it is playing, and output what it has played since it started. A device that "
		"sleeps can take a minute to open. The game goes on meanwhile, and after five seconds the answer is "
		"given with opening true; audio.get says when it is on. Only a review session allows it, and not "
		"while a recording is running.",
		Access::Write,
		schema::object( { { "on", schema::boolean( "Whether the game should be heard." ), false } } ),
		schema::any(), [g, sound, door, desk]( const Json& params, [[maybe_unused]] Call& call ) -> Reply {
			if ( !params.has( "on" ) )
				return remote::ok( heard( g, sound, door->opening ) );
			if ( Reply gate = permitted( g, { "switch its sound", "switching the sound" } ); !gate )
				return gate;
			if ( !sound )
				return remote::fail( remote::code::unavailable, "This session has no sound to switch." );
			door->wanted = params.at( "on" ).boolean();
			if ( !door->wanted ) {
				(void)sound->Stop();
				return remote::ok( heard( g, sound ) );
			}
			if ( sound->Totals() )
				return remote::ok( heard( g, sound ) );
			// A listener made as it starts, as a recorded take's is, so that nothing already past is struck
			// again.
			const auto listen = [g] {
				return ::orra::SoundListener( g->chime, g->impacts, g->filterTrack, g->soundConfig );
			};
			const auto refusal = [] {
				return remote::fail( remote::code::unavailable,
									 "The sound did not start. Check that this Mac has a sound output chosen, "
									 "then call audio.set again. The game's log has the reason." );
			};
			if constexpr ( std::is_class_v<Desk> ) {
				using Clock = std::chrono::steady_clock;
				if ( desk && !door->opening ) {
					door->opening = true;
					door->refused = false;
					door->answered.store( false, std::memory_order_relaxed );
					const auto profile = g->soundConfig;
					dispatch_async( dispatch_get_global_queue( QOS_CLASS_USER_INITIATED, 0 ), ^{
					  door->output = ::orra::Sound::Open( profile );
					  door->answered.store( true, std::memory_order_release );
					} );
					// It is taken up whoever still waits for the answer, so this step has no caller.
					desk->wait( "audio.opening", 0, [g, sound, door, listen]( bool ) -> std::optional<Reply> {
						if ( !door->answered.load( std::memory_order_acquire ) )
							return std::nullopt;
						// A recording that began meanwhile keeps the sound it began with.
						if ( door->wanted && !permitted( g, { "switch its sound", "switching the sound" } ) )
							return std::nullopt;
						::orra::Sound::Opened output = std::exchange( door->output, {} );
						door->opening = false;
						if ( door->wanted )
							door->refused = !sound->Take( std::move( output ), listen() );
						else
							[output.engine stop];
						return remote::ok( Json() );
					} );
				}
				if ( desk ) {
					desk->wait( "audio.set", call.defer(),
								[g, sound, door, refusal, asked = Clock::now()]( bool ) -> std::optional<Reply> {
									if ( door->opening && Clock::now() - asked < std::chrono::seconds( 5 ) )
										return std::nullopt;
									if ( door->refused )
										return refusal();
									return remote::ok( heard( g, sound, door->opening ) );
								} );
					return remote::ok( Json() );
				}
			}
			if ( !sound->Start( g->soundConfig, listen() ) )
				return refusal();
			return remote::ok( heard( g, sound ) );
		} } );

	using Mix = ::orra::combat::ImpactMix;
	methods.add( Method{
		"audio.contacts",
		"Lists the latest impact sounds, newest first: what struck, the surface it struck, how loud it is at "
		"the player's head, which side it is heard on from -1 for left to 1 for right, how badly the struck "
		"part was strained, and its age in seconds of play. The game keeps only the last " +
			std::to_string( Mix::capacity ) + "; total counts every one since launch.",
		Access::Read,
		schema::object( { { "limit",
							schema::integer( 1, Mix::capacity,
											 "How many impacts to list. All that are kept when left out." ),
							false } } ),
		schema::any(
			"total, omitted, and contacts, each with striker, surface, strength, pan, stress and ageSeconds. "
			"strength and stress run from 0 to 1. ageSeconds is null once an impact is more than 1.36 seconds "
			"old, which is as far back as the game times them." ),
		[g]( const Json& params, Call& ) {
			// A reader that starts at the beginning is given every note still kept.
			::orra::combat::ImpactTrack::Reader start{};
			const Mix mix = g->impacts.snapshot( start );
			const uint64_t kept = std::min<uint64_t>( mix.end, Mix::capacity );
			const uint64_t listed =
				std::min( kept, static_cast<uint64_t>( params.at( "limit" ).integer( Mix::capacity ) ) );
			const uint64_t window = mix.through - mix.origin();
			Json list = Json::array();
			for ( uint64_t back = 1; back <= listed; ++back ) {
				const ::orra::combat::ImpactAccent& note = mix.notes[( mix.end - back ) % Mix::capacity];
				// The two sides are the gain times the roots of .5 - .45 pan and .5 + .45 pan, so their squares
				// give back both.
				const double left = note.left / 255., right = note.right / 255.;
				const double power = left * left + right * right;
				const double pan = power > 0. ? ( right * right - left * left ) / ( .9 * power ) : 0.;
				list.push( Json::object()
							   .set( "striker", inspect::named( mediumNames, size_t( note.source ) ) )
							   .set( "surface", inspect::named( mediumNames, size_t( note.target ) ) )
							   .set( "strength", rounded( std::sqrt( power ), 1000. ) )
							   .set( "pan", rounded( std::clamp( pan, -1., 1. ), 100. ) )
							   .set( "stress", rounded( note.stress / 255., 1000. ) )
							   .set( "ageSeconds",
									 note.offset ? rounded( double( window - note.offset ) / Mix::rate, 1000. )
												 : Json() ) );
			}
			return remote::ok( Json::object()
								   .set( "total", mix.end )
								   .set( "omitted", mix.end - listed )
								   .set( "contacts", std::move( list ) ) );
		} } );
}

} // namespace detail::physical

// Registers every method in this file. Called once, when the game first serves remote calls. The sound is the
// view's, and null when there is none to read or switch. Without a desk to finish calls later, opening the
// sound is waited for.
template <class Game, class Desk = int>
void bindPhysics( remote::Registry& methods, Game* g, ::orra::Sound* sound = nullptr, Desk* desk = nullptr ) {
	detail::physical::solidMethods( methods, g );
	detail::physical::waterMethods( methods, g );
	detail::physical::soundMethods( methods, g, sound, desk );
}

} // namespace game::orra::runtime
