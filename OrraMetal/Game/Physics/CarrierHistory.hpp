#pragma once
#include "Game/Combat/Carrier.hpp"
#include "Game/Physics/FieldView.hpp"
#include "Game/Physics/ParticleExposure.h"
#include "Game/Physics/CarrierCloud.h"
namespace orra::physics::field {
// A dynamic, owned emissive field. No aerodynamic or chemical substance
// is synthesized for an explicitly authored moving pattern of light.
inline constexpr unsigned emissionKind = unsigned( FieldKind::Count );
class CarrierHistory {
public:
	static constexpr unsigned capacity = 128;
	static float visibleSeconds( const impact::Carrier& c, float delay ) {
		return std::min( c.trajectoryAgeSeconds, fall::sample.sampleSeconds - delay );
	}
	static constexpr unsigned maxGroups =
		capacity * ( ( carrier_cloud::samples + groupWidth - 1 ) / groupWidth );

private:
	struct Prior {
		uint64_t id;
		uint32_t owner, seed;
		Uuid material;
		V3 centre, origin;
		float half, age;
	};
	std::array<Prior, capacity> history[2]{};
	unsigned page{}, length{};
	static uint32_t key( const impact::Carrier& c ) {
		uint32_t h = c.owner ^ uint32_t( c.id ) ^ std::rotl( uint32_t( c.id >> 32 ), 13 );
		for ( auto byte : c.material.bytes )
			h = ( h ^ byte ) * 16777619u;
		return h;
	}

public:
	unsigned count() const { return length; }
	unsigned row( uint32_t owner, uint64_t id ) const {
		for ( unsigned i = 0; i < length; ++i )
			if ( history[page][i].owner == owner && history[page][i].id == id )
				return i;
		return length;
	}
	unsigned write( std::span<const impact::Carrier> active, const Observer& view, std::span<FieldBatch> dst,
					std::span<const float> delays = {}, unsigned continuous = capacity ) {
		if ( !delays.empty() && delays.size() != active.size() )
			throw std::invalid_argument( "Unpaired shutter offsets" );
		if ( active.size() > capacity || dst.size() < active.size() )
			throw std::length_error( "Moving emission page" );
		const auto& old = history[page];
		auto& now = history[1 - page];
		unsigned n = 0;
		if ( !active.empty() ) {
			const Frustum frustum( view.clip );
			for ( const auto& a : active ) {
				if ( !a.owner || !a.id || !a.material ||
					 !( a.radiusCm > 0 && a.radiusCm < 1.e5f && a.ageSeconds >= 0 && a.ageSeconds < 1.e8f &&
						a.trajectoryAgeSeconds >= 0 && a.trajectoryAgeSeconds <= a.ageSeconds &&
						simd_length_squared( a.worldCm ) < 1.e14f &&
						simd_length_squared( a.velocityMps ) < 1.e8f && a.areaCm2 > 0 && a.areaCm2 < 1.e10f &&
						simd_all( a.emittedRGB >= 0.f ) && simd_length_squared( a.emittedRGB ) < 1.e10f ) )
					throw std::invalid_argument( "Incomplete moving emission" );
				const auto centre = a.worldCm - view.originCm;
				// Paired exposure uses two measured states. Without both endpoints
				// current velocity is only valid since its motion started. An already
				// charged source can enter the frustum exactly as it detaches.
				const auto position = unsigned( &a - active.data() );
				const bool terminal = position >= continuous;
				const float lag = delays.empty() ? 0.f : delays[position];
				const float open = fall::sample.sampleSeconds;
				if ( !( lag >= 0.f && lag <= open ) || ( !terminal && lag != 0.f ) )
					throw std::invalid_argument( "Invalid end of emission" );
				const float shutter = terminal ? visibleSeconds( a, lag ) : std::min( a.ageSeconds, open );
				if ( terminal && shutter <= 0.f )
					continue;
				const float extrapolate = std::min( a.trajectoryAgeSeconds, shutter );
				if ( !frustum.touches( centre,
									   a.radiusCm + simd_length( a.velocityMps ) * ( shutter * 100.f ) + 1.f ) )
					continue;
				for ( unsigned i = 0; i < n; ++i )
					if ( now[i].id == a.id && now[i].owner == a.owner )
						throw std::invalid_argument( "Duplicate moving emission" );
				auto e = std::find_if( old.begin(), old.begin() + length,
									   [&]( const auto& o ) { return o.id == a.id && o.owner == a.owner; } );
				const bool keep = !view.cut && e != old.begin() + length && e->material == a.material &&
								  e->age <= a.ageSeconds && a.ageSeconds - e->age <= .25f;
				const uint32_t seed = key( a );
				// Preserve exact integrated projected area before filtering.
				constexpr unsigned count = carrier_cloud::samples;
				const float area = a.areaCm2 / count;
				const float r = std::sqrt( area / std::numbers::pi_v<float> );
				if ( r > a.radiusCm )
					throw std::invalid_argument( "Projected emission exceeds field" );
				const float available = std::max( .00001f, a.radiusCm - r );
				const Prior cur{ a.id,	 a.owner,		seed,	   a.material,
								 centre, view.originCm, available, a.ageSeconds };
				const auto& prev = keep ? *e : cur;
				const float dt = cur.age - prev.age;
				const auto phase = [&]( float t ) {
					return float( std::remainder( double( t ) * carrier_cloud::rate( seed ),
												  double( carrier_cloud::tau ) ) );
				};
				// Integrate optical cross section over time. Keep the previous
				// position and previous camera transform in their own chart.
				const bool endPair = terminal && keep && dt > 0.f;
				const float fraction = terminal ? shutter / open : 1.f;
				const auto data = endPair ? a.worldCm - prev.origin : a.velocityMps * 100.f;
				const float exposure = endPair ? lag / ( dt + lag ) : extrapolate;
				dst[n] = { simd_make_float4( centre, available ),
						   simd_make_float4( prev.centre, keep ? prev.half : -available ),
						   simd_make_float4( a.emittedRGB, phase( prev.age ) ),
						   V4{ r, area * fraction, phase( cur.age ), exposure },
						   simd_make_float4( data, dt > 0 ? std::min( 1.f, shutter / dt ) : 0.f ),
						   seed,
						   emissionKind,
						   count,
						   endPair ? 5u : 4u };
				now[n++] = cur;
			}
		}
		page = 1 - page;
		length = n;
		return n;
	}
};
} // namespace orra::physics::field
