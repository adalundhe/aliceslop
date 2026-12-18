#pragma once
#include "Engine/Core/Config.hpp"
#include "Game/Environment/BuildingSkin.hpp"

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

namespace game::orra::environment {

struct WetStockConfig {
	::engine::core::ConfigVec3 dryReflectanceDefault{ 1.f, 1.f, 1.f };
	float porousStoneWetLow = 0.10f;
	float porousStoneWetHigh = 0.20f;
	float porousStoneDryLow = 0.32f;
	float porousStoneDryHigh = 0.42f;
	float porousStoneWetOverDry = ( 0.10f + 0.20f ) / ( 0.32f + 0.42f );

	[[nodiscard]] static ::engine::core::ConfigResult<WetStockConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		WetStockConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.dryReflectanceDefault = r.requireVec3( "dry_reflectance_default", 0.f, 2.f );
		cfg.porousStoneWetLow = r.requireFloat( "porous_stone_wet_low", 0.f, 1.f );
		cfg.porousStoneWetHigh = r.requireFloat( "porous_stone_wet_high", 0.f, 1.f );
		cfg.porousStoneDryLow = r.requireFloat( "porous_stone_dry_low", 0.01f, 1.f );
		cfg.porousStoneDryHigh = r.requireFloat( "porous_stone_dry_high", 0.01f, 1.f );
		cfg.porousStoneWetOverDry = r.requireFloat( "porous_stone_wet_over_dry", 0.01f, 1.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<WetStockConfig>( std::move( status ).error() );
		return ::engine::core::configOk<WetStockConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const WetStockConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<WetStockConfig>( "Environment/WetStock" );
	}
};

} // namespace game::orra::environment
