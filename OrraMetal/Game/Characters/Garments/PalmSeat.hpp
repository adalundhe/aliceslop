#pragma once
#include "Game/Characters/Garments/DigitFit.hpp"
#include "Resources/Generated/GripArc.hpp"
#include "Resources/Generated/PalmSeat.hpp"

namespace orra::digits {
using Seat = resources::PalmSeat::Data;

inline bool valid( const Seat& v ) {
	return v.lowOrbit >= 0.f && v.lowOrbit <= 1.f && std::abs( v.turn ) <= .50f && v.pressure >= .2f &&
		   v.pressure <= 1.f && std::abs( v.slope ) <= .45f && std::abs( v.bank ) <= .3f &&
		   simd_all( simd_abs( v.wristCm ) <= 16.f ) && v.wristCm.z > 0.f && v.wristCm.z < 7.f &&
		   resources::DigitPose::find( v.nearPose ) && resources::DigitPose::find( v.loadedPose );
}
using Roll = resources::GripArc::Data;
inline bool valid( const Roll& v ) {
	return v.pivotCm > 0 && v.pivotCm < 8 && v.turnRad >= 0 && v.turnRad < 1 && v.indexOpen >= 0 &&
		   v.indexOpen <= 1 && v.middleOpen >= 0 && v.middleOpen <= 1 && v.orbitRad >= 0.f && v.orbitRad < 1.3f;
}
inline const Roll& roll( int side ) {
	return ( side ? resources::GripArc::RungRight : resources::GripArc::RungLeft ).data;
}
// Room between a reaching wrist and the inside edge of a post.
// A full forearm may need the complete arc. A passage wider than the
// entire outstretched arm never needs a detour.
inline double passage( int side, double roomCm, double upperCm, double lowerCm, double weight ) {
	const double u = std::clamp( ( roomCm - lowerCm ) / upperCm, 0., 1. );
	const double narrow = 1. - u * u * ( 3. - 2. * u );
	return ( side ? -1. : 1. ) * roll( side ).orbitRad * weight * narrow;
}
inline void checkSeats() {
	for ( const auto& row : resources::GripArc::all )
		if ( !valid( row.data ) )
			throw std::logic_error( "Invalid hand roll" );
	for ( const auto& row : resources::PalmSeat::all )
		if ( !valid( row.data ) )
			throw std::logic_error( "Invalid hand support frame" );
}
inline const Seat& seat( int side, bool edge ) {
	using namespace resources::PalmSeat;
	return ( edge ? ( side ? LipRight : LipLeft ) : ( side ? BraceRight : BraceLeft ) ).data;
}
inline const Seat& rung( int side ) {
	using namespace resources::PalmSeat;
	return ( side ? RungRight : RungLeft ).data;
}
inline void offer( HandKey& key, const Seat& fit, float weight, float load ) {
	auto& light = resources::DigitPose::find( fit.nearPose )->data;
	auto& firm = resources::DigitPose::find( fit.loadedPose )->data;
	offer( key, light, firm, weight, load / fit.pressure );
}
// Release the unsupported fingers independently of the wrist.
// Their travel is driven by the same separation that clears the rung.
inline void withdraw( HandKey& key, int side, float opening ) {
	if ( opening <= 0.f )
		return;
	using namespace resources::DigitPose;
	const auto& open = ( side ? TransferRight : TransferLeft ).data;
	offer( key, open, open, opening, 0.f );
}
// Opening the entire grip at once would let go of the outer pad.
// Pay out only the fingers that would fold through the support.
inline void unhook( HandKey& key, int side, float amount ) {
	const auto& r = roll( side );
	const auto& open = ( side ? resources::DigitPose::TransferRight : resources::DigitPose::TransferLeft ).data;
	const auto reach = [&]( int digit, float weight, V3 bend, V3 fan ) {
		const float u = amount * weight;
		key.base[digit] = std::lerp( key.base[digit], bend.x, u );
		key.middle[digit] = std::lerp( key.middle[digit], bend.y, u );
		key.tip[digit] = std::lerp( key.tip[digit], bend.z, u );
		key.spread[digit] = std::lerp( key.spread[digit], fan.x, u );
	};
	reach( 1, r.indexOpen, open.index, open.indexFan );
	reach( 2, r.middleOpen, open.middle, open.middleFan );
}
} // namespace orra::digits
