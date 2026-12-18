#pragma once
#include "Engine/Core/Config.hpp"
#include <filesystem>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace game::orra::runtime {

struct StudioProfiles {
	std::vector<std::string> presets;

	[[nodiscard]] static bool isCanonicalRelativePresetId( std::string_view name ) {
		if ( name.empty() || name.find( '\\' ) != std::string_view::npos )
			return false;
		size_t start = 0;
		while ( true ) {
			const size_t slash = name.find( '/', start );
			const std::string_view part =
				slash == std::string_view::npos ? name.substr( start ) : name.substr( start, slash - start );
			if ( part.empty() || part == "." || part == ".." )
				return false;
			if ( slash == std::string_view::npos )
				break;
			start = slash + 1;
		}
		const std::filesystem::path id( name );
		return !id.is_absolute() && id.lexically_normal().generic_string() == name;
	}

	[[nodiscard]] static ::engine::core::ConfigResult<StudioProfiles>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view file ) {
		using namespace ::engine::core;
		ConfigReader reader( obj, file );
		(void)reader.requireSchemaVersion( 1u );
		// The library owns the stack budget, including a deliberately empty stack.
		auto names = reader.requireStringVector( "presets", 0, std::numeric_limits<size_t>::max() );
		std::unordered_set<std::string_view> seen;
		seen.reserve( names.size() );
		for ( const auto& name : names ) {
			if ( !isCanonicalRelativePresetId( name ) || !seen.insert( name ).second ) {
				reader.fail( ConfigErrorCode::RangeViolation, "presets",
							 "expected unique relative preset IDs" );
				break;
			}
		}
		if ( auto status = reader.finishStrict(); !status )
			return configErr<StudioProfiles>( std::move( status ).error() );
		return configOk<StudioProfiles>( { std::move( names ) } );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const StudioProfiles*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<StudioProfiles>( "Runtime/StudioProfiles" );
	}
};

} // namespace game::orra::runtime
