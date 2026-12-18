#pragma once
#include "CoreMinimal.h"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Core/EngineBindings.hpp"

namespace orra::gesture {
// A committed pose, independent of actor heading, bank and rib rotation.
// Links are parent-relative, ordered shoulder, elbow, wrist. The caller
// owns validity across a cut or a change of hand task.
struct ArmPass {
	FQuat q[3]{};

	static ArmPass read( const auto& bones, int side ) {
		auto spin = [&]( int i ) {
			const auto s = simd_quaternion( bones[i] ).vector;
			return FQuat( s.x, s.y, s.z, s.w ).GetNormalized();
		};
		ArmPass frame{};
		auto parent = spin( 1 );
		for ( int i = 0; i != 3; ++i ) {
			const auto link = spin( 3 + side * 3 + i );
			frame.q[i] = parent.Inverse() * link;
			parent = link;
		}
		return frame;
	}

	// Right increments. At a constant rate b = a * exp(rate * dt).
	// q and -q encode the same orientation, including at an axis cut.
	static FVector offset( FQuat a, FQuat b ) {
		auto turn = a.Inverse() * b;
		if ( turn.W < 0. )
			turn = turn * -1.;
		return turn.ToRotationVector();
	}
	FVector velocity( const ArmPass& previous, int i ) const {
		return offset( previous.q[i], q[i] ) * double( SimulationHz );
	}
};
} // namespace orra::gesture
