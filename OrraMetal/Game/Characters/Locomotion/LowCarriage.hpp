#pragma once
#include "OrraSpine.h"
#include "Game/Characters/Locomotion/LowPace.hpp"
#include "Resources/Generated/NellLow.hpp"
#include <algorithm>
#include <cmath>

namespace orra::gesture {
// Sample by compression, so a reversal or a low lintel can stop anywhere.
// The supporting leg, travel direction and approach velocity are common
// to the shin, torso and arm paths. No gesture clock advances on a draw.
struct LowCarriage {
	using Curve = resources::NellLow::Data;
	using Shape = TravellingPose::Shape;
	TravellingPose gait;
	static constexpr unsigned end = resources::NellLow::all.size() - 1;
	static_assert( end == 120 );
	unsigned at{};
	double between{}, weight{}, pace{}, lateral{}, bearing{}, exchange{}, rate{}, stop{};
	double armSupport{}, passingArm{}, reachSide{}, release{}, rising{};
	static constexpr double transfer = .86;

	// Let the postural controller take the weight while the arms open.
	// Maya already carries the amplitude of each rotation through depth.
	float upperShare() const { return FMath::SmoothStep( 0.f, 1.f, float( weight + .89 * release ) ); }

	static double neckShare( float amount, float speed ) {
		const double u = std::clamp( double( amount ), 0., 1. ) * end;
		const unsigned i = std::min( unsigned( u ), end - 1 );
		const auto& rows = resources::NellLow::all;
		return std::lerp( double( rows[i].data.neckShare ), double( rows[i + 1].data.neckShare ), u - i ) -
			   TravellingPose( speed, amount )( &Shape::neckRelease );
	}

	double clavicle( double s ) const {
		const double travel = held( &Curve::clavicleDeg, .89 ) - gait( &Shape::collarDeg );
		return travel * ( 1. - .23 * s * reachSide );
	}

	double value( float Curve::* member ) const {
		const auto& rows = resources::NellLow::all;
		return std::lerp( double( rows[at].data.*member ), double( rows[at + 1].data.*member ), between );
	}

	LowCarriage( float amount, float speed, FVector travel, double support, double stagger, double braking,
				 double fullDrive, double passing = 0., double following = 0., float paceCmS = 0.f )
		: gait( paceCmS, amount ) {
		weight = std::clamp( double( amount ), 0., 1. );
		const double sample = weight * end;
		at = std::min( unsigned( sample ), end - 1 );
		between = sample - at;
		// A running support travels farther than the deliberate step.
		// Normalize the entire exchange before resolving either shoulder.
		const double normal = std::max( { .001, fullDrive, double( travel.Size2D() ) } );
		pace = std::min( 1., travel.Size2D() / normal );
		lateral = std::clamp( travel.Y / normal, -1., 1. );
		// GroundCarriage's signed support is positive on the left.
		bearing = std::clamp( support / normal, -1., 1. );
		const double hold = 1. - pace;
		const double seatExchange = std::clamp( hold + transfer * bearing + .37 * stagger / normal, -1., 1. );

		// GroundCarriage has already moved the seat over the stance foot.
		// Apply only the remaining share of that transfer to the whole column.
		// Keep the held asymmetry and give the changing balance only the
		// fraction missing from the gait at this compression.
		const double remaining = 1. - std::min( 1., normal );
		exchange = std::lerp( hold, seatExchange, remaining );
		// Lead with the same shoulder as the low hand. The support change
		// carries the hips farther than the ribs during a travelling pass.
		reachSide = std::lerp( exchange, 1., .69 * pace );
		armSupport = bearing * remaining;
		passingArm = std::clamp( passing / normal, -1., 1. ) * remaining;
		rate = std::tanh( speed / 4.7 ) * std::min( 1., 5. * weight );
		stop = std::clamp( braking, 0., 1. ) * pace;
		// The planted leg initiates the rise. Curve time follows the
		// actual extension velocity and vanishes at rest or reversal.
		rising = std::clamp( following, 0., 1. );
		release = weight * ( 1. - weight ) * rising;
	}

	double held( float Curve::* member, double follow ) const {
		if ( release <= 0. )
			return value( member );
		const double u = ( weight + follow * release ) * end;
		const unsigned i = std::min( unsigned( u ), end - 1 );
		const auto& rows = resources::NellLow::all;
		return std::lerp( double( rows[i].data.*member ), double( rows[i + 1].data.*member ), u - i );
	}

	FVector offset() const {
		const double seat = value( &Curve::dropCm ) - gait( &Shape::riseCm );
		const double surge = value( &Curve::driveCm ) * pace;
		return { -value( &Curve::backCm ) - gait( &Shape::returnCm ) + .55 * surge - 1.8 * weight * stop,
				 -value( &Curve::shiftCm ) * exchange + 2.4 * weight * lateral,
				 -seat + surge - weight * ( 2.45 * stop + 1.6 * pace * bearing * bearing ) };
	}

	void turn( FRotator& pelvis, FRotator& chest, Orra::FTrunkPose& trunk ) const {
		const double hinge = value( &Curve::seatDeg );
		const double incline = held( &Curve::inclineDeg, .92 ) - gait( &Shape::sternumUpDeg ) +
							   pace * value( &Curve::strideDeg ) + 3.8 * rate * ( 1. - .6 * rising ) +
							   3.2 * stop * weight;
		const double screw = value( &Curve::windDeg ) * exchange;
		// In this frame the supporting left boot is at negative Y. Lean
		// into it from the low ribs. On a side step allow some of that
		// line to follow the travel. The pelvic rim counterbalances.
		const double tip = value( &Curve::bankDeg ) + gait( &Shape::unbankDeg );
		const double tilt = tip * ( reachSide - .43 * lateral );
		pelvis += FRotator( -hinge, .58 * screw, .34 * tip * exchange );
		// The belt, low back, floating ribs and sternum have independent
		// Maya tracks. FYardSpine already passes part of the sternum
		// rotation down each link. Subtract only that angular contribution
		// from the low pose, so its inherited step and inertia remain.
		const double lead = incline + gait( &Shape::sternumUpDeg ) - held( &Curve::inclineDeg, .92 );
		const double lumbar = held( &Curve::lumbarDeg, .35 ) - gait( &Shape::lumbarUpDeg ) + .26 * lead;
		const double ribs = held( &Curve::thoraxDeg, .81 ) - gait( &Shape::ribsUpDeg ) + .72 * lead;
		trunk.Lower += FRotator( std::lerp( hinge, incline, .36 ) - lumbar, -.13 * screw, .29 * tilt );
		trunk.Ribs += FRotator( std::lerp( lumbar, incline, .61 ) - ribs, -.25 * screw, .25 * tilt );
		chest += FRotator( -incline, -.70 * screw + 5. * weight * lateral, tilt );
	}

	void reach( int side, FRotator& arm, float& elbow ) const {
		const double s = side ? 1. : -1.;
		// The carried arm makes a wider counterbalance. Let the free
		// palm drop by the knee as the other forearm gathers higher.
		// A swing swaps the feet. It need not swap the tasks of the arms.
		// Let the free shoulder continue to reach as the back foot passes.
		const double share = side ? .12 : .5;
		const double lowSide = share * ( 1. - s * reachSide );
		const double stretch =
			std::lerp( held( &Curve::outerReachDeg, .75 ), held( &Curve::freeReachDeg, .75 ), lowSide );
		// The outside forearm finishes gathering as the foot comes
		// through. Let the reaching shoulder and the near elbow turn
		// over the support. Both phases come from the same footfall.
		const double outside = std::min( 0., s * lateral );
		const double follow = outside * outside * ( passingArm - armSupport );
		const double gather = std::clamp( lowSide - share * transfer * s * follow, 0., 1. );
		const double clear =
			std::lerp( held( &Curve::outerOpenDeg, .75 ), held( &Curve::openDeg, .75 ), gather );
		const double bend =
			std::lerp( held( &Curve::outerFoldDeg, .75 ), held( &Curve::freeFoldDeg, .75 ), gather );
		const double sweep = weight * armSupport * s;
		const double folding = weight * ( armSupport + follow ) * s;
		const double trail = weight * lateral * s;
		// Bend the counter arm later. Carry the low hand past the
		// supporting knee and leave room for a change of support.
		const double opening = clear + 2.3 * folding + ( side ? 1.5 : -4. ) * trail + 2.5 * rate;
		const double hang = rising * lowSide * value( &Curve::fallDeg );
		// Carry the arm on the rotating shoulder. As the ribs lift the
		// elbow comes through on its own arc over the opposite print.
		const double back = gait( side ? &Shape::farBackDeg : &Shape::freeBackDeg );
		const double lift = gait( side ? &Shape::farLiftDeg : &Shape::freeLiftDeg );
		const double pulse = gait( &Shape::swingDeg ) * s * bearing;
		arm += FRotator( stretch - back + pulse + hang + 4.2 * weight * pace - 5.6 * sweep + 4.2 * rate,
						 -s * ( 5.2 * weight + 4.8 * trail ), -s * opening );
		elbow += float( bend + lift + .55 * hang + 4.5 * folding + 3.1 * rate );
	}
};
} // namespace orra::gesture
