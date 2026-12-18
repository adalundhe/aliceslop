#import <Foundation/Foundation.h>

#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/API/SceneRecipeDslAndPresetExplorer.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/PresetLibrary.hpp"
#include "Engine/Core/Units.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <new>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <unistd.h>
#include <unordered_map>
#include <vector>

// ============================================================================
// Scoped Global Allocation Counter (Proves Zero-Cost Disabled Path!)
// ============================================================================
namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0u, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }
	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	void* p = std::malloc( sz == 0u ? 1u : sz );
	if ( !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	void* p = nullptr;
	const std::size_t align = std::max<std::size_t>( static_cast<std::size_t>( al ), sizeof( void* ) );
	const std::size_t bytes = ( sz == 0u ) ? align : sz;
	if ( posix_memalign( &p, align, bytes ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " CHECK(" #cond ")\n";                    \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _va = static_cast<double>( a );                                                           \
		const double _vb = static_cast<double>( b );                                                           \
		if ( !std::isfinite( _va ) || !std::isfinite( _vb ) || std::fabs( _va - _vb ) > ( eps ) ) {            \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " CHECK_NEAR(" #a "=" << _va << ", " #b   \
					  << "=" << _vb << ", eps=" << ( eps ) << ")\n";                                           \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

struct ScopedTempDir {
	std::filesystem::path path{};

	explicit ScopedTempDir( std::string_view tag ) {
		const auto pid = static_cast<unsigned long long>( ::getpid() );
		static std::atomic<uint64_t> seq{ 0u };
		const uint64_t seqId = seq.fetch_add( 1u, std::memory_order_relaxed );
		path = std::filesystem::temp_directory_path() /
			   ( "orra_recipe_explorer_test_" + std::string( tag ) + "_" + std::to_string( pid ) + "_" +
				 std::to_string( seqId ) );
		std::error_code ec;
		std::filesystem::remove_all( path, ec );
		std::filesystem::create_directories( path, ec );
	}

	~ScopedTempDir() {
		if ( !path.empty() ) {
			std::error_code ec;
			std::filesystem::remove_all( path, ec );
		}
	}

	ScopedTempDir( const ScopedTempDir& ) = delete;
	ScopedTempDir& operator=( const ScopedTempDir& ) = delete;
};

[[nodiscard]] std::string readFileText( const std::filesystem::path& filePath ) {
	std::ifstream ifs( filePath, std::ios::binary );
	if ( !ifs.is_open() ) {
		return {};
	}
	std::ostringstream oss;
	oss << ifs.rdbuf();
	return oss.str();
}

bool writeFileText( const std::filesystem::path& filePath, std::string_view content ) {
	std::error_code ec;
	std::filesystem::create_directories( filePath.parent_path(), ec );
	std::ofstream ofs( filePath, std::ios::binary | std::ios::trunc );
	if ( !ofs.is_open() ) {
		return false;
	}
	ofs.write( content.data(), static_cast<std::streamsize>( content.size() ) );
	return ofs.good();
}

// Lightweight read-only probe schemas used to verify `applyToRegistry` delivers
// real PresetLibrary layers AND config patches to downstream ConfigRegistry consumers.
struct DenoiserVramProbeConfig {
	float vramBudgetMiB = 0.0f;

	[[nodiscard]] static engine::core::ConfigResult<DenoiserVramProbeConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		const engine::core::ConfigValue* v = obj.find( "vram_budget_mib" );
		if ( v == nullptr || !v->isNumber() ) {
			return engine::core::configErr<DenoiserVramProbeConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::MissingRequiredKey,
				std::string( filePath ),
				"vram_budget_mib",
				0u,
				0u,
				"missing numeric vram_budget_mib",
			} );
		}
		return engine::core::configOk<DenoiserVramProbeConfig>(
			DenoiserVramProbeConfig{ static_cast<float>( v->asNumber() ) } );
	}
};

struct PhysicalLensProbeConfig {
	float focalLengthMm = 0.0f;
	float anamorphicSqueeze = 0.0f;

	[[nodiscard]] static engine::core::ConfigResult<PhysicalLensProbeConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		const engine::core::ConfigValue* opt = obj.find( "optics" );
		if ( opt == nullptr || !opt->isObject() ) {
			return engine::core::configErr<PhysicalLensProbeConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::MissingRequiredKey,
				std::string( filePath ),
				"optics",
				0u,
				0u,
				"missing optics object",
			} );
		}
		const engine::core::ConfigValue* focal = opt->asObject().find( "focal_length_mm" );
		const engine::core::ConfigValue* squeeze = opt->asObject().find( "anamorphic_squeeze" );
		if ( focal == nullptr || !focal->isNumber() || squeeze == nullptr || !squeeze->isNumber() ) {
			return engine::core::configErr<PhysicalLensProbeConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::MissingRequiredKey,
				std::string( filePath ),
				"optics",
				0u,
				0u,
				"missing optics focal_length_mm or anamorphic_squeeze",
			} );
		}
		return engine::core::configOk<PhysicalLensProbeConfig>( PhysicalLensProbeConfig{
			static_cast<float>( focal->asNumber() ),
			static_cast<float>( squeeze->asNumber() ),
		} );
	}
};

// ============================================================================
// 1. Strict Engine-Only Config Load, Positive Overrides, Negative Controls &
//    Zero-Cost Disabled Path
// ============================================================================
void testStrictConfigAndDisabledZeroCostPath() {
	using namespace engine::api;
	using namespace engine::core;

	// Default load from Engine/Config/API/scene_recipe_dsl_and_preset_explorer_config.json
	{
		ConfigRegistry reg;
		auto cfgRes = loadConfig<SceneRecipeDslAndPresetExplorerConfig>( reg );
		CHECK( static_cast<bool>( cfgRes ) );
		if ( cfgRes ) {
			const auto& cfg = cfgRes.value();
			CHECK( cfg.schemaVersion == 1u );
			CHECK( cfg.enabled );
			CHECK_NEAR( cfg.defaultVramCeilingMiB, 256.0f, 1e-5 );
			CHECK( cfg.maxPresetsPerRecipe == 32u );
			CHECK( cfg.maxSearchResults == 32u );
			CHECK( cfg.enableFuzzySubsequenceMatch );
			CHECK( cfg.strictVramBudgetEnforcement );
			CHECK( cfg.requireKnownPresets );
		}
	}

	// Positive programmatic override
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "API/SceneRecipeDslAndPresetExplorer",
								   R"({
										"default_vram_ceiling_mib": 128.0,
										"max_presets_per_recipe": 12,
										"max_search_results": 16,
										"enable_fuzzy_subsequence_match": false,
										"strict_vram_budget_enforcement": false
									})" );
		auto cfgRes = SceneRecipeDslAndPresetExplorerConfig::loadDefaultConfig( reg );
		CHECK( static_cast<bool>( cfgRes ) );
		if ( cfgRes ) {
			const auto& cfg = *cfgRes.value();
			CHECK_NEAR( cfg.defaultVramCeilingMiB, 128.0f, 1e-5 );
			CHECK( cfg.maxPresetsPerRecipe == 12u );
			CHECK( cfg.maxSearchResults == 16u );
			CHECK( !cfg.enableFuzzySubsequenceMatch );
			CHECK( !cfg.strictVramBudgetEnforcement );
			CHECK( cfg.requireKnownPresets );
		}
	}

	// Negative controls: UnknownKey, RangeViolation, SchemaVersionMismatch, TypeMismatch, ParseError
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "API/SceneRecipeDslAndPresetExplorer", R"({"unknown_extra_flag": true})" );
		auto rUnknown = loadConfig<SceneRecipeDslAndPresetExplorerConfig>( reg );
		CHECK( !static_cast<bool>( rUnknown ) );
		CHECK( rUnknown.error().code == ConfigErrorCode::UnknownKey );

		reg.clearOverrides();
		reg.setEngineOverrideJson( "API/SceneRecipeDslAndPresetExplorer", R"({"default_vram_ceiling_mib": 0.0})" );
		auto rRangeCeiling = loadConfig<SceneRecipeDslAndPresetExplorerConfig>( reg );
		CHECK( !static_cast<bool>( rRangeCeiling ) );
		CHECK( rRangeCeiling.error().code == ConfigErrorCode::RangeViolation );

		reg.clearOverrides();
		reg.setEngineOverrideJson( "API/SceneRecipeDslAndPresetExplorer", R"({"max_presets_per_recipe": 0})" );
		auto rRangePresets = loadConfig<SceneRecipeDslAndPresetExplorerConfig>( reg );
		CHECK( !static_cast<bool>( rRangePresets ) );
		CHECK( rRangePresets.error().code == ConfigErrorCode::RangeViolation );

		reg.clearOverrides();
		reg.setEngineOverrideJson( "API/SceneRecipeDslAndPresetExplorer", R"({"max_search_results": 0})" );
		auto rRangeResults = loadConfig<SceneRecipeDslAndPresetExplorerConfig>( reg );
		CHECK( !static_cast<bool>( rRangeResults ) );
		CHECK( rRangeResults.error().code == ConfigErrorCode::RangeViolation );

		reg.clearOverrides();
		reg.setEngineOverrideJson( "API/SceneRecipeDslAndPresetExplorer", R"({"schema_version": 7})" );
		auto rSchema = loadConfig<SceneRecipeDslAndPresetExplorerConfig>( reg );
		CHECK( !static_cast<bool>( rSchema ) );
		CHECK( rSchema.error().code == ConfigErrorCode::SchemaVersionMismatch );

		reg.clearOverrides();
		reg.setEngineOverrideJson( "API/SceneRecipeDslAndPresetExplorer", R"({"enabled": "yes"})" );
		auto rType = loadConfig<SceneRecipeDslAndPresetExplorerConfig>( reg );
		CHECK( !static_cast<bool>( rType ) );
		CHECK( rType.error().code == ConfigErrorCode::TypeMismatch );

		reg.clearOverrides();
		reg.setEngineOverrideJson( "API/SceneRecipeDslAndPresetExplorer", R"({"default_vram_ceiling_mib": NaN})" );
		auto rParse = loadConfig<SceneRecipeDslAndPresetExplorerConfig>( reg );
		CHECK( !static_cast<bool>( rParse ) );
		CHECK( rParse.error().code == ConfigErrorCode::ParseError );
	}

	// Zero-cost disabled path (`enabled: false`): 0 heap allocations on index, search, compile & apply!
	{
		ConfigRegistry reg;
		reg.setEngineOverrideJson( "API/SceneRecipeDslAndPresetExplorer", R"({"enabled": false})" );
		PresetExplorer explorer;
		auto initRes = explorer.initialize( reg );
		CHECK( static_cast<bool>( initRes ) );
		CHECK( !explorer.isEnabled() );

		const SceneRecipeDslAndPresetExplorerConfig disabledCfg = explorer.config();
		const PresetLibrary lib{};
		const PresetSearchQuery emptyQuery{};
		const SceneRecipe sampleRecipe = SceneRecipe::create( "DisabledProbe" )
											 .profile( SceneStudioProfile::MinimalLookDev )
											 .withPreset( "NoirRain_Anamorphic_5222" )
											 .build();
		const uint64_t genBefore = reg.generation();

		uint64_t allocsAfterCompile = 0u;
		uint64_t allocsAfterApply = 0u;
		std::optional<StudioResult<size_t>> applyResOpt;
		auto idxRes = studioOk<size_t>( 999u );
		std::vector<PresetSearchHit> hits;
		auto planRes = studioOk<CompiledScenePlan>( CompiledScenePlan{} );
		{
			ScopedZeroAllocProbe probe;
			idxRes = explorer.indexFromLibrary( lib );
			hits = explorer.search( emptyQuery );
			planRes = SceneRecipeCompiler::compileWithConfig( sampleRecipe, explorer, disabledCfg );
			allocsAfterCompile = probe.allocations();
			if ( planRes ) {
				applyResOpt.emplace( SceneRecipeCompiler::applyToRegistry( planRes.value(), reg ) );
			}
			allocsAfterApply = probe.allocations();
		}
		CHECK( static_cast<bool>( idxRes ) && idxRes.value() == 0u );
		CHECK( explorer.presetCount() == 0u );
		CHECK( hits.empty() );
		CHECK( static_cast<bool>( planRes ) && planRes.value().disabled );
		CHECK( planRes.value().studioEnableMask == 0u );
		CHECK( allocsAfterCompile == 0ull );
		CHECK( applyResOpt.has_value() && static_cast<bool>( *applyResOpt ) && applyResOpt->value() == 0u );
		CHECK( reg.generation() == genBefore );
		CHECK( allocsAfterApply == 0ull );
	}

	std::cout << "[PASS] 1. Strict Engine config, negative controls & zero-cost disabled path\n";
}

// ============================================================================
// 2. Fluent SceneRecipe DSL, Strict JSON Round-Trip, Compiler & Atomic Apply
// ============================================================================
void testFluentRecipeDslCompilerAndAtomicApply() {
	using namespace engine::api;
	using namespace engine::core;

	// Build fluent recipe matching the Pillar #9 specification
	const OrraSceneRecipe recipe =
		SceneRecipe::create( "StormyCathedral" )
			.profile( SceneStudioProfile::CinematicProduction )
			.withPreset( "NoirRain_Anamorphic_5222" )
			.withWeatherPreset( "CoastalDownpour" )
			.withDirectorIntent( "intimate tension" )
			.withAudioProfile( "CathedralReverb" )
			.withCameraLens( engine::units::Meters{ 0.050f }, 2.0f ) // 50mm T2.0
			.withVramCeilingMiB( 48.0f )
			.withConfigPatch( "Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction",
							  R"({"vram_budget_mib": 12.0})" )
			.withTags( { "cinematic", "rain", "cathedral" } )
			.build();

	CHECK( recipe.name == "StormyCathedral" );
	CHECK( recipe.profile == SceneStudioProfile::CinematicProduction );
	CHECK( recipe.presetIds.size() == 1u && recipe.presetIds[0] == "NoirRain_Anamorphic_5222" );
	CHECK( recipe.weatherPreset.has_value() && *recipe.weatherPreset == "CoastalDownpour" );
	CHECK( recipe.directorIntent.has_value() && *recipe.directorIntent == "intimate tension" );
	CHECK( recipe.audioProfile.has_value() && *recipe.audioProfile == "CathedralReverb" );
	CHECK( recipe.cameraLens.has_value() );
	if ( recipe.cameraLens.has_value() ) {
		CHECK_NEAR( recipe.cameraLens->focalLengthMm(), 50.0f, 1e-4 );
		CHECK_NEAR( recipe.cameraLens->apertureTStop, 2.0f, 1e-5 );
	}
	CHECK( recipe.vramCeilingMiB.has_value() );
	CHECK_NEAR( *recipe.vramCeilingMiB, 48.0f, 1e-5 );
	CHECK( recipe.configPatches.size() == 1u );

	// Strict JSON serialization & deserialization round-trip
	const std::string recipeJson = recipe.toJson();
	auto parsedJsonDoc = parseConfigJson( recipeJson, "<StormyCathedral.recipe.json>" );
	CHECK( static_cast<bool>( parsedJsonDoc ) && parsedJsonDoc.value().isObject() );

	auto parsedRecipeRes = SceneRecipe::fromJson( recipeJson, "StormyCathedral.recipe.json" );
	CHECK( static_cast<bool>( parsedRecipeRes ) );
	if ( parsedRecipeRes ) {
		const SceneRecipe& rt = parsedRecipeRes.value();
		CHECK( rt.name == recipe.name );
		CHECK( rt.profile == recipe.profile );
		CHECK( rt.presetIds == recipe.presetIds );
		CHECK( rt.weatherPreset == recipe.weatherPreset );
		CHECK( rt.directorIntent == recipe.directorIntent );
		CHECK( rt.audioProfile == recipe.audioProfile );
		CHECK( rt.cameraLens == recipe.cameraLens );
		CHECK( rt.vramCeilingMiB == recipe.vramCeilingMiB );
		CHECK( rt.tags == recipe.tags );
		CHECK( rt.configPatches.size() == 1u );
		CHECK( rt.configPatches[0].modulePath == recipe.configPatches[0].modulePath );
	}

	// Negative JSON controls for SceneRecipe::fromJson
	{
		auto rUnknown = SceneRecipe::fromJson( R"({"schema_version": 1, "name": "Bad", "mystery_key": 42})" );
		CHECK( !static_cast<bool>( rUnknown ) );
		CHECK( rUnknown.error().code == StudioErrorCode::ConfigFailure );

		auto rSchema = SceneRecipe::fromJson( R"({"schema_version": 2, "name": "Bad"})" );
		CHECK( !static_cast<bool>( rSchema ) );

		auto rProfile = SceneRecipe::fromJson( R"({"schema_version": 1, "name": "Bad", "profile": "BogusProfile"})" );
		CHECK( !static_cast<bool>( rProfile ) );

		auto rNaN = SceneRecipe::fromJson( R"({"schema_version": 1, "name": "Bad", "vram_ceiling_mib": NaN})" );
		CHECK( !static_cast<bool>( rNaN ) );

		auto rDup = SceneRecipe::fromJson( R"({"schema_version": 1, "name": "A", "name": "B"})" );
		CHECK( !static_cast<bool>( rDup ) );
	}

	// Compile both the C++-built recipe and JSON-deserialized recipe against real PresetLibrary
	ConfigRegistry reg;
	const PresetLibrary presetLib{};

	auto planRes = SceneRecipeCompiler::compile( recipe, presetLib, reg );
	CHECK( static_cast<bool>( planRes ) );
	if ( planRes ) {
		const CompiledScenePlan& plan = planRes.value();
		CHECK( !plan.disabled );
		CHECK( plan.recipeName == "StormyCathedral" );
		CHECK( plan.resolvedPresetIds.size() == 1u );
		CHECK( plan.resolvedPresetIds[0] == "LookDev/NoirRain_Anamorphic_5222" );
		CHECK( plan.hasStudio( SceneStudioBit::CoreAndStreaming ) );
		CHECK( plan.hasStudio( SceneStudioBit::VisualsAndMaterials ) );
		CHECK( plan.hasStudio( SceneStudioBit::Audio ) );
		CHECK( plan.hasStudio( SceneStudioBit::WorldAndWeather ) );
		CHECK( plan.hasStudio( SceneStudioBit::CinemaAndAutomation ) );
		CHECK( plan.hasStudio( SceneStudioBit::FrontierRender ) );
		CHECK( !plan.hasStudio( SceneStudioBit::Physics ) );
		CHECK( plan.vramBudget.withinBudget );
		CHECK_NEAR( plan.vramBudget.studioBaselineMiB, 17.0f, 1e-4 );
		CHECK_NEAR( plan.vramBudget.presetOverlaysMiB, 16.0f, 1e-4 );
		CHECK_NEAR( plan.vramBudget.configPatchesMiB, 12.0f, 1e-4 );
		CHECK_NEAR( plan.vramBudget.estimatedTotalMiB, 45.0f, 1e-4 );
		CHECK_NEAR( plan.vramBudget.ceilingMiB, 48.0f, 1e-4 );
		CHECK_NEAR( plan.vramBudget.headroomMiB, 3.0f, 1e-4 );
		CHECK( plan.recipeHash64 != 0ull );

		const MergedConfigPatch* denoiserPatch =
			plan.findConfigPatch( "Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction" );
		CHECK( denoiserPatch != nullptr );
		if ( denoiserPatch != nullptr ) {
			CHECK( denoiserPatch->moduleRelPath ==
				   "Render/Denoising/spatiotemporal_denoiser_and_ray_reconstruction_config.json" );
			CHECK( denoiserPatch->mergedJson == R"({"vram_budget_mib":12.0})" );
		}

		// Deterministic hash equality across C++ builder vs JSON round-trip!
		if ( parsedRecipeRes ) {
			auto rtPlanRes = SceneRecipeCompiler::compile( parsedRecipeRes.value(), presetLib, reg );
			CHECK( static_cast<bool>( rtPlanRes ) );
			if ( rtPlanRes ) {
				CHECK( rtPlanRes.value().recipeHash64 == plan.recipeHash64 );
				CHECK( rtPlanRes.value().studioEnableMask == plan.studioEnableMask );
				CHECK( rtPlanRes.value().resolvedPresetIds == plan.resolvedPresetIds );
			}
		}

		// Changing recipe lens must alter recipeHash64
		const SceneRecipe tweakedRecipe =
			SceneRecipe::create( "StormyCathedral" )
				.profile( SceneStudioProfile::CinematicProduction )
				.withPreset( "NoirRain_Anamorphic_5222" )
				.withWeatherPreset( "CoastalDownpour" )
				.withDirectorIntent( "intimate tension" )
				.withAudioProfile( "CathedralReverb" )
				.withCameraLens( engine::units::Meters{ 0.085f }, 2.0f ) // 85mm instead of 50mm
				.withVramCeilingMiB( 48.0f )
				.withConfigPatch( "Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction",
								  R"({"vram_budget_mib": 12.0})" )
				.build();
		auto tweakedPlanRes = SceneRecipeCompiler::compile( tweakedRecipe, presetLib, reg );
		CHECK( static_cast<bool>( tweakedPlanRes ) );
		if ( tweakedPlanRes ) {
			CHECK( tweakedPlanRes.value().recipeHash64 != plan.recipeHash64 );
		}

		// Atomic applyToRegistry: verify BOTH PresetLibrary layer AND config patch reach consumers!
		ConfigRegistry liveReg;
		auto applyRes = SceneRecipeCompiler::applyToRegistry( plan, liveReg );
		CHECK( static_cast<bool>( applyRes ) );
		if ( applyRes ) {
			CHECK( applyRes.value() == 2u ); // 1 preset + 1 config patch
			const auto layers = liveReg.presetLayers();
			CHECK( layers != nullptr && layers->size() == 1u &&
				   layers->at( 0u ).id == "LookDev/NoirRain_Anamorphic_5222" );

			// Verify preset layer actually applied LookDev/NoirRain_Anamorphic_5222 (40mm 2x anamorphic)!
			auto lensProbe = liveReg.loadEngine<PhysicalLensProbeConfig>( "Camera/PhysicalLens" );
			CHECK( static_cast<bool>( lensProbe ) );
			if ( lensProbe ) {
				CHECK_NEAR( lensProbe.value()->focalLengthMm, 40.0f, 1e-4 );
				CHECK_NEAR( lensProbe.value()->anamorphicSqueeze, 2.0f, 1e-4 );
			}

			// Verify config patch applied vram_budget_mib = 12.0f (override to 9.5f in second plan too)!
			auto denoiserProbe = liveReg.loadEngine<DenoiserVramProbeConfig>(
				"Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction" );
			CHECK( static_cast<bool>( denoiserProbe ) );
			if ( denoiserProbe ) {
				CHECK_NEAR( denoiserProbe.value()->vramBudgetMiB, 12.0f, 1e-4 );
			}

			// Now apply a second recipe overriding denoiser vram_budget_mib to 9.5f and confirm live hot-reload!
			const SceneRecipe compactRecipe =
				SceneRecipe::create( "CompactDenoiser" )
					.profile( SceneStudioProfile::MinimalLookDev )
					.withPreset( "GoldenHour_Cinema_Vision3" )
					.withVramCeilingMiB( 48.0f )
					.withConfigPatch( "Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction",
									  R"({"vram_budget_mib": 9.5})" )
					.build();
			auto compactPlan = SceneRecipeCompiler::compile( compactRecipe, presetLib, liveReg );
			CHECK( static_cast<bool>( compactPlan ) );
			if ( compactPlan ) {
				auto applyCompact = SceneRecipeCompiler::applyToRegistry( compactPlan.value(), liveReg );
				CHECK( static_cast<bool>( applyCompact ) );
				CHECK_NEAR( liveReg.get<DenoiserVramProbeConfig>().vramBudgetMiB, 9.5f, 1e-4 );
				CHECK_NEAR( liveReg.get<PhysicalLensProbeConfig>().focalLengthMm, 50.0f, 1e-4 );
				CHECK_NEAR( liveReg.get<PhysicalLensProbeConfig>().anamorphicSqueeze, 1.0f, 1e-4 );
			}

			// Atomic rollback negative control: pre-load CoreAndStreamingStudioConfig, apply an invalid
			// range patch, and confirm `liveReg` rolls back cleanly to prior valid state!
			auto coreBefore = loadConfig<CoreAndStreamingStudioConfig>( liveReg );
			CHECK( static_cast<bool>( coreBefore ) );
			const uint32_t priorReserve = coreBefore ? coreBefore.value().defaultEntityReserve : 0u;
			const auto layersBeforeRollback = liveReg.presetLayers();

			CompiledScenePlan badPlan{};
			badPlan.recipeName = "InvalidRangeRollback";
			badPlan.mergedConfigPatches.push_back( MergedConfigPatch{
				"API/core_and_streaming_studio_config.json",
				R"({"default_entity_reserve":0})",
				{ "API/CoreAndStreamingStudio" },
			} );
			auto rollbackRes = SceneRecipeCompiler::applyToRegistry( badPlan, liveReg );
			CHECK( !static_cast<bool>( rollbackRes ) );
			CHECK( rollbackRes.error().code == StudioErrorCode::ConfigFailure );
			CHECK( liveReg.get<CoreAndStreamingStudioConfig>().defaultEntityReserve == priorReserve );
			CHECK( liveReg.presetLayers() == layersBeforeRollback );
		}
	}

	// Compiler Negative Controls: unknown preset, duplicate preset, over-VRAM-ceiling, invalid patch key,
	// and strict conflict rejection
	{
		ConfigRegistry negReg;

		// 1) Unknown preset rejected
		const SceneRecipe badPresetRecipe = SceneRecipe::create( "UnknownPresetScene" )
												.profile( SceneStudioProfile::MinimalLookDev )
												.withPreset( "LookDev/DoesNotExist_9999" )
												.build();
		auto unknownRes = SceneRecipeCompiler::compile( badPresetRecipe, presetLib, negReg );
		CHECK( !static_cast<bool>( unknownRes ) );
		CHECK( unknownRes.error().code == StudioErrorCode::PresetFailure );

		// 2) Duplicate preset overlay (same canonical preset via short name + full ID) rejected
		const SceneRecipe dupPresetRecipe = SceneRecipe::create( "DupPresetScene" )
												.profile( SceneStudioProfile::MinimalLookDev )
												.withPreset( "NoirRain_Anamorphic_5222" )
												.withPreset( "LookDev/NoirRain_Anamorphic_5222" )
												.build();
		auto dupRes = SceneRecipeCompiler::compile( dupPresetRecipe, presetLib, negReg );
		CHECK( !static_cast<bool>( dupRes ) );
		CHECK( dupRes.error().code == StudioErrorCode::PresetFailure );

		// 3) Over-VRAM-ceiling rejected under strict_vram_budget_enforcement = true
		const SceneRecipe overBudgetRecipe =
			SceneRecipe::create( "OverBudgetCathedral" )
				.profile( SceneStudioProfile::CinematicProduction )
				.withPreset( "NoirRain_Anamorphic_5222" )
				.withVramCeilingMiB( 24.0f ) // 17 studio + 16 preset + 12 patch = 45 MiB > 24 MiB!
				.withConfigPatch( "Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction",
								  R"({"vram_budget_mib": 12.0})" )
				.build();
		auto overRes = SceneRecipeCompiler::compile( overBudgetRecipe, presetLib, negReg );
		CHECK( !static_cast<bool>( overRes ) );
		CHECK( overRes.error().code == StudioErrorCode::InvalidArgument );

		// Non-strict VRAM mode warns instead of failing
		ConfigRegistry warnReg;
		warnReg.setEngineOverrideJson( "API/SceneRecipeDslAndPresetExplorer",
									   R"({"strict_vram_budget_enforcement": false})" );
		auto warnRes = SceneRecipeCompiler::compile( overBudgetRecipe, presetLib, warnReg );
		CHECK( static_cast<bool>( warnRes ) );
		if ( warnRes ) {
			CHECK( !warnRes.value().vramBudget.withinBudget );
			CHECK( warnRes.value().vramBudget.headroomMiB < 0.0f );
			CHECK( !warnRes.value().warnings.empty() );
		}

		// 4) Unknown key in config patch rejected against real base Engine/Config schema
		const SceneRecipe badPatchRecipe =
			SceneRecipe::create( "BadPatchKey" )
				.profile( SceneStudioProfile::MinimalLookDev )
				.withConfigPatch( "Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction",
								  R"({"nonexistent_denoiser_knob": 42})" )
				.build();
		auto badPatchRes = SceneRecipeCompiler::compile( badPatchRecipe, presetLib, negReg );
		CHECK( !static_cast<bool>( badPatchRes ) );
		CHECK( badPatchRes.error().code == StudioErrorCode::ConfigFailure );

		// 5) Conflicting stacked presets detected in plan.overlayConflicts AND rejected when strict
		const SceneRecipe conflictRecipe = SceneRecipe::create( "ConflictingLookDev" )
											   .profile( SceneStudioProfile::MinimalLookDev )
											   .withPreset( "GoldenHour_Cinema_Vision3" )
											   .withPreset( "NoirRain_Anamorphic_5222" )
											   .withVramCeilingMiB( 64.0f )
											   .build();
		auto conflictPlanRes = SceneRecipeCompiler::compile( conflictRecipe, presetLib, negReg );
		CHECK( static_cast<bool>( conflictPlanRes ) );
		if ( conflictPlanRes ) {
			CHECK( !conflictPlanRes.value().overlayConflicts.empty() );
		}

		const SceneRecipe strictConflictRecipe = SceneRecipe::create( "StrictConflictingLookDev" )
													 .profile( SceneStudioProfile::MinimalLookDev )
													 .withPreset( "GoldenHour_Cinema_Vision3" )
													 .withPreset( "NoirRain_Anamorphic_5222" )
													 .withVramCeilingMiB( 64.0f )
													 .rejectPresetConflicts( true )
													 .build();
		auto strictConflictRes = SceneRecipeCompiler::compile( strictConflictRecipe, presetLib, negReg );
		CHECK( !static_cast<bool>( strictConflictRes ) );
		CHECK( strictConflictRes.error().code == StudioErrorCode::PresetFailure );
	}

	std::cout << "[PASS] 2. Fluent SceneRecipe DSL, JSON round-trip, compiler & atomic apply\n";
}

// ============================================================================
// 3. Live PresetExplorer Over All Shipped Presets: Fuzzy Search, Budget Filter,
//    Leaf Diff, Stack Preview & Live Sparse Delta Capture
// ============================================================================
void testLivePresetExplorerOverShippedCatalog() {
	using namespace engine::api;
	using namespace engine::core;

	ConfigRegistry reg;
	PresetExplorer explorer;
	CHECK( static_cast<bool>( explorer.initialize( reg ) ) );

	const PresetLibrary presetLib{};
	auto countRes = explorer.indexFromLibrary( presetLib );
	CHECK( static_cast<bool>( countRes ) );
	const size_t indexedCount = countRes ? countRes.value() : 0u;
	CHECK( indexedCount >= 3600u ); // Real shipped catalog contains 3,643 presets!
	CHECK( explorer.presetCount() == indexedCount );

	// ---- 3A. Ranked Fuzzy & Token Search ("rain anamorphic", "cathedral", "noir") ----
	{
		PresetSearchQuery qRainAnamorphic{};
		qRainAnamorphic.text = "rain anamorphic";
		qRainAnamorphic.limit = 10u;
		const auto hits = explorer.search( qRainAnamorphic );
		CHECK( !hits.empty() );
		if ( !hits.empty() ) {
			CHECK( hits[0].id == "LookDev/NoirRain_Anamorphic_5222" );
			CHECK( hits[0].score > 0.0f );
			CHECK_NEAR( hits[0].estimatedVramMiB, 16.0f, 1e-4 );
		}
	}

	{
		PresetSearchQuery qCathedral{};
		qCathedral.text = "cathedral";
		qCathedral.limit = 20u;
		const auto hits = explorer.search( qCathedral );
		CHECK( hits.size() >= 15u );
		if ( !hits.empty() ) {
			CHECK( hits[0].id == "Subsystems/Audio/Cathedral_RichAcousticPortals" );
		}
		bool foundLookDevCathedral = false;
		for ( const auto& h : hits ) {
			if ( h.id == "LookDev/MoonlitCathedral_Candlelight" ) {
				foundLookDevCathedral = true;
			}
			// Every hit must mention cathedral in id, title, summary, or tags
			std::string combined = h.id + " " + h.title + " " + h.summary;
			for ( const auto& tag : h.tags ) {
				combined += " " + tag;
			}
			CHECK( engine::api::detail::toLowerAscii( combined ).find( "cathedral" ) != std::string::npos );
		}
		CHECK( foundLookDevCathedral );
	}

	{
		PresetSearchQuery qNoir{};
		qNoir.text = "noir";
		qNoir.limit = 10u;
		const auto hits = explorer.search( qNoir );
		CHECK( !hits.empty() );
		if ( !hits.empty() ) {
			CHECK( hits[0].id == "LookDev/NoirRain_Anamorphic_5222" );
		}
	}

	// Fuzzy subsequence match verification (enabled vs disabled)
	{
		PresetSearchQuery qFuzzy{};
		qFuzzy.text = "anmrphc"; // ordered subsequence of "anamorphic"
		qFuzzy.domain = "LookDev";
		qFuzzy.limit = 8u;
		const auto fuzzyHits = explorer.search( qFuzzy );
		bool foundNoirViaFuzzy = false;
		for ( const auto& h : fuzzyHits ) {
			if ( h.id == "LookDev/NoirRain_Anamorphic_5222" ) {
				foundNoirViaFuzzy = true;
			}
		}
		CHECK( foundNoirViaFuzzy );

		SceneRecipeDslAndPresetExplorerConfig noFuzzyCfg = explorer.config();
		noFuzzyCfg.enableFuzzySubsequenceMatch = false;
		PresetExplorer strictExplorer( noFuzzyCfg );
		CHECK( static_cast<bool>( strictExplorer.indexFromLibrary( presetLib ) ) );
		const auto strictHits = strictExplorer.search( qFuzzy );
		CHECK( strictHits.empty() );
	}

	// VRAM-budget filter + domain + requiredTags + touchedModuleSubstring + limit
	{
		PresetSearchQuery qBudget{};
		qBudget.text = "cinema";
		qBudget.maxEstimatedVramMiB = 16.0f;
		qBudget.touchedModuleSubstring = "physical_lens_config.json";
		qBudget.limit = 12u;
		const auto budgetHits = explorer.search( qBudget );
		CHECK( !budgetHits.empty() );
		CHECK( budgetHits.size() <= 12u );
		bool foundGoldenHour = false;
		for ( const auto& h : budgetHits ) {
			CHECK( h.estimatedVramMiB <= 16.0f );
			bool touchesLens = false;
			for ( const auto& mod : h.overriddenModules ) {
				if ( engine::api::detail::toLowerAscii( mod ).find( "physical_lens_config.json" ) != std::string::npos ) {
					touchesLens = true;
					break;
				}
			}
			CHECK( touchesLens );
			if ( h.id == "LookDev/GoldenHour_Cinema_Vision3" ) {
				foundGoldenHour = true;
			}
		}
		CHECK( foundGoldenHour );

		// Required tags filter
		PresetSearchQuery qTagged{};
		qTagged.domain = "LookDev";
		qTagged.requiredTags = { "lookdev", "rain", "anamorphic" };
		const auto tagHits = explorer.search( qTagged );
		CHECK( tagHits.size() == 1u );
		if ( !tagHits.empty() ) {
			CHECK( tagHits[0].id == "LookDev/NoirRain_Anamorphic_5222" );
		}
	}

	// ---- 3B. Leaf-Level JSON Diff: GoldenHour_Cinema_Vision3 vs NoirRain_Anamorphic_5222 ----
	{
		auto diffRes = explorer.diffPresets( "GoldenHour_Cinema_Vision3", "NoirRain_Anamorphic_5222" );
		CHECK( static_cast<bool>( diffRes ) );
		if ( diffRes ) {
			const PresetDiffReport& diff = diffRes.value();
			CHECK( diff.presetIdA == "LookDev/GoldenHour_Cinema_Vision3" );
			CHECK( diff.presetIdB == "LookDev/NoirRain_Anamorphic_5222" );
			CHECK( !diff.added.empty() );
			CHECK( !diff.removed.empty() );
			CHECK( !diff.changed.empty() );
			CHECK( diff.totalDifferences() > 20u );

			const ModulePresetDiff* lensMod = diff.findModule( "Camera/physical_lens_config.json" );
			CHECK( lensMod != nullptr );
			if ( lensMod != nullptr ) {
				bool sawFocalChange = false;
				bool sawSqueezeChange = false;
				bool sawMumpsAdded = false;
				bool sawDrRemoved = false;
				for ( const auto& c : lensMod->changed ) {
					if ( c.keyPath == "optics.focal_length_mm" ) {
						CHECK( c.valueA == "50.0" && c.valueB == "40.0" );
						sawFocalChange = true;
					} else if ( c.keyPath == "optics.anamorphic_squeeze" ) {
						CHECK( c.valueA == "1.0" && c.valueB == "2.0" );
						sawSqueezeChange = true;
					}
				}
				for ( const auto& a : lensMod->added ) {
					if ( a.keyPath == "optics.anamorphic_mumps" ) {
						CHECK( a.valueA.empty() && a.valueB == "0.18" );
						sawMumpsAdded = true;
					}
				}
				for ( const auto& r : lensMod->removed ) {
					if ( r.keyPath == "sensor.dynamic_range_stops" ) {
						CHECK( r.valueA == "16.0" && r.valueB.empty() );
						sawDrRemoved = true;
					}
				}
				CHECK( sawFocalChange );
				CHECK( sawSqueezeChange );
				CHECK( sawMumpsAdded );
				CHECK( sawDrRemoved );
			}

			// Module present only in B (added) and only in A (removed)
			const ModulePresetDiff* weatherMod = diff.findModule( "Materials/weathering_field_config.json" );
			CHECK( weatherMod != nullptr && !weatherMod->added.empty() && weatherMod->removed.empty() );
			const ModulePresetDiff* cloudsMod = diff.findModule( "World/Clouds/nubis_clouds_config.json" );
			CHECK( cloudsMod != nullptr && !cloudsMod->removed.empty() && cloudsMod->added.empty() );
		}

		// Self-diff has zero differences; unknown preset fails cleanly
		auto selfDiff = explorer.diffPresets( "NoirRain_Anamorphic_5222", "LookDev/NoirRain_Anamorphic_5222" );
		CHECK( static_cast<bool>( selfDiff ) && selfDiff.value().totalDifferences() == 0u );

		auto badDiff = explorer.diffPresets( "GoldenHour_Cinema_Vision3", "Nonexistent_Preset_Id" );
		CHECK( !static_cast<bool>( badDiff ) && badDiff.error().code == StudioErrorCode::PresetFailure );
	}

	// ---- 3C. Stack Simulation previewStack() with Winning Presets & ShadowedKeyConflict ----
	{
		const std::array<std::string_view, 2> stackIds = {
			"GoldenHour_Cinema_Vision3",
			"NoirRain_Anamorphic_5222",
		};
		auto previewRes = explorer.previewStack( std::span<const std::string_view>( stackIds ) );
		CHECK( static_cast<bool>( previewRes ) );
		if ( previewRes ) {
			const PresetStackPreview& preview = previewRes.value();
			CHECK( preview.resolvedPresetIds.size() == 2u );
			CHECK( preview.resolvedPresetIds[0] == "LookDev/GoldenHour_Cinema_Vision3" );
			CHECK( preview.resolvedPresetIds[1] == "LookDev/NoirRain_Anamorphic_5222" );
			CHECK_NEAR( preview.totalEstimatedVramMiB, 24.0f, 1e-4 ); // 8 MiB + 16 MiB
			CHECK( preview.valueConflictCount() > 0u );

			// Later layer wins overlapping leaf
			const StackResolvedLeaf* focalLeaf =
				preview.findLeaf( "Camera/physical_lens_config.json", "optics.focal_length_mm" );
			CHECK( focalLeaf != nullptr );
			if ( focalLeaf != nullptr ) {
				CHECK( focalLeaf->finalValueJson == "40.0" );
				CHECK( focalLeaf->winningPresetId == "LookDev/NoirRain_Anamorphic_5222" );
				CHECK( focalLeaf->winningLayerIndex == 1u );
				CHECK( focalLeaf->overwriteCount == 1u );
			}

			// Earlier-only leaf survives untouched
			const StackResolvedLeaf* drLeaf =
				preview.findLeaf( "Camera/physical_lens_config.json", "sensor.dynamic_range_stops" );
			CHECK( drLeaf != nullptr );
			if ( drLeaf != nullptr ) {
				CHECK( drLeaf->finalValueJson == "16.0" );
				CHECK( drLeaf->winningPresetId == "LookDev/GoldenHour_Cinema_Vision3" );
				CHECK( drLeaf->winningLayerIndex == 0u );
				CHECK( drLeaf->overwriteCount == 0u );
			}

			// Exact ShadowedKeyConflict recorded for focal_length_mm
			bool sawFocalConflict = false;
			for ( const auto& c : preview.shadowedConflicts ) {
				if ( c.moduleRelPath == "Camera/physical_lens_config.json" &&
					 c.keyPath == "optics.focal_length_mm" ) {
					CHECK( c.shadowedPresetId == "LookDev/GoldenHour_Cinema_Vision3" );
					CHECK( c.shadowedValueJson == "50.0" );
					CHECK( c.winningPresetId == "LookDev/NoirRain_Anamorphic_5222" );
					CHECK( c.winningValueJson == "40.0" );
					CHECK( c.valueChanged );
					sawFocalConflict = true;
				}
			}
			CHECK( sawFocalConflict );

			// Every merged module JSON cleanly re-parses as strict RFC 8259 JSON
			CHECK( !preview.mergedModuleJson.empty() );
			for ( const auto& [modRel, modJson] : preview.mergedModuleJson ) {
				auto reparsed = parseConfigJson( modJson, "<stack_preview:" + modRel + ">" );
				CHECK( static_cast<bool>( reparsed ) && reparsed.value().isObject() );
			}
		}
	}

	// ---- 3D. Live Sparse Delta Preset Capture (`captureDeltaPreset`) ----
	{
		const std::filesystem::path configRoot = engine::core::detail::discoverConfigRoot( {} );
		const std::filesystem::path baseEngineConfigDir = configRoot / "Engine" / "Config";

		const std::filesystem::path denoiserPath =
			baseEngineConfigDir / "Render/Denoising/spatiotemporal_denoiser_and_ray_reconstruction_config.json";
		const std::filesystem::path lensPath = baseEngineConfigDir / "Camera/physical_lens_config.json";
		const std::string denoiserBaseJson = readFileText( denoiserPath );
		const std::string lensBaseJson = readFileText( lensPath );
		CHECK( !denoiserBaseJson.empty() );
		CHECK( !lensBaseJson.empty() );

		// Build a live tuned version of denoiser where ONLY 2 leaves change (`vram_budget_mib` and `atrous_pass_count`),
		// while `Camera/physical_lens_config.json` remains 100% identical to base!
		auto denoiserParsed = parseConfigJson( denoiserBaseJson, denoiserPath.string() );
		CHECK( static_cast<bool>( denoiserParsed ) && denoiserParsed.value().isObject() );
		std::string denoiserLiveJson;
		if ( denoiserParsed && denoiserParsed.value().isObject() ) {
			ConfigObject liveObj = denoiserParsed.value().asObject().clone();
			liveObj.setOrInsert( "vram_budget_mib", 1u, 1u, ConfigValue::makeDouble( 9.5, 1u, 1u ) );
			liveObj.setOrInsert( "atrous_pass_count", 1u, 1u, ConfigValue::makeInt( 3, 1u, 1u ) );
			auto serLive = engine::api::detail::serializeConfigObjectCanonical( liveObj );
			CHECK( static_cast<bool>( serLive ) );
			if ( serLive ) {
				denoiserLiveJson = std::move( serLive ).value();
			}
		}

		const ModuleJsonMap baseByMod = {
			{ "Render/Denoising/spatiotemporal_denoiser_and_ray_reconstruction_config.json", denoiserBaseJson },
			{ "Camera/physical_lens_config.json", lensBaseJson },
		};
		const ModuleJsonMap liveByMod = {
			{ "Render/Denoising/spatiotemporal_denoiser_and_ray_reconstruction_config.json", denoiserLiveJson },
			{ "Camera/physical_lens_config.json", lensBaseJson }, // unchanged -> must NOT be emitted!
		};

		auto capRes = explorer.captureDeltaPreset(
			baseByMod, liveByMod, "LookDev/CapturedLeanDenoiser", "LookDev",
			{ "captured", "denoiser", "lean-vram" }, "Captured Lean Denoiser",
			"Sparse live delta reducing denoiser VRAM budget and atrous passes." );
		CHECK( static_cast<bool>( capRes ) );
		if ( capRes ) {
			const CapturedPresetManifest& cap = capRes.value();
			CHECK( cap.hasChanges() );
			CHECK( cap.id == "LookDev/CapturedLeanDenoiser" );
			CHECK( cap.category == "LookDev" );
			CHECK( cap.recommendedStackLayer == 3u );
			CHECK( cap.overriddenModules.size() == 1u ); // unchanged lens module omitted!
			CHECK( cap.overriddenModules[0] ==
				   "Render/Denoising/spatiotemporal_denoiser_and_ray_reconstruction_config.json" );
			CHECK( cap.totalModifiedLeaves == 2u ); // EXACTLY 2 leaves, 0 unchanged keys leaked!

			const CapturedModuleOverlay* ov = cap.findModuleOverlay(
				"Render/Denoising/spatiotemporal_denoiser_and_ray_reconstruction_config.json" );
			CHECK( ov != nullptr );
			if ( ov != nullptr ) {
				auto reparsedOv = parseConfigJson( ov->sparseOverlayJson, "<captured_sparse>" );
				CHECK( static_cast<bool>( reparsedOv ) && reparsedOv.value().isObject() );
				if ( reparsedOv && reparsedOv.value().isObject() ) {
					const ConfigObject& deltaObj = reparsedOv.value().asObject();
					CHECK( deltaObj.size() == 2u );
					CHECK( deltaObj.contains( "vram_budget_mib" ) );
					CHECK( deltaObj.contains( "atrous_pass_count" ) );
					// Unchanged keys MUST NOT leak into sparse diff!
					CHECK( !deltaObj.contains( "schema_version" ) );
					CHECK( !deltaObj.contains( "enabled" ) );
					CHECK( !deltaObj.contains( "default_width" ) );
					CHECK( !deltaObj.contains( "phi_luminance" ) );
					CHECK_NEAR( deltaObj.find( "vram_budget_mib" )->asNumber(), 9.5, 1e-6 );
					CHECK( deltaObj.find( "atrous_pass_count" )->asInt() == 3 );
				}
			}

			// Captured manifestJson passes strict PresetManifest::fromConfig!
			auto reparsedManifestDoc = parseConfigJson( cap.manifestJson, "<captured_manifest>" );
			CHECK( static_cast<bool>( reparsedManifestDoc ) && reparsedManifestDoc.value().isObject() );
			if ( reparsedManifestDoc && reparsedManifestDoc.value().isObject() ) {
				auto strictManifest =
					PresetManifest::fromConfig( reparsedManifestDoc.value().asObject(), "<captured_manifest>" );
				CHECK( static_cast<bool>( strictManifest ) );
			}

			// Captured directory preset AND catalog bundle BOTH pass PresetLibrary strict schema audit
			// against the real live Engine/Config base files!
			ScopedTempDir tmp( "captured_delta" );
			const std::filesystem::path presetDir = tmp.path / "CapturedLeanDenoiser";
			auto writeRes = cap.writeToDirectory( presetDir );
			CHECK( static_cast<bool>( writeRes ) );
			if ( writeRes ) {
				auto dirAudit = PresetLibrary::auditDirectorySchema( presetDir, baseEngineConfigDir );
				CHECK( static_cast<bool>( dirAudit ) );
				if ( dirAudit ) {
					CHECK( dirAudit.value().overlayFilesAudited == 1u );
					CHECK( dirAudit.value().leafKeysValidated == 2u );
				}
			}

			auto catJsonRes = cap.toCatalogJson( "CapturedSmokeCatalog" );
			CHECK( static_cast<bool>( catJsonRes ) );
			if ( catJsonRes ) {
				const std::filesystem::path catPath = tmp.path / "captured_smoke.preset_catalog.json";
				CHECK( writeFileText( catPath, catJsonRes.value() ) );
				auto catAudit = PresetLibrary::auditCatalogSchema( catPath, baseEngineConfigDir );
				CHECK( static_cast<bool>( catAudit ) );
				if ( catAudit ) {
					CHECK( catAudit.value().presetsAudited == 1u );
					CHECK( catAudit.value().overlaysAudited == 1u );
					CHECK( catAudit.value().leafKeysValidated == 2u );
				}
			}
		}

		// Identical live vs base produces empty delta (0 unchanged keys leaked!)
		auto emptyDeltaRes = explorer.captureDeltaPreset( baseByMod, baseByMod, "LookDev/NoOpDelta", "LookDev" );
		CHECK( static_cast<bool>( emptyDeltaRes ) );
		if ( emptyDeltaRes ) {
			CHECK( !emptyDeltaRes.value().hasChanges() );
			CHECK( emptyDeltaRes.value().totalModifiedLeaves == 0u );
			CHECK( emptyDeltaRes.value().moduleOverlays.empty() );
		}

		// Negative controls on captureDeltaPreset: unknown key & type mismatch rejected!
		const ModuleJsonMap badUnknownLive = {
			{ "Render/Denoising/spatiotemporal_denoiser_and_ray_reconstruction_config.json",
			  R"({"schema_version": 1, "fabricated_unknown_key": 7})" },
		};
		auto badUnknownCap = explorer.captureDeltaPreset(
			baseByMod, badUnknownLive, "LookDev/BadUnknown", "LookDev" );
		CHECK( !static_cast<bool>( badUnknownCap ) );
		CHECK( badUnknownCap.error().code == StudioErrorCode::ConfigFailure );

		const ModuleJsonMap badTypeLive = {
			{ "Render/Denoising/spatiotemporal_denoiser_and_ray_reconstruction_config.json",
			  R"({"vram_budget_mib": "not_a_number"})" },
		};
		auto badTypeCap = explorer.captureDeltaPreset( baseByMod, badTypeLive, "LookDev/BadType", "LookDev" );
		CHECK( !static_cast<bool>( badTypeCap ) );
		CHECK( badTypeCap.error().code == StudioErrorCode::ConfigFailure );

		// Constrained template overload works cleanly with std::unordered_map too!
		std::unordered_map<std::string, std::string> uBase{
			{ "Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction", denoiserBaseJson }
		};
		std::unordered_map<std::string, std::string> uLive{
			{ "Render/Denoising/SpatiotemporalDenoiserAndRayReconstruction", denoiserLiveJson }
		};
		auto uCapRes = PresetExplorer::captureDeltaPreset( uBase, uLive, "LookDev/UnorderedCapture", "LookDev" );
		CHECK( static_cast<bool>( uCapRes ) && uCapRes.value().totalModifiedLeaves == 2u );
	}

	std::cout << "[PASS] 3. Live PresetExplorer over " << indexedCount
			  << " shipped presets (fuzzy search, budget filter, diff, stack preview & sparse delta capture)\n";
}

} // namespace

int main() {
	@autoreleasepool {
		testStrictConfigAndDisabledZeroCostPath();
		testFluentRecipeDslCompilerAndAtomicApply();
		testLivePresetExplorerOverShippedCatalog();
	}

	if ( gFailures != 0 ) {
		std::cerr << "SceneRecipeDslAndPresetExplorerTest FAILED with " << gFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "SceneRecipeDslAndPresetExplorerTest PASSED (all strict config, zero-cost disabled path, "
				 "fluent DSL, JSON round-trip, compiler, atomic apply & live 3,643-preset explorer checks "
				 "green).\n";
	return 0;
}
