#pragma once
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace engine::render::visuals {
// Count actual entries. Explicit counts also allow a subrange of a padded
// buffer. The built-in catalogue length does not describe custom streams.
inline uint32_t liquidTableCount( size_t bytes, uint32_t supplied = 0 ) {
	constexpr size_t stride = sizeof( engine::physics::thermo::LiquidSpeciesGpu );
	const size_t available = bytes / stride;
	if ( supplied && supplied <= available )
		return supplied;
	if ( !supplied && available && bytes % stride == 0 && available <= std::numeric_limits<uint32_t>::max() )
		return uint32_t( available );
	throw std::invalid_argument( "Liquid table and selected record count disagree" );
}
// The initialized built-in catalogue count does not describe a custom buffer.
// A supplied subrange is checked against the real capacity before encoding.
inline uint32_t boundLiquidTableCount( size_t bytes, uint32_t requested, bool custom ) {
	return liquidTableCount(
		bytes, custom && requested == engine::physics::thermo::kLiquidSpeciesBuiltinCount ? 0u : requested );
}
} // namespace engine::render::visuals
