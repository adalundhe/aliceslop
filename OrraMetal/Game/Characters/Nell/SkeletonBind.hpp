#pragma once
#include "Resources/Generated/SkeletonBind.hpp"
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <array>
#include <type_traits>
#include <stdexcept>

namespace orra::skeleton {
// Neutral joints in cm, expressed in the same frame as the fitted mesh.
// These are the pivots of the registered deformation palette. Local
// attachments, support hulls and the Night pose retain their own frames.
using Calibration = resources::SkeletonBind::Data;

template <class Point> struct Side {
	Point clavicle, shoulder, elbow, wrist, handTail;
	Point hip, knee, ankle, bootTail;
};
template <class Point> struct Centre {
	Point hipCentre, waist, lumbar, ribs, neck, head, headTail;
};

namespace detail {
// Preserve authored decimal cm when a double-precision solver reads the
// float table. A round trip must recover the exact packed float. Reject
// out-of-grid data before conversion instead of silently losing precision.
constexpr double cm( float x ) {
	return int( double( x ) * 10000. + ( x < 0 ? -.5 : .5 ) ) / 10000.;
}
constexpr bool calibrated( V3 p ) {
	for ( float x : { p.x, p.y, p.z } )
		if ( !( x >= -500 && x <= 500 ) || float( cm( x ) ) != x )
			return false;
	return true;
}
template <class Point> constexpr Point point( V3 p ) {
	if constexpr ( std::is_same_v<Point, V3> )
		return p;
	else {
		if ( !calibrated( p ) )
			throw std::invalid_argument( "Off-grid bind landmark" );
		return { cm( p.x ), cm( p.y ), cm( p.z ) };
	}
}
constexpr bool span( V3 a, V3 b, float lo, float hi ) {
	const auto d = a - b;
	const auto square = d.x * d.x + d.y * d.y + d.z * d.z;
	return square >= lo * lo && square <= hi * hi;
}
} // namespace detail

template <class Point> struct Bind {
	Centre<Point> centre;
	std::array<Side<Point>, 2> sides;

	constexpr explicit Bind( const Calibration& r ) {
		using detail::point;
		centre = { point<Point>( r.hipCentreCm ), point<Point>( r.waistCm ), point<Point>( r.lumbarCm ),
				   point<Point>( r.ribsCm ),	  point<Point>( r.neckCm ),	 point<Point>( r.headCm ),
				   point<Point>( r.headTailCm ) };
		sides[0] = { point<Point>( r.leftClavicleCm ), point<Point>( r.leftShoulderCm ),
					 point<Point>( r.leftElbowCm ),	   point<Point>( r.leftWristCm ),
					 point<Point>( r.leftHandTailCm ), point<Point>( r.leftHipCm ),
					 point<Point>( r.leftKneeCm ),	   point<Point>( r.leftAnkleCm ),
					 point<Point>( r.leftBootTailCm ) };
		sides[1] = { point<Point>( r.rightClavicleCm ), point<Point>( r.rightShoulderCm ),
					 point<Point>( r.rightElbowCm ),	point<Point>( r.rightWristCm ),
					 point<Point>( r.rightHandTailCm ), point<Point>( r.rightHipCm ),
					 point<Point>( r.rightKneeCm ),		point<Point>( r.rightAnkleCm ),
					 point<Point>( r.rightBootTailCm ) };
	}
};

constexpr bool valid( const Calibration& r ) {
	using detail::span;
	const Bind<V3> b( r );
	const auto& c = b.centre;
	for ( V3 p : { c.hipCentre, c.waist, c.lumbar, c.ribs, c.neck, c.head, c.headTail } )
		if ( !detail::calibrated( p ) )
			return false;
	if ( !( c.hipCentre.z < c.waist.z && c.waist.z < c.lumbar.z && c.lumbar.z < c.ribs.z &&
			c.ribs.z < c.neck.z && c.neck.z < c.head.z && c.head.z < c.headTail.z ) ||
		 !span( c.hipCentre, c.neck, 16, 110 ) || !span( c.neck, c.headTail, 5, 55 ) ||
		 !span( c.hipCentre, c.waist, 2, 36 ) || !span( c.waist, c.lumbar, 2, 36 ) ||
		 !span( c.lumbar, c.ribs, 2, 36 ) || !span( c.ribs, c.neck, 2, 36 ) || !span( c.neck, c.head, 2, 36 ) ||
		 !span( c.head, c.headTail, 2, 36 ) )
		return false;
	for ( int i = 0; i < 2; ++i ) {
		const auto& s = b.sides[i];
		for ( V3 p :
			  { s.clavicle, s.shoulder, s.elbow, s.wrist, s.handTail, s.hip, s.knee, s.ankle, s.bootTail } )
			if ( !detail::calibrated( p ) )
				return false;
		const float sign = i ? 1.f : -1.f;
		if ( ( s.hip.y - c.hipCentre.y ) * sign <= 0 || ( s.shoulder.y - c.neck.y ) * sign <= 0 ||
			 !span( c.hipCentre, s.hip, 2, 35 ) || !span( c.neck, s.clavicle, 0, 25 ) ||
			 !span( s.clavicle, s.shoulder, 2, 45 ) || !span( s.shoulder, s.elbow, 8, 68 ) ||
			 !span( s.elbow, s.wrist, 6, 56 ) || !span( s.wrist, s.handTail, 2, 34 ) ||
			 !span( s.hip, s.knee, 12, 85 ) || !span( s.knee, s.ankle, 12, 85 ) ||
			 !span( s.ankle, s.bootTail, 3, 50 ) )
			return false;
	}
	return true;
}
static_assert(
	[] {
		for ( const auto& r : resources::SkeletonBind::all )
			if ( !valid( r.data ) )
				return false;
		return true;
	}(),
	"Invalid biped bind or unsupported micrometre coordinate" );

template <class Point = V3> inline constexpr Bind<Point> nell( resources::SkeletonBind::Nell.data );
template <class Point = V3> inline constexpr const auto& centre = nell<Point>.centre;
// Player convention throughout the palette is 0 left, 1 right.
template <class Point = V3> constexpr const Side<Point>& side( int i ) {
	return nell<Point>.sides.at( i );
}
} // namespace orra::skeleton
