#include "Game/Combat/CombatPose.hpp"
#include "Game/Characters/Garments/ArmReach.hpp"
#include <cassert>
#include <cstdio>

using namespace orra;
using namespace orra::combat;
namespace {
void projection( double bound ) {
	const FVector axis( 0, 0, 1 ), mount( .8, 0, .6 );
	auto previous = FQuat::Identity;
	for ( int i = -72; i <= 72; i++ ) {
		auto orient = FQuat( FVector( 0, 1, 0 ), i * .024 ) * FQuat( axis, i * .06 );
		const auto target = orient.RotateVector( mount );
		auto upper = FQuat( axis, .31 );
		auto hand = upper.Inverse() * orient;
		ArmReach::align( mount, axis, upper, hand, 1., bound, ArmReach::Demand::Travel );
		assert( ( ( upper * hand ).RotateVector( mount ) - target ).Size() < .000001 );
		assert( ( upper.RotateVector( axis ) - axis ).Size() < .000001 );
		assert( std::abs( ArmReach::axialAngle( axis, upper ) ) <= std::abs( bound ) );
		if ( i > -72 )
			assert( ( upper * previous.Inverse() ).ToRotationVector().Size() < .09 );
		previous = upper;
	}
}
void entry( Command c ) {
	constexpr Admission gate{ true, true, true, 0, 1, 1, 1, 1 };
	using namespace orra::combat;
	Sequence s;
	const auto steps = plan( c );
	for ( int t = 1; t < steps.end; ++t ) {
		s.step( {}, t == 1 ? c : Command::None, gate );
		const auto& data = s.trajectory();
		auto v = pose( s );
		assert( v.armWeight( 0 ) <= v.armWeight( 1 ) );
		const auto loaded = withGuard( v, .07f, .16f );
		assert( loaded.armWeight( 0 ) >= v.armWeight( 0 ) - .000001f );
		assert( loaded.armWeight( 0 ) <= 1.00001f );
		if ( t <= int( data.freeLagTicks ) )
			assert( v.armWeight( 0 ) == 0 );
		if ( s.sample().active() ) {
			assert( v.armWeight( 1 ) == 1.f );
			assert( std::abs( v.armWeight( 0 ) - data.freeReach ) < .000001f );
		}
		if ( !data.swingCm )
			assert( data.openDeg == 0 && simd_length_squared( data.plantCm ) == 0 );
	}
}
} // namespace
int main() {
	for ( auto key : { Command::Cut, Command::BackCut, Command::Sweep, Command::Lunge, Command::Point } )
		entry( key );
	for ( double sign : { -1., 1. } )
		projection( 1.49 * sign );
	std::puts( "Both travel roll signs, arm weighting, contact and hold transitions passed." );
}
