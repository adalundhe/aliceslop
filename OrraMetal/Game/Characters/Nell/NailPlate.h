#pragma once
#ifndef __METAL_VERSION__
#include "Game/Characters/Nell/FaceSurface.h"
#include "Game/Runtime/Shared.h"
#include "Resources/Generated/NailContour.hpp"
namespace orra {
#endif

// Same anatomy order as TempleHand. Record names make reordering the
// underlying collection safe. Both paths decode a single packed source.
using NailData = orra::resources::NailContour::Data;
namespace nail {
using namespace orra::resources::NailContour;
#ifdef __METAL_VERSION__
constant NailData
#else
inline constexpr NailData
#endif
	shapes[2][5] = { { LeftIndex.data, LeftMiddle.data, LeftRing.data, LeftLittle.data, LeftThumb.data },
					 { RightIndex.data, RightMiddle.data, RightRing.data, RightLittle.data, RightThumb.data } };

inline LockVec across( LockVec a, LockVec b ) {
#ifndef __METAL_VERSION__
	return simd_cross( a, b );
#else
	return cross( a, b );
#endif
}
struct Section {
	V4 start, span;
};
struct Plate {
	Section bed, rim;
};
inline float extent( V4 marker ) {
	return marker.w < 0 ? -marker.w : marker.w;
}

struct Basis {
	LockVec x, y, z, origin;
	LockVec at( LockVec local ) const { return origin + local.x * x + local.y * y + local.z * z; }
	Section section( LockVec a, LockVec b, float radius ) const {
		const auto p = at( a ), v = at( b ) - p;
		return { V4{ p.x, p.y, p.z, radius }, V4{ v.x, v.y, v.z, -radius } };
	}
};

// marker.xyz is the measured point off the terminal axis. The signed
// broad-phase extent names the hand (+left, -right, zero absent).
// It is independent of which temple or side of the head is being touched.
inline Plate plate( unsigned digit, V4 marker, V4 pad, V4 axis ) {
	if ( digit >= 5 || !marker.w || !( pad.w > 0.f && axis.w < 0.f ) )
		return {};
	const LockVec v = -axis.xyz;
	const float length2 = hairDot( v, v );
	if ( !( length2 > .01f ) )
		return {};
	const auto x = v * templeReciprocal( length2 );
	const auto pole = across( marker.xyz - pad.xyz, x );
	const float radius2 = hairDot( pole, pole );
	if ( !( radius2 > 1.e-5f ) )
		return {};
	const auto y = pole * templeReciprocal( radius2 );
	const Basis frame{ x, y, across( x, y ), marker.xyz };
	const auto data = shapes[marker.w < 0.f][digit];
	return { frame.section( data.bedBaseCm, data.bedEndCm, data.bedRadiusCm ),
			 frame.section( data.rimBaseCm, data.rimEndCm, data.rimRadiusCm ) };
}

#ifndef __METAL_VERSION__
inline bool valid( const NailData& s ) {
	const auto inside = [&]( V3 a, V3 b, float radius ) {
		return radius > .02f && radius < 1.f && simd_distance_squared( a, b ) > 1.e-5f &&
			   simd_length( a ) + radius <= s.extentCm && simd_length( b ) + radius <= s.extentCm;
	};
	return s.extentCm > 0.f && s.extentCm < 3.f && inside( s.bedBaseCm, s.bedEndCm, s.bedRadiusCm ) &&
		   inside( s.rimBaseCm, s.rimEndCm, s.rimRadiusCm );
}

inline V4 marker( unsigned owner, unsigned digit, V4 measured ) {
	if ( !measured.w )
		return {};
	if ( owner < 1 || owner > 2 || digit >= 5 || !( measured.w > 0.f && measured.w < 1.f ) ||
		 !( simd_length_squared( measured ) < 1.e8f ) || !valid( shapes[owner - 1][digit] ) )
		throw std::invalid_argument( "Invalid nail profile" );
	const auto extent = shapes[owner - 1][digit].extentCm;
	measured.w = owner == 1 ? extent : -extent;
	return measured;
}
#endif
} // namespace nail
#ifndef __METAL_VERSION__
} // namespace orra
#endif
