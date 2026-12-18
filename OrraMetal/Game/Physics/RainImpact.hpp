#pragma once
#include "Game/Physics/FluidLoad.hpp"
#include "Game/Physics/Matter.hpp"
#include "Resources/Generated/RainImpact.hpp"
#include "Game/Graphs/Generated/DropEjection.hpp"

namespace orra::physics::rain {
inline constexpr const auto& law = resources::RainImpact::Paving.data;
static_assert( law.parent == matterResource( Material::Water ).uuid &&
			   law.child == matterResource( Material::Spray ).uuid && law.medium == water::standard.uuid &&
			   law.onset > 0.f && law.maxMassShare > 0.f && law.maxMassShare < 1.f &&
			   law.maxEnergyShare > 0.f && law.maxEnergyShare < 1.f && law.radialScale >= 0.f &&
			   law.liftScale > 0.f && law.tangentScale >= 0.f && law.durationS > 0 && law.clearanceCm >= 0 );
struct Daughter {
	V3 velocityMps{};
	float radiusCm{}, kineticJ{}, surfaceJ{};
	explicit operator bool() const { return radiusCm > 0.f; }
};
// A single tracked child of a rain impact. Reserve the entire new
// liquid-air area before assigning translation. All energies refer
// to the receiver at the contact, even on a moving, spinning body.
inline Daughter eject( uint64_t key, V3 incidentMps, float radiusCm, const Collision& impact ) {
	constexpr auto& response = water::standard.data;
	constexpr float density = substance( Material::Water ).densityKgM3;
	constexpr float sprayDensity = substance( Material::Spray ).densityKgM3;
	const V3 normal = impact.normal;
	const float closing = -simd_dot( impact.relativeMps, normal );
	if ( !( closing > 0 && radiusCm > 0 ) )
		return {};
	const float diameterM = .02f * radiusCm;
	const float weber = density * diameterM * closing * closing / response.tensionNm;
	const float reynolds = density * diameterM * closing / response.viscosityPaS;
	const auto sample =
		graph::DropEjection::evaluate( { weber, reynolds, law.onset, law.maxMassShare, law.maxEnergyShare } );
	if ( !( sample.share > 0.f && sample.share <= law.maxMassShare && sample.work > 0.f &&
			sample.work <= law.maxEnergyShare ) )
		return {};
	const float source = sphereKg( radiusCm, density );
	const float r = radiusCm * std::cbrt( sample.share * density / sprayDensity );
	if ( r <= 0.f )
		return {};
	const float kg = sphereKg( r, sprayDensity );
	constexpr float areaScale = .0004f * std::numbers::pi_v<float>;
	const float film = areaScale * r * r * response.tensionNm;
	const float available = .5f * source * closing * closing * sample.work - film;
	if ( !( available > 0 && kg > 0 && kg < source ) )
		return {};
	// The drop and the receiver define one relative motion. Sample
	// azimuth from the stable impact pair, independent of job order.
	uint64_t bits = key ^ ( impact.b + 0x9e3779b97f4a7c15ull );
	bits = ( bits ^ ( bits >> 30 ) ) * 0xbf58476d1ce4e5b9ull;
	bits = ( bits ^ ( bits >> 27 ) ) * 0x94d049bb133111ebull;
	const float theta =
		float( ( bits ^ ( bits >> 31 ) ) >> 40 ) * ( 2.f * std::numbers::pi_v<float> / 16777216.f );
	const V3 axis =
		simd_normalize( simd_cross( normal, std::abs( normal.z ) > .8f ? V3{ 1, 0, 0 } : V3{ 0, 0, 1 } ) );
	const V3 radial = axis * std::cos( theta ) + simd_cross( normal, axis ) * std::sin( theta );
	const V3 tangent = impact.relativeMps + normal * closing;
	const float speed = simd_length( tangent );
	const float friction = impact.frictionB >= 0.f
							   ? std::sqrt( impact.frictionB * substance( Material::Water ).friction )
							   : substance( Material::Water ).friction;
	const float carry = std::max( 0.f, 1.f - friction * closing / std::max( 1.e-6f, speed ) );
	V3 outgoing =
		tangent * ( law.tangentScale * carry ) +
		( normal * law.liftScale + radial * law.radialScale ) * ( std::sqrt( sample.strength ) * closing );
	const float requested = .5f * kg * simd_length_squared( outgoing );
	if ( requested > available )
		outgoing *= std::sqrt( available / requested );
	const V3 receiver = incidentMps - impact.relativeMps;
	return { receiver + outgoing, r, .5f * kg * simd_length_squared( outgoing ), film };
}
} // namespace orra::physics::rain
