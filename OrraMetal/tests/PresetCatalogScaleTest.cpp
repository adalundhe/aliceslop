#include "Engine/Camera/CinemaFrontier/CinemaRigAndMotionControl.hpp"
#include "Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.hpp"
#include "Engine/Camera/CinemaFrontier/MultiElementLensOptics.hpp"
#include "Engine/Camera/CinemaLab/CinemaCameraController.hpp"
#include "Engine/Camera/CinemaLab/OpticalBenchAndMtfLab.hpp"
#include "Engine/Camera/CinemaLab/PhotochemicalFilmAndFilterLab.hpp"
#include "Engine/Camera/OpticalFiltersAndFilm.hpp"
#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Color/ColorManagement.hpp"
#include "Engine/Color/HdrDisplayAndGrading.hpp"
#include "Engine/Color/SpectralEngine.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PresetLibrary.hpp"
#include "Engine/Materials/WeatheringField.hpp"
#include "Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.hpp"
#include "Engine/Physics/Frontier/AeroVortexField.hpp"
#include "Engine/Physics/Thermo/Condensation.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/CinematicLightShaping.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/HeroLookDevOptics.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/StageCraftLedVolume.hpp"
#include "Engine/Render/Lighting/LightStudio.hpp"
#include "Engine/Render/Lighting/PhysicalSkyAtmosphere.hpp"
#include "Engine/Render/Lighting/RadianceCascades.hpp"
#include "Engine/Render/Lighting/SoftCachedShadows.hpp"
#include "Engine/Render/Lighting/SpectralCaustics.hpp"
#include "Engine/Render/PostProcess/PostProcess.hpp"
#include "Engine/Render/Visuals/GtaoAndTemporalVisuals.hpp"
#include "Engine/Render/Visuals/HybridReflections.hpp"
#include "Engine/Render/WaveOptics/GlintPolarizedVrs.hpp"
#include "Engine/World/Clouds/NubisClouds.hpp"
#include "Engine/World/GI/VoxelIrradiance.hpp"
#include "Engine/World/Terrain/TerrainClipmap.hpp"
#include "Engine/World/Terrain/Volumetric/TerrainSvtAndErosion.hpp"
#include "Engine/World/Terrain/Volumetric/VolumetricTerrainSdf.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unistd.h>
#include <unordered_map>
#include <vector>

namespace {

using namespace engine::core;

void expect( bool cond, const std::string& msg ) {
	if ( !cond )
		throw std::runtime_error( "PresetCatalogScaleTest failure: " + msg );
}

bool approx( float a, float b, float eps = 1e-4f ) noexcept {
	return std::fabs( a - b ) <= eps;
}

struct TempDirGuard {
	std::filesystem::path path;

	explicit TempDirGuard( std::string_view tag ) {
		path = std::filesystem::temp_directory_path() /
			   ( std::string( "orra_preset_catalog_scale_test_" ) + std::string( tag ) + "_" +
				 std::to_string( ::getpid() ) );
		std::error_code ec;
		std::filesystem::remove_all( path, ec );
		std::filesystem::create_directories( path );
	}

	~TempDirGuard() {
		std::error_code ec;
		std::filesystem::remove_all( path, ec );
	}
};

void writeTextFile( const std::filesystem::path& filePath, std::string_view content ) {
	std::filesystem::create_directories( filePath.parent_path() );
	std::ofstream ofs( filePath, std::ios::binary | std::ios::trunc );
	expect( static_cast<bool>( ofs ), "failed to open temp file for writing: " + filePath.string() );
	ofs.write( content.data(), static_cast<std::streamsize>( content.size() ) );
	ofs.flush();
	expect( static_cast<bool>( ofs ), "failed to write temp file: " + filePath.string() );
}

template <ConfigSchema T> void loadEngineSchema( ConfigRegistry& reg, std::string_view modulePath ) {
	auto res = reg.loadEngine<T>( modulePath );
	expect( static_cast<bool>( res ), "loadEngine<" + std::string( modulePath ) +
										  "> failed: " + ( res ? std::string{} : res.error().format() ) );
}

void loadAll32CatalogEngineConfigs( ConfigRegistry& reg ) {
	// Camera (8)
	loadEngineSchema<engine::camera::PhysicalLensConfig>( reg, "Camera/PhysicalLens" );
	loadEngineSchema<engine::camera::OpticalFiltersAndFilmConfig>( reg, "Camera/OpticalFiltersAndFilm" );
	loadEngineSchema<engine::camera::cinema_frontier::CinemaRigAndMotionControlConfig>(
		reg, "Camera/CinemaFrontier/CinemaRigAndMotionControl" );
	loadEngineSchema<engine::camera::cinema_frontier::CinemaSensorAndPrintConfig>(
		reg, "Camera/CinemaFrontier/CinemaSensorAndPrint" );
	loadEngineSchema<engine::camera::cinema_frontier::MultiElementLensOpticsConfig>(
		reg, "Camera/CinemaFrontier/MultiElementLensOptics" );
	loadEngineSchema<engine::camera::lab::CinemaCameraControllerConfig>(
		reg, "Camera/CinemaLab/CinemaCameraController" );
	loadEngineSchema<engine::camera::lab::OpticalBenchAndMtfLabConfig>(
		reg, "Camera/CinemaLab/OpticalBenchAndMtfLab" );
	loadEngineSchema<engine::camera::lab::PhotochemicalFilmAndFilterLabConfig>(
		reg, "Camera/CinemaLab/PhotochemicalFilmAndFilterLab" );

	// Color (3)
	loadEngineSchema<engine::color::ColorManagementConfig>( reg, "Color/ColorManagement" );
	loadEngineSchema<engine::color::HdrDisplayAndGradingConfig>( reg, "Color/HdrDisplayAndGrading" );
	loadEngineSchema<engine::color::SpectralEngineConfig>( reg, "Color/SpectralEngine" );

	// Render (12)
	loadEngineSchema<engine::render::lighting::LightStudioConfig>( reg, "Render/Lighting/LightStudio" );
	loadEngineSchema<engine::render::lighting::PhysicalSkyAtmosphereConfig>(
		reg, "Render/Lighting/PhysicalSkyAtmosphere" );
	loadEngineSchema<engine::render::lighting::cinema_frontier::CinematicLightShapingConfig>(
		reg, "Render/Lighting/CinemaFrontier/CinematicLightShaping" );
	loadEngineSchema<engine::render::lighting::cinema_frontier::StageCraftLedVolumeConfig>(
		reg, "Render/Lighting/CinemaFrontier/StageCraftLedVolume" );
	loadEngineSchema<engine::render::lighting::cinema_frontier::HeroLookDevOpticsConfig>(
		reg, "Render/Lighting/CinemaFrontier/HeroLookDevOptics" );
	loadEngineSchema<engine::render::lighting::SoftCachedShadowsConfig>( reg,
																		 "Render/Lighting/SoftCachedShadows" );
	loadEngineSchema<engine::render::lighting::SpectralCausticsConfig>( reg,
																		"Render/Lighting/SpectralCaustics" );
	loadEngineSchema<engine::render::lighting::RadianceCascadesConfig>( reg,
																		"Render/Lighting/RadianceCascades" );
	loadEngineSchema<engine::render::post::PostProcessConfig>( reg, "Render/PostProcess/PostProcess" );
	loadEngineSchema<engine::render::visuals::GtaoAndTemporalVisualsConfig>(
		reg, "Render/Visuals/GtaoAndTemporalVisuals" );
	loadEngineSchema<engine::render::visuals::HybridReflectionsConfig>( reg,
																		"Render/Visuals/HybridReflections" );
	loadEngineSchema<engine::render::wave_optics::GlintPolarizedVrsConfig>(
		reg, "Render/WaveOptics/GlintPolarizedVrs" );

	// World + Weathering + Physics (9)
	loadEngineSchema<engine::world::clouds::NubisCloudConfig>( reg, "World/Clouds/NubisClouds" );
	loadEngineSchema<engine::world::gi::VoxelIrradianceConfig>( reg, "World/GI/VoxelIrradiance" );
	loadEngineSchema<engine::world::terrain::TerrainClipmapConfig>( reg, "World/Terrain/TerrainClipmap" );
	loadEngineSchema<engine::world::terrain::volumetric::TerrainSvtAndErosionConfig>(
		reg, "World/Terrain/Volumetric/TerrainSvtAndErosion" );
	loadEngineSchema<engine::world::terrain::volumetric::VolumetricTerrainSdfConfig>(
		reg, "World/Terrain/Volumetric/VolumetricTerrainSdf" );
	loadEngineSchema<engine::materials::WeatheringFieldConfig>( reg, "Materials/WeatheringField" );
	loadEngineSchema<engine::physics::thermo::CondensationConfig>( reg, "Physics/Thermo/Condensation" );
	loadEngineSchema<engine::physics::fluids::frontier::OceanSpectrumCouplerConfig>(
		reg, "Physics/Fluids/Frontier/OceanSpectrumCoupler" );
	loadEngineSchema<engine::physics::frontier::AeroVortexFieldConfig>( reg,
																		"Physics/Frontier/AeroVortexField" );
}

using ValidatorFn = std::function<ConfigResult<engine::fx::Unit>( const ConfigObject&, std::string_view )>;

template <ConfigSchema T> ValidatorFn makeSchemaValidator() {
	return []( const ConfigObject& obj, std::string_view path ) -> ConfigResult<engine::fx::Unit> {
		auto parsed = T::fromConfig( obj, path );
		if ( !parsed )
			return configErr<engine::fx::Unit>( std::move( parsed ).error() );
		return configOk<engine::fx::Unit>( engine::fx::Unit{} );
	};
}

std::unordered_map<std::string, ValidatorFn> buildAll32Validators() {
	std::unordered_map<std::string, ValidatorFn> m;
	m["Camera/physical_lens_config.json"] = makeSchemaValidator<engine::camera::PhysicalLensConfig>();
	m["Camera/optical_filters_and_film_config.json"] =
		makeSchemaValidator<engine::camera::OpticalFiltersAndFilmConfig>();
	m["Camera/CinemaFrontier/cinema_rig_and_motion_control_config.json"] =
		makeSchemaValidator<engine::camera::cinema_frontier::CinemaRigAndMotionControlConfig>();
	m["Camera/CinemaFrontier/cinema_sensor_and_print_config.json"] =
		makeSchemaValidator<engine::camera::cinema_frontier::CinemaSensorAndPrintConfig>();
	m["Camera/CinemaFrontier/multi_element_lens_optics_config.json"] =
		makeSchemaValidator<engine::camera::cinema_frontier::MultiElementLensOpticsConfig>();
	m["Camera/CinemaLab/cinema_camera_controller_config.json"] =
		makeSchemaValidator<engine::camera::lab::CinemaCameraControllerConfig>();
	m["Camera/CinemaLab/optical_bench_and_mtf_lab_config.json"] =
		makeSchemaValidator<engine::camera::lab::OpticalBenchAndMtfLabConfig>();
	m["Camera/CinemaLab/photochemical_film_and_filter_lab_config.json"] =
		makeSchemaValidator<engine::camera::lab::PhotochemicalFilmAndFilterLabConfig>();
	m["Color/color_management_config.json"] = makeSchemaValidator<engine::color::ColorManagementConfig>();
	m["Color/hdr_display_and_grading_config.json"] =
		makeSchemaValidator<engine::color::HdrDisplayAndGradingConfig>();
	m["Color/spectral_engine_config.json"] = makeSchemaValidator<engine::color::SpectralEngineConfig>();
	m["Render/Lighting/light_studio_config.json"] =
		makeSchemaValidator<engine::render::lighting::LightStudioConfig>();
	m["Render/Lighting/physical_sky_atmosphere_config.json"] =
		makeSchemaValidator<engine::render::lighting::PhysicalSkyAtmosphereConfig>();
	m["Render/Lighting/CinemaFrontier/cinematic_light_shaping_config.json"] =
		makeSchemaValidator<engine::render::lighting::cinema_frontier::CinematicLightShapingConfig>();
	m["Render/Lighting/CinemaFrontier/stage_craft_led_volume_config.json"] =
		makeSchemaValidator<engine::render::lighting::cinema_frontier::StageCraftLedVolumeConfig>();
	m["Render/Lighting/CinemaFrontier/hero_look_dev_optics_config.json"] =
		makeSchemaValidator<engine::render::lighting::cinema_frontier::HeroLookDevOpticsConfig>();
	m["Render/Lighting/soft_cached_shadows_config.json"] =
		makeSchemaValidator<engine::render::lighting::SoftCachedShadowsConfig>();
	m["Render/Lighting/spectral_caustics_config.json"] =
		makeSchemaValidator<engine::render::lighting::SpectralCausticsConfig>();
	m["Render/Lighting/radiance_cascades_config.json"] =
		makeSchemaValidator<engine::render::lighting::RadianceCascadesConfig>();
	m["Render/PostProcess/post_process_config.json"] =
		makeSchemaValidator<engine::render::post::PostProcessConfig>();
	m["Render/Visuals/gtao_and_temporal_visuals_config.json"] =
		makeSchemaValidator<engine::render::visuals::GtaoAndTemporalVisualsConfig>();
	m["Render/Visuals/hybrid_reflections_config.json"] =
		makeSchemaValidator<engine::render::visuals::HybridReflectionsConfig>();
	m["Render/WaveOptics/glint_polarized_vrs_config.json"] =
		makeSchemaValidator<engine::render::wave_optics::GlintPolarizedVrsConfig>();
	m["World/Clouds/nubis_clouds_config.json"] = makeSchemaValidator<engine::world::clouds::NubisCloudConfig>();
	m["World/GI/voxel_irradiance_config.json"] =
		makeSchemaValidator<engine::world::gi::VoxelIrradianceConfig>();
	m["World/Terrain/terrain_clipmap_config.json"] =
		makeSchemaValidator<engine::world::terrain::TerrainClipmapConfig>();
	m["World/Terrain/Volumetric/terrain_svt_and_erosion_config.json"] =
		makeSchemaValidator<engine::world::terrain::volumetric::TerrainSvtAndErosionConfig>();
	m["World/Terrain/Volumetric/volumetric_terrain_sdf_config.json"] =
		makeSchemaValidator<engine::world::terrain::volumetric::VolumetricTerrainSdfConfig>();
	m["Materials/weathering_field_config.json"] =
		makeSchemaValidator<engine::materials::WeatheringFieldConfig>();
	m["Physics/Thermo/condensation_config.json"] =
		makeSchemaValidator<engine::physics::thermo::CondensationConfig>();
	m["Physics/Fluids/Frontier/ocean_spectrum_coupler_config.json"] =
		makeSchemaValidator<engine::physics::fluids::frontier::OceanSpectrumCouplerConfig>();
	m["Physics/Frontier/aero_vortex_field_config.json"] =
		makeSchemaValidator<engine::physics::frontier::AeroVortexFieldConfig>();
	return m;
}

void testCatalogScaleDiscoveryAndLatency() {
	const std::filesystem::path configRoot = detail::discoverConfigRoot( {} );
	const std::filesystem::path presetsRoot = configRoot / "Engine" / "Presets";
	const std::filesystem::path catalogsDir = presetsRoot / "Catalogs";

	// Ensure generous cap for full-scale multi-lane discovery while honoring config.
	PresetLibraryConfig cfg = PresetLibrary::config();
	if ( cfg.maxPresetsDiscovered < 16384u ) {
		cfg.maxPresetsDiscovered = 16384u;
		PresetLibrary::setConfig( cfg );
	}

	// 1. Timed discovery of ALL catalogs under Engine/Presets/Catalogs/ (MUST be < 50 ms!).
	const auto t0 = std::chrono::steady_clock::now();
	auto catRes = PresetLibrary::discover( catalogsDir );
	const auto t1 = std::chrono::steady_clock::now();
	const double catalogLoadMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();

	expect( static_cast<bool>( catRes ), "PresetLibrary::discover(Catalogs) failed: " +
											 ( catRes ? std::string{} : catRes.error().format() ) );
	expect( catalogLoadMs < 50.0,
			"Catalogs discovery took " + std::to_string( catalogLoadMs ) + " ms (must be < 50 ms!)" );

	const size_t nLens = PresetLibrary::listByCatalog( "CinemaLensesAndGates" ).size();
	const size_t nFilm = PresetLibrary::listByCatalog( "FilmStocksFiltersAndColor" ).size();
	const size_t nLight = PresetLibrary::listByCatalog( "LightingSkyAndAtmosphere" ).size();
	const size_t nWorld = PresetLibrary::listByCatalog( "WorldBiomesTerrainAndWeather" ).size();
	const size_t nC1 = nLens + nFilm + nLight + nWorld;

	expect( nLens >= 320u, "expected >= 320 CinemaLensesAndGates presets, got " + std::to_string( nLens ) );
	expect( nFilm >= 300u,
			"expected >= 300 FilmStocksFiltersAndColor presets, got " + std::to_string( nFilm ) );
	expect( nLight >= 280u,
			"expected >= 280 LightingSkyAndAtmosphere presets, got " + std::to_string( nLight ) );
	expect( nWorld >= 260u,
			"expected >= 260 WorldBiomesTerrainAndWeather presets, got " + std::to_string( nWorld ) );
	expect( nC1 >= 1160u, "expected >= 1160 C1 catalog presets, got " + std::to_string( nC1 ) );

	std::printf( "[Scale] Loaded %zu catalog presets (%zu C1: Lens=%zu Film=%zu Light=%zu World=%zu) in %.2f "
				 "ms (< 50 ms gate PASS)\n",
				 catRes.value().size(), nC1, nLens, nFilm, nLight, nWorld, catalogLoadMs );

	// 2. Unified discovery of BOTH directory presets AND all catalogs under Engine/Presets/.
	const auto t2 = std::chrono::steady_clock::now();
	auto allRes = PresetLibrary::discover( presetsRoot );
	const auto t3 = std::chrono::steady_clock::now();
	const double fullLoadMs = std::chrono::duration<double, std::milli>( t3 - t2 ).count();
	expect( static_cast<bool>( allRes ), "Unified PresetLibrary::discover(Presets) failed: " +
											 ( allRes ? std::string{} : allRes.error().format() ) );
	expect( allRes.value().size() >= catRes.value().size() + 20u,
			"Unified discovery must include both directory presets and all catalog presets" );

	// O(1) lookup + describe sanity on catalog entry.
	const std::string_view sampleId =
		"Catalog/CinemaLensesAndGates/PanavisionCSeriesAnam_40mm_T2_Super35_WideOpen";
	const auto found = PresetLibrary::find( sampleId );
	expect( found.has_value() && found->isCatalogPreset && found->catalogId == "CinemaLensesAndGates",
			"O(1) find() failed on catalog preset" );
	const auto desc = PresetLibrary::describe( sampleId );
	expect( static_cast<bool>( desc ) && desc.value().find( "Panavision C-Series" ) != std::string::npos,
			"describe() failed on catalog preset" );

	std::printf( "[Unified] Discovered %zu total presets (directory + catalogs) in %.2f ms\n",
				 allRes.value().size(), fullLoadMs );
}

void testExhaustiveAuditAndCppFromConfigOnAllC1Presets() {
	const std::filesystem::path configRoot = detail::discoverConfigRoot( {} );
	const std::filesystem::path baseConfigDir = configRoot / "Engine" / "Config";
	const std::filesystem::path catalogsDir = configRoot / "Engine" / "Presets" / "Catalogs";

	static constexpr std::array<std::string_view, 4> kC1Files = {
		"CinemaLensesAndGates.preset_catalog.json",
		"FilmStocksFiltersAndColor.preset_catalog.json",
		"LightingSkyAndAtmosphere.preset_catalog.json",
		"WorldBiomesTerrainAndWeather.preset_catalog.json",
	};

	const auto validators = buildAll32Validators();
	detail::BaseConfigCache baseCache{};

	size_t totalPresetsParsed = 0u;
	size_t totalModulesParsed = 0u;
	size_t totalLeavesAudited = 0u;

	const auto t0 = std::chrono::steady_clock::now();
	for ( const std::string_view fname : kC1Files ) {
		const std::filesystem::path cPath = catalogsDir / fname;
		auto auditRes = PresetLibrary::auditCatalogSchema( cPath, baseConfigDir );
		expect( static_cast<bool>( auditRes ), "auditCatalogSchema failed for " + std::string( fname ) + ": " +
												   ( auditRes ? std::string{} : auditRes.error().format() ) );
		totalLeavesAudited += auditRes.value().leafKeysValidated;

		auto parsedList = PresetLibrary::parseCatalogFile( cPath );
		expect( static_cast<bool>( parsedList ), "parseCatalogFile failed for " + std::string( fname ) );

		for ( const PresetManifest& preset : parsedList.value() ) {
			expect( preset.catalogOverrides != nullptr && !preset.catalogOverrides->empty(),
					"catalog preset missing overrides: " + preset.id );
			for ( const CatalogOverrideEntry& entry : *preset.catalogOverrides ) {
				const auto vIt = validators.find( entry.moduleRelPath );
				expect( vIt != validators.end(),
						"unregistered C++ fromConfig validator for module " + entry.moduleRelPath );

				auto baseRes = baseCache.loadBaseObject( baseConfigDir, entry.moduleRelPath, preset.id );
				expect( static_cast<bool>( baseRes ), "base config load failed for " + entry.moduleRelPath );

				const std::string virtualSrc = cPath.string() + "#" + preset.id + "::" + entry.moduleRelPath;
				auto mergedRes = mergeConfigObject( *baseRes.value(), entry.patch, virtualSrc );
				expect( static_cast<bool>( mergedRes ),
						"mergeConfigObject failed for " + virtualSrc + ": " +
							( mergedRes ? std::string{} : mergedRes.error().format() ) );

				auto cfgRes = vIt->second( mergedRes.value(), virtualSrc );
				expect( static_cast<bool>( cfgRes ), "REAL C++ fromConfig() failed for " + virtualSrc + ": " +
														 ( cfgRes ? std::string{} : cfgRes.error().format() ) );
				++totalModulesParsed;
			}
			++totalPresetsParsed;
		}
	}
	const auto t1 = std::chrono::steady_clock::now();
	const double parseMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();

	expect( totalPresetsParsed >= 1160u, "expected >= 1160 C1 presets parsed via C++ fromConfig()" );
	std::printf( "[Exhaustive C++ fromConfig] 100%% PASS on ALL %zu C1 presets (%zu module merges, %zu audited "
				 "leaves) in %.2f ms\n",
				 totalPresetsParsed, totalModulesParsed, totalLeavesAudited, parseMs );
}

void testLiveRegistryApplyStackDeepMergeAndPrecedence() {
	ConfigRegistry reg{};
	loadAll32CatalogEngineConfigs( reg );

	// Capture base defaults before applying anything.
	const float baseFocalMm = reg.get<engine::camera::PhysicalLensConfig>().defaultLens.focalLengthMm;
	const float baseSqueeze = reg.get<engine::camera::PhysicalLensConfig>().defaultLens.anamorphicSqueeze;
	const float baseShutterDeg = reg.get<engine::camera::PhysicalLensConfig>().defaultLens.shutterAngleDeg;
	const float baseCoverage = reg.get<engine::world::clouds::NubisCloudConfig>().coverage;
	const float baseMie = reg.get<engine::render::lighting::PhysicalSkyAtmosphereConfig>().defaultMieTurbidity;

	// 1. Single catalog preset apply() via ConfigRegistry::setEngineOverrideJson.
	{
		auto res = PresetLibrary::apply(
			reg, "Catalog/CinemaLensesAndGates/PanavisionCSeriesAnam_40mm_T2_Super35_WideOpen" );
		expect( static_cast<bool>( res ),
				"apply(PanavisionCSeriesAnam_40mm) failed: " + ( res ? std::string{} : res.error().format() ) );

		const auto& lens = reg.get<engine::camera::PhysicalLensConfig>().defaultLens;
		expect( approx( lens.focalLengthMm, 40.0f ) && approx( lens.anamorphicSqueeze, 2.0f ) &&
					approx( lens.apertureFStop, 2.0f ),
				"Panavision C-Series catalog preset did not update PhysicalLensConfig" );
		const auto& multi = reg.get<engine::camera::cinema_frontier::MultiElementLensOpticsConfig>();
		expect( multi.enableAnamorphicStreaks && approx( multi.maxCocPx, 26.0f ),
				"Panavision C-Series catalog preset did not update MultiElementLensOpticsConfig" );
	}

	// 2. Incremental second catalog preset touching the SAME module (`Camera/physical_lens_config.json`)
	//    proves deep merge preserves untouched keys from the first catalog preset!
	{
		auto res = PresetLibrary::apply( reg, "Catalog/CinemaLensesAndGates/Gate_Super35_Combat24_90deg" );
		expect( static_cast<bool>( res ), "incremental catalog apply(Gate_Super35_Combat24_90deg) failed: " +
											  ( res ? std::string{} : res.error().format() ) );
		const auto& lens = reg.get<engine::camera::PhysicalLensConfig>().defaultLens;
		expect( approx( lens.shutterAngleDeg, 90.0f ) && approx( lens.frameRateFps, 24.0f ),
				"second catalog preset shutter angle did not apply" );
		expect( approx( lens.focalLengthMm, 40.0f ) && approx( lens.anamorphicSqueeze, 2.0f ),
				"first catalog preset optics keys must survive incremental deep merge" );
	}

	// 3. Full 5-layer mixed Directory + 4-Catalog stack via applyStack().
	{
		auto res = PresetLibrary::applyStack(
			reg, {
					 "Performance/M5Max_4K60_Ultra",
					 "Catalog/CinemaLensesAndGates/ArriMasterPrime_32mm_T1_3_Super35_WideOpen",
					 "Catalog/FilmStocksFiltersAndColor/Film_KodakVision3_500T_BleachBypass_35pct",
					 "Catalog/LightingSkyAndAtmosphere/Sky_CivilDawn_BlueHour_MaritimeClean",
					 "Catalog/WorldBiomesTerrainAndWeather/Biome_ScottishHighlands_HeavySquall",
				 } );
		expect( static_cast<bool>( res ) && res.value() == 5u,
				"5-layer mixed directory+catalog applyStack failed: " +
					( res ? std::string{} : res.error().format() ) );

		// Layer 1 (dir): M5Max sets half_res_mode=false on HybridReflections & vsmVirtualPagesDim=64 on
		// Shadows.
		expect( !reg.get<engine::render::visuals::HybridReflectionsConfig>().halfResMode,
				"Layer 1 directory preset M5Max half_res_mode=false must survive catalog stack" );
		expect( reg.get<engine::render::lighting::SoftCachedShadowsConfig>().vsmVirtualPagesDim == 64u,
				"Layer 1 directory preset M5Max vsm_virtual_pages_dim=64 must persist" );
		// Layer 2 (cat): ARRI Master Prime 32mm T1.3
		expect( approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.focalLengthMm, 32.0f ) &&
					approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.apertureFStop, 1.3f ),
				"ARRI Master Prime 32mm T1.3 catalog layer did not apply" );
		// Layer 3 (cat): Vision3 500T Bleach Bypass 35%
		expect(
			approx( reg.get<engine::camera::cinema_frontier::CinemaSensorAndPrintConfig>().film.bleachBypassMix,
					0.35f ),
			"Vision3 500T Bleach Bypass 35% catalog layer did not apply" );
		// Layer 4 (cat): Civil Dawn Blue Hour Maritime Clean
		expect(
			reg.get<engine::render::lighting::LightStudioConfig>().defaultPreset ==
					engine::render::lighting::LightingPreset::BlueHourOzone &&
				approx( reg.get<engine::render::lighting::PhysicalSkyAtmosphereConfig>().defaultMieTurbidity,
						0.85f ),
			"Civil Dawn Blue Hour catalog layer did not apply" );
		// Layer 5 (cat): Scottish Highlands Heavy Squall (deep-merges wetness_floor onto M5Max
		// HybridReflections!)
		expect( approx( reg.get<engine::world::clouds::NubisCloudConfig>().coverage, 0.94f ) &&
					reg.get<engine::render::visuals::HybridReflectionsConfig>().wetnessFloor > 0.6f,
				"Scottish Highlands Heavy Squall catalog layer did not apply / deep-merge with M5Max" );
	}

	// 4. Interleaved precedence: Catalog FIRST, Directory SECOND touching the SAME module -> Directory wins!
	{
		auto res = PresetLibrary::applyStack(
			reg, {
					 "Catalog/CinemaLensesAndGates/PanavisionCSeriesAnam_40mm_T2_Super35_WideOpen",
					 "LookDev/StudioPortrait_Softbox_XDR",
				 } );
		expect( static_cast<bool>( res ) && res.value() == 2u,
				"interleaved catalog->directory stack failed: " +
					( res ? std::string{} : res.error().format() ) );
		const auto& lens = reg.get<engine::camera::PhysicalLensConfig>().defaultLens;
		// StudioPortrait (later directory preset) explicitly overrides focal_length_mm=85.0 and
		// anamorphic_squeeze=1.0 over Panavision's 40.0 / 2.0!
		expect( approx( lens.focalLengthMm, 85.0f ) && approx( lens.anamorphicSqueeze, 1.0f ),
				"later directory preset StudioPortrait must override earlier catalog preset focal length & "
				"squeeze" );
		// Keys only touched by Panavision (untouched by StudioPortrait) must survive!
		expect( approx( lens.abbeNumberVd, 54.0f ) && approx( lens.anamorphicMumps, 0.34f ) &&
					approx( lens.frameRateFps, 24.0f ),
				"untouched earlier catalog keys (abbeNumberVd/anamorphicMumps/frameRateFps) must survive later "
				"directory overlay" );
	}

	// 5. resetToDefaults() clears BOTH override roots AND programmatic catalog patches cleanly!
	{
		const auto reset = PresetLibrary::resetToDefaults( reg );
		expect( reset.errors.empty(), "resetToDefaults produced errors" );
		expect( PresetLibrary::activePresetStack().empty(), "activePresetStack must be empty after reset" );
		expect(
			approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.focalLengthMm, baseFocalMm ) &&
				approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.anamorphicSqueeze,
						baseSqueeze ) &&
				approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.shutterAngleDeg,
						baseShutterDeg ) &&
				approx( reg.get<engine::world::clouds::NubisCloudConfig>().coverage, baseCoverage ) &&
				approx( reg.get<engine::render::lighting::PhysicalSkyAtmosphereConfig>().defaultMieTurbidity,
						baseMie ),
			"resetToDefaults did not restore exact base defaults after catalog overrides" );
	}
}

void testTransactionalRollbackAndNegativeControls( const std::filesystem::path& tempRoot ) {
	const std::filesystem::path configRoot = detail::discoverConfigRoot( {} );
	const std::filesystem::path baseConfigDir = configRoot / "Engine" / "Config";

	// 1. Transactional rollback when a catalog preset has an out-of-range value during apply() and
	// applyStack().
	{
		const std::filesystem::path mockRoot = tempRoot / "rollback_catalog";
		writeTextFile( mockRoot / "Catalogs/RollbackTest.preset_catalog.json", R"JSON({
  "schema_version": 1,
  "catalog_id": "RollbackTest",
  "category": "Catalog",
  "domain": "RollbackTest",
  "description": "Tests atomic transactional rollback of catalog programmatic patches.",
  "presets": [
    {
      "id": "Catalog/RollbackTest/ValidBaseline",
      "title": "Valid Baseline",
      "summary": "Sets 50mm T2.0 and coverage 0.77",
      "recommended_stack_layer": 3,
      "tags": ["test", "valid"],
      "overrides": {
        "Camera/physical_lens_config.json": {
          "optics": {
            "focal_length_mm": 50.0,
            "aperture_fstop": 2.0
          }
        },
        "World/Clouds/nubis_clouds_config.json": {
          "coverage": 0.77
        }
      }
    },
    {
      "id": "Catalog/RollbackTest/InvalidRange",
      "title": "Invalid Out-Of-Range",
      "summary": "Valid coverage 0.22 + invalid aperture_fstop 999.0",
      "recommended_stack_layer": 3,
      "tags": ["test", "invalid"],
      "overrides": {
        "World/Clouds/nubis_clouds_config.json": {
          "coverage": 0.22
        },
        "Camera/physical_lens_config.json": {
          "optics": {
            "focal_length_mm": 135.0,
            "aperture_fstop": 999.0
          }
        }
      }
    }
  ]
})JSON" );

		auto disc = PresetLibrary::discover( mockRoot );
		expect( static_cast<bool>( disc ) && disc.value().size() == 2u,
				"rollback test catalog discovery failed" );

		ConfigRegistry reg{};
		loadEngineSchema<engine::camera::PhysicalLensConfig>( reg, "Camera/PhysicalLens" );
		loadEngineSchema<engine::world::clouds::NubisCloudConfig>( reg, "World/Clouds/NubisClouds" );

		expect( static_cast<bool>( PresetLibrary::apply( reg, "Catalog/RollbackTest/ValidBaseline" ) ),
				"ValidBaseline catalog preset must apply cleanly" );
		expect( approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.focalLengthMm, 50.0f ) &&
					approx( reg.get<engine::world::clouds::NubisCloudConfig>().coverage, 0.77f ),
				"ValidBaseline live values mismatch" );

		// Single incremental apply() failure must roll back BOTH PhysicalLens and NubisClouds!
		auto badApply = PresetLibrary::apply( reg, "Catalog/RollbackTest/InvalidRange" );
		expect( !badApply && badApply.error().code == ConfigErrorCode::RangeViolation,
				"InvalidRange catalog apply() must fail loudly with RangeViolation" );
		expect( approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.focalLengthMm, 50.0f ) &&
					approx( reg.get<engine::world::clouds::NubisCloudConfig>().coverage, 0.77f ),
				"failed catalog apply() must roll back ALL previously reloaded slots to ValidBaseline" );

		// applyStack() failure must also roll back cleanly!
		auto badStack = PresetLibrary::applyStack(
			reg, { "Catalog/RollbackTest/ValidBaseline", "Catalog/RollbackTest/InvalidRange" } );
		expect( !badStack && badStack.error().code == ConfigErrorCode::RangeViolation,
				"InvalidRange inside applyStack() must fail loudly with RangeViolation" );
		expect( approx( reg.get<engine::camera::PhysicalLensConfig>().defaultLens.focalLengthMm, 50.0f ) &&
					approx( reg.get<engine::world::clouds::NubisCloudConfig>().coverage, 0.77f ),
				"failed catalog applyStack() must preserve pre-stack ValidBaseline state" );
	}

	// 2. Negative control: unknown key inside catalog overrides fails auditCatalogSchema with UnknownKey.
	{
		const std::filesystem::path badCat = tempRoot / "BadKey.preset_catalog.json";
		writeTextFile( badCat, R"JSON({
  "schema_version": 1,
  "catalog_id": "BadKey",
  "category": "Catalog",
  "domain": "BadKey",
  "description": "Contains misspelled leaf key",
  "presets": [
    {
      "id": "Catalog/BadKey/Typo",
      "title": "Typo",
      "summary": "Misspelled focal_lenght_mm",
      "overrides": {
        "Camera/physical_lens_config.json": {
          "optics": {
            "focal_lenght_mm": 50.0
          }
        }
      }
    }
  ]
})JSON" );
		auto audit = PresetLibrary::auditCatalogSchema( badCat, baseConfigDir );
		expect( !audit && audit.error().code == ConfigErrorCode::UnknownKey &&
					audit.error().keyPath == "optics.focal_lenght_mm",
				"misspelled key in catalog must fail auditCatalogSchema with UnknownKey" );
	}

	// 3. Negative control: type mismatch inside catalog fails auditCatalogSchema with TypeMismatch.
	{
		const std::filesystem::path badType = tempRoot / "BadType.preset_catalog.json";
		writeTextFile( badType, R"JSON({
  "schema_version": 1,
  "catalog_id": "BadType",
  "category": "Catalog",
  "domain": "BadType",
  "description": "Float on integer field",
  "presets": [
    {
      "id": "Catalog/BadType/FloatOnInt",
      "title": "FloatOnInt",
      "summary": "Float on iris_blade_count",
      "overrides": {
        "Camera/physical_lens_config.json": {
          "optics": {
            "iris_blade_count": 9.5
          }
        }
      }
    }
  ]
})JSON" );
		auto audit = PresetLibrary::auditCatalogSchema( badType, baseConfigDir );
		expect( !audit && audit.error().code == ConfigErrorCode::TypeMismatch,
				"float on int field in catalog must fail auditCatalogSchema with TypeMismatch" );
	}

	// 4. Negative control: duplicate ID across two catalog entries fails discover() loudly.
	{
		const std::filesystem::path dupRoot = tempRoot / "dup_catalog";
		writeTextFile( dupRoot / "Dup.preset_catalog.json", R"JSON({
  "schema_version": 1,
  "catalog_id": "Dup",
  "category": "Catalog",
  "domain": "Dup",
  "description": "Duplicate ID test",
  "presets": [
    {
      "id": "Catalog/Dup/Same",
      "title": "First",
      "summary": "First",
      "overrides": { "World/Clouds/nubis_clouds_config.json": { "coverage": 0.4 } }
    },
    {
      "id": "Catalog/Dup/Same",
      "title": "Second",
      "summary": "Second",
      "overrides": { "World/Clouds/nubis_clouds_config.json": { "coverage": 0.6 } }
    }
  ]
})JSON" );
		auto dup = PresetLibrary::discover( dupRoot );
		expect( !dup && dup.error().code == ConfigErrorCode::ParseError,
				"duplicate preset id in catalog must fail discover() loudly" );
	}
}

} // namespace

int main() {
	TempDirGuard tempDir( "scale" );
	testCatalogScaleDiscoveryAndLatency();
	testExhaustiveAuditAndCppFromConfigOnAllC1Presets();
	testLiveRegistryApplyStackDeepMergeAndPrecedence();
	testTransactionalRollbackAndNegativeControls( tempDir.path );
	std::printf( "PresetCatalogScaleTest: ALL PASSED\n" );
	return 0;
}
