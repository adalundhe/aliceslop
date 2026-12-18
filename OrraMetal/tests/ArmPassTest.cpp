#include "Game/Characters/Garments/ArmPass.hpp"
#include <cassert>
using orra::gesture::ArmPass;
static simd_float4x4 spin( FQuat q ) {
	return simd_matrix4x4(
		simd_quaternion( simd_float4{ float( q.X ), float( q.Y ), float( q.Z ), float( q.W ) } ) );
}
int main() {
	simd_float4x4 p[18]{};
	auto pose = [&]( double yaw, double flex ) {
		FQuat chest( FVector( 0, 0, 1 ), yaw );
		p[1] = spin( chest );
		for ( int side = 0; side != 2; ++side ) {
			const auto a = chest * FQuat( FVector( 1, 0, 0 ), .67 );
			const auto b =
				a * FQuat( FVector( 0, 0, 1 ), .45 ) * FQuat( FVector( 0, 1, 0 ), side ? flex : -flex );
			p[3 + side * 3] = spin( a );
			p[4 + side * 3] = spin( b );
			p[5 + side * 3] = spin( b * FQuat( FVector( 1, 0, 0 ), -.44 ) );
		}
	};
	for ( int side = 0; side != 2; ++side ) {
		pose( 2.64, .55 );
		auto before = ArmPass::read( p, side );
		pose( -2.06, .57 );
		auto after = ArmPass::read( p, side );
		for ( int i = 0; i != 3; ++i ) {
			const auto expected = FVector( 0, i == 1 ? ( side ? 2.4 : -2.4 ) : 0, 0 );
			assert( ( after.velocity( before, i ) - expected ).Size() < .0002 );
			after.q[i] = after.q[i] * -1.;
			assert( ( after.velocity( before, i ) - expected ).Size() < .0002 );
			const auto step =
				FQuat::MakeFromRotationVector( after.velocity( before, i ) / double( orra::SimulationHz ) );
			assert( ArmPass::offset( before.q[i] * step, after.q[i] ).Size() < 1.e-8 );
		}
	}
}
