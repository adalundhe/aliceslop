#pragma once
#include "Game/Enemies/FerryRig.hpp"
#include "Game/Enemies/FerryContact.hpp"

namespace orra::quay {
struct Look {
	V3 aim{};
	float active = 0, near = 0, breadth = 0;
};

// The head remains a possible object of attention even outside the
// danger window. On release follow the visible advancing course nearest
// the player. A spent, extinguished or hidden current cannot cue a brace.
template <class Visible>
inline Look look( const Actor& actor, V3 player, unsigned disabled, bool available, const Visible& seen ) {
	const auto& l = actor.load;
	const auto pose = ferryJoints( l, actor.phase );
	const auto at = [&]( int link, V3 p ) {
		return actor.pos + world( moveLink( p, pose.link[link], false ) );
	};
	const V3 head = at( 5, V3{ 21, 0, 279 } );
	const float offer = hold( actor.phase, .54f, .65f, .83f, .97f );
	Look out{ head + offer * ( at( 14, V3{} ) - head ) };
	const auto local = world( player - actor.pos );
	if ( !available || !onDeck( local ) || !seen( head, 15.f, 22.f ) )
		return out;
	const auto front = pose.sheet[0], spill = pose.sheet[1];
	const float cross = ( local.y - front.y ) / spill.x;
	if ( std::abs( cross ) >= 126.f )
		return out;
	const int course =
		std::clamp( int( std::round( ( cross / 216.f + .5f ) * surfaceBands ) ), 0, surfaceBands );
	const V3 p = surfaceMark( course );
	const auto site = ferryChannel( p.y );
	const float flow = 1.f - ferryFall( p.y, l.impairment, l.loss ).x;
	if ( disabled & ( 1u << site ) || flow < .2f )
		return out;
	const auto crest = ferryPoint( p, V4{ p.y, p.z, 0, 1 }, pose, false );
	const auto mark = actor.pos + world( crest );
	const float lead = local.x - crest.x;
	if ( lead <= 0 || lead >= 340 || !seen( mark, 18.f, 20.f ) )
		return out;
	out.aim = mark;
	out.near = ( 1.f - ramp( std::abs( cross ), 82.f, 126.f ) ) * flow;
	// The lip can rise above its unbroken height and the foaming
	// sheet can widen past full coverage. Both are unit cues to Nell.
	out.active = hold( lead, 0, 54, 145, 286 ) * ( .53f + .47f * std::min( front.z, 1.f ) );
	out.breadth = std::min( 1.f, .82f * spill.x ) * out.near;
	return out;
}
} // namespace orra::quay
