#pragma once
#include "Game/Physics/AirColumn.hpp"

namespace orra::physics::field {
struct Arrival {
	V3 relativeMps{};
	float radiusCm{}, dropsM2S{}, kgM2S{};
};
using Catchment = std::array<Arrival, rainBins.size()>;

// Count drop centres crossing a moving outward-facing area. Flux is an
// intensive rate, independent of optical samples, render cadence and area.
// A world obstruction stays fixed as the receiver moves through the wind.
template <class Blocked>
inline Catchment incident( const Column& column, V3 worldCm, V3 receiverMps, V3 outward,
						   const Blocked& blocked ) {
	if ( !( simd_length_squared( worldCm ) < 1.e16f && simd_length_squared( receiverMps ) < 1.e10f &&
			std::abs( simd_length_squared( outward ) - 1.f ) < .0005f ) )
		throw std::invalid_argument( "Bad precipitation receiver" );
	Catchment arrivals{};
	if ( !column.enabled )
		return arrivals;
	const auto gust = column.eddy.relative( worldCm );
	for ( unsigned i = 0; i < arrivals.size(); ++i ) {
		const auto& band = column.bands[i];
		if ( band.kind != FieldKind::Rain || !( band.numberPerM3 > 0 ) )
			continue;
		auto& result = arrivals[i];
		result.relativeMps = air_motion::incidentMps( gust, {}, band.velocityMps, band.radiusCm ) - receiverMps;
		result.radiusCm = band.radiusCm;
		const float approach = -simd_dot( outward, result.relativeMps );
		if ( !( approach > 0 ) )
			continue;
		// Respect the same local supply depth as the atmospheric volume.
		// A roof above that volume is checked separately at the receiver.
		const float speed = simd_length( band.velocityMps );
		const float sampleCm = 100.f * fall::sample.sideM;
		const auto base = air_motion::reference( gust, {}, band.radiusCm );
		const V3 upstream = worldCm + air_motion::displaced( gust, base, 100.f * band.velocityMps,
															 -sampleCm / ( 100.f * std::max( .00001f, speed ) ),
															 band.radiusCm );
		if ( blocked( upstream, worldCm ) )
			continue;
		result.dropsM2S = band.numberPerM3 * approach;
		result.kgM2S = result.dropsM2S * sphereKg( band.radiusCm, grain( FieldKind::Rain ).densityKgM3 );
	}
	return arrivals;
}
} // namespace orra::physics::field
