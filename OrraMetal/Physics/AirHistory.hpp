#pragma once
#include "AirCargo.hpp"
#include "FieldView.hpp"

namespace orra::physics::field {
// This history belongs to one rendered view. Simulation copies own no
// upload pages and never advance this history during skipped submissions.
class AirHistory {
	struct Prior {
		V3 centre{}, trail{};
		uint64_t id{};
		float half{}, age{};
		uint32_t seed{};
	};
	std::vector<Prior> records[2];
	unsigned page{};

public:
	AirHistory() {
		for ( auto& r : records )
			r.reserve( AirCargo::capacity );
	}
	unsigned write( std::span<const Carrier> active, V3 physicsCm, float airC, const Observer& observer,
					std::span<FieldBatch> target, float humidity = 1.f ) {
		const auto& old = records[page];
		page = 1 - page;
		auto& now = records[page];
		now.clear();
		if ( active.empty() )
			return 0;
		if ( target.size() < active.size() || active.size() > AirCargo::capacity )
			throw std::length_error( "Carrier page" );
		const Frustum view( observer.clip );
		const moist::Environment mixture( airC, humidity );
		unsigned slot = 0, count = 0;
		for ( const auto& p : active ) {
			const auto centre = p.localCm + ( physicsCm - observer.originCm );
			const float half = 100.f * p.widthM;
			const V3 trail = p.continuous() ? p.path.tail() : V3{};
			if ( !view.touches( centre + .5f * trail, 2.f * half + 20.f + .5f * simd_length( trail ) ) )
				continue;
			const bool fog = p.cloud();
			const float radius = fog ? half * .46f : p.radiusM * 100.f;
			const float area = p.areaCm2() * p.suspendedFraction( mixture );
			if ( !( area > 0 ) )
				continue;
			while ( slot < old.size() && old[slot].id < p.id )
				++slot;
			Prior cur{ centre, trail, p.id, half, p.age, p.seed };
			now.push_back( cur );
			const bool held = !observer.cut && slot < old.size() && old[slot].id == p.id &&
							  old[slot].seed == p.seed && old[slot].age <= p.age &&
							  p.age - old[slot].age <= .25f;
			const auto& prior = held ? old[slot] : cur;
			const float shutter = fog ? 0.f : std::min( fall::sample.sampleSeconds, p.age );
			const float interval = p.age - prior.age;
			const float fraction = interval > 0 ? std::min( 1.f, shutter / interval ) : 0.f;
			// A gas parcel carries one integrated cross section. Changing
			// the sampling density divides its area, never its temperature.
			// Never change the strata on a continuing identity. A continuous
			// parcel fills one mesh SIMD group at most.
			const unsigned n = p.continuous() ? 32u : fog ? 16u : 1u;
			const float kelvin = airC + 273.15f + p.excessK();
			target[count++] = { simd_make_float4( centre, half ),
								simd_make_float4( prior.centre, held ? prior.half : -half ),
								simd_make_float4( trail, 0.f ),
								V4{ radius, area / n, kelvin, shutter },
								simd_make_float4( fog ? prior.trail : p.velocityMps * 100.f, fraction ),
								p.seed,
								unsigned( p.kind ),
								n,
								fog ? 1u : 2u };
		}
		return count;
	}
};
} // namespace orra::physics::field
