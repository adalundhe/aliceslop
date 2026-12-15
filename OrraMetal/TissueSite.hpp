#pragma once
#include <stdexcept>

namespace orra {
// Only the non-emissive anatomy of the older processional sculptures
// and the Bell Widow uses these sites. Preserve material IDs, measured
// roughness, pigment, motion weights and UVs. Glass restores emission
// before adding any response. The family stays flat with the material.
enum class TissueSite : unsigned {
	None,
	Muscle,
	Tendon,
	Vessel,
	Marrow,
	Bone,
	Protected // A dye reused for an eye insert or an eyelash.
};
constexpr float siteEmission( TissueSite site, float light = 0 ) {
	if ( site == TissueSite::None )
		return light;
	if ( light != 0 || site > TissueSite::Protected )
		throw std::runtime_error( "invalid or emissive tissue site" );
	return -16.f - float( site );
}
} // namespace orra
