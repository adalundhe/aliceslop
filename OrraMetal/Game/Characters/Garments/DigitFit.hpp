#pragma once
#include "Game/Characters/Garments/Fingers.hpp"
#include "Resources/Generated/DigitPose.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace orra::digits {
// Signed controls in the artist's NellHand range. X/Y/Z give flexion
// at successive joints. The thumb has no middle joint. Its second
// channel remains zero. Fan vectors carry spread, roll and lead.
using Shape = resources::DigitPose::Data;
inline bool valid( const Shape& p ) {
	auto bounded = []( V3 v ) { return simd_all( simd_abs( v ) <= 1.f ); };
	for ( auto v : { p.thumb, p.index, p.middle, p.ring, p.little, p.palm } )
		if ( !bounded( v ) )
			return false;
	for ( auto v : { p.thumbFan, p.indexFan, p.middleFan, p.ringFan, p.littleFan } )
		if ( !bounded( v ) || v.y < 0 || std::abs( v.z ) > .75f )
			return false;
	return p.thumb.y == 0.f && p.thumbFan.y == 0.f && p.clear >= 0.f && p.clear <= 1.f && p.wrap >= 0.f &&
		   p.wrap <= 1.f;
}
inline void check() {
	for ( const auto& row : resources::DigitPose::all )
		if ( !valid( row.data ) )
			throw std::logic_error( "Invalid digit fit" );
}

// Hold the opposing pads in a measured region of the skin, across
// different loads. The caller supplies both ownership and load. No
// state, clock or delayed release is hidden in the projection.
template <class Load>
inline void articulate( HandKey& key, const Shape& light, const Shape& firm, float weight, float pressure,
						Load load ) {
	if ( !( weight > 0.f ) )
		return;
	const float w = std::min( 1.f, weight ), t = std::clamp( pressure, 0.f, 1.f );
	auto joint = [&]( int d, V3 a, V3 b, V3 begin, V3 end ) {
		const float p = load( t, end.z );
		const auto flex = a + ( b - a ) * p, fan = begin + ( end - begin ) * p;
		// The constraint takes effect smoothly and monotonically, even
		// if ownership reverses before it reaches the loaded pose.
		const float strength = w + fan.z * w * ( 1.f - w );
		key.base[d] = std::lerp( key.base[d], flex.x, strength );
		key.middle[d] = std::lerp( key.middle[d], flex.y, strength );
		key.tip[d] = std::lerp( key.tip[d], flex.z, strength );
		key.spread[d] = std::lerp( key.spread[d], fan.x, strength );
		key.roll[d] = std::lerp( key.roll[d], fan.y, strength );
	};
	joint( 0, light.thumb, firm.thumb, light.thumbFan, firm.thumbFan );
	joint( 1, light.index, firm.index, light.indexFan, firm.indexFan );
	joint( 2, light.middle, firm.middle, light.middleFan, firm.middleFan );
	joint( 3, light.ring, firm.ring, light.ringFan, firm.ringFan );
	joint( 4, light.little, firm.little, light.littleFan, firm.littleFan );
	const V3 palm = light.palm + ( firm.palm - light.palm ) * t;
	key.grip = std::lerp( key.grip, palm.x, w );
	key.cup = std::lerp( key.cup, palm.y, w );
	key.oppose = std::lerp( key.oppose, palm.z, w );
	key.clear = std::lerp( key.clear, std::lerp( light.clear, firm.clear, t ), w );
	key.wrap = std::lerp( key.wrap, std::lerp( light.wrap, firm.wrap, t ), w );
}

// A loaded fit uses the same pressure at every site. Only the path into
// the fit varies by digit, preserving simultaneous support at full weight.
inline void offer( HandKey& key, const Shape& light, const Shape& firm, float weight, float pressure ) {
	articulate( key, light, firm, weight, pressure, []( float p, float ) { return p; } );
}
} // namespace orra::digits
