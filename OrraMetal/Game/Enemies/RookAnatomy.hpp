#pragma once
#include "Game/Combat/Injuries.hpp"
#include "Game/Enemies/RookSkin.h"

namespace orra::rook {
// Left first for every pair. The eight independent digits follow the
// order of the claw chart. Only P7 has a breakable outer shaft.
enum Part : uint8_t {
	Breast,
	Neck,
	Skull,
	Bill,
	Jaw,
	Tail,
	ShoulderL,
	ShoulderR,
	WristL,
	WristR,
	PrimaryL,
	PrimaryR,
	LegL,
	LegR,
	PadL,
	PadR,
	SecondL,
	ThirdL,
	FourthL,
	HalluxL,
	SecondR,
	ThirdR,
	FourthR,
	HalluxR,
	Count
};
static_assert( Count <= impact::Location::capacity );
inline Part part( int link, int material ) {
	if ( link < 0 || link >= 80 || ( link >= 36 && link < 40 ) || material < 55 || material > 60 )
		throw std::invalid_argument( "Missing Storm Rook attachment" );
	return Part( rookPart( link, material ) );
}
inline impact::Part anatomy( unsigned slot ) {
	using M = impact::Medium;
	// Effective masses and loss gains are play controls for this bird.
	if ( slot >= Count )
		throw std::out_of_range( "Unknown Storm Rook part" );
	if ( slot >= SecondL )
		return { M::Horn, ( slot % 4 == 3 ? 1.37f : 1.13f ), 1.48f, 1.64f };
	if ( slot >= PadL )
		return { M::Hide, 2.81f, 1.22f, 1.27f };
	if ( slot >= LegL )
		return { M::Hide, 4.43f, 1.24f, 1.47f };
	if ( slot >= PrimaryL )
		return { M::Feather, .71f, 2.83f, 1.74f, true };
	if ( slot >= WristL )
		return { M::Feather, 1.67f, 1.72f, 1.49f };
	if ( slot >= ShoulderL )
		return { M::Feather, 5.14f, 1.14f, 1.37f };
	constexpr impact::Part torso[] = { { M::Feather, 18.1f, .73f, .63f }, { M::Hide, 6.4f, 1.13f, 1.24f },
									   { M::Hide, 4.8f, .88f, 1.19f },	  { M::Horn, 3.54f, 1.11f, 1.37f },
									   { M::Horn, 1.73f, 1.34f, 1.62f },  { M::Feather, .98f, 1.24f, .73f } };
	static_assert( std::size( torso ) == ShoulderL );
	return torso[slot];
}
inline int sideOf( unsigned slot ) {
	return slot < ShoulderL ? -1 : slot < SecondL ? int( slot % 2 ) : int( slot >= SecondR );
}
inline bool canStrike( const impact::Injuries& wounds, Part site ) {
	const auto live = [&]( unsigned k ) {
		const auto& q = wounds.part( k );
		return !q.disabled && !q.detached;
	};
	if ( !live( site ) || !live( Breast ) )
		return false;
	if ( site == Bill || site == Jaw )
		return live( Skull ) && live( Neck ) && live( Bill ) && live( Jaw );
	const int side = sideOf( site );
	if ( site >= SecondL )
		return live( PadL + side ) && live( LegL + side );
	if ( site >= ShoulderL && site <= PrimaryR )
		return live( ShoulderL + side ) && ( site < WristL || live( WristL + side ) );
	return false;
}

// Continuous inhibition follows the condition solver. A disabled part
// stops making new impacts immediately, before it completes withdrawal.
inline void innervate( BodyLoad& load, const impact::Injuries& wounds ) {
	auto loss = [&]( unsigned k ) { return wounds.part( k ).inhibition; };
	load.loss.x = std::max( { loss( Bill ), loss( Jaw ), loss( Skull ), loss( Neck ) } );
	for ( int i = 0; i < 2; ++i ) {
		const auto& vane = wounds.part( PrimaryL + i );
		// A fresh break starts where the frayed shaft ended. Keep the
		// last 0.4 of this channel for actual distal separation.
		const float fray = .6f * std::max( vane.opening, vane.integrityLoss );
		load.loss[1 + i] = fray + ( 1.f - fray ) * vane.separation;
		load.impairment[i] =
			std::max( { loss( ShoulderL + i ), .82f * loss( WristL + i ), .26f * loss( PrimaryL + i ),
						.43f * loss( Breast ), .18f * loss( Tail ) } );
		const int a = SecondL + 4 * i;
		const float toes =
			.34f * loss( a ) + .48f * loss( a + 1 ) + .32f * loss( a + 2 ) + .59f * loss( a + 3 );
		load.impairment[2 + i] = std::max( { loss( LegL + i ), loss( PadL + i ), impact::unit( toes ) } );
	}
}
inline bool cannotLaunch( const impact::Injuries& wounds ) {
	const auto down = [&]( unsigned k ) { return wounds.part( k ).disabled; };
	return down( Breast ) || down( ShoulderL ) || down( ShoulderR ) || ( down( WristL ) && down( WristR ) ) ||
		   ( ( down( LegL ) || down( PadL ) ) && ( down( LegR ) || down( PadR ) ) );
}
} // namespace orra::rook
