#pragma once
#include "BuildingSkin.hpp"

namespace orra::fabrication {
// A passive endpoint of the body scatter only, in linear reflectance.
// The caller owns the contact address, pore fraction and optical path.
// valid=1 is an available analogue. It does not certify a quarry assay.
struct Response {
	V3 wetOverDry{ 1.f, 1.f, 1.f };
	uint32_t valid{};
};
enum class Evidence : uint32_t { Unknown, PorousStoneAnalogue };
inline constexpr Evidence wetEvidence( Uuid material ) {
	namespace plate = resources::Fabric;
	if ( material == plate::Pennant.uuid || material == plate::YorkFlag.uuid ||
		 material == plate::SplitFlag.uuid )
		return Evidence::PorousStoneAnalogue;
	return Evidence::Unknown;
}
inline Response wetResponse( uint64_t layer, Uuid material ) {
	if ( !layer || wetEvidence( material ) != Evidence::PorousStoneAnalogue )
		return {};
	// Lu et al., Synthesis of Material Drying History, fig. 2. Wet stone
	// without surface film. Rough endpoint proxy, preserving dry chroma.
	// Derivation, limitations and transferable stocks in StockResponse.md.
	constexpr float gain = ( .10f + .20f ) / ( .32f + .42f );
	return { { gain, gain, gain }, 1u };
}
inline Response wetResponse( const Layer& placed ) {
	namespace plate = resources::Fabric;
	if ( !( placed.thicknessM > 0.f && placed.data.connectedFraction > 0.f ) ||
		 placed.data.stockId >= plate::all.size() || plate::all[placed.data.stockId].uuid != placed.material )
		return {};
	return wetResponse( placed.id, placed.material );
}
} // namespace orra::fabrication
