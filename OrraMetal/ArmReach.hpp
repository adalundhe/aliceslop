#pragma once
#include "CoreMinimal.h"
#include <span>
#include "Resources/Generated/CarriedReach.hpp"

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

	// The held line anchors two points, leaving one rotation about the
	// line itself. Share the remaining bend with the elbow orbit. Both
	// circles are in the present skeleton frame, before finger transport.
	struct Mount {
		FVector axis, offset, radial;
		double side;
	};
	using Coupling = resources::CarriedReach::Data;
	static constexpr bool valid( const Coupling& p ) {
		return p.softRad > 0 && p.softRad < 1.2f && p.fullRad > p.softRad && p.fullRad <= 1.55f &&
			   p.rollRad >= 0 && p.opposeRad >= 0 && p.biasRad >= 0 &&
			   p.rollRad + 2 * p.opposeRad + p.biasRad < 1.1f && p.guideRad >= 0 && p.guideRad < .67f &&
			   p.spanTurnRad >= 0.f && p.spanTurnRad < .82f && p.flightClearRad >= 0.f &&
			   p.flightClearRad < .32f && p.flightTrailRad >= 0.f && p.flightTrailRad < .22f &&
			   p.flightSettleRad >= 0.f && p.flightSettleRad < .27f && p.flightSweepRad >= 0.f &&
			   p.flightSweepRad < .39f && p.flightFoldRad >= 0.f && p.flightFoldRad < .55f;
	}

	// A carried span follows a wider arc than an empty hand. Transport
	// the elbow guide with that arm in the moving shoulder frame. Only a
	// folded elbow has room to turn separately about the line to the wrist.
	// The original arm solver still owns the radius and the binding.
	struct Arc {
		FVector hand, pole;
	};
	static Arc carry( Arc aim, FVector direction, double side, double grip, double exchange,
					  const Coupling& p ) {
		if ( !( grip > 0. ) )
			return aim;
		// This is the moving target. Its owner already blends direction,
		// bend plane and reach on the way in and out. A second open/close
		// weight here would redirect the wrist during the receiving step.
		const double radius = aim.hand.Size();
		if ( radius < 1.e-6 )
			return aim;
		const auto line = aim.hand / radius;
		const double retreat = std::max( 0., -direction.X );
		const double reserve = p.flightClearRad * ( 1. + .36 * retreat );
		const auto lag = direction * ( p.flightTrailRad * exchange );
		const FVector bias =
			FVector( 0., side * reserve, .5 * p.flightClearRad * retreat - p.flightSettleRad * exchange ) - lag;
		const auto across = simd_cross( line.xyz(), bias.xyz() ) * grip;
		const auto tilt = FQuat::MakeFromRotationVector( { across.x, across.y, across.z } );
		const auto sweep = FQuat( { 0., 0., 1. }, side * grip * p.flightSweepRad * direction.X * direction.X );
		const auto turn = sweep * tilt;
		const double fold = 1. - FMath::SmoothStep( 34., 48., radius );
		const FQuat elbow( line, -side * grip * p.flightFoldRad * fold );
		return { turn.RotateVector( aim.hand ), turn.RotateVector( elbow.RotateVector( aim.pole ) ) };
	}

	// Keep the projected span outboard. Pressure on the mobile panels is
	// resolved on the garment with the final hand and trim positions.
	static FQuat carriage( FVector shoulder, FVector wrist, FVector span, double side, double amount,
						   const Coupling& p ) {
		const auto chord = shoulder - wrist;
		if ( !( amount > 0. ) || chord.SizeSquared() < 1.e-8 || span.IsNearlyZero() )
			return FQuat::Identity;
		const double inward = 1. - FMath::SmoothStep( -.57, .26, side * span.GetSafeNormal().Y );
		return FQuat( chord.GetSafeNormal(), side * amount * p.spanTurnRad * inward );
	}

	static Pose around( const Pose& in, const Mount& mount, const Coupling& p, double weight ) {
		if ( weight <= 0 )
			return in;
		const auto distal = in.hand.RotateVector( mount.radial );
		const auto lower = in.tip - in.bend, upper = in.bend - in.root;
		const auto fore = lower.GetSafeNormal();
		const double parallel = std::clamp( distal | fore, -1., 1. );
		if ( parallel >= std::cos( p.softRad ) )
			return in;
		const double share =
			weight * FMath::SmoothStep( double( p.softRad ), double( p.fullRad ), std::acos( parallel ) );
		const auto aim = in.hand.RotateVector( mount.axis );
		const auto offset = in.hand.RotateVector( mount.offset );
		// At alignment the projected plane can disappear. These signed
		// projections have no branch or normalisation at that singularity.
		auto sine = []( FVector n, FVector a, FVector b ) {
			return simd_dot( n.xyz(), simd_cross( a.xyz(), b.xyz() ) );
		};
		const double c = parallel - ( distal | aim ) * ( fore | aim );
		const double s = sine( aim, distal, fore );
		double pivot = share * ( p.biasRad * s - mount.side * ( p.rollRad + p.opposeRad * ( 1. - c ) ) );
		const double a = upper.Size(), b = lower.Size(), length = ( in.tip - in.root ).Size();
		// The arc bounds the displacement of either endpoint. Fade the
		// remaining turn before either limit of the two-link reach.
		const double room = std::min( length - std::abs( a - b ), a + b - length );
		if ( room <= 1.e-5 || length < 1.e-5 )
			return in;
		const double arc = std::abs( pivot ) * ( offset - aim * ( offset | aim ) ).Size();
		const double start = .84 * room;
		if ( arc > start )
			pivot *= ( start + .14 * room * std::tanh( ( arc - start ) / ( .14 * room ) ) ) / arc;
		const FQuat swivel( aim, pivot );
		const auto hand = swivel * in.hand;
		const auto tip = in.tip + offset - swivel.RotateVector( offset );
		const auto old = ( in.tip - in.root ) / length;
		const double distance = ( tip - in.root ).Size();
		const auto line = ( tip - in.root ) / distance;
		const auto pole = FQuat::FindBetweenNormals( old, line )
							  .RotateVector( ( upper - old * ( upper | old ) ).GetSafeNormal() );
		const auto toward = hand.RotateVector( mount.radial );
		const double orbit = share * p.guideRad * sine( line, -pole, toward );
		const double mid = ( a * a - b * b + distance * distance ) / ( 2. * distance );
		const auto bend =
			in.root + line * mid +
			FQuat( line, orbit ).RotateVector( pole ) * std::sqrt( std::max( 0., a * a - mid * mid ) );
		return { in.root,
				 bend,
				 tip,
				 FQuat::FindBetweenVectors( upper, bend - in.root ) * in.upper,
				 FQuat::FindBetweenVectors( lower, tip - bend ) * in.fore,
				 hand };
	}

	// Combine displacements from the same wrist in centimetres. Only
	// parallel, same-direction motion can be assigned twice. Retain the
	// perpendicular clearance and any support already carrying a load.
	static FVector combine( FVector cover, FVector drive, double supported ) {
		const auto path = cover + drive;
		const double shared = cover | drive;
		if ( shared <= 0. || supported >= 1. )
			return path;
		// For positive overlap, |a + b|² >= 4(a · b). The removed share
		// is therefore bounded at a quarter and vanishes at either end.
		return path - drive * ( ( 1. - supported ) * shared / path.SizeSquared() );
	}

	// Resolve the pole in the plane of the requested reach. Carry that
	// plane to the current shoulder-to-wrist line instead of reprojecting
	// the same hint through a near-parallel wrist on every sample.
	static FVector guide( FVector axis, FVector elbow, FVector aim, FVector hint, double weight ) {
		if ( weight <= 0. )
			return elbow;
		aim = aim.GetSafeNormal( 1.e-8, axis );
		const auto target = hint.GetSafeNormal();
		const auto plane = target - aim * ( target | aim );
		const double span = plane.Size();
		if ( span < 1.e-8 )
			return elbow;
		const auto turn = FQuat::FindBetweenNormals( aim, axis );
		const auto goal = turn.RotateVector( plane / span );
		const double alignment = goal | elbow;
		const double strength = FMath::SmoothStep( 0., .45, span ) *
								FMath::SmoothStep( -.975, -.5, alignment ) *
								FMath::SmoothStep( -.999, -.73, aim | axis );
		const auto lateral = simd_dot( axis.xyz(), simd_cross( elbow.xyz(), goal.xyz() ) );
		return FQuat( axis, weight * strength * std::atan2( lateral, alignment ) ).RotateVector( elbow );
	}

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
	enum class Demand : uint8_t { Contact, Travel };
	static void align( FVector bindAxis, FVector forearm, FQuat& relative, FQuat& hand, double influence,
					   double preferredRad = -1.49, Demand demand = Demand::Contact ) {
		if ( influence <= 0. )
			return;
		const double now = axialAngle( forearm, relative );
		const auto desired = FQuat( forearm, now ).RotateVector( hand.RotateVector( bindAxis ) );
		const auto flat = desired - forearm * ( desired | forearm );
		const double cosine = bindAxis | flat;
		const double sine = simd_dot( forearm.xyz(), simd_cross( bindAxis.xyz(), flat.xyz() ) );
		double target;
		if ( demand == Demand::Travel ) {
			// A moving forearm has no fixed support normal. The first
			// harmonic of the projection remains continuous even at a
			// vanishing radius. Since cosine² + sine² <= 1, the maximum
			// share is .34 + hypot(.34,.55) < 1 of either signed limit.
			target = .34 * preferredRad * ( 1. - cosine ) + .55 * std::abs( preferredRad ) * sine;
		} else {
			// A supported axis retains the preferred side of a half turn.
			const double oppose = FMath::SmoothStep( -.14, .38, -cosine );
			const double radius = std::hypot( .30, std::max( 0., cosine ) );
			const double free = std::abs( preferredRad ) * std::tanh( sine / radius );
			target = std::lerp( free, preferredRad, oppose );
		}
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

	// Reach a material point carried by a hand. The endpoint is offset
	// from the wrist, so the second segment is elbow to point. Preserve
	// the chosen wrist bend while the radius and palm rotate together.
	static Pose locate( const Pose& in, FVector offset, FVector target ) {
		const auto now = in.tip + in.hand.RotateVector( offset );
		const auto shift = target - now;
		if ( shift.SizeSquared() < 1.e-10 )
			return in;
		const auto upper = in.bend - in.root, reach = now - in.bend;
		const double a = upper.Size(), b = reach.Size();
		const auto radial = now - in.root;
		if ( a < .01 || b < .01 || radial.SizeSquared() < 1.e-8 )
			return in;
		const auto start = radial.GetSafeNormal();
		const auto path = target - in.root;
		const auto ray = path.GetSafeNormal( 1.e-8, start );
		const double distance = std::clamp( path.Size(), std::abs( a - b ) + .001, a + b - .001 );
		const double mid = ( a * a - b * b + distance * distance ) / ( 2. * distance );
		const auto axis = FQuat::FindBetweenNormals( start, ray );
		const auto outside = std::abs( ray.Y ) > .95 ? FVector( 0, 0, -1 ) : FVector( 0, 1, 0 );
		const auto fallback = ( outside - ray * ( ray | outside ) ).GetSafeNormal();
		const auto pole =
			axis.RotateVector( upper - start * ( start | upper ) ).GetSafeNormal( 1.e-9, fallback );
		const auto joint = in.root + ray * mid + pole * std::sqrt( std::max( 0., a * a - mid * mid ) );
		const auto carry = FQuat::FindBetweenVectors( reach, in.root + ray * distance - joint );
		return { in.root,
				 joint,
				 joint + carry.RotateVector( in.tip - in.bend ),
				 FQuat::FindBetweenVectors( upper, joint - in.root ) * in.upper,
				 carry * in.fore,
				 carry * in.hand };
	}

	// The rigid part of a reacting arm must travel around a moving
	// body surface. Work in the surface frame, after sharing the wrist
	// twist and before publishing either segment. Hair and loose
	// textile do not contribute to the exclusion surface.
	struct Ovoid {
		FVector centre;
		FQuat rotation;
		FVector radii;
	};
	struct Sleeve {
		double elbow, cuff, knuckle;
		double palmLength;
	};
	static Pose clearBody( Pose pose, const Ovoid& body, const Sleeve& arm ) {
		const auto frame = body.rotation.Inverse();
		constexpr double easeCm = .4;
		for ( int pass = 0; pass < 5; ++pass ) {
			const auto wrist = frame.RotateVector( pose.tip - body.centre );
			const auto elbow = frame.RotateVector( pose.bend - body.centre );
			const auto fore = wrist - elbow;
			const double length = fore.Size();
			if ( length < .01 )
				break;
			double correction = -easeCm, fraction = 1.;
			FVector normal{};
			// Find the closest point on the tapered interval in
			// normalized coordinates. Interpolate the point back on
			// the original interval so the arm lever stays in cm.
			auto interval = [&]( FVector a, FVector b, double ra, double rb, double ta, double tb ) {
				auto scale = [&]( FVector p, double r ) {
					return FVector( p.X / ( body.radii.X + r ), p.Y / ( body.radii.Y + r ),
									p.Z / ( body.radii.Z + r ) );
				};
				const auto start = scale( a, ra ), line = scale( b, rb ) - start;
				const double u = std::clamp( -( start | line ) / std::max( 1.e-10, line.SizeSquared() ),
											 0., 1. );
				const auto mean = ( body.radii.X + body.radii.Y + body.radii.Z ) / 3.;
				const auto t = u * ( mean + ra ) / ( mean + std::lerp( rb, ra, u ) );
				const auto radius = std::lerp( ra, rb, t );
				const auto at = scale( a + ( b - a ) * t, radius );
				const auto gradient = scale( at, radius );
				const auto depth = ( 1. - at.Size() ) * ( mean + radius );
				if ( depth > correction ) {
					correction = depth;
					fraction = std::lerp( ta, tb, t );
					normal = gradient.GetSafeNormal( 1.e-12, FVector( 0, 0, 1 ) );
				}
			};
			interval( elbow, wrist, arm.elbow, arm.cuff, 0., 1. );
			const double reach = arm.palmLength / length;
			interval( wrist, wrist + fore * reach, arm.cuff, arm.knuckle, 1., 1. + reach );
			if ( correction <= -easeCm )
				break;
			// Ease into contact without a velocity jump at first touch.
			if ( correction < easeCm )
				correction = ( correction + easeCm ) * ( correction + easeCm ) / ( 4. * easeCm );
			// Reduce the gain close to the elbow where moving the
			// endpoint has little authority over the contact patch.
			const double step = correction / std::max( .65, fraction );
			pose = locate( pose, {}, pose.tip + body.rotation.RotateVector( normal ) * step );
		}
		return pose;
	}

	// A contact pad starts collecting load over the last pad radius.
	// Match value and slope both where the reach is free and at full
	// pressure. Leave both tangent coordinates and wrist swing alone.
	struct Plane {
		FVector normal;
		double level;
	};
	static Pose support( const Pose& in, FVector offset, const Plane& surface, double radius ) {
		const auto site = in.tip + in.hand.RotateVector( offset );
		const double height = ( site | surface.normal ) - surface.level;
		if ( height >= 2. * radius )
			return in;
		const double rise = height <= 0.
								? radius - height
								: ( 2. * radius - height ) * ( 2. * radius - height ) / ( 4. * radius );
		return locate( in, offset, site + surface.normal * rise );
	}

	// An unloaded wrist can follow its forearm once the extremity
	// has room to rotate. At radius r a turn theta displaces any
	// marker by at most r*theta. Smoothstep(x/1.25) <= .9*x.
	// The caller supplies the actual rise from the contact plane.
	static FQuat released( FQuat planted, FQuat free, double riseCm, double radiusCm ) {
		if ( riseCm <= 0. )
			return planted;
		const double angle = 2. * std::acos( std::clamp( std::abs( planted | free ), 0., 1. ) );
		if ( radiusCm * angle <= 1.e-8 )
			return free;
		return FQuat::Slerp( planted, free, FMath::SmoothStep( 0., 1.25 * angle * radiusCm, riseCm ) );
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
