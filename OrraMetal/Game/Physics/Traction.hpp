#pragma once
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Physics/Rigid/Gravity.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Graphs/Generated/SupportGrip.hpp"
#include "Resources/Generated/Footing.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace orra::physics::traction {
using Coefficients = graph::SupportGrip::Outputs;
using Law = resources::Footing::Data;
inline bool valid( const Law& a ) {
	return a.hold >= a.slide && a.hold <= 4.f && a.slide >= 0 && a.wetRatio >= 0 && a.wetRatio <= 2.f &&
		   a.snowRatio >= 0 && a.snowRatio <= 2.f && a.peakWeight >= 1 && a.peakWeight <= 12.f;
}
inline Coefficients unlocated( const Law& law, float wet, float snow ) {
	return graph::SupportGrip::evaluate( { law.hold, law.slide, law.wetRatio, law.snowRatio, wet, snow } );
}
// Hold and slide share one resolved normal budget. Existing slip cannot
// purchase the larger static reaction to stop in a single interval.
template <class T> inline T allowed( T demand, T normal, Coefficients grip, bool sliding ) {
	if ( !sliding && demand <= normal * T( grip.stick ) )
		return demand;
	return std::min( demand, normal * T( grip.slip ) );
}
struct Contact {
	uint64_t receiver{};
	float ratio = 1.f;
	bool valid() const { return receiver && ratio >= 0 && ratio <= 4; }
};
struct Pair {
	Contact foot[2]{};
	unsigned mask() const { return unsigned( !!foot[0].receiver ) | unsigned( !!foot[1].receiver ) << 1; }
	// Two contacts divide one weight budget. Never transfer a sole
	// coefficient to the wrist, clothing or an unlocated foot.
	float ratio( unsigned supports, float fallback ) const {
		const unsigned bits = supports & 3;
		float total = 0;
		unsigned n = 0;
		for ( unsigned j : { 0u, 1u } )
			if ( bits & ( 1u << j ) ) {
				total += foot[j].receiver ? foot[j].ratio : fallback;
				++n;
			}
		return n ? total / float( n ) : fallback;
	}
};
struct Stamp {
	Entity wearer;
	V3 rootCm{};
	float yaw{};
	Pair purchase{};
	bool present() const { return purchase.mask() != 0u; }
};
struct Interval {
	Stamp next{};
	Pair active{};
};
enum class Fault { Data, Pose };
struct Placement {
	Entity owner;
	V3 rootCm;
	float yaw;
};
inline bool matches( const Stamp& s, const Placement& p ) {
	return s.wearer && s.wearer == p.owner && simd_all( s.rootCm == p.rootCm ) && s.yaw == p.yaw;
}

struct Drive {
	Coefficients grip{};
	float peakWeight = 0;
	bool sliding = false, used = false;
	Entity wearer{};
	Pair prior{};
	bool continuous( Entity id, const Pair& now ) const {
		if ( !used || !sliding || id != wearer )
			return false;
		for ( unsigned j : { 0u, 1u } )
			if ( now.foot[j].receiver && now.foot[j].receiver == prior.foot[j].receiver )
				return true;
		return false;
	}
	bool active() const { return peakWeight > 0; }
	// Existing actuator recruitment, effort and the force filter remain
	// in the movement owner. Only the resulting stance impulse is limited.
	// Both forecast and live use copies of the same contact state.
	template <class Vector>
	Vector transmit( Vector before, Vector goal, Vector& acceleration, bool snap, double load, double dt,
					 double ceiling ) {
		ORRA_MARK_MODULE_RAN( "Physics/Rigid/Gravity" );
		used = true;
		const Vector error = goal - before;
		Vector delta = snap ? error : acceleration * dt;
		const double normal = gravityCm * std::min( double( peakWeight ), load ) * dt;
		const double need = delta.Size2D();
		const double bound = std::min( allowed( need, normal, grip, sliding ), ceiling * dt );
		const bool limited = need > bound;
		// Unpaid overrun stays as existing velocity. At zero command a
		// sliding sole may brake but not accelerate or turn the body.
		const bool passive = goal.SizeSquared() == 0. && ( sliding || limited );
		if ( passive ) {
			const double speed = before.Size2D();
			const double stop = std::min( normal * grip.slip, ceiling * dt );
			sliding = speed > stop;
			if ( !sliding ) {
				acceleration = {};
				return goal;
			}
			const auto reaction = before * ( -stop / speed );
			acceleration = reaction * ( 1. / dt );
			return before + reaction;
		}
		sliding = limited;
		if ( sliding )
			delta = delta * ( bound / need );
		if ( snap && !sliding ) {
			acceleration = {};
			return goal;
		}
		if ( sliding )
			acceleration = delta * ( 1. / dt );
		return before + delta;
	}
};
} // namespace orra::physics::traction
