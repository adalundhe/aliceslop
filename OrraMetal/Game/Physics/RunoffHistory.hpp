#pragma once
#include "Game/Physics/RoofFlight.hpp"
#include "Game/Physics/FieldView.hpp"
#include "Game/Physics/ParticleExposure.h"
#include <vector>

namespace orra::physics::field {
// Previous positions belong to this view, in the coordinates and phase
// actually submitted. A paused interval does not create another release.
class RunoffHistory {
	struct Prior {
		V3 centre, trail;
		uint64_t id, serial;
		uint32_t seed;
		float age;
		unsigned lanes;
	};
	std::vector<Prior> history[2];
	unsigned page = 0;

public:
	RunoffHistory() {
		for ( auto& records : history )
			records.reserve( roof::Flights::capacity );
	}
	unsigned write( std::span<const roof::Parcel> parcels, V3 originCm, const Observer& camera,
					std::span<FieldBatch> dst ) {
		if ( dst.size() < parcels.size() || parcels.size() > roof::Flights::capacity )
			throw std::length_error( "Runoff page" );
		const auto& prior = history[page];
		page = 1 - page;
		auto& now = history[page];
		now.clear();
		if ( parcels.empty() )
			return 0;
		const Frustum frustum( camera.clip );
		unsigned cursor = 0, used = 0;
		for ( const auto& p : parcels ) {
			const auto c = p.centreCm + ( originCm - camera.originCm );
			const auto trail = p.trailCm;
			const float r = p.radiusCm;
			const float length = simd_length( trail );
			const float shutter = std::min( p.ageS, fall::sample.sampleSeconds );
			const float smear = simd_length( p.velocityMps ) * ( 100.f * shutter );
			if ( !frustum.touches( c + trail * .5f, r + .5f * length + smear + 1.f ) )
				continue;
			const float disc = std::numbers::pi_v<float> * r * r;
			// A capillary thread subtends a capsule, a broken column spans
			// separated lenses. Unresolved drops never stack hundreds of
			// independent radiances on top of a single trajectory.
			const auto population = float( p.volumeM3 * 1.e6 * ( .75 / std::numbers::pi ) / ( r * r * r ) );
			const auto view = c - camera.eyeCm;
			const float range = simd_length( view );
			const float projected = range > .01f ? simd_length( simd_cross( view / range, trail ) ) : length;
			const bool connected = p.phase == roof::Phase::Thread;
			const unsigned lanes = p.strand() ? 32u : 1u;
			const float area = connected ? std::min( lanes * disc, disc + 2.f * r * projected )
										 : disc * std::min( float( lanes ), population );
			while ( cursor < prior.size() && prior[cursor].id < p.id )
				++cursor;
			const bool held = !camera.cut && cursor < prior.size() && prior[cursor].id == p.id &&
							  prior[cursor].seed == p.seed && prior[cursor].serial == p.serial &&
							  prior[cursor].lanes == lanes && p.ageS >= prior[cursor].age &&
							  p.ageS - prior[cursor].age <= .25f;
			const Prior cur{ c, trail, p.id, p.serial, p.seed, p.ageS, lanes };
			const auto& prev = held ? prior[cursor] : cur;
			const float interval = p.ageS - prev.age;
			const float fraction = interval > 0 ? std::min( 1.f, shutter / interval ) : 0.f;
			const float duration = std::min( p.ageS, p.durationS );
			dst[used++] = { simd_make_float4( c, r ),
							simd_make_float4( prev.centre, held ? r : -r ),
							simd_make_float4( trail, duration > 0 ? 1.f / duration : 0.f ),
							V4{ r, area / lanes, 0, shutter },
							simd_make_float4( p.strand() ? prev.trail : p.velocityMps * 100.f, fraction ),
							p.seed,
							unsigned( FieldKind::Rain ),
							lanes,
							p.strand() ? 3u : 2u };
			now.push_back( cur );
		}
		return used;
	}
};
} // namespace orra::physics::field
