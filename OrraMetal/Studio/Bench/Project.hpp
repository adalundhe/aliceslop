#pragma once

// The project's settings, as a game reads them: the engine's own file, the presets the project has on, its
// overrides, and over those what is being tried. The engine's registry does the layering and the game's own
// function says what the project has on, so a subsystem that is run here gets the config it would get in play.

#include "Engine/Core/PresetLibrary.hpp"
#include "Game/Runtime/ProjectConfig.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace orra::bench {

// A config file with every layer laid over it, as text. The registry hands whatever it has put together to the
// type it is asked for, and this one only keeps it.
struct Layered {
	std::string text;
	[[nodiscard]] static ::engine::core::ConfigResult<Layered> fromConfig( const ::engine::core::ConfigObject& object,
																		   std::string_view ) {
		auto written = ::engine::core::detail::serializeConfigObjectToJson( object );
		if ( !written )
			return ::engine::core::configErr<Layered>( written.error() );
		return ::engine::core::configOk<Layered>( { std::move( written ).value() } );
	}
};

class Project {
public:
	using Preset = ::engine::core::PresetManifest;

	explicit Project( const std::filesystem::path& repository ) : root_( repository / "OrraMetal" ) {}

	[[nodiscard]] const std::filesystem::path& root() const noexcept { return root_; }

	struct Settings {
		std::string text, problem;
	};
	// One config file, "Engine/Config/Combat/posture_and_clash_config.json", with the project's layers, then these
	// presets, then `patch`, which is JSON by the file's own keys.
	[[nodiscard]] Settings settings( const std::string& file, const std::vector<std::string>& presets,
									 const std::string& patch ) {
		refresh();
		const auto staged = registry_->createValidationStaging();
		if ( !presets.empty() ) {
			auto layers = std::make_shared<std::vector<::engine::core::ConfigPresetLayer>>();
			if ( const auto on = staged->presetLayers() )
				*layers = *on;
			for ( const std::string& id : presets ) {
				const Preset* preset = find( id );
				if ( !preset )
					return { {}, "There is no preset " + id };
				layers->push_back( { preset->id, { preset->manifestPath, {} }, preset->catalogOverrides } );
			}
			(void)staged->replacePresetDefaults( std::move( layers ) );
		}
		const auto [game, module] = parted( file );
		if ( !patch.empty() )
			game ? staged->setGameOverrideJson( module, patch ) : staged->setEngineOverrideJson( module, patch );
		const auto loaded = game ? staged->loadGame<Layered>( module ) : staged->loadEngine<Layered>( module );
		if ( !loaded )
			return { {}, loaded.error().format() };
		return { loaded.value()->text, {} };
	}

	// Why the presets and overrides the project has on are not applied, when they cannot be read.
	[[nodiscard]] const std::string& problem() {
		refresh();
		return problem_;
	}

	// The presets that change a config file, without those made for the player character or for a ballet dancer:
	// she is not set up by the engine's presets, and nothing here is offered as hers.
	[[nodiscard]] std::vector<const Preset*> presets( const std::string& file ) {
		refresh();
		discover( false );
		const std::string module = parted( file ).second;
		std::vector<const Preset*> out;
		for ( const Preset& preset : presets_ ) {
			if ( !changes( preset, module ) || namedForHer( preset.id ) || namedForHer( preset.title ) )
				continue;
			out.push_back( &preset );
		}
		return out;
	}

	// Whether a preset may be tried at all.
	[[nodiscard]] static bool namedForHer( std::string_view text ) {
		// Word by word, and a capital after a small letter begins a word, so that Snell is not Nell.
		std::string word;
		const auto hers = [&]() {
			return word == "nell" || word.starts_with( "ballet" ) || word.starts_with( "ballerin" ) ||
				   word == "dancer" || word == "dancers";
		};
		char before = ' ';
		for ( const char c : text ) {
			const bool letter = std::isalpha( static_cast<unsigned char>( c ) );
			const bool begins = std::isupper( static_cast<unsigned char>( c ) ) &&
								std::islower( static_cast<unsigned char>( before ) );
			if ( !letter || begins ) {
				if ( hers() )
					return true;
				word.clear();
			}
			if ( letter )
				word.push_back( char( std::tolower( static_cast<unsigned char>( c ) ) ) );
			before = c;
		}
		return hers();
	}

private:
	// "Engine/Config/Graph/spring_config.json" is the engine's "Graph/spring_config.json".
	[[nodiscard]] static std::pair<bool, std::string> parted( const std::string& file ) {
		static constexpr std::string_view engine = "Engine/Config/", game = "Game/Config/";
		if ( file.starts_with( game ) )
			return { true, file.substr( game.size() ) };
		return { false, file.starts_with( engine ) ? file.substr( engine.size() ) : file };
	}

	[[nodiscard]] static bool changes( const Preset& preset, const std::string& module ) {
		if ( preset.catalogOverrides )
			return std::any_of( preset.catalogOverrides->begin(), preset.catalogOverrides->end(),
								[&]( const auto& entry ) { return entry.moduleRelPath == module; } );
		return !::engine::core::detail::findDirectoryOverlayFilesForModule( preset.directory, module ).empty();
	}

	[[nodiscard]] const Preset* find( const std::string& id ) {
		if ( namedForHer( id ) )
			return nullptr;
		// One that was saved a moment ago is looked for once more.
		for ( const bool again : { false, true } ) {
			discover( again );
			const auto found =
				std::find_if( presets_.begin(), presets_.end(), [&]( const Preset& each ) { return each.id == id; } );
			if ( found != presets_.end() )
				return &*found;
		}
		return nullptr;
	}

	void discover( bool again ) {
		if ( !presets_.empty() && !again )
			return;
		auto found = ::engine::core::PresetLibrary::discover( root_ / "Engine" / "Presets" );
		if ( found )
			presets_ = std::move( found ).value();
	}

	// What the project has on is read again when the files that say so have changed, and so are the presets when
	// one has been added. A config file itself is read afresh for every run.
	void refresh() {
		std::string stamp;
		for ( const char* file :
			  { "Game/Config/Runtime/studio_profiles_config.json", "Game/Overrides/Runtime/studio_profiles_config.json",
				"Game/Overrides/Game/Runtime/studio_profiles_config.json",
				"Game/Overrides/Game/Config/Runtime/studio_profiles_config.json",
				"Engine/Config/Core/preset_library_config.json", "Engine/Presets", "Engine/Presets/Project" } ) {
			std::error_code missing;
			const auto written = std::filesystem::last_write_time( root_ / file, missing );
			stamp += ( missing ? std::string( "-" ) : std::to_string( int64_t( written.time_since_epoch().count() ) ) ) + "/";
		}
		if ( registry_ && stamp == stamp_ )
			return;
		stamp_ = stamp;
		problem_.clear();
		try {
			registry_ = ::game::orra::runtime::projectRegistry( nullptr, root_ );
		} catch ( const std::exception& problem ) {
			problem_ = problem.what();
			registry_ = std::make_shared<::engine::core::ConfigRegistry>( root_, nullptr,
																		  ::game::orra::runtime::projectOverrides );
		}
		presets_.clear();
	}

	std::filesystem::path root_;
	std::shared_ptr<::engine::core::ConfigRegistry> registry_;
	std::vector<Preset> presets_;
	std::string stamp_, problem_;
};

} // namespace orra::bench
