#pragma once

#include "Engine/Combat/DamageModel.hpp"
#include "Engine/Core/Config.hpp"

#include <string_view>

namespace game::orra::combat {

// Saint Orra armor & garment tissue stack presets backed by
// Game/Config/Combat/armor_presets_config.json.
struct ArmorPresetsConfig {
	::engine::combat::ArmorTissueStack lightTailoredCoat =
		::engine::combat::ArmorTissueStack::lightTailoredCoat();
	::engine::combat::ArmorTissueStack watchMailAndGambeson =
		::engine::combat::ArmorTissueStack::mailAndGambeson();

	[[nodiscard]] constexpr const ::engine::combat::ArmorTissueStack& nellTailoredCoat() const noexcept {
		return lightTailoredCoat;
	}
	[[nodiscard]] constexpr const ::engine::combat::ArmorTissueStack& watchHarness() const noexcept {
		return watchMailAndGambeson;
	}

	[[nodiscard]] static constexpr ArmorPresetsConfig defaults() noexcept { return {}; }

	[[nodiscard]] static ::engine::core::ConfigResult<ArmorPresetsConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ArmorPresetsConfig out{};
		r.requireObject( "light_tailored_coat", [&]( ::engine::core::ConfigReader& s ) {
			::engine::combat::ArmorTissueStack::readFrom( s, out.lightTailoredCoat );
		} );
		r.requireObject( "watch_mail_and_gambeson", [&]( ::engine::core::ConfigReader& s ) {
			::engine::combat::ArmorTissueStack::readFrom( s, out.watchMailAndGambeson );
		} );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<ArmorPresetsConfig>( std::move( status ).error() );
		return ::engine::core::configOk<ArmorPresetsConfig>( out );
	}
};

} // namespace game::orra::combat
