#pragma once
#include "Game/Physics/Gust.h"
#include "Resources/Generated/GustFlow.hpp"
#include <algorithm>
#include <numbers>

namespace orra::physics::air_motion {
inline constexpr const auto& law = resources::GustFlow::Street.data;
static_assert( law.travel >= 0 && law.travel <= 1 && law.timeS > 0 && law.responseMm > 0 &&
			   law.referenceMps > 0 && law.xCm >= 0 && law.yCm >= 0 && law.fineCm >= 0 );
constexpr V3 sideways{ .01f * law.xyRadM, .01f * law.yxRadM, .01f * law.fineYRadM };
constexpr V3 height{ .01f * law.xzRadM, .01f * law.yzRadM, .01f * law.fineZRadM };
constexpr V3 intensity{ law.xCm, law.yCm, law.fineCm };
constexpr float marginCm = law.xCm + law.yCm + law.fineCm;
static_assert( marginCm < 50.f );
struct Flow {
	simd_double2 advectCm{};
	double amplitude{}, target{};
	V2 windCmps{};
	void condition( V3 windMps, float storm, bool birth ) {
		target = std::min( 1., double( simd_length( windMps.xy ) / law.referenceMps ) ) * storm;
		if ( birth ) {
			amplitude = target;
			advectCm = {};
		}
		windCmps = ( 100.f * law.travel ) * windMps.xy;
	}
	void advance( double seconds ) {
		advectCm += simd_double2{ windCmps.x, windCmps.y } * seconds;
		amplitude += ( target - amplitude ) * -std::expm1( -seconds / law.timeS );
	}
	Domain relative( V3 origin ) const {
		const simd_double2 d = simd_double2{ origin.x, origin.y } - advectCm;
		V4 phase{ 0.f, 0.f, 0.f, law.responseMm };
		for ( int i = 0; i < 3; ++i )
			phase[i] = float(
				std::remainder( double( sideways[i] ) * d[( i + 1 ) % 2] + double( height[i] ) * origin.z,
								2. * std::numbers::pi ) );
		return { phase,
				 simd_make_float4( intensity * float( amplitude ), 0.f ),
				 simd_make_float4( intensity * float( ( target - amplitude ) / law.timeS ), 0.f ),
				 simd_make_float4( -sideways * windCmps.yxy, 0.f ),
				 simd_make_float4( sideways, 0.f ),
				 simd_make_float4( height, 0.f ) };
	}
};
static_assert( sizeof( History ) == 192 );
} // namespace orra::physics::air_motion
