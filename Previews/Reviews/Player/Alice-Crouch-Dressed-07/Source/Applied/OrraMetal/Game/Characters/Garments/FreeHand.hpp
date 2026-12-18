#pragma once
#include "Game/Characters/Garments/DigitFit.hpp"
#include "Game/Characters/Nell/SkeletonBind.hpp"
#include "Resources/Generated/HandCarriage.hpp"
#include "OrraGloveData.h"

namespace orra::digits {
// The input pose already owns balance and phase. Read the solved wrist
// against its forearm. Translation, transport and global yaw cancel.
// Positive is extension about the signed metacarpal hinge in either hand.
inline float extension( int side, const M4& forearm, const M4& wrist ) {
	auto unit = []( const auto& a ) {
		return simd_normalize( V3{ float( a.X ), float( a.Y ), float( a.Z ) } );
	};
	const auto& palm = OrraGlove::Bones[side][2];
	const V3 axis = unit( palm[1].X ), shaft = unit( palm[1].Head - palm[0].Head );
	const V3 ray = simd_normalize( shaft - axis * simd_dot( shaft, axis ) );
	const V3 dorsal = simd_cross( axis, ray );
	const V3 north = simd_mul( forearm, simd_make_float4( dorsal, 0.f ) ).xyz;
	const V3 along = simd_mul( wrist, simd_make_float4( ray, 0.f ) ).xyz;
	return simd_dot( north, along );
}

// Resolve links once. The editable fit owns the ranges, the runtime
// owns the wrist transform, support and response ordering.
using HandFit = resources::HandCarriage::Data;
constexpr bool valid( const HandFit& a ) {
	const Uuid ids[]{ a.reachLeft, a.reachRight, a.foldLeft, a.foldRight, a.passing };
	for ( auto id : ids )
		if ( !resources::DigitPose::find( id ) )
			return false;
	for ( float x : { a.rest - a.asymmetry, a.rest + a.asymmetry, a.extension, a.low, a.speed, a.lateral,
					  a.support, a.stepRest, a.stepExtension, a.stepReach, a.stepAdvance } )
		if ( !( x >= 0.f && x <= 1.f ) )
			return false;
	// Authored wrist targets are small offsets from the line of the
	// radius. Keep them in the near hemisphere of the forward guide.
	for ( float x : { a.stepReachWristDeg, a.stepGatherWristDeg, a.stepHighWristDeg, a.lowReachWristDeg,
					  a.lowOuterWristDeg } )
		if ( !( x >= -40.f && x <= 40.f ) )
			return false;
	if ( !( a.lowTransferDeg >= 0.f && a.lowTransferDeg <= 20.f ) )
		return false;
	// A completely open socket has unit travel. The rate coefficient
	// is in seconds so a unit change per second cannot open more than
	// the full range. Invalid data fails before the first pose.
	return a.socket > 0.f && a.socket <= 1.f && a.descentSeconds >= 0.f && a.descentSeconds <= 1.f;
}
inline constexpr auto& handFit = resources::HandCarriage::Nell.data;
static_assert( valid( handFit ), "Missing or invalid hand carriage resource" );

struct Carriage {
	float low, lowRate;			   // share and share/s of the level change
	float speed, lateral, support; // actor-space stride and signed weight transfer
	float pads = 0.f;
};
inline void orient( HandKey& key, int side, float share, float close ) {
	if ( !( share > 0.f ) )
		return;
	namespace pose = resources::DigitPose;
	constexpr auto leftReach = pose::find( handFit.reachLeft ), rightReach = pose::find( handFit.reachRight );
	constexpr auto leftFold = pose::find( handFit.foldLeft ), rightFold = pose::find( handFit.foldRight );
	const auto& reach = ( side ? rightReach : leftReach )->data;
	const auto& fold = ( side ? rightFold : leftFold )->data;
	// When no pad bears a load, the ulnar digits can collect first.
	// The same smooth path opens index-first on the way out.
	articulate( key, reach, fold, share, close,
				[]( float p, float lead ) { return p + lead * p * ( 1.f - p ); } );
}

inline void loose( HandKey& key, int side, float share, float bend, const Carriage& c ) {
	// Give toward the receiving side and collect behind it. The loading
	// hand opens during descent, then recovers through the wrist on rise.
	// Signed coupling only. The endpoints are authored for each bind.
	const float sign = side ? 1.f : -1.f;
	const float close = handFit.rest + sign * handFit.asymmetry + handFit.extension * bend -
						handFit.low * c.low - handFit.descentSeconds * c.lowRate + handFit.speed * c.speed -
						sign * ( handFit.lateral * c.lateral + handFit.support * c.support ) + c.pads;
	orient( key, side, share, close );
}

// The final wrist is relative to the lower arm. Re-aim its sweep,
// retaining the inherited turn around the forearm. The extended index
// continues the line of the arm. On the upward arc the palm softens.
inline FQuat transportWrist( int side, FQuat source, double share, double tilt ) {
	if ( !( share > 0. ) )
		return source;
	const auto& bind = skeleton::side<FVector>( side );
	const auto& middle = OrraGlove::Bones[side][2][1];
	const auto shaft = ( bind.wrist - bind.elbow ).GetSafeNormal();
	const auto palm = ( middle.Head - bind.wrist ).GetSafeNormal();
	const auto across = ( middle.X - palm * ( middle.X | palm ) ).GetSafeNormal();
	// Both sides have their own calibrated flexion axis. Invert the
	// desired tilt to obtain the ray which should reach the shaft.
	const auto guide = FQuat( across, -tilt * M_PI / 180. ).RotateVector( palm );
	const auto swing = FQuat::FindBetweenNormals( source.RotateVector( guide ), shaft );
	return ( FQuat::Slerp( FQuat::Identity, swing, share ) * source ).GetNormalized();
}

inline FQuat flightWrist( int side, FQuat source, double share, double opening, double height ) {
	const auto stretch = FMath::SmoothStep( .40, .91, opening );
	const auto high = FMath::SmoothStep( .02, .76, height );
	const double low =
		std::lerp( double( handFit.stepGatherWristDeg ), double( handFit.stepReachWristDeg ), stretch );
	const double tilt = std::lerp( low, double( handFit.stepHighWristDeg ), high );
	return transportWrist( side, source, share, tilt );
}

// A dipping free arm lengthens on its receiving side. The arm already
// fades to Listening downstream. Only use the fraction of that moving
// frame occupied by the crouch, so a half descent is counted once.
struct LowWrist {
	double level, moving, exchange, rate;
	FQuat aim( int side, FQuat wrist, FQuat elbow ) const {
		if ( !( level > 0. && moving > 0. ) )
			return wrist;
		const auto& bind = skeleton::side<FVector>( side );
		const auto arm = ( bind.elbow - bind.shoulder ).GetSafeNormal();
		const auto fore = elbow.RotateVector( ( bind.wrist - bind.elbow ).GetSafeNormal() );
		const auto opening = .5 + .5 * ( arm | fore );
		const double toward = std::clamp( .5 + ( side ? -.5 : .5 ) * exchange, 0., 1. );
		const double tilt = std::lerp( double( handFit.lowOuterWristDeg ), double( handFit.lowReachWristDeg ),
									   toward * opening ) +
							handFit.lowTransferDeg * rate;
		return transportWrist( side, wrist, std::min( 1., level / moving ), tilt );
	}
};

inline void inFlight( HandKey& key, int side, float share, float bend, float open, float ahead ) {
	const float close = handFit.stepRest + handFit.stepExtension * bend - handFit.stepReach * open -
						handFit.stepAdvance * ahead;
	orient( key, side, share, close );
}

// Only the interval at the socket asks the free hand to spread. Grip
// ownership is applied once downstream, after the socket clears.
inline void passing( HandKey& key, float carry, float occupied ) {
	constexpr auto& p = resources::DigitPose::find( handFit.passing )->data;
	const float x = std::clamp( carry / handFit.socket, 0.f, 1.f );
	offer( key, p, p, ( 1.f - occupied ) * x * x * ( 3.f - 2.f * x ), 0.f );
}
} // namespace orra::digits
