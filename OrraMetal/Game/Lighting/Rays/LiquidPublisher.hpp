#pragma once
#include "Game/Lighting/Rays/LiquidOptics.hpp"
#include "Game/Lighting/Rays/Media.h"
#include "Game/Physics/LiquidSurface.hpp"
#include <array>
#include <span>
#include <cstdint>

namespace orra::lighting {
// Molecular extinction and suspended matter are independent. Do not
// convert heat into an RGB tint. Our 650,550,450 nm temperature slopes
// round to zero over the measured range (Sullivan et al. 2006, table 1).
// The red salinity increment is per practical salinity unit per metre.
// Its use at the profile's g/kg is an approximation at seawater strength.
inline V3 waterLoss( float salinityGkg ) {
	return { transport::waterAbsorption[0] + std::min( salinityGkg, 35.f ) * .0000002f,
			 transport::waterAbsorption[1], transport::waterAbsorption[2] };
}
struct LiquidOpticalKey {
	float ior;
	float salinityGkg;
	bool aqueous;
	bool operator==( const LiquidOpticalKey& ) const = default;
};
inline LiquidOpticalKey coating( const physics::liquids::LiquidSurface& body ) {
	if ( !body.profile )
		throw std::invalid_argument( "No material for visible liquid" );
	const auto& material = *body.profile;
	const auto n = refraction::resolve( material, body.properties );
	const auto& d = material.data;
	return { float( n.inAir ), d.salinityGkg, d.law == unsigned( physics::liquids::Family::Aqueous ) };
}
class LiquidPublisher {
	struct Entry {
		LiquidOpticalKey key{};
		water_column::Window kernel{};
		float phase{};
		unsigned long long seen{};
	};
	std::array<Entry, 64 + LiquidFillCount> cache{};
	unsigned long long clock{}, solves{};
	const water_column::Window& angular( LiquidOpticalKey key, float phase ) {
		Entry* oldest = &cache[0];
		for ( auto& e : cache ) {
			if ( e.key.ior == key.ior && phase == e.phase && e.seen ) {
				e.seen = ++clock;
				return e.kernel;
			}
			if ( e.seen < oldest->seen )
				oldest = &e;
		}
		auto built = water_column::skyWindow( key.ior, phase );
		*oldest = { key, built, phase, ++clock };
		++solves;
		return oldest->kernel;
	}

	static DistrictMedia compose( const DistrictMedia& optical, LiquidOpticalKey k,
								  const water_column::Window& kernel ) {
		DistrictMedia out = optical;
		if ( k.aqueous )
			out.molecular = simd_make_float4( waterLoss( k.salinityGkg ), 0.f );
		else {
			// An unrated clear liquid is an ideal transparent bound.
			// Never give it water's molecular spectrum, phase lobe or
			// suspended district matter. Spectral assays can replace
			// this entry separately from the equation of state.
			out.molecular = {};
			out.scatterIor = {};
			out.lossPhase = {};
		}
		out.scatterIor.w = k.ior;
		out.window = kernel;
		return out;
	}

public:
	DistrictMedia material( const DistrictMedia& optical, LiquidOpticalKey k ) {
		return compose( optical, k, angular( k, k.aqueous ? optical.lossPhase.w : 0.f ) );
	}
	auto quadratures() const { return solves; }
	void publish( MediumBank& page, const DistrictMedia& optical,
				  std::span<const physics::liquids::LiquidSurface> surfaces ) {
		if ( surfaces.size() > 64 )
			throw std::length_error( "Too many visible liquid volumes" );
		std::array<LiquidOpticalKey, 64> unique{};
		std::array<LiquidFootprint, 64> footprints{};
		unsigned bodies = 0, records = 0;
		for ( auto& s : surfaces ) {
			const auto a = s.lowerCm, b = s.upperCm;
			if ( !s.id || !simd_all( a < b ) ||
				 !std::isfinite( simd_reduce_add( simd_abs( a ) + simd_abs( b ) ) ) )
				throw std::invalid_argument( "Invalid optical reach" );
			const auto key = coating( s );
			unsigned found = 0;
			while ( found < records && !( unique[found] == key ) )
				++found;
			if ( found == records )
				unique[records++] = key;
			for ( unsigned k = 0; k < bodies; ++k ) {
				const auto& earlier = surfaces[k];
				if ( earlier.id == s.id )
					throw std::invalid_argument( "Repeated liquid surface" );
				if ( earlier.upperCm.z == b.z && a.x < earlier.upperCm.x && b.x > earlier.lowerCm.x &&
					 a.y < earlier.upperCm.y && b.y > earlier.lowerCm.y &&
					 footprints[k].surface.y != float( found + 1 ) )
					throw std::invalid_argument( "Ambiguous optical material at liquid surface" );
			}
			footprints[bodies++] = { { a.x, a.y, b.x, b.y }, { b.z, float( found + 1 ), a.z, 0.f } };
		}
		// Resolve unique windows before touching a leased frame. Keeping
		// an old page is useful for a failed or intentionally partial test.
		std::array<const water_column::Window*, 64> windows{};
		for ( unsigned i = 0; i < records; ++i ) {
			const auto k = unique[i];
			const float phase = k.aqueous ? optical.lossPhase.w : 0.f;
			windows[i] = &angular( k, phase );
		}
		page.count = { float( bodies ), float( records ), 0.f, 0.f };
		page.records[0] = optical;
		std::copy_n( footprints.data(), bodies, page.bodies );
		for ( unsigned i = 0; i < records; ++i ) {
			const auto k = unique[i];
			page.records[i + 1] = compose( optical, k, *windows[i] );
		}
	}
};
} // namespace orra::lighting
