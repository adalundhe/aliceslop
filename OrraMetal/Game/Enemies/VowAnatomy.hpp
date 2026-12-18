#pragma once
#include "Game/Combat/Damage.hpp"
#include "Game/Enemies/VowSkin.h"
#include "Game/Characters/Nell/MarkSite.h"

namespace orra::vow {
enum Link : unsigned {
	Seat,
	Rib,
	Helm,
	OpenArm,
	OpenElbow,
	OpenHand,
	LeadArm,
	LeadElbow,
	LeadHand,
	Needle,
	RightThigh,
	RightCalf,
	RightFoot,
	LeftThigh,
	LeftCalf,
	LeftFoot,
	Rose,
	Thorn,
	Stalk,
	Crest,
	Thumb,
	Index,
	Middle,
	Ring,
	Little,
	RightToe,
	LeftToe,
	Pendant,
	Heart,
	Mantle,
	Count
};
static_assert( Count == 30 );
constexpr unsigned pendantPart = 20, heartPart = 21, mantlePart = 22, partCount = 23;

inline unsigned part( V4 uv ) {
	if ( !( uv.w >= 0 && uv.w < float( Count ) ) || uv.w != float( int( uv.w ) ) )
		throw std::invalid_argument( "Missing Handclasp attachment" );
	return unsigned( vowSite( int( uv.w ) ) );
}

// Effective game weights. No force, mass or strength is taken from film.
inline impact::Part anatomy( unsigned id ) {
	using M = impact::Medium;
	constexpr impact::Part body[] = {
		{ M::Iron, 67, .72f, .62f },		 { M::Glass, 46, 1.44f, .89f },
		{ M::Iron, 16, 1.06f, 1.14f },		 { M::Iron, 18, .82f, .74f },
		{ M::Glass, 11, 2.16f, 1.2f, true }, { M::Glass, 5, 2.3f, 1.35f, true },
		{ M::Iron, 23, .83f, .92f },		 { M::Glass, 14, 2.08f, 1.37f, true },
		{ M::Iron, 8, 1.31f, 1.57f, true },	 { M::Glass, 5.1f, 2.63f, 1.25f, true },
		{ M::Iron, 31, .78f, .74f },		 { M::Glass, 22, 1.35f, 1.17f },
		{ M::Iron, 17, .82f, .91f },		 { M::Glass, 26, 1.18f, .96f },
		{ M::Iron, 27, .88f, .84f },		 { M::Iron, 17, .86f, .88f },
		{ M::Glass, 21, 2.21f, .73f, true }, { M::Glass, 8, 2.48f, .8f, true },
		{ M::Glass, 12, 2.21f, .63f, true }, { M::Glass, 6, 2.37f, .71f, true },
		{ M::Iron, 3, 1.16f, .3f, true },	 { M::Glass, 9, 1.93f, 1.16f, true },
		{ M::Iron, 16, .71f, .71f, true } };
	static_assert( std::size( body ) == partCount && partCount <= impact::Location::capacity );
	if ( id >= std::size( body ) )
		throw std::invalid_argument( "Missing Handclasp part" );
	return body[id];
}
using Injuries = std::array<impact::Condition, impact::Location::capacity>;
// A separate ornament can stay with its falling gauntlet. Each part
// retains its own address if it has itself separated.
inline unsigned carrier( unsigned p, const Injuries& injury ) {
	if ( p >= partCount )
		throw std::invalid_argument( "Missing Handclasp fragment" );
	if ( injury[p].detached )
		return p;
	if ( p == Needle && injury[LeadHand].detached )
		return LeadHand;
	if ( ( p == Needle || p == LeadHand ) && injury[LeadElbow].detached )
		return LeadElbow;
	if ( p == OpenHand && injury[OpenElbow].detached )
		return OpenElbow;
	if ( ( p == Thorn || p == Stalk ) && injury[Rose].detached )
		return Rose;
	return p;
}
inline bool inhibited( const Injuries& injury ) {
	for ( auto p : { LeadArm, LeadElbow, LeadHand, Needle } )
		if ( injury[p].disabled || injury[p].detached )
			return true;
	return false;
}
// Store the four loss axes in the same per-draw snapshot as aim and
// recoil. A pass that draws last frame's hero must use last frame's loss.
inline BodyLoad wounded( BodyLoad fresh, const Injuries& injury ) {
	auto loss = [&]( unsigned p ) {
		const auto& c = injury[p];
		return c.inhibition;
	};
	const float stem = std::max( { .33f * loss( Seat ), .42f * loss( Rib ), .49f * loss( heartPart ) } );
	fresh.strain.x = std::max( { stem, loss( OpenArm ), loss( OpenElbow ), loss( OpenHand ) } );
	fresh.strain.y = std::max( { stem, loss( LeadArm ), loss( LeadElbow ), loss( LeadHand ), loss( Needle ) } );
	const float right = std::max( { loss( RightThigh ), loss( RightCalf ), loss( RightFoot ) } );
	const float left = std::max( { loss( LeftThigh ), loss( LeftCalf ), loss( LeftFoot ) } );
	// With both legs injured the free hand drops to guard the
	// body. A symmetric loss must still lower the pelvis.
	fresh.strain.x = std::max( fresh.strain.x, std::min( right, left ) );
	fresh.strain.z = right - left;
	fresh.strain.w = std::max( { loss( Rose ), loss( Thorn ), loss( Stalk ) } );
	return fresh;
}
} // namespace orra::vow
