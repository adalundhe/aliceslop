#pragma once
#include "Engine/Core/PresetLibrary.hpp"
#include "Game/Runtime/StudioProfiles.hpp"
#include <memory>

namespace game::orra::runtime {
// ConfigRegistry discovers the root for packaged as well as loose sources.
// A game supplies sparse settings. Session overrides still win.
inline constexpr char projectOverrides[] = "Game/Overrides";

inline void bindProfiles( ::engine::core::ConfigRegistry& registry ) {
	using namespace ::engine::core;
	const auto& names = requireConfigOrThrow( StudioProfiles::loadDefaultConfig( registry ) )->presets;
	std::vector<std::string_view> ids( names.begin(), names.end() );
	const auto selected = requireConfigOrThrow( PresetLibrary::applyDefaults( registry, ids ) );
	if ( selected.empty() )
		return;
	const auto& library = registry.get<PresetLibraryConfig>();
	const auto base = ::engine::core::detail::discoverConfigRoot( registry.rootOverride() ) /
					  library.defaultPresetsRelativeDir;
	std::error_code baseEc;
	const auto canonicalBase = std::filesystem::weakly_canonical( base, baseEc );
	if ( baseEc )
		throw std::runtime_error( "Preset library root is invalid: " + base.string() );
	// A take can only be sealed if independent readers resolve every ID to
	// the same source inside the preset root, irrespective of discovery order.
	for ( const auto& profile : selected ) {
		if ( profile.isCatalogPreset )
			continue;
		std::error_code ec;
		if ( !std::filesystem::is_directory( profile.directory, ec ) || ec )
			throw std::runtime_error( "Preset directory is missing for " + profile.id );
		const auto canonicalDir = std::filesystem::weakly_canonical( profile.directory, ec );
		if ( ec )
			throw std::runtime_error( "Preset path disagrees with its manifest " + profile.id );
		const auto rel = canonicalDir.lexically_relative( canonicalBase );
		if ( rel.empty() || rel.is_absolute() || *rel.begin() == ".." )
			throw std::runtime_error( "Preset directory escapes library root " + profile.id );
		const auto expected = base / profile.id;
		std::error_code existsEc;
		if ( std::filesystem::exists( expected, existsEc ) && !existsEc ) {
			std::error_code eqEc;
			if ( !std::filesystem::equivalent( profile.directory, expected, eqEc ) || eqEc )
				throw std::runtime_error( "Preset path disagrees with its manifest " + profile.id );
		}
	}
}
inline std::shared_ptr<::engine::core::ConfigRegistry>
projectRegistry( ::engine::core::ConfigFingerprint identify = nullptr, std::filesystem::path root = {} ) {
	auto registry =
		std::make_shared<::engine::core::ConfigRegistry>( std::move( root ), identify, projectOverrides );
	bindProfiles( *registry );
	return registry;
}
} // namespace game::orra::runtime
