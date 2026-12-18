#pragma once
#include "Game/Characters/Nell/Rig.hpp"
#include <cstdio>
namespace orra::combat {
// Read only after the owner commits this step. The profile log never
// produces an effect and a displayed frame cannot replay a transfer.
constexpr const char* guardName( Guard result ) noexcept {
	using enum Guard;
	switch ( result ) {
		case Open:
			return "open";
		case Covered:
			return "covered";
		case Blocked:
			return "blocked";
		case Broken:
			return "broken";
		case Turned:
			return "turned";
	}
	return "invalid";
}
inline void reportImpact( uint64_t sample, const Rig& rig ) {
	const auto guard = rig.guardImpact();
	if ( !guard.serial && !rig.injuryEvents().size() )
		return;
	auto report = [&]( uint64_t serial, uint8_t site, V3 impulse, V3 point, uint32_t lost, Guard result,
					   float load, bool broken, bool held, float fraction ) {
		const auto at = rig.position;
		std::printf( "Defender step %llu serial %llu site %u guard %u load %.6f broken %d lost %u life %u "
					 "impulseNs %.5f %.5f %.5f worldCm %.4f %.4f %.4f rootCm %.4f %.4f %.4f speedCmps %.4f "
					 "outcome %s held %d fraction %.8f\n",
					 (unsigned long long)sample, (unsigned long long)serial, unsigned( site ),
					 unsigned( result ), load, int( broken ), lost, rig.injuries().vitals().life, impulse.x,
					 impulse.y, impulse.z, point.x, point.y, point.z, at.x, at.y, at.z, rig.speed,
					 guardName( result ), int( held ), fraction );
	};
	if ( guard.serial )
		report( guard.serial, guard.site, guard.impulseNs, guard.pointCm, 0, Guard::Turned, guard.load,
				guard.broken, false, guard.fraction );
	for ( const auto& e : rig.injuryEvents() ) {
		const auto& outcome = e.response.outcome;
		report( e.hit.serial, e.hit.site.part, e.response.transfer.impulseNs, e.hit.contact.pointCm,
				outcome.lost, outcome.guard, 0, outcome.guard == Guard::Broken, e.hit.guarded,
				e.hit.contact.fraction );
	}
}
} // namespace orra::combat
