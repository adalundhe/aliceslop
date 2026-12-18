#pragma once

// Live character, combat and wildlife data for the editor: the player's skeleton and where it is now, what each
// muscle has left, her moves, the fight under way, what she attends to, and why an animal acts.
//
// Every method only reads. The pose is the rig's, effort and capacity are the one exertion model's, wounds are
// the injury records' and a decision is worked out by the graph that takes it. Nothing is kept between calls.

#include "Engine/Core/SimulationTime.hpp"
#include "Engine/Remote/Inspect.hpp"
#include "Engine/Remote/Protocol.hpp"
#include "Game/Characters/Garments/Fingers.hpp"
#include "Game/Characters/Garments/Sole.hpp"
#include "Game/Characters/Locomotion/Perception.hpp"
#include "Game/Characters/Locomotion/Recovery.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Characters/Nell/SkeletonBind.hpp"
#include "Game/Characters/Nell/WearerSites.hpp"
#include "Game/Combat/Combat.hpp"
#include "Game/Combat/Injuries.hpp"
#include "Game/Combat/Receiver.hpp"
#include "Game/Combat/Vitality.hpp"
#include "Game/Enemies/ApplauseInjury.hpp"
#include "Game/Enemies/AshAnatomy.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/Enemies/CourtAnatomy.hpp"
#include "Game/Enemies/FerryCurrent.hpp"
#include "Game/Enemies/GalleryAnatomy.hpp"
#include "Game/Enemies/KilnContact.hpp"
#include "Game/Enemies/PillarDamage.hpp"
#include "Game/Enemies/Procession.hpp"
#include "Game/Enemies/RookAnatomy.hpp"
#include "Game/Enemies/VowAnatomy.hpp"
#include "Game/Graphs/Generated/Roost.hpp"
#include "Game/Physics/World.hpp"
#include "Game/Runtime/Inspect.hpp"
#include "Game/Runtime/Observe.hpp"
#include "Game/Runtime/RemoteValues.hpp"
#include "Game/Runtime/RemoteViews.hpp"
#include "Game/Wildlife/RockDoves.hpp"
#include "Resources/Generated/CombatAction.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( ORRA_INSPECT_PINS )
#include "CoreMinimal.h"
#include "OrraMuscleData.h"
#include "OrraTissueData.h"
#endif

namespace game::orra::runtime {

namespace detail::character {

using ::orra::anatomy::Site;

// The player's convention throughout: 0 is left and 1 is right.
inline constexpr std::array sideNames{ "left", "right", "centre" };
inline constexpr std::array suffixes{ "Left", "Right" };

// --- The skeleton ----------------------------------------------------------------------------------

// The landmarks worth drawing: seven up the middle of the body, then twelve a side.
enum Mark : uint8_t {
	hipCentre,
	waist,
	lumbar,
	ribs,
	neck,
	head,
	headTail,
	clavicle,
	shoulder,
	elbow,
	wrist,
	handTail,
	hip,
	knee,
	ankle,
	bootTail,
	heel,
	ball,
	toe,
	markCount
};

// The joint that carries a landmark, the landmark its line starts from, the joint that line belongs to, and the
// joint whose thickness it has. A row of the paired half names the left side's joints.
struct Landmark {
	const char* name;
	Site joint;
	Mark from;
	Site line, girth;
};
inline constexpr auto landmarks = std::to_array<Landmark>( {
	{ "hipCentre", Site::Pelvis, hipCentre, Site::Pelvis, Site::Pelvis },
	{ "waist", Site::Pelvis, hipCentre, Site::Pelvis, Site::Pelvis },
	{ "lumbar", Site::Lumbar, waist, Site::Lumbar, Site::Lumbar },
	{ "ribs", Site::Ribs, lumbar, Site::Ribs, Site::Ribs },
	{ "neck", Site::Neck, ribs, Site::Thorax, Site::Thorax },
	{ "head", Site::Head, neck, Site::Neck, Site::Neck },
	{ "headTail", Site::Head, head, Site::Head, Site::Head },
	{ "clavicle", Site::Thorax, neck, Site::Thorax, Site::ArmL },
	{ "shoulder", Site::ArmL, clavicle, Site::Thorax, Site::ArmL },
	{ "elbow", Site::ForearmL, shoulder, Site::ArmL, Site::ArmL },
	{ "wrist", Site::HandL, elbow, Site::ForearmL, Site::ForearmL },
	{ "handTail", Site::HandL, wrist, Site::HandL, Site::HandL },
	{ "hip", Site::ThighL, hipCentre, Site::Pelvis, Site::ThighL },
	{ "knee", Site::CalfL, hip, Site::ThighL, Site::ThighL },
	{ "ankle", Site::FootL, knee, Site::CalfL, Site::CalfL },
	{ "bootTail", Site::FootL, ankle, Site::FootL, Site::FootL },
	{ "heel", Site::FootL, ankle, Site::FootL, Site::FootL },
	{ "ball", Site::FootL, heel, Site::FootL, Site::FootL },
	{ "toe", Site::FootL, ball, Site::FootL, Site::FootL },
} );
static_assert( landmarks.size() == markCount );

inline constexpr size_t middle = clavicle, paired = markCount - clavicle, bodyPoints = middle + 2 * paired;

// Where a landmark falls in the list: the middle of the body, her left side, then her right.
[[nodiscard]] constexpr size_t slotOf( size_t mark, int side ) {
	return mark < middle ? mark : mark + paired * static_cast<size_t>( side );
}

[[nodiscard]] constexpr size_t jointOf( Site site, int side ) {
	return site >= Site::ArmL && site <= Site::FootR ? ::orra::anatomy::limb( site, side ) : site;
}

// The joint each one hangs from, in the rig's order. The pelvis hangs from nothing and names itself.
inline constexpr std::array<Site, ::orra::anatomy::joints> parents{
	Site::Pelvis, Site::Ribs,	Site::Neck,		Site::Thorax, Site::ArmL,	Site::ForearmL,
	Site::Thorax, Site::ArmR,	Site::ForearmR, Site::Pelvis, Site::ThighL, Site::CalfL,
	Site::Pelvis, Site::ThighR, Site::CalfR,	Site::Thorax, Site::Pelvis, Site::Lumbar };

// Each finger's joints run from the knuckle out to the tip, as Rig::digitCm counts them. A thumb has one fewer.
inline constexpr std::array fingers{ "thumb", "index", "middle", "ring", "little" };
inline constexpr int digits = static_cast<int>( fingers.size() );
[[nodiscard]] constexpr int knuckles( int digit ) {
	return digit ? 4 : 3;
}
inline constexpr size_t allPoints = bodyPoints + 2 * ( 4 * fingers.size() - 1 );

// The landmarks of one side in the bind pose, in the order of Mark. The pivots are the rig's own, and the sole
// is the profile of the fitted tread along the middle of the boot.
[[nodiscard]] inline std::array<simd_float3, markCount> bindPlaces( int side ) {
	const auto& rest = ::orra::skeleton::nell<>;
	const auto& c = rest.centre;
	const auto& s = rest.sides[side];
	const auto tread = [&s]( const ::orra::boot::Station& at ) {
		return simd_float3{ static_cast<float>( at.x ), s.ankle.y, static_cast<float>( at.z ) };
	};
	constexpr size_t tip = std::size( ::orra::boot::tread ) - 1;
	return { c.hipCentre,
			 c.waist,
			 c.lumbar,
			 c.ribs,
			 c.neck,
			 c.head,
			 c.headTail,
			 s.clavicle,
			 s.shoulder,
			 s.elbow,
			 s.wrist,
			 s.handTail,
			 s.hip,
			 s.knee,
			 s.ankle,
			 s.bootTail,
			 tread( ::orra::boot::tread[0] ),
			 tread( ::orra::boot::tread[2] ),
			 tread( ::orra::boot::tread[tip] ) };
}

// Every landmark as she stands now, from her root along the world's axes: the body's, then the finger joints.
[[nodiscard]] inline std::vector<simd_float3> placed( const ::orra::Rig& rig ) {
	std::vector<simd_float3> out;
	out.reserve( allPoints );
	for ( const int side : { 0, 1 } ) {
		const auto rest = bindPlaces( side );
		for ( size_t mark = side ? middle : 0; mark < markCount; ++mark ) {
			const simd_float4x4& frame = rig.bones[jointOf( landmarks[mark].joint, side )];
			const simd_float3 at = simd_mul( frame, simd_make_float4( rest[mark], 1.f ) ).xyz;
			out.push_back( at );
		}
	}
	for ( const int side : { 0, 1 } )
		for ( int digit = 0; digit < digits; ++digit )
			for ( int joint = 0; joint < knuckles( digit ); ++joint )
				out.push_back( rig.digitCm( side, digit, joint ) );
	for ( simd_float3& at : out )
		at = ::orra::applause::local( at, -rig.yaw );
	return out;
}

// --- The muscles -----------------------------------------------------------------------------------

// One muscle group: the first of its paths on each side, in the rig's order, and how many in a row are its own.
// The regions are the three the exertion model sums local fatigue over.
struct Muscle {
	const char* name;
	const char* region;
	uint8_t left, right, slips;
};

// The limb groups in the order of OrraMuscle::EGroup. Its last, scm, and the axial and wall paths after it in
// OrraTissueData.h make up the core.
inline constexpr std::array legGroups{
	"gluteMax", "gluteMed",	 "adductor", "iliopsoas", "vastus",	   "hamstring",	   "rectusFemoris", "gluteMin",
	"tfl",		"sartorius", "brevis",	 "gracilis",  "fibularis", "tibPosterior", "tibialis",		"calf" };
inline constexpr std::array armGroups{ "biceps",		"triceps",		 "deltoid",			 "latissimus",
									   "serratus",		"pectoral",		 "pecMinor",		 "rhomboid",
									   "subscapularis", "infraspinatus", "supraspinatus",	 "levator",
									   "trapezius",		"brachialis",	 "coracobrachialis", "forearm" };

inline constexpr auto muscles = [] {
	std::array<Muscle, legGroups.size() + armGroups.size() + 10> out{};
	size_t count = 0;
	unsigned path = 0;
	const auto add = [&]( const char* name, const char* region, unsigned slips ) {
		out[count++] = { name, region, static_cast<uint8_t>( path ), static_cast<uint8_t>( path + slips ),
						 static_cast<uint8_t>( slips ) };
		path += 2 * slips;
	};
	for ( const char* name : legGroups )
		add( name, "leg", 1 );
	for ( const char* name : armGroups )
		add( name, "arm", 1 );
	for ( const char* name : { "scm", "erector", "flank", "internalOblique", "externalOblique" } )
		add( name, "core", 1 );
	add( "multifidus", "core", 15 );
	for ( const char* name :
		  { "rectusAbdominis", "transversusInferior", "transversusMiddle", "transversusSuperior" } )
		add( name, "core", 1 );
	return out;
}();
static_assert( size_t( muscles.back().right ) + 1 == ::orra::Recovery::pathCount &&
				   sizeof( ::orra::Rig::muscles ) == ::orra::Recovery::pathCount * sizeof( float ),
			   "the groups must cover every muscle path once" );

#if defined( ORRA_INSPECT_PINS )
static_assert( legGroups.size() == OrraMuscle::Biceps &&
			   legGroups.size() + armGroups.size() == OrraMuscle::SCM &&
			   UE_ARRAY_COUNT( OrraTissue::Limb ) == OrraMuscle::SCM + 1 &&
			   UE_ARRAY_COUNT( OrraTissue::Axial ) == 40 && UE_ARRAY_COUNT( OrraTissue::Wall ) == 3 );
#endif

// Each path by name, in the order player.pose sends them. A slip of multifidus is numbered by its upper end.
[[nodiscard]] inline Json muscleNames() {
	std::array<std::string, ::orra::Recovery::pathCount> names;
	for ( const Muscle& group : muscles )
		for ( const int side : { 0, 1 } )
			for ( size_t slip = 0; slip < group.slips; ++slip )
				names[( side ? group.right : group.left ) + slip] =
					std::string( group.name ) + suffixes[side] +
					( group.slips > 1 ? std::to_string( slip + 3 ) : std::string() );
	Json out = Json::array();
	for ( std::string& name : names )
		out.push( std::move( name ) );
	return out;
}

// What player.skeleton answers. The body's thickness is read off the contact spheres the game seats on her,
// which belong to Observe.hpp: the first and the last along a joint give the radius at its two ends.
[[nodiscard]] inline Json skeleton( const ::orra::Rig& rig, bool hands ) {
	using ::orra::applause::Receipt;
	const ::orra::Receiver worn = ::orra::receiver( rig );
	const Receipt& body = worn.gloves.body;
	const unsigned spheres = body.start[Receipt::Count];
	std::array<simd_float2, ::orra::anatomy::joints> girth{};
	for ( unsigned i = 0; i < spheres; ++i ) {
		const size_t part = body.parts[i];
		if ( part >= girth.size() )
			continue;
		const float radius = body.sites[i].w;
		if ( girth[part].x == 0.f )
			girth[part].x = radius;
		girth[part].y = radius;
	}

	std::array<Json, ::orra::anatomy::joints> carried;
	carried.fill( Json::array() );
	Json points = Json::array(), lines = Json::array();
	const auto point = [&]( std::string name, size_t joint, simd_float3 bindCm ) {
		carried[joint].push( points.size() );
		points.push( Json::object()
						 .set( "name", std::move( name ) )
						 .set( "joint", siteNames[joint] )
						 .set( "bindCm", xyz( bindCm ) ) );
	};
	const auto line = [&]( size_t from, size_t to, size_t joint, int side, float start, float end ) {
		lines.push(
			Json::object()
				.set( "from", from )
				.set( "to", to )
				.set( "joint", siteNames[joint] )
				.set( "side", sideNames[side] )
				.set( "radiusCm", Json::array().push( rounded( start, 100. ) ).push( rounded( end, 100. ) ) ) );
	};

	for ( const int side : { 0, 1 } ) {
		const auto rest = bindPlaces( side );
		for ( size_t mark = side ? middle : 0; mark < markCount; ++mark ) {
			const Landmark& here = landmarks[mark];
			const bool sided = mark >= middle;
			point( std::string( here.name ) + ( sided ? suffixes[side] : "" ), jointOf( here.joint, side ),
				   rest[mark] );
			const size_t from = here.from;
			if ( from == mark )
				continue;
			// No sphere is seated beyond the ankle, so the boot's lines taper to nothing there.
			const simd_float2 thick = girth[jointOf( here.girth, side )];
			const float start = from > ankle ? 0.f : thick.x;
			const float end = mark > ankle ? 0.f : here.girth == here.line ? thick.y : thick.x;
			line( slotOf( from, side ), slotOf( mark, side ), jointOf( here.line, side ), sided ? side : 2,
				  start, end );
		}
	}

	if ( hands ) {
		const std::vector<simd_float3> now = placed( rig );
		// A finger joint has a sphere of its own, so the nearest one is the one seated on it.
		const auto seated = [&]( simd_float3 at, size_t part ) {
			float nearest = std::numeric_limits<float>::max(), radius = 0.f;
			for ( unsigned i = 0; i < spheres; ++i ) {
				const size_t seat = body.parts[i];
				const float apart = simd_distance( body.sites[i].xyz, at );
				if ( seat != part || apart >= nearest )
					continue;
				nearest = apart;
				radius = body.sites[i].w;
			}
			return radius;
		};
		for ( const int side : { 0, 1 } ) {
			const size_t hand = jointOf( Site::HandL, side );
			const ::orra::HandBasis open =
				::orra::poseDigits( side, {}, matrix_identity_float4x4, matrix_identity_float4x4 );
			for ( int digit = 0; digit < digits; ++digit ) {
				size_t from = slotOf( wrist, side );
				float start = girth[hand].x;
				for ( int joint = 0; joint < knuckles( digit ); ++joint ) {
					const size_t to = points.size();
					point( std::string( fingers[digit] ) + suffixes[side] + std::to_string( joint + 1 ), hand,
						   ::orra::digitPoint( open, side, digit, joint ) );
					const float end = seated( now[to], hand );
					line( from, to, hand, side, start, end );
					from = to;
					start = end;
				}
			}
		}
	}

	Json joints = Json::array(), soles = Json::array();
	for ( size_t i = 0; i < parents.size(); ++i ) {
		const unsigned site = static_cast<unsigned>( i );
		const int side = std::max( ::orra::anatomy::armSide( site ), ::orra::anatomy::legSide( site ) );
		const size_t parent = parents[i];
		joints.push( Json::object()
						 .set( "name", siteNames[i] )
						 .set( "parent", parent == i ? Json() : Json( siteNames[parent] ) )
						 .set( "side", sideNames[side < 0 ? 2 : side] )
						 .set( "points", std::move( carried[i] ) ) );
	}
	for ( const int side : { 0, 1 } )
		soles.push( Json::array()
						.push( slotOf( heel, side ) )
						.push( slotOf( ball, side ) )
						.push( slotOf( toe, side ) ) );
	return Json::object()
		.set( "detail", hands ? "hands" : "body" )
		.set( "axes", Json::object().set( "x", "forward" ).set( "y", "right" ).set( "z", "up" ) )
		.set(
			"placing",
			"bodyCm = rotation * bindCm + offsetCm, with the rotation and offset player.pose gives the "
			"point's joint. worldCm = positionCm + bodyCm turned by yawRad about z, from x toward y. This "
			"holds for the first bodyPoints points. The rest are finger joints, which bend on their own: take "
			"those from player.points." )
		.set( "bodyPoints", bodyPoints )
		.set( "joints", std::move( joints ) )
		.set( "points", std::move( points ) )
		.set( "segments", std::move( lines ) )
		.set( "soles", std::move( soles ) )
		.set( "muscles", muscleNames() );
}

template <class Game> void poseMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"player.skeleton",
		"Lists what player.pose and player.points refer to, none of which changes while the game runs: the "
		"joints and their parents, the landmarks each joint carries in the bind pose, the lines to draw "
		"between landmarks with the body's radius at each end, and the muscles in the order player.pose sends "
		"them.",
		Access::Read,
		schema::object(
			{ { "detail", schema::choice( { "body", "hands" },
										  "body for the whole figure, or hands for the same list with the "
										  "finger joints after it." ) } } ),
		schema::any(
			"detail, axes, placing, bodyPoints, joints (name, parent, side, points), points (name, joint, "
			"bindCm), segments (from, to, joint, side, radiusCm), soles and muscles. Where several segments "
			"leave one point, the first carries on the limb." ),
		[g]( const Json& params, Call& ) {
			return remote::ok( skeleton( g->rig, params.at( "detail" ).string() == "hands" ) );
		} } );

	methods.add( Method{
		"player.points",
		"Reads where the character is now in world centimetres, ready to draw: every landmark in the order "
		"player.skeleton lists them with its hands, her soles from left to right and whether each is planted, "
		"her pelvis, the point between her eyes, and unit directions for where her head faces and where her "
		"eyes look.",
		Access::Read, schema::nothing(),
		schema::any( "tick, positionCm, yawRad, pointsCm, soles (planted, gapCm, lowestCm), pelvisCm and "
					 "focus (eyeCm, facing, gaze). A sole is null until the first tick after world.goto." ),
		[g]( const Json&, Call& ) {
			const ::orra::Rig& rig = g->rig;
			const std::vector<simd_float3> places = placed( rig );
			Json points = Json::array();
			for ( const simd_float3 place : places )
				points.push( xyz( rig.position + place, 10. ) );
			const ::orra::physics::Report& scene = g->dynamics.report();
			Json soles = Json::array();
			for ( const ::orra::physics::Support& sole : scene.feet )
				soles.push( scene.step ? Json::object()
											 .set( "planted", sole.onGround )
											 .set( "gapCm", rounded( sole.gapCm, 100. ) )
											 .set( "lowestCm", xyz( sole.pointCm, 10. ) )
									   : Json() );
			const auto eye = g->eyeFrame();
			// Each pupil has a direction of its own in the head's bind, and the two meet on what she looks at.
			const simd_float3 pupils = rig.eyes.axis[0].xyz + rig.eyes.axis[1].xyz;
			const simd_float3 gaze = ::orra::applause::local(
				simd_mul( rig.bones[Site::Head], simd_make_float4( pupils, 0.f ) ).xyz, -rig.yaw );
			return remote::ok( Json::object()
								   .set( "tick", g->ticks )
								   .set( "positionCm", xyz( rig.position, 10. ) )
								   .set( "yawRad", rounded( rig.yaw ) )
								   .set( "pointsCm", std::move( points ) )
								   .set( "soles", std::move( soles ) )
								   .set( "pelvisCm", xyz( rig.position + places[hipCentre], 10. ) )
								   .set( "focus", Json::object()
													  .set( "eyeCm", xyz( eye.position, 10. ) )
													  .set( "facing", xyz( eye.direction, 1000. ) )
													  .set( "gaze", simd_length_squared( gaze ) > 0.f
																		? xyz( simd_normalize( gaze ), 1000. )
																		: Json() ) ) );
		} } );

	methods.add( Method{
		"player.muscles",
		"Reads how hard each muscle group works and what it has left. Every pair is left then right, from 0 "
		"to 1: activation, the fast and the slow fibres already spent, the strength lost to loaded "
		"lengthening, and the capacity left. A group of several slips gives the most worked of them.",
		Access::Read, schema::nothing(),
		schema::any(
			"tick, and groups, each with name, region (leg, arm or core), slips, activation, fatigueFast, "
			"fatigueSlow, strengthLost and capacity." ),
		[g]( const Json&, Call& ) {
			const ::orra::Rig& rig = g->rig;
			const ::orra::Recovery effort = rig.recovery();
			const auto both = []( const auto& values ) {
				return Json::array().push( rounded( values[0], 1000. ) ).push( rounded( values[1], 1000. ) );
			};
			Json groups = Json::array();
			for ( const Muscle& group : muscles ) {
				std::array<double, 2> activation{}, fast{}, slow{}, lost{}, capacity{ 1., 1. };
				for ( const int side : { 0, 1 } ) {
					const size_t first = side ? group.right : group.left;
					for ( size_t path = first; path < first + group.slips; ++path ) {
						const ::orra::Recovery::Path& held = effort.paths[path];
						const double drive = rig.muscles[path / 4][path % 4];
						const double left = rig.pathCapacity( static_cast<int>( path ) );
						activation[side] = std::max( activation[side], drive );
						fast[side] = std::max( fast[side], held.rapidFatigued );
						slow[side] = std::max( slow[side], held.enduringFatigued );
						lost[side] = std::max( lost[side], held.loss );
						capacity[side] = std::min( capacity[side], left );
					}
				}
				groups.push( Json::object()
								 .set( "name", group.name )
								 .set( "region", group.region )
								 .set( "slips", group.slips )
								 .set( "activation", both( activation ) )
								 .set( "fatigueFast", both( fast ) )
								 .set( "fatigueSlow", both( slow ) )
								 .set( "strengthLost", both( lost ) )
								 .set( "capacity", both( capacity ) ) );
			}
			return remote::ok( Json::object().set( "tick", g->ticks ).set( "groups", std::move( groups ) ) );
		} } );
}

// --- The fight -------------------------------------------------------------------------------------

using ::orra::combat::Command;

// The player's moves, with the action input.press takes for each and the record that tunes it.
struct Move {
	Command command;
	const char* name;
	const char* input;
	const ::orra::Resource<::orra::resources::CombatAction::Data>* record;
};
inline constexpr auto moves = std::to_array<Move>( {
	{ Command::Cut, "cut", "cut", &::orra::resources::CombatAction::Cut },
	{ Command::BackCut, "backCut", "backCut", &::orra::resources::CombatAction::BackCut },
	{ Command::Sweep, "sweep", "sweep", &::orra::resources::CombatAction::Sweep },
	{ Command::Lunge, "lunge", "lunge", &::orra::resources::CombatAction::Lunge },
	{ Command::Point, "point", "point", &::orra::resources::CombatAction::Point },
	{ Command::Return, "return", "parry", &::orra::resources::CombatAction::Return },
	{ Command::HighReturn, "highReturn", "guardLeft", &::orra::resources::CombatAction::HighReturn },
	{ Command::SideReturn, "sideReturn", "guardRight", &::orra::resources::CombatAction::SideReturn },
} );
static_assert( moves.size() == size_t( Command::SideReturn ) );

[[nodiscard]] constexpr const char* moveName( Command command ) {
	for ( const Move& move : moves )
		if ( move.command == command )
			return move.name;
	return "none";
}

// The parts each apparition can be struck on, in the order of its own anatomy. Left is at its left hand.
inline constexpr std::array pillarParts{
	"belt", "rib",	"flank",		"helm",		   "collar",	  "cup",		 "counterCup",	"arm",
	"cuff", "hand", "grip",			"counterArm",  "counterCuff", "counterHand", "counterGrip", "thigh",
	"shin", "boot", "counterThigh", "counterShin", "counterBoot", "arch",		 "web",			"thread" };
inline constexpr std::array vowParts{
	"seat",		"rib",	  "helm",		"openArm",	 "openElbow", "openHand",  "leadArm",  "leadElbow",
	"leadHand", "needle", "thighRight", "calfRight", "footRight", "thighLeft", "calfLeft", "footLeft",
	"rose",		"thorn",  "stalk",		"crest",	 "pendant",	  "heart",	   "mantle" };
inline constexpr std::array ashParts{
	"lowerCoreThorax",	   "lowerCoreFace",		   "lowerCoreWingLeft",	   "lowerCoreWingRight",
	"lowerCoreAbdomen",	   "upperCoreThorax",	   "upperCoreFace",		   "upperCoreWingLeft",
	"upperCoreWingRight",  "upperCoreAbdomen",	   "lowerFringeThorax",	   "lowerFringeFace",
	"lowerFringeWingLeft", "lowerFringeWingRight", "lowerFringeAbdomen",   "upperFringeThorax",
	"upperFringeFace",	   "upperFringeWingLeft",  "upperFringeWingRight", "upperFringeAbdomen" };
inline constexpr std::array kilnParts{ "upperTooth1", "upperTooth2", "upperTooth3", "upperTooth4",
									   "upperTooth5", "upperTooth6", "upperTooth7", "lowerTooth1",
									   "lowerTooth2", "lowerTooth3", "lowerTooth4", "lowerTooth5",
									   "brow",		  "mandible",	 "foreLeft",	"foreRight" };
inline constexpr std::array applauseParts{
	"palmLeft",	  "indexLeft",	 "middleLeft", "ringLeft",	  "littleLeft", "thumbLeft",
	"carpusLeft", "palmRight",	 "indexRight", "middleRight", "ringRight",	"littleRight",
	"thumbRight", "carpusRight", "skull",	   "eye",		  "vault" };
inline constexpr std::array courtParts{
	"mask",	  "temple",	 "runner", "eyeLeft", "eyeRight", "orbit",	  "throat",		"chest",
	"spring", "plunger", "catch",  "key",	  "hemLeft",  "hemRight", "sleeveLeft", "sleeveRight",
	"coat",	  "leather", "knee",   "axle",	  "roller",	  "ramLeft",  "ramRight" };
inline constexpr std::array galleryParts{
	"little",  "ring",	"middle", "index",	 "thumb",  "palm",		 "wrist",		"bracelet",
	"forearm", "upper", "glove",  "support", "boot",   "sole",		 "shin",		"bodice",
	"train",   "face",	"hair",	  "chest",	 "pearls", "sleeveLeft", "sleeveRight", "stocking" };
inline constexpr std::array ferryParts{ "current1", "current2", "current3", "current4",
										"current5", "current6", "current7" };
inline constexpr std::array rookParts{
	"breast",		"neck",			 "skull",		"bill",		  "jaw",		 "tail",
	"shoulderLeft", "shoulderRight", "wristLeft",	"wristRight", "primaryLeft", "primaryRight",
	"legLeft",		"legRight",		 "padLeft",		"padRight",	  "secondLeft",	 "thirdLeft",
	"fourthLeft",	"halluxLeft",	 "secondRight", "thirdRight", "fourthRight", "halluxRight" };
static_assert( pillarParts.size() == ::orra::PillarCount && vowParts.size() == ::orra::vow::partCount &&
			   ashParts.size() == 4 * ::orra::AshRegions && kilnParts.size() == ::orra::kiln::ForeR + 1 &&
			   applauseParts.size() == 17 && courtParts.size() == ::orra::CourtCount &&
			   galleryParts.size() == ::orra::GalleryCount && ferryParts.size() == ::orra::quay::channels &&
			   rookParts.size() == ::orra::rook::Count );

// By the apparition's type. The types left out are never wounded and have no parts.
[[nodiscard]] inline std::span<const char* const> partsOf( int type ) {
	switch ( type ) {
		case 2:
			return pillarParts;
		case 3:
			return vowParts;
		case 4:
			return ashParts;
		case 12:
			return kilnParts;
		case 21:
			return applauseParts;
		case 22:
			return courtParts;
		case 23:
			return galleryParts;
		case 30:
			return ferryParts;
		case 31:
			return rookParts;
	}
	return {};
}

// What both sides of a fight have in common.
[[nodiscard]] inline Json fighter( std::string_view name, const ::orra::impact::Injuries& wounds,
								   std::span<const char* const> partNames ) {
	const ::orra::combat::Vitality vitals = wounds.vitals();
	Json afflictions = Json::array();
	for ( unsigned i = 1; i < unsigned( ::orra::combat::Effect::Count ); ++i )
		if ( vitals.affected( ::orra::combat::Effect( i ) ) )
			afflictions.push( afflictionName( ::orra::combat::Effect( i ) ) );
	Json parts = Json::array();
	for ( unsigned i = 0; i < partNames.size(); ++i ) {
		const ::orra::impact::Condition& part = wounds.part( i );
		const bool whole = part == ::orra::impact::Condition{};
		parts.push( Json::object()
						.set( "name", partNames[i] )
						.set( "state", part.detached   ? "detached"
									   : part.disabled ? "disabled"
									   : whole		   ? "whole"
													   : "hurt" )
						.set( "function", rounded( part.function(), 1000. ) )
						.set( "integrity", rounded( 1.f - part.integrityLoss, 1000. ) )
						.set( "shock", rounded( part.shock, 1000. ) ) );
	}
	return Json::object()
		.set( "name", name )
		.set( "life", vitals.life )
		.set( "lifeFull", ::orra::combat::Vitality::full )
		.set( "recoverable", vitals.usableCredit() )
		.set( "afflictions", std::move( afflictions ) )
		.set( "parts", std::move( parts ) );
}

template <class Game> void combatMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"combat.moves",
		"Lists the player's sword moves and parries for a timeline, in ticks at 120 a second: the phases of "
		"each with the first and last tick both included, its cost to the exertion model, the capacity from 0 "
		"to 1 her weakest arm and leg must exceed to start it, and the moves that may follow a miss or a hit.",
		Access::Read, schema::object( { { "limit", limitOf( "moves" ), false } } ),
		schema::any(
			"ticksPerSecond, total, and moves, each with name, kind (strike or parry), input (the action "
			"input.press takes), ticks, seconds, prepareTick, activeTicks, releaseTick, cost, armsAbove, "
			"legsAbove (null for a parry, which asks nothing of the legs), afterMiss, afterHit, phases (name, "
			"fromTick, toTick) and resource (the record that holds cost and limits)." ),
		[]( const Json& params, Call& ) {
			const size_t kept =
				std::min( moves.size(), static_cast<size_t>( params.at( "limit" ).integer( usualListed ) ) );
			Json list = Json::array();
			for ( size_t i = 0; i < kept; ++i ) {
				const Move& move = moves[i];
				const ::orra::combat::Plan span = ::orra::combat::plan( move.command );
				const ::orra::combat::ActionDemand need = ::orra::combat::actionDemand( move.command );
				const bool strike = ::orra::combat::directed( move.command );
				Json phases = Json::array();
				int from = 0;
				const auto phase = [&]( const char* name, int to ) {
					phases.push(
						Json::object().set( "name", name ).set( "fromTick", from ).set( "toTick", to ) );
					from = to + 1;
				};
				phase( "windup", span.open - 1 );
				phase( "active", span.close );
				phase( "followThrough", span.release );
				phase( "recovery", span.end );
				const auto followers = [&move]( ::orra::combat::LinkResult result ) {
					Json out = Json::array();
					for ( const Move& next : moves )
						if ( ::orra::combat::canLink( move.command, next.command, result ) )
							out.push( next.name );
					return out;
				};
				list.push(
					Json::object()
						.set( "name", move.name )
						.set( "kind", strike ? "strike" : "parry" )
						.set( "input", move.input )
						.set( "ticks", span.end )
						.set( "seconds", rounded( double( span.end ) / ::engine::core::SimulationHz, 1000. ) )
						.set( "prepareTick", span.prepare )
						.set( "activeTicks", Json::array().push( span.open ).push( span.close ) )
						.set( "releaseTick", span.release )
						.set( "cost", rounded( need.cost ) )
						.set( "armsAbove", rounded( need.arms ) )
						.set( "legsAbove", strike ? rounded( need.legs ) : Json() )
						.set( "afterMiss", followers( ::orra::combat::LinkResult::Miss ) )
						.set( "afterHit", followers( ::orra::combat::LinkResult::Hit ) )
						.set( "phases", std::move( phases ) )
						.set( "resource", remote::resourceIdentity( "CombatAction", move.record ) ) );
			}
			return remote::ok( Json::object()
								   .set( "ticksPerSecond", ::engine::core::SimulationHz )
								   .set( "total", moves.size() )
								   .set( "moves", std::move( list ) ) );
		} } );

	methods.add( Method{
		"combat.get",
		"Reads the fight now from both sides: life out of lifeFull, afflictions and the condition of every "
		"part that can be struck, the player's guard and the move she is in, and how far the opponent is "
		"through its stroke, from 0 to 1. opponent is null while no apparition is engaged.",
		Access::Read, schema::nothing(),
		schema::any(
			"tick, player and opponent. Both have name, life, lifeFull, recoverable, afflictions and parts "
			"(name, state, function, integrity, shock). player adds guard (left, right, load, broken) and "
			"move, or null: name, stroke, active, answering, ticks (its whole length), ageTicks (how far it "
			"is), resultTicks (since it met or missed), phase (offer, play, answered, empty or interrupted) "
			"and queued (the move that follows). opponent adds instance, type, distanceCm and move (phase, "
			"progress, second, landed)." ),
		[g]( const Json&, Call& ) {
			const ::orra::Rig& rig = g->rig;
			const ::orra::combat::Sample fence = rig.combatSample();
			const ::orra::combat::GuardImpact guard = rig.guardImpact();
			const uint32_t answering = rig.parryTarget();
			Json move;
			if ( fence.move != Command::None ) {
				move.set( "name", moveName( fence.move ) )
					.set( "stroke", fence.stroke )
					.set( "active", fence.contact || answering != 0 )
					.set( "answering", answering ? Json( answering ) : Json() )
					.set( "ticks", ::orra::combat::plan( fence.move ).end );
				constexpr std::array phases{ "rest", "offer", "answered", "empty", "interrupted", "play" };
				const ::orra::combat::Sequence& gesture = rig.combatSequence();
				move.set( "phase", phases[size_t( gesture.phase )] )
					.set( "ageTicks", gesture.age )
					.set( "resultTicks", gesture.resultAge )
					.set( "queued",
						  gesture.queued == Command::None ? Json() : Json( moveName( gesture.queued ) ) );
			}
			Json player = fighter( "Nell", rig.injuries(), siteNames );
			player
				.set( "guard", Json::object()
								   .set( "left", ( fence.guard & 1 ) != 0 )
								   .set( "right", ( fence.guard & 2 ) != 0 )
								   .set( "load", rounded( guard.serial ? guard.load : 0.f ) )
								   .set( "broken", guard.serial != 0 && guard.broken ) )
				.set( "move", std::move( move ) );

			Json opponent;
			const ::orra::ReplyCue reply = g->procession.replyCue();
			const ::orra::Procession::ReplayState rite = g->procession.Snapshot();
			const ::orra::Actor* rival =
				reply.instance ? inspect::actorIn( g->procession, reply.instance ) : nullptr;
			if ( rival ) {
				// A phase past one is the second of the two strokes some apparitions alternate.
				const bool second = rival->phase > 1.f;
				opponent =
					fighter( rival->name, g->procession.injuries( rival->instance ), partsOf( rival->action ) );
				opponent.set( "instance", rival->instance )
					.set( "type", rival->action )
					.set( "distanceCm", rounded( simd_distance( rival->pos, rig.position ), 1. ) )
					.set( "move", Json::object()
									  .set( "phase", reply.open										  ? "reply"
													 : rite.pauseSeconds > 0.f || rival->phase == 0.f ? "rest"
																									  : "call" )
									  .set( "progress", rounded( rival->phase - float( second ) ) )
									  .set( "second", second )
									  .set( "landed", g->procession.struckPlayer() ) );
			}
			return remote::ok( Json::object()
								   .set( "tick", g->ticks )
								   .set( "player", std::move( player ) )
								   .set( "opponent", std::move( opponent ) ) );
		} } );
}

// --- What she attends to ---------------------------------------------------------------------------

template <class Game> void senseMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"player.senses",
		"Reads what the character attends to, as her next step will find it: whom she watches and where, "
		"whether the lock-on holds it, how far it holds her interest, how imminent its blow is and which side "
		"it comes from. Levels run from 0 to 1 and side from -1 at her left to 1 at her right.",
		Access::Read, schema::nothing(),
		schema::any(
			"tick, target, instance, lockedOn, markCm, distanceCm, interest, warning (how imminent a blow "
			"is), loom (how fast it fills her view), overhead, breadth, side, answerable (a parry now would "
			"face it), contact (a blow landing on her) and press (a weight held on her). target, instance, "
			"markCm and distanceCm are null while nothing is watched." ),
		[g]( const Json&, Call& ) {
			// The question the game asks before each step. The answer is a copy and the lock-on is left alone.
			const ::orra::Perception cue =
				::orra::perceive( g->rig, g->city, g->cast, g->procession, g->focusId );
			const uint32_t watched = cue.visualTarget();
			const ::orra::Actor* subject = nullptr;
			if ( watched ) {
				subject = inspect::actorIn( g->procession, watched );
				if ( !subject )
					subject = inspect::actorIn( g->cast, watched );
			}
			return remote::ok(
				Json::object()
					.set( "tick", g->ticks )
					.set( "target", subject ? Json( subject->name ) : Json() )
					.set( "instance", watched ? Json( watched ) : Json() )
					.set( "lockedOn", cue.fixed )
					.set( "markCm", watched ? centimetres( cue.markCm ) : Json() )
					.set( "distanceCm", watched
											? rounded( simd_distance( cue.markCm, g->eyeFrame().position ), 1. )
											: Json() )
					.set( "interest", rounded( cue.interest ) )
					.set( "warning", rounded( cue.warning ) )
					.set( "loom", rounded( cue.loom ) )
					.set( "overhead", rounded( cue.overhead ) )
					.set( "breadth", rounded( cue.breadth ) )
					.set( "side", rounded( cue.crossing ) )
					.set( "answerable", cue.challenger != 0 )
					.set( "contact", rounded( cue.contact ) )
					.set( "press", rounded( cue.press ) ) );
		} } );
}

// --- Why an animal acts ----------------------------------------------------------------------------

// The values of a graph by the names its JSON source gives them, in its order.
struct Node {
	std::string_view name;
	Json value;
};
[[nodiscard]] inline Json named( std::initializer_list<Node> nodes ) {
	Json out = Json::object();
	for ( const Node& node : nodes )
		out.set( std::string( node.name ), node.value );
	return out;
}

#if defined( ORRA_INSPECT_PINS )
static_assert( ::orra::graph::Roost::resource.data.inputs == 28 &&
			   ::orra::graph::Roost::resource.data.nodes == 58 &&
			   ::orra::graph::Roost::resource.data.outputs == 8 );
#endif

[[nodiscard]] inline Json shown( const ::orra::graph::Roost::Inputs& in ) {
	return named( { { "originSite", in.originSite },
					{ "goalSite", in.goalSite },
					{ "westSite", in.westSite },
					{ "grainSite", in.grainSite },
					{ "eastSite", in.eastSite },
					{ "legAge", in.legAge },
					{ "contactAge", in.contactAge },
					{ "checkAge", in.checkAge },
					{ "settledAge", in.settledAge },
					{ "passLatched", in.passLatched },
					{ "onStreet", in.onStreet },
					{ "goalCm", rounded( in.goalCm ) },
					{ "travelCm", rounded( in.travelCm ) },
					{ "hereCm", rounded( in.hereCm ) },
					{ "frightCm", rounded( in.frightCm ) },
					{ "observerWest", in.observerWest },
					{ "precipitation", rounded( in.precipitation ) },
					{ "hereRoof", in.hereRoof },
					{ "westRoof", in.westRoof },
					{ "eastRoof", in.eastRoof },
					{ "westCm", rounded( in.westCm ) },
					{ "eastCm", rounded( in.eastCm ) },
					{ "grainCm", rounded( in.grainCm ) },
					{ "clearCm", rounded( in.clearCm ) },
					{ "nextQuiet", in.nextQuiet },
					{ "quietLimit", in.quietLimit },
					{ "dusk", in.dusk },
					{ "preferWest", in.preferWest } } );
}

[[nodiscard]] inline Json shown( const ::orra::graph::Roost::Trace& at ) {
	return named( { { "inFlight", at.inFlight },
					{ "checkDue", at.checkDue },
					{ "sampleLanding", at.sampleLanding },
					{ "reserveCm", rounded( at.reserveCm ) },
					{ "marginCm", rounded( at.marginCm ) },
					{ "insideMargin", at.insideMargin },
					{ "occupiedSite", at.occupiedSite },
					{ "atContact", at.atContact },
					{ "atBlockedSite", at.atBlockedSite },
					{ "reverseLeg", at.reverseLeg },
					{ "recoveryOver", at.recoveryOver },
					{ "completeLeg", at.completeLeg },
					{ "onGround", at.onGround },
					{ "insideFright", at.insideFright },
					{ "originIsGrain", at.originIsGrain },
					{ "atDusk", at.atDusk },
					{ "restCm", rounded( at.restCm ) },
					{ "restClear", at.restClear },
					{ "seekRest", at.seekRest },
					{ "storm", at.storm },
					{ "exposed", at.exposed },
					{ "needsRoof", at.needsRoof },
					{ "hasRoof", at.hasRoof },
					{ "rainResponse", at.rainResponse },
					{ "roofCm", rounded( at.roofCm ) },
					{ "roofClear", at.roofClear },
					{ "seekRoof", at.seekRoof },
					{ "leaveFeed", at.leaveFeed },
					{ "urgent", at.urgent },
					{ "staying", at.staying },
					{ "resting", at.resting },
					{ "offGrain", at.offGrain },
					{ "awake", at.awake },
					{ "dry", at.dry },
					{ "feedHours", at.feedHours },
					{ "canFeed", at.canFeed },
					{ "grainClear", at.grainClear },
					{ "safeReturn", at.safeReturn },
					{ "quietStep", at.quietStep },
					{ "interrupted", at.interrupted },
					{ "forgetQuiet", at.forgetQuiet },
					{ "leaveNow", at.leaveNow },
					{ "waitOver", at.waitOver },
					{ "returnNow", at.returnNow },
					{ "takeOff", at.takeOff },
					{ "goalIsGrain", at.goalIsGrain },
					{ "goalIsEast", at.goalIsEast },
					{ "oppositeEnd", at.oppositeEnd },
					{ "diversion", at.diversion },
					{ "flush", at.flush },
					{ "awayFromGrain", at.awayFromGrain },
					{ "escapeSite", at.escapeSite },
					{ "shelterSite", at.shelterSite },
					{ "restSite", at.restSite },
					{ "refuge", at.refuge },
					{ "urgentSite", at.urgentSite },
					{ "groundRoute", at.groundRoute },
					{ "nextRoute", at.nextRoute } } );
}

[[nodiscard]] inline Json shown( const ::orra::graph::Roost::Outputs& out ) {
	return named( { { "sampleApproach", out.sampleApproach },
					{ "blocked", out.blocked },
					{ "pivot", out.pivot },
					{ "land", out.land },
					{ "countQuiet", out.countQuiet },
					{ "resetQuiet", out.resetQuiet },
					{ "launch", out.launch },
					{ "nextSite", out.nextSite } } );
}

// Only Roost can be shown. DoveStep and Forage are asked with a closing speed the same tick then discards.
template <class Game> void graphMethods( remote::Registry& methods, Game* g ) {
	methods.add( Method{
		"graph.live",
		"Reads every value of a decision graph for one animal, as its next tick will work them out if nothing "
		"else moves, by the names the graph's JSON source gives them. Roost decides when a rock dove flies "
		"and where. Its sites are 0 for the west perch, 1 for the feeding mark and 2 for the east perch.",
		Access::Read,
		schema::object(
			{ { "graph", schema::choice( { "Roost" }, "The graph's name." ) },
			  { "entity", schema::string( "The id of a rock dove from entity.list, as index:generation." )
							  .set( "maxLength", 24 ) } } ),
		schema::any(
			"graph, entity, tick, running, and inputs, nodes and outputs, each an object of values by name. "
			"running is false while the player is too far underground for the birds to be moved." ),
		[g]( const Json& params, Call& ) {
			const ::orra::Entity bird = remote::parseEntityId( params.at( "entity" ).string() );
			if ( !bird )
				return remote::fail( remote::code::invalidParams,
									 "params.entity must be an index and a generation, such as 12:3. Call "
									 "entity.list with kind dove for the ids." );
			const ::orra::Registry& world = g->entities;
			const auto* memory = world.get<::orra::doves::Memory>( bird );
			if ( !memory || !memory->instance.base )
				return remote::fail(
					remote::code::unavailable,
					"That entity is not a rock dove, or it has gone. Doves come and go as the player moves. "
					"Call entity.list with kind dove for the ones here now." );
			const ::orra::doves::Dove& dove = memory->instance.state;
			::orra::graph::Roost::Inputs in =
				dove.survey( g->city.climate( dove.site[::orra::doves::Grain], false ), g->rig.position,
							 std::abs( g->rig.speed ), memory->instance.base->data );
			// In flight the dove counts the tick first and then decides, as Dove::advance does.
			if ( dove.active() )
				++in.legAge;
			::orra::graph::Roost::Trace trace{};
			const ::orra::graph::Roost::Outputs out = ::orra::graph::Roost::inspect( in, trace );
			return remote::ok( Json::object()
								   .set( "graph", ::orra::graph::Roost::resource.data.name )
								   .set( "entity", remote::entityId( bird ) )
								   .set( "tick", g->ticks )
								   .set( "running", !g->flock.suspended )
								   .set( "inputs", shown( in ) )
								   .set( "nodes", shown( trace ) )
								   .set( "outputs", shown( out ) ) );
		} } );
}

} // namespace detail::character

// Registers every method in this file. Called once, beside bindViews.
template <class Game> void bindCharacter( remote::Registry& methods, Game* g, const ::orra::Controls* ) {
	detail::character::poseMethods( methods, g );
	detail::character::combatMethods( methods, g );
	detail::character::senseMethods( methods, g );
	detail::character::graphMethods( methods, g );
}

} // namespace game::orra::runtime
