// API: a scene recipe compiled against the engine's shipped presets, and a search of those presets.
//
// The presets are the engine's own, read from its folder of presets as the explorer finds it; nothing is written.
// Text cannot be typed on a page (the layer describes an array of characters as one of numbers), so a preset and a
// search are chosen from those of the engine's own test.

#include "Studio/Bench/Bind.hpp"
#include "Engine/API/SceneRecipeDslAndPresetExplorer.hpp"

#include <cstdio>
#include <string>
#include <vector>

using namespace engine::api;
using Config = SceneRecipeDslAndPresetExplorerConfig;

namespace {

constexpr const char* header = "OrraMetal/Engine/API/SceneRecipeDslAndPresetExplorer.hpp";

// Every shipped preset, indexed once for a whole chart.
[[nodiscard]] StudioResult<PresetExplorer> indexed( const Config& config ) {
	PresetExplorer explorer( config );
	if ( auto counted = explorer.indexFromLibrary(); !counted )
		return studioErr<PresetExplorer>( std::move( counted ).error() );
	return studioOk<PresetExplorer>( std::move( explorer ) );
}

// --- A recipe ---------------------------------------------------------------------------------------------------

// Two presets the engine's test stacks, which then shadow some of each other's keys.
enum class Preset { None, NoirRain_Anamorphic_5222, GoldenHour_Cinema_Vision3 };

[[nodiscard]] const char* idOf( Preset preset ) {
	return preset == Preset::NoirRain_Anamorphic_5222	 ? "NoirRain_Anamorphic_5222"
		   : preset == Preset::GoldenHour_Cinema_Vision3 ? "GoldenHour_Cinema_Vision3"
														 : "";
}

// The engine test's "StormyCathedral": a cinematic profile, the noir rain preset, a coastal downpour, a director's
// intent, a cathedral reverb, a 50 mm lens at T2.0, a denoiser given 12 MiB and a ceiling of 48 MiB.
struct Recipe {
	SceneStudioProfile profile = SceneStudioProfile::CinematicProduction;
	Preset first = Preset::NoirRain_Anamorphic_5222, second = Preset::None;
	bool weatherPreset = true, directorIntent = true, audioProfile = true, cameraLens = true;
	float focalLengthMm = 50.f, apertureTStop = 2.f;
	// The denoiser's own key, patched in by the recipe; none at 0.
	float denoiserVramBudgetMiB = 12.f;
	float vramCeilingMiB = 48.f;
	bool rejectPresetConflicts = false;
};

// What the compiler made of it: the studios it turns on, by the engine's own list and names, the presets as it
// resolved them, the budget with every item that went into it, the keys one preset shadows of another, the patches
// as merged, and the recipe's hash.
struct Compiled {
	std::vector<std::string> studios, resolvedPresetIds;
	VramBudgetBreakdown vramBudget;
	std::vector<ShadowedKeyConflict> overlayConflicts;
	std::vector<MergedConfigPatch> mergedConfigPatches;
	std::vector<std::string> warnings;
	std::string recipeHash64;
};

[[nodiscard]] StudioResult<Compiled> compiled( const Recipe& in, const PresetExplorer& explorer ) {
	SceneRecipeBuilder recipe = SceneRecipe::create( "StormyCathedral" );
	recipe.profile( in.profile ).withVramCeilingMiB( in.vramCeilingMiB ).rejectPresetConflicts( in.rejectPresetConflicts );
	for ( const Preset preset : { in.first, in.second } )
		if ( preset != Preset::None )
			recipe.withPreset( idOf( preset ) );
	if ( in.weatherPreset )
		recipe.withWeatherPreset( "CoastalDownpour" );
	if ( in.directorIntent )
		recipe.withDirectorIntent( "intimate tension" );
	if ( in.audioProfile )
		recipe.withAudioProfile( "CathedralReverb" );
	if ( in.cameraLens )
		recipe.withCameraLens( engine::units::Millimeters{ in.focalLengthMm }, in.apertureTStop );
	if ( in.denoiserVramBudgetMiB > 0.f )
		recipe.withConfigPatch( "Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction",
								"{\"vram_budget_mib\": " + std::to_string( in.denoiserVramBudgetMiB ) + "}" );

	auto made = SceneRecipeCompiler::compileWithConfig( recipe.build(), explorer, explorer.config() );
	if ( !made )
		return studioErr<Compiled>( std::move( made ).error() );
	CompiledScenePlan plan = std::move( made ).value();
	Compiled out{ {}, std::move( plan.resolvedPresetIds ), std::move( plan.vramBudget ), std::move( plan.overlayConflicts ),
				  std::move( plan.mergedConfigPatches ), std::move( plan.warnings ), {} };
	for ( const SceneStudioBit bit : kAllSceneStudioBits )
		if ( plan.hasStudio( bit ) )
			out.studios.emplace_back( studioBitName( bit ) );
	char hash[17];
	std::snprintf( hash, sizeof hash, "%016llx", static_cast<unsigned long long>( plan.recipeHash64 ) );
	out.recipeHash64 = hash;
	return studioOk<Compiled>( std::move( out ) );
}

// --- A search ---------------------------------------------------------------------------------------------------

// The searches of the engine's test: "anmrphc" is an ordered subsequence of "anamorphic", found only fuzzily.
enum class Words { Cinema, RainAnamorphic, Cathedral, Noir, Anmrphc };

[[nodiscard]] const char* textOf( Words words ) {
	switch ( words ) {
		case Words::Cinema:
			return "cinema";
		case Words::RainAnamorphic:
			return "rain anamorphic";
		case Words::Cathedral:
			return "cathedral";
		case Words::Noir:
			return "noir";
		case Words::Anmrphc:
			return "anmrphc";
	}
	return "";
}

// The test's search under a budget: cinema presets that touch the physical lens and fit in 16 MiB, twelve at most.
struct Search {
	Words text = Words::Cinema;
	float maxEstimatedVramMiB = 16.f;
	bool touchesPhysicalLens = true, lookDevOnly = false;
	uint32_t limit = 12;
};

struct Found {
	uint64_t indexedPresets = 0;
	std::vector<PresetSearchHit> hits;
};

const orra::bench::Bound sceneRecipe{ []( orra::bench::Bindings& bind ) {
	bind.at( header, "Scene recipe studios, preset stack and VRAM budget" )
		.config<Config>()
		.input<Recipe>()
		.limit( "focalLengthMm", 1., 2000. )
		.limit( "apertureTStop", .5, 128. )
		.limit( "denoiserVramBudgetMiB", 0., 512. )
		.limit( "vramCeilingMiB", 1., 4096. )
		.make( []( const Config& config ) { return indexed( config ); } )
		.answer( []( const Recipe& in, const PresetExplorer& explorer ) { return compiled( in, explorer ); } )
		.sweep( "vramCeilingMiB", 16., 96. );

	bind.at( header, "Shipped preset search under a VRAM budget", "Search" )
		.config<Config>()
		.input<Search>()
		.limit( "maxEstimatedVramMiB", 0., 512. )
		.limit( "limit", 0, 256 )
		.make( []( const Config& config ) { return indexed( config ); } )
		.answer( []( const Search& in, const PresetExplorer& explorer ) {
			PresetSearchQuery query{};
			query.text = textOf( in.text );
			query.maxEstimatedVramMiB = in.maxEstimatedVramMiB;
			if ( in.touchesPhysicalLens )
				query.touchedModuleSubstring = "physical_lens_config.json";
			if ( in.lookDevOnly )
				query.domain = "LookDev";
			query.limit = in.limit;
			return Found{ explorer.presetCount(), explorer.search( query ) };
		} )
		.sweep( "maxEstimatedVramMiB", 0., 64. );
} };

} // namespace
