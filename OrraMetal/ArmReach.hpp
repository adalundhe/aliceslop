#pragma once
#include "CoreMinimal.h"

namespace orra {
// A task may specify both a hand position and a hand attitude. With
// lengths and position fixed, the elbow is free to turn on a circle.
// All directions are unit vectors in the solved actor frame.
struct ArmReach {
	double shoulderBias, wristBias;
	double softRad, travelRad;
	// Parent-relative angular interpolation keeps both measured segment
	// lengths fixed. Crossing two goals in Cartesian space can drive the
	// elbow through the chest and change the pole in a single sample.
	struct Pivots {
		FVector upper, hinge, wrist;
	};
	struct Pose {
		FVector root, bend, tip;
		FQuat upper, fore, hand;
		Pose toward( const Pose& other, const Pivots& bind, double u ) const {
			const auto start = FMath::Lerp( root, other.root, u );
			const auto shoulder = FQuat::Slerp( upper, other.upper, u );
			const auto elbow =
				shoulder * FQuat::Slerp( upper.Inverse() * fore, other.upper.Inverse() * other.fore, u );
			const auto wrist =
				elbow * FQuat::Slerp( fore.Inverse() * hand, other.fore.Inverse() * other.hand, u );
			const auto mid = start + shoulder.RotateVector( bind.hinge - bind.upper );
			return { start, mid, mid + elbow.RotateVector( bind.wrist - bind.hinge ), shoulder, elbow, wrist };
		}
	};

	FVector pole( FVector axis, FVector preferred, FVector neutral, double demand ) const {
		if ( demand <= 0. )
			return preferred;
		// On the hinge circle the forearm points *away* from the
		// elbow pole. Project that preference without moving either
		// socket. Retain the outward branch for opposing demands.
		const auto target = axis * ( axis | neutral ) - neutral;
		auto blended = preferred * std::lerp( 1., shoulderBias, demand ) + target * ( wristBias * demand );
		const double out = blended | preferred;
		if ( out < .08 )
			blended += preferred * ( .08 - out );
		return blended.GetSafeNormal( 1.e-12, preferred );
	}

	// Use the signed path nearest the intended half-turn around the
	// local elevation axis. A moving reference can cross 180 degrees
	// as a raised hand gives way to a stride. Choosing the shortest
	// arc separately at each tick would reverse the whole blend.
	static FQuat turn( FQuat start, FQuat finish, FVector elevation, double u ) {
		if ( u <= 0. )
			return start;
		if ( u >= 1. )
			return finish;
		auto q = start.Inverse() * finish;
		const FVector v( q.X, q.Y, q.Z );
		if ( q.W + ( v | elevation ) < 0. )
			q = q * -1.;
		return start * FQuat::MakeFromRotationVector( q.ToRotationVector() * u );
	}

	static double axialAngle( FVector axis, FQuat elbow ) {
		const FVector vector( elbow.X, elbow.Y, elbow.Z );
		return 2. * std::atan2( ( vector | axis ) * ( elbow.W < 0. ? -1. : 1. ), std::abs( elbow.W ) );
	}

	// The carried object fixes an axis in the local hand. Removing the
	// existing axial twist before projecting the goal avoids allocating
	// roll twice. The signed limit is the preferred side of a half-turn.
	static void align( FVector bindAxis, FVector forearm, FQuat& relative, FQuat& hand, double influence,
					   double preferredRad = -1.49 ) {
		if ( influence <= 0. )
			return;
		const double now = axialAngle( forearm, relative );
		const auto desired = FQuat( forearm, now ).RotateVector( hand.RotateVector( bindAxis ) );
		const auto flat = desired - forearm * ( desired | forearm );
		const double cosine = bindAxis | flat;
		const double sine = simd_dot( forearm.xyz(), simd_cross( bindAxis.xyz(), flat.xyz() ) );
		// Across the opposite arc either sign yields the same projection.
		// Fade to the anatomically preferred branch before that ambiguity.
		const double oppose = FMath::SmoothStep( -.14, .38, -cosine );
		// Limit sensitivity as the projection vanishes. A hard floor
		// on the cosine gave a visible rate change on a rising hand.
		const double radius = std::hypot( .30, std::max( 0., cosine ) );
		const double free = std::abs( preferredRad ) * std::tanh( sine / radius );
		const double target = std::lerp( free, preferredRad, oppose );
		const FQuat share( forearm, ( target - now ) * influence );
		relative = relative * share;
		hand = share.Inverse() * hand;
		const auto direct = FQuat::FindBetweenVectors( bindAxis, hand.RotateVector( bindAxis ) );
		hand = FQuat::Slerp( hand, direct, influence );
	}

	// The mounted face follows the radius. Set only its absolute axial
	// angle. The elbow hinge and both sockets retain their solved points.
	static void mounted( FVector axis, FQuat& relative, double desiredRad, double influence ) {
		const double now = axialAngle( axis, relative );
		relative = ( relative * FQuat( axis, ( desiredRad - now ) * influence ) ).GetNormalized();
	}

	FQuat orient( FQuat hand, FVector bindAxis, FVector forearm, double demand ) const {
		if ( demand <= 0. )
			return hand;
		const auto axis = hand.RotateVector( bindAxis );
		const double angle = std::acos( std::clamp( axis | forearm, -1., 1. ) );
		if ( angle <= softRad )
			return hand;
		// Reduce only the swing left after the elbow solve. The tangent
		// is continuous at engagement. Twist still belongs to the radius.
		const double swing = softRad + travelRad * std::tanh( ( angle - softRad ) / travelRad );
		const auto follow = FQuat::FindBetweenNormals( axis, forearm );
		return FQuat::Slerp( FQuat::Identity, follow, demand * ( 1. - swing / angle ) ) * hand;
	}
};
} // namespace orra
