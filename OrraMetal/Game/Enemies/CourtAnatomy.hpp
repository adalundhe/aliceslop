#pragma once
#include "Game/Enemies/CourtSkin.h"
#include "Game/Combat/Injuries.hpp"

namespace orra::court {
inline unsigned part( const Vertex& v ) {
	if ( !std::isfinite( v.p.w + v.uv.w + v.uv.y ) || v.p.w < 0 || v.p.w > 44 || v.uv.w < 0 || v.uv.w > 625 ||
		 std::abs( v.uv.y ) > 460 || v.p.w != std::floor( v.p.w ) || v.uv.w != std::floor( v.uv.w ) )
		throw std::invalid_argument( "Unbound courtier casting" );
	const int k = courtSite( int( v.p.w ), int( v.uv.w ), int( v.uv.y ) );
	if ( k >= CourtCount )
		throw std::invalid_argument( "Unknown courtier material" );
	return unsigned( k );
}

// Effective moving masses and response gains are authored game parameters.
// No part severs. Even the loose temple is riveted to its retained hinge.
inline impact::Part anatomy( unsigned k ) {
	using enum impact::Medium;
	constexpr impact::Part parts[] = {
		{ Porcelain, 24.f, 1.14f, .76f }, { Porcelain, 9.1f, 1.57f, 1.21f },
		{ Iron, 27.f, .54f, .74f },		  { Glass, 1.7f, 2.18f, 1.38f },
		{ Glass, 1.9f, 2.05f, 1.29f },	  { Iron, 5.7f, .91f, 1.61f },
		{ Iron, 23.6f, .77f, 1.1f },	  { Iron, 57.1f, .43f, .39f, false, .71f },
		{ Iron, 9.47f, 1.19f, 1.69f },	  { Iron, 25.4f, .82f, 1.43f },
		{ Iron, 6.7f, .98f, 1.54f },	  { Iron, 3.74f, .87f, 1.28f },
		{ Textile, 1.52f, 1.42f, .5f },	  { Textile, 1.58f, 1.42f, .5f },
		{ Textile, 3.4f, 1.17f, .61f },	  { Textile, 3.76f, 1.14f, .59f },
		{ Textile, 18.2f, .93f, .42f },	  { Textile, 4.9f, .89f, .49f },
		{ Iron, 47.6f, .33f, .72f },	  { Iron, 39.7f, .43f, 1.13f },
		{ Iron, 22.f, .47f, .97f },		  { Iron, 28.8f, .68f, 1.33f },
		{ Iron, 28.8f, .68f, 1.33f } };
	static_assert( std::size( parts ) == CourtCount && CourtCount <= impact::Location::capacity );
	if ( k >= CourtCount )
		throw std::invalid_argument( "Unknown courtier part" );
	return parts[k];
}

struct Loss {
	float clutch = 0, socket = 0, split = 0, tails = 0, braid = 0;
	bool jammed = false;
};

inline Loss loss( const impact::Injuries& record ) {
	if ( !record.active() )
		return {};
	const auto& p = record.parts();
	Loss l;
	// A broken stop, a sheared drive part or a seized set of rollers
	// prevents the next launch. A damaged eye alone cannot do that.
	for ( auto i : { CourtMask, CourtTemple, CourtRunner, CourtThroat, CourtSpring, CourtPlunger, CourtCatch,
					 CourtKey, CourtKnee, CourtAxle, CourtRoller, CourtRamLeft, CourtRamRight } ) {
		l.clutch = std::max( l.clutch, .58f * p[i].inhibition );
		l.jammed |= p[i].disabled;
	}
	if ( l.jammed )
		l.clutch = 1.f;
	l.socket = p[CourtEyeLeft].inhibition - p[CourtEyeRight].inhibition;
	l.split = std::max( p[CourtOrbit].inhibition, p[CourtTemple].inhibition );
	l.tails = .5f * ( p[CourtHemLeft].inhibition + p[CourtHemRight].inhibition );
	l.braid = p[CourtSleeveLeft].inhibition - p[CourtSleeveRight].inhibition;
	return l;
}
} // namespace orra::court
