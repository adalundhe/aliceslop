#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Resources/Generated/Matter.hpp"
#include "Resources/Generated/ParticleOptics.hpp"
#include "Game/Lighting/Transport.h"
#include "Game/Lighting/Rays/WaterIndex.h"
#include <array>
#include <span>
#include <cmath>
#include <stdexcept>

namespace orra::lighting {
// Bind each UUID in the compiled material catalog to a single GPU slot.
// Slot zero is a conspicuous invalid tag. Physics validates before emission.
struct alignas( 16 ) Coefficients {
	V4 baseRough{}, attenuationIor{}, emissionMetal{};
	float asymmetry = 0.f;
	transport::Drop drop{};
};
static_assert( sizeof( Coefficients ) == 64 );
using ParticleTable = std::array<Coefficients, 19>;
inline ParticleTable opticalTable(
	std::span<const Resource<resources::ParticleOptics::Data>> records = resources::ParticleOptics::all ) {
	ParticleTable table{};
	std::array<bool, table.size()> filled{};
	table[0] = { { 1, 0, 1, .8f }, { 1, 1, 1, 0 }, { 1, 0, 1, 0 } };
	for ( const auto& r : records ) {
		const auto& a = r.data;
		const auto* base = resources::Matter::find( a.matter );
		if ( !base )
			throw std::invalid_argument( "Unresolved optical material UUID" );
		const uint32_t id = base->data.materialSlot;
		if ( !id || id >= table.size() || filled[id] )
			throw std::invalid_argument( "Invalid or repeated optical slot" );
		if ( !( simd_all( a.albedo >= 0.f ) && simd_all( a.albedo <= 1.f ) && a.roughness > 0.f &&
				a.roughness <= 1.f && a.metalness >= 0.f && a.metalness <= 1.f &&
				( a.ior == 0.f || a.ior > 1.f ) && simd_all( a.extinctionCm >= 0.f ) &&
				std::abs( a.asymmetry ) < 1.f && simd_all( a.emission >= 0.f ) ) )
			throw std::invalid_argument( "Unphysical particle optics" );
		// Falling water and spray share the same measured wavelengths.
		if ( base == &resources::Matter::Spray || base == &resources::Matter::Water )
			for ( size_t ch = 0; ch < 3; ++ch )
				if ( a.extinctionCm[ch] != transport::waterAbsorption[ch] )
					throw std::invalid_argument( "Inconsistent water absorption" );
		table[id] = { simd_make_float4( a.albedo, a.roughness ), simd_make_float4( a.extinctionCm, a.ior ),
					  simd_make_float4( a.emission, a.metalness ), a.asymmetry };
		if ( base == &resources::Matter::Spray || base == &resources::Matter::Water ) {
			if ( !( a.ior > 1.f && a.ior < 2.f ) )
				throw std::invalid_argument( "Missing drop refractive index" );
			table[id].drop = transport::dropMoments( a.ior );
		}
		filled[id] = true;
	}
	for ( size_t i = 1; i < filled.size(); ++i )
		if ( !filled[i] )
			throw std::invalid_argument( "Incomplete particle reflectance collection" );
	return table;
}
// State belongs to this droplet population. Droplets in the air
// may have a different density and temperature than the receiving basin.
inline void bindWater( Coefficients& water, refraction::WaterState state ) {
	const float index = float( refraction::inAir( state ) );
	if ( index == water.attenuationIor.w )
		return;
	const auto moments = transport::dropMoments( index );
	water.attenuationIor.w = index;
	water.drop = moments;
}
} // namespace orra::lighting
