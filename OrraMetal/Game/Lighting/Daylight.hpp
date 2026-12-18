#pragma once
#include "Game/City/Exposure.hpp"
#include "Game/Lighting/Channel.hpp"
#include "Game/Graphs/Generated/DirectSky.hpp"
#include "Resources/Generated/SkyResponse.hpp"

namespace orra::lighting {
// The directional source uses the unsheltered sky. Local occlusion belongs
// to each light path. The camera response is independent of the light level
// used by the simulation, so a user exposure change cannot move the sun.
using Calibration = resources::SkyResponse::Data;
struct Daylight {
	V4 source{}, climate{}, direct{}, weather{};
	float exposure = 0.f;
	Discharge discharge{};
	Daylight() = default;
	explicit Daylight( const weather::Climate& air,
					   const Calibration& data = resources::SkyResponse::Exterior.data )
		: discharge( air ) {
		const float flux = air.precipitation();
		const auto response = graph::DirectSky::evaluate(
			{ air.daylight, air.lightDirection.z, flux, air.fog, data.moon, data.lowSun, data.highSun,
			  data.cloudLoss, data.wetCover, data.hazeCover, data.dayCompensation, data.zenithCompensation } );
		source = simd_make_float4( air.lightDirection, flux );
		climate = { air.daylight, air.fog, air.wetness, air.snowCover };
		weather = { air.windMps.x, air.windMps.y, air.sleet, air.snow };
		direct = simd_make_float4( response.direct, response.cloud );
		exposure = response.exposure;
	}
	bool matches( const weather::Climate& a ) const {
		return discharge.matches( a ) &&
			   simd_equal( source, simd_make_float4( a.lightDirection, a.precipitation() ) ) &&
			   simd_equal( climate, V4{ a.daylight, a.fog, a.wetness, a.snowCover } ) &&
			   simd_equal( weather, V4{ a.windMps.x, a.windMps.y, a.sleet, a.snow } );
	}
};
} // namespace orra::lighting
