#pragma once

#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Camera/OpticalFiltersAndFilm.hpp"
#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Color/ColorManagement.hpp"
#include "Engine/Color/HdrDisplayAndGrading.hpp"
#include "Engine/Color/SpectralEngine.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/Units.hpp"
#include "Engine/Materials/Exotic/ExoticMaterialsAndSpecialtyColor.hpp"
#include "Engine/Materials/Frontier/InverseBrdfFitter.hpp"
#include "Engine/Materials/Frontier/ProceduralMicrostructure.hpp"
#include "Engine/Materials/Frontier/StratifiedInterior.hpp"
#include "Engine/Materials/Frontier/ThermomechanicalPhase.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include "Engine/Materials/SubstrateMaterial.hpp"
#include "Engine/Materials/WeatheringField.hpp"
#include "Engine/Render/Lighting/AreaIesGoboLights.hpp"
#include "Engine/Render/Lighting/LightStudio.hpp"
#include "Engine/Render/Lighting/PhysicalSkyAtmosphere.hpp"
#include "Engine/Render/Lighting/RadianceCascades.hpp"
#include "Engine/Render/Lighting/RestirGi.hpp"
#include "Engine/Render/Lighting/SoftCachedShadows.hpp"
#include "Engine/Render/Lighting/SpectralCaustics.hpp"
#include "Engine/Render/PostProcess/PostProcess.hpp"
#include "Engine/Render/Visuals/AaaShadingModels.hpp"
#include "Engine/Render/Visuals/GtaoAndTemporalVisuals.hpp"
#include "Engine/Render/Visuals/HybridReflections.hpp"
#include "Engine/Shaders/Frontier/MicroFiberGlintsVolumetricsAndShellRelief.hpp"
#include "Engine/Shaders/Frontier/SimdgroupNeuralBrdfAndRelightable4Dgs.hpp"
#include "Engine/Shaders/Frontier/SpectralPolarizedMultiBounceTransport.hpp"
#include "Engine/Shaders/Frontier/TbdrWaveCompactionSerAndCrossPhysicsOptics.hpp"
#include "Engine/Shaders/OrraCanonicalShaderLibrary.hpp"
#include "Engine/Shaders/OrraMaterialComposer.hpp"
#include "Engine/Shaders/OrraPixelDebuggerAndPsoGovernance.hpp"
#include "Engine/Shaders/OrraShaderChecker.hpp"
#include "Engine/Shaders/OrraShaderExchange.hpp"
#include "Engine/Shaders/OrraShaderIR.hpp"
#include "Engine/World/Clouds/NubisClouds.hpp"
#include "Engine/World/ClusterLodDag.hpp"
#include "Engine/World/Terrain/Volumetric/VolumetricTerrainSdf.hpp"
#include "Engine/World/WorldPartition.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::api {

// ============================================================================
// Unified ToneMapperKind — Eliminates the Inverted Enum Trap Forever!
//
// Underlying subsystems historically used inverted integer encodings:
//   - PostProcess.h (`ToneMapperMode`):         AgX = 0, ACES2 = 1
//   - HdrDisplayAndGrading.h (`ToneMapperId`):  ACES2 = 0, AgX = 1,
//                                               KhronosPbrNeutral = 2, None = 3
//
// Callers use ONE canonical `ToneMapperKind` enum and let these constexpr
// adapters translate reliably into both subsystems!
// ============================================================================
enum class ToneMapperKind : uint8_t {
	AgX = 0u,
	Aces2 = 1u,
	KhronosPbrNeutral = 2u,
	LinearNone = 3u,
};

[[nodiscard]] constexpr engine::render::post::ToneMapperMode
toPostProcessToneMapper( ToneMapperKind kind ) noexcept {
	switch ( kind ) {
		case ToneMapperKind::AgX:
			return engine::render::post::kToneMapperAgX;
		case ToneMapperKind::Aces2:
			return engine::render::post::kToneMapperACES2;
		case ToneMapperKind::KhronosPbrNeutral:
			return static_cast<engine::render::post::ToneMapperMode>( 2u );
		case ToneMapperKind::LinearNone:
			return static_cast<engine::render::post::ToneMapperMode>( 3u );
	}
	return engine::render::post::kToneMapperAgX;
}

[[nodiscard]] constexpr std::optional<engine::render::post::ToneMapperMode>
tryToExactPostProcessToneMapper( ToneMapperKind kind ) noexcept {
	switch ( kind ) {
		case ToneMapperKind::AgX:
			return engine::render::post::kToneMapperAgX;
		case ToneMapperKind::Aces2:
			return engine::render::post::kToneMapperACES2;
		case ToneMapperKind::KhronosPbrNeutral:
			return static_cast<engine::render::post::ToneMapperMode>( 2u );
		case ToneMapperKind::LinearNone:
			return static_cast<engine::render::post::ToneMapperMode>( 3u );
	}
	return std::nullopt;
}

[[nodiscard]] constexpr engine::color::ToneMapperId toHdrGradingToneMapper( ToneMapperKind kind ) noexcept {
	switch ( kind ) {
		case ToneMapperKind::Aces2:
			return engine::color::kToneMapperAces2_0;
		case ToneMapperKind::AgX:
			return engine::color::kToneMapperAgX;
		case ToneMapperKind::KhronosPbrNeutral:
			return engine::color::kToneMapperKhronosPbrNeutral;
		case ToneMapperKind::LinearNone:
			return engine::color::kToneMapperNone;
	}
	return engine::color::kToneMapperAces2_0;
}

[[nodiscard]] constexpr ToneMapperKind
fromPostProcessToneMapper( engine::render::post::ToneMapperMode mode ) noexcept {
	switch ( static_cast<uint32_t>( mode ) ) {
		case static_cast<uint32_t>( engine::render::post::kToneMapperAgX ):
			return ToneMapperKind::AgX;
		case static_cast<uint32_t>( engine::render::post::kToneMapperACES2 ):
			return ToneMapperKind::Aces2;
		case 2u:
			return ToneMapperKind::KhronosPbrNeutral;
		case 3u:
			return ToneMapperKind::LinearNone;
		default:
			return ToneMapperKind::AgX;
	}
}

[[nodiscard]] constexpr ToneMapperKind fromHdrGradingToneMapper( engine::color::ToneMapperId id ) noexcept {
	switch ( id ) {
		case engine::color::kToneMapperAces2_0:
			return ToneMapperKind::Aces2;
		case engine::color::kToneMapperAgX:
			return ToneMapperKind::AgX;
		case engine::color::kToneMapperKhronosPbrNeutral:
			return ToneMapperKind::KhronosPbrNeutral;
		case engine::color::kToneMapperNone:
			return ToneMapperKind::LinearNone;
	}
	return ToneMapperKind::Aces2;
}

[[nodiscard]] inline std::optional<ToneMapperKind> parseToneMapperKind( std::string_view s ) noexcept {
	if ( s == "agx" || s == "AgX" ) {
		return ToneMapperKind::AgX;
	}
	if ( s == "aces2" || s == "aces2_0" || s == "ACES2" ) {
		return ToneMapperKind::Aces2;
	}
	if ( s == "khronos_pbr_neutral" || s == "pbr_neutral" ) {
		return ToneMapperKind::KhronosPbrNeutral;
	}
	if ( s == "none" || s == "linear" ) {
		return ToneMapperKind::LinearNone;
	}
	return std::nullopt;
}

// Compile-time proof that the inverted enum trap is completely eliminated.
static_assert( static_cast<uint32_t>( toPostProcessToneMapper( ToneMapperKind::AgX ) ) == 0u );
static_assert( static_cast<uint32_t>( toHdrGradingToneMapper( ToneMapperKind::AgX ) ) == 1u );
static_assert( static_cast<uint32_t>( toPostProcessToneMapper( ToneMapperKind::Aces2 ) ) == 1u );
static_assert( static_cast<uint32_t>( toHdrGradingToneMapper( ToneMapperKind::Aces2 ) ) == 0u );
static_assert( fromPostProcessToneMapper( toPostProcessToneMapper( ToneMapperKind::AgX ) ) ==
			   ToneMapperKind::AgX );
static_assert( fromPostProcessToneMapper( toPostProcessToneMapper( ToneMapperKind::Aces2 ) ) ==
			   ToneMapperKind::Aces2 );
static_assert( fromHdrGradingToneMapper( toHdrGradingToneMapper( ToneMapperKind::AgX ) ) ==
			   ToneMapperKind::AgX );
static_assert( fromHdrGradingToneMapper( toHdrGradingToneMapper( ToneMapperKind::Aces2 ) ) ==
			   ToneMapperKind::Aces2 );
static_assert( fromPostProcessToneMapper( toPostProcessToneMapper( ToneMapperKind::KhronosPbrNeutral ) ) ==
			   ToneMapperKind::KhronosPbrNeutral );
static_assert( fromPostProcessToneMapper( toPostProcessToneMapper( ToneMapperKind::LinearNone ) ) ==
			   ToneMapperKind::LinearNone );

// ============================================================================
// Unified Display Mastering Target
// ============================================================================
enum class DisplayTarget : uint8_t {
	AppleXDR_1600Nit = 0u,
	Hdr10_1000Nit = 1u,
	Hdr10_4000Nit = 2u,
	Hlg_Rec2020 = 3u,
	DciP3_Theater = 4u,
	Rec709_Bt1886 = 5u,
	Srgb_Iec = 6u,
};

[[nodiscard]] constexpr engine::color::DisplayTargetId toHdrDisplayTargetId( DisplayTarget target ) noexcept {
	switch ( target ) {
		case DisplayTarget::AppleXDR_1600Nit:
			return engine::color::kDisplayAppleXdrEdr;
		case DisplayTarget::Hdr10_1000Nit:
		case DisplayTarget::Hdr10_4000Nit:
			return engine::color::kDisplayHdr10PqRec2020;
		case DisplayTarget::Hlg_Rec2020:
			return engine::color::kDisplayHlgRec2020;
		case DisplayTarget::DciP3_Theater:
			return engine::color::kDisplayDciP3Theater;
		case DisplayTarget::Rec709_Bt1886:
			return engine::color::kDisplayRec709Bt1886;
		case DisplayTarget::Srgb_Iec:
			return engine::color::kDisplaySrgbIec;
	}
	return engine::color::kDisplayAppleXdrEdr;
}

[[nodiscard]] constexpr engine::render::post::OutputColorSpace
toPostOutputColorSpace( DisplayTarget target ) noexcept {
	switch ( target ) {
		case DisplayTarget::AppleXDR_1600Nit:
		case DisplayTarget::Hdr10_1000Nit:
		case DisplayTarget::Hdr10_4000Nit:
		case DisplayTarget::Hlg_Rec2020:
			return engine::render::post::kColorSpaceDisplayP3Edr;
		case DisplayTarget::DciP3_Theater:
			return engine::render::post::kColorSpaceDisplayP3Sdr;
		case DisplayTarget::Rec709_Bt1886:
		case DisplayTarget::Srgb_Iec:
			return engine::render::post::kColorSpaceRec709Sdr;
	}
	return engine::render::post::kColorSpaceDisplayP3Edr;
}

[[nodiscard]] constexpr engine::units::Nits targetPeakNits( DisplayTarget target ) noexcept {
	switch ( target ) {
		case DisplayTarget::AppleXDR_1600Nit:
			return engine::units::Nits( 1600.0f );
		case DisplayTarget::Hdr10_1000Nit:
		case DisplayTarget::Hlg_Rec2020:
			return engine::units::Nits( 1000.0f );
		case DisplayTarget::Hdr10_4000Nit:
			return engine::units::Nits( 4000.0f );
		case DisplayTarget::DciP3_Theater:
			return engine::units::Nits( 48.0f );
		case DisplayTarget::Rec709_Bt1886:
		case DisplayTarget::Srgb_Iec:
			return engine::units::Nits( 100.0f );
	}
	return engine::units::Nits( 1600.0f );
}

[[nodiscard]] inline std::optional<DisplayTarget> parseDisplayTarget( std::string_view s ) noexcept {
	if ( s == "apple_xdr_1600nit" || s == "apple_xdr_edr" ) {
		return DisplayTarget::AppleXDR_1600Nit;
	}
	if ( s == "hdr10_1000nit" ) {
		return DisplayTarget::Hdr10_1000Nit;
	}
	if ( s == "hdr10_4000nit" ) {
		return DisplayTarget::Hdr10_4000Nit;
	}
	if ( s == "hlg_rec2020" ) {
		return DisplayTarget::Hlg_Rec2020;
	}
	if ( s == "dci_p3_theater" ) {
		return DisplayTarget::DciP3_Theater;
	}
	if ( s == "rec709_bt1886" ) {
		return DisplayTarget::Rec709_Bt1886;
	}
	if ( s == "srgb_iec" ) {
		return DisplayTarget::Srgb_Iec;
	}
	return std::nullopt;
}

// ============================================================================
// Unified MotionVectorAdapter (UV-Space GTAO/TSR <-> Pixel-Space ReSTIR GI)
//
// Exact verified shader conventions:
//   - GtaoAndTemporalVisuals.metal (TSR):
//       `prevUv = currUv + motionUv`   (backward UV delta: prevUv - currUv)
//   - RestirGi.metal (Temporal Reuse):
//       `prevPx = currPx - motionPx`   (forward pixel velocity: currPx - prevPx)
//
// Translates BOTH scale (UV <-> pixels) AND sign cleanly in one place!
// ============================================================================
struct MotionVectorAdapter {
	float widthPx = 1920.0f;
	float heightPx = 1080.0f;

	constexpr MotionVectorAdapter() noexcept = default;
	constexpr MotionVectorAdapter( uint32_t width, uint32_t height ) noexcept
		: widthPx( width > 0u ? float( width ) : 1.0f ), heightPx( height > 0u ? float( height ) : 1.0f ) {}

	// Canonical helper from screen-space pixel endpoints:
	[[nodiscard]] constexpr simd_float2 gtaoUvFromPixels( simd_float2 currPx,
														  simd_float2 prevPx ) const noexcept {
		return simd_float2{ ( prevPx.x - currPx.x ) / widthPx, ( prevPx.y - currPx.y ) / heightPx };
	}

	[[nodiscard]] constexpr simd_float2 restirPxFromPixels( simd_float2 currPx,
															simd_float2 prevPx ) const noexcept {
		return simd_float2{ currPx.x - prevPx.x, currPx.y - prevPx.y };
	}

	// Direct conversion: GTAO/TSR backward UV motion -> ReSTIR GI forward pixel velocity.
	[[nodiscard]] constexpr simd_float2 gtaoUvToRestirPx( simd_float2 gtaoMotionUv ) const noexcept {
		return simd_float2{ -gtaoMotionUv.x * widthPx, -gtaoMotionUv.y * heightPx };
	}

	// Direct conversion: ReSTIR GI forward pixel velocity -> GTAO/TSR backward UV motion.
	[[nodiscard]] constexpr simd_float2 restirPxToGtaoUv( simd_float2 restirMotionPx ) const noexcept {
		return simd_float2{ -restirMotionPx.x / widthPx, -restirMotionPx.y / heightPx };
	}

	// Direct packed `RestirSurface::motionPx16` conversions.
	[[nodiscard]] inline uint32_t gtaoUvToRestirPackedPx16( simd_float2 gtaoMotionUv ) const noexcept {
		const simd_float2 px = gtaoUvToRestirPx( gtaoMotionUv );
		return engine::render::lighting::restirPackMotionPx( px.x, px.y );
	}

	[[nodiscard]] inline simd_float2 restirPackedPx16ToGtaoUv( uint32_t motionPx16 ) const noexcept {
		const simd_float2 px = engine::render::lighting::restirUnpackMotionPx( motionPx16 );
		return restirPxToGtaoUv( px );
	}
};

// ============================================================================
// One-Line Studio Light Presets & Custom Material Descriptor
// ============================================================================
enum class LightPreset : uint8_t {
	WarmKeySun = 0u,
	SoftboxKey = 1u,
	RimBacklight = 2u,
	CandlePoint = 3u,
	StreetlampSpot = 4u,
	SkyPortalWindow = 5u,
	BounceCardFill = 6u,
	NegativeFillFlag = 7u,
};

struct CustomMaterialDesc {
	std::string name{};
	engine::core::Uuid uuid{}; // Optional: auto-synthesized deterministically from name when empty!
	float densityKgM3 = 2400.0f;
	float youngsModulusPa = 3.5e10f;
	float friction = 0.62f;
	float restitution = 0.15f;
	simd_float3 linearAlbedo{ 0.35f, 0.35f, 0.35f };
	float roughness = 0.45f;
	float metallic = 0.0f;
	float ior = 1.50f;
	float clearcoat = 0.0f;
	uint32_t groupId = 0u;
	bool registerSubstrateGpuRecord = true;
};

// ============================================================================
// Strict Mirrored Config Schema
// (`Engine/Config/API/visuals_and_materials_studio_config.json`)
// ============================================================================
struct VisualsAndMaterialsStudioConfig {
	uint32_t schemaVersion = 1u;
	uint32_t defaultWidth = 3840u;
	uint32_t defaultHeight = 2160u;
	ToneMapperKind defaultToneMapper = ToneMapperKind::AgX;
	DisplayTarget defaultDisplayTarget = DisplayTarget::AppleXDR_1600Nit;
	float defaultEdrHeadroom = 4.0f;
	float defaultLatitudeDeg = 51.5f;
	float defaultDayOfYear = 172.0f;
	float defaultSolarHour = 16.5f;
	float defaultCameraFocalMm = 50.0f;
	float defaultCameraFStop = 2.0f;
	bool allowUnboundedMaterials = true;
	uint32_t initialMaterialReserve = 512u;

	// Opt-in exotic/frontier materials & photometric area/IES lighting (default false -> 0 B allocated!)
	bool enableExoticMaterials = false;
	bool enableInverseBrdfFitter = false;
	bool enableProceduralMicrostructure = false;
	bool enableStratifiedInterior = false;
	bool enableAreaIesGoboLights = false;

	// Opt-in OrraShader Waves 1-4 subsystems (default false -> 0 B allocated!)
	bool enableOrraShaderIr = false;
	bool enableOrraMaterialComposer = false;
	bool enableOrraShaderExchange = false;
	bool enableCanonicalShaderLibrary = false;
	bool enableOrraShaderChecker = false;
	bool enableOrraPixelDebugger = false;
	bool enableOrraHotReloader = false;
	bool enableOrraPsoGovernance = false;
	bool enableSpectralPolarizedTransport = false;
	bool enableMicroFiberGlintsVolumetrics = false;
	bool enableSimdgroupNeuralBrdf4Dgs = false;
	bool enableTbdrWaveCompactionSer = false;

	[[nodiscard]] static engine::core::ConfigResult<VisualsAndMaterialsStudioConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		VisualsAndMaterialsStudioConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.defaultWidth = r.requireUint( "default_width", 64u, 16384u );
		cfg.defaultHeight = r.requireUint( "default_height", 64u, 16384u );

		const std::string tmStr = r.requireString( "default_tonemapper", false );
		if ( auto parsed = parseToneMapperKind( tmStr ); parsed.has_value() ) {
			cfg.defaultToneMapper = *parsed;
		} else if ( r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_tonemapper",
					"unknown tonemapper kind '" + tmStr + "'" );
		}

		const std::string dtStr = r.requireString( "default_display_target", false );
		if ( auto parsed = parseDisplayTarget( dtStr ); parsed.has_value() ) {
			cfg.defaultDisplayTarget = *parsed;
		} else if ( r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_display_target",
					"unknown display target '" + dtStr + "'" );
		}

		cfg.defaultEdrHeadroom = r.requireFloat( "default_edr_headroom", 1.0f, 16.0f );
		cfg.defaultLatitudeDeg = r.requireFloat( "default_latitude_deg", -90.0f, 90.0f );
		cfg.defaultDayOfYear = r.requireFloat( "default_day_of_year", 1.0f, 366.0f );
		cfg.defaultSolarHour = r.requireFloat( "default_solar_hour", 0.0f, 24.0f );
		cfg.defaultCameraFocalMm = r.requireFloat( "default_camera_focal_mm", 8.0f, 1200.0f );
		cfg.defaultCameraFStop = r.requireFloat( "default_camera_fstop", 0.7f, 64.0f );
		cfg.allowUnboundedMaterials = r.requireBool( "allow_unbounded_materials" );
		cfg.initialMaterialReserve = r.requireUint( "initial_material_reserve", 16u, 1048576u );
		if ( obj.contains( "enable_exotic_materials" ) )
			cfg.enableExoticMaterials = r.requireBool( "enable_exotic_materials" );
		if ( obj.contains( "enable_inverse_brdf_fitter" ) )
			cfg.enableInverseBrdfFitter = r.requireBool( "enable_inverse_brdf_fitter" );
		if ( obj.contains( "enable_procedural_microstructure" ) )
			cfg.enableProceduralMicrostructure = r.requireBool( "enable_procedural_microstructure" );
		if ( obj.contains( "enable_stratified_interior" ) )
			cfg.enableStratifiedInterior = r.requireBool( "enable_stratified_interior" );
		if ( obj.contains( "enable_area_ies_gobo_lights" ) )
			cfg.enableAreaIesGoboLights = r.requireBool( "enable_area_ies_gobo_lights" );
		if ( obj.contains( "enable_orra_shader_ir" ) )
			cfg.enableOrraShaderIr = r.requireBool( "enable_orra_shader_ir" );
		if ( obj.contains( "enable_orra_material_composer" ) )
			cfg.enableOrraMaterialComposer = r.requireBool( "enable_orra_material_composer" );
		if ( obj.contains( "enable_orra_shader_exchange" ) )
			cfg.enableOrraShaderExchange = r.requireBool( "enable_orra_shader_exchange" );
		if ( obj.contains( "enable_canonical_shader_library" ) )
			cfg.enableCanonicalShaderLibrary = r.requireBool( "enable_canonical_shader_library" );
		if ( obj.contains( "enable_orra_shader_checker" ) )
			cfg.enableOrraShaderChecker = r.requireBool( "enable_orra_shader_checker" );
		if ( obj.contains( "enable_orra_pixel_debugger" ) )
			cfg.enableOrraPixelDebugger = r.requireBool( "enable_orra_pixel_debugger" );
		if ( obj.contains( "enable_orra_hot_reloader" ) )
			cfg.enableOrraHotReloader = r.requireBool( "enable_orra_hot_reloader" );
		if ( obj.contains( "enable_orra_pso_governance" ) )
			cfg.enableOrraPsoGovernance = r.requireBool( "enable_orra_pso_governance" );
		if ( obj.contains( "enable_spectral_polarized_transport" ) )
			cfg.enableSpectralPolarizedTransport = r.requireBool( "enable_spectral_polarized_transport" );
		if ( obj.contains( "enable_micro_fiber_glints_volumetrics" ) )
			cfg.enableMicroFiberGlintsVolumetrics = r.requireBool( "enable_micro_fiber_glints_volumetrics" );
		if ( obj.contains( "enable_simdgroup_neural_brdf_4dgs" ) )
			cfg.enableSimdgroupNeuralBrdf4Dgs = r.requireBool( "enable_simdgroup_neural_brdf_4dgs" );
		if ( obj.contains( "enable_tbdr_wave_compaction_ser" ) )
			cfg.enableTbdrWaveCompactionSer = r.requireBool( "enable_tbdr_wave_compaction_ser" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<VisualsAndMaterialsStudioConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<VisualsAndMaterialsStudioConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const VisualsAndMaterialsStudioConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<VisualsAndMaterialsStudioConfig>( "API/VisualsAndMaterialsStudio" );
	}
};

// ============================================================================
// Opt-In Exotic, Microstructure, Stratified Interior & Area/IES Catalog Holders
// ============================================================================
struct ExoticMaterialsCatalog {
	engine::materials::exotic::ExoticMaterialsAndSpecialtyColorConfig config{};
	std::vector<engine::materials::exotic::ExoticMaterialDesc> materials{};
	engine::materials::exotic::HistoricalFilmParams filmParams{};
	engine::materials::exotic::CvdAccessibilityParams cvdParams{};

	explicit ExoticMaterialsCatalog(
		const engine::materials::exotic::ExoticMaterialsAndSpecialtyColorConfig& cfg )
		: config( cfg ), filmParams( cfg.toDefaultFilmParams() ), cvdParams( cfg.toDefaultCvdParams() ) {
		materials.reserve( cfg.defaultMaterialCapacity );
	}

	uint32_t addMaterial( const engine::materials::exotic::ExoticMaterialDesc& desc ) {
		const uint32_t idx = static_cast<uint32_t>( materials.size() );
		materials.push_back( desc );
		return idx;
	}

	uint32_t evaluateBatchCpu( std::span<const engine::materials::exotic::ExoticMaterialSampleInput> inputs,
							   std::span<engine::materials::exotic::ExoticMaterialEval> outputs,
							   uint32_t requestedThreads = 0u ) const {
		return engine::materials::exotic::evaluateExoticMaterialBatchCpu( materials, inputs, outputs, config,
																		  requestedThreads );
	}

	void evaluateFilmBatchCpu( std::span<const engine::materials::exotic::FilmSampleInput> inputs,
							   std::span<engine::materials::exotic::FilmSampleOutput> outputs,
							   uint32_t requestedThreads = 0u ) const {
		engine::materials::exotic::evaluateHistoricalFilmBatchCpu( filmParams, inputs, outputs, config,
																   requestedThreads );
	}

	void evaluateCvdBatchCpu( std::span<const engine::materials::exotic::ExoticF4> inColors,
							  std::span<engine::materials::exotic::CvdSampleOutput> outputs,
							  uint32_t requestedThreads = 0u ) const {
		engine::materials::exotic::evaluateCvdAccessibilityBatchCpu( cvdParams, inColors, outputs, config,
																	 requestedThreads );
	}
};

struct ProceduralMicrostructureLibrary {
	engine::materials::frontier::ProceduralMicrostructureConfig config{};
	std::vector<engine::materials::frontier::MicrostructureDesc> descriptors{};

	explicit ProceduralMicrostructureLibrary(
		const engine::materials::frontier::ProceduralMicrostructureConfig& cfg )
		: config( cfg ) {
		descriptors.reserve( std::min<uint32_t>( cfg.maxDescriptors, 1024u ) );
	}

	uint32_t addDescriptor( const engine::materials::frontier::MicrostructureDesc& desc ) {
		const uint32_t idx = static_cast<uint32_t>( descriptors.size() );
		descriptors.push_back( desc );
		return idx;
	}

	[[nodiscard]] engine::materials::frontier::MicrostructureEval
	evaluate( uint32_t descIndex, simd_float2 uvMm, float pixelFootprintMm,
			  simd_float3 halfVecTS = simd_float3{ 0.0f, 0.0f, 1.0f } ) const noexcept {
		if ( descIndex >= descriptors.size() ) {
			return engine::materials::frontier::MicrostructureEval{};
		}
		return engine::materials::frontier::evaluateMicrostructure(
			descriptors[descIndex], uvMm.x, uvMm.y, pixelFootprintMm, halfVecTS, config.globalLodScale,
			config.glintGainScale, config.slopeVarianceCap );
	}

	void evaluateBatchCpu( std::span<const engine::materials::frontier::MicrostructureSampleInput> inputs,
						   std::span<engine::materials::frontier::MicrostructureEval> outputs,
						   uint32_t requestedThreads = 0u ) const {
		engine::materials::frontier::evaluateMicrostructureBatchCpu( descriptors, inputs, outputs, config,
																	 requestedThreads );
	}
};

struct StratifiedInteriorLibrary {
	engine::materials::frontier::StratifiedInteriorConfig config{};
	std::vector<engine::materials::frontier::StratifiedMaterialProfile> profiles{};

	explicit StratifiedInteriorLibrary( const engine::materials::frontier::StratifiedInteriorConfig& cfg )
		: config( cfg ) {
		profiles.reserve( std::min<uint32_t>( cfg.maxProfiles, 512u ) );
	}

	uint32_t addProfile( const engine::materials::frontier::StratifiedMaterialProfile& profile ) {
		const uint32_t idx = static_cast<uint32_t>( profiles.size() );
		profiles.push_back( profile );
		return idx;
	}

	[[nodiscard]] engine::materials::frontier::StratifiedInteriorEval
	evaluate( uint32_t profileIndex, simd_float3 posMm, float depthMm, float exposureTimeSec = 0.0f,
			  float rainFlux = 0.0f ) const noexcept {
		if ( profileIndex >= profiles.size() ) {
			return engine::materials::frontier::makeInvalidStratifiedInteriorEval();
		}
		return engine::materials::frontier::evaluateStratifiedInterior(
			profiles[profileIndex], posMm, depthMm, exposureTimeSec, rainFlux, config.rainHalfSaturation,
			config.wetRoughnessFloor, config.wetRoughnessScale, config.moistureImpedanceGain );
	}

	uint32_t evaluateBatchCpu( std::span<const engine::materials::frontier::StratifiedSampleInput> inputs,
							   std::span<engine::materials::frontier::StratifiedInteriorEval> outputs,
							   uint32_t requestedThreads = 0u ) const {
		return engine::materials::frontier::evaluateStratifiedBatchCpu( profiles, inputs, outputs, config,
																		requestedThreads );
	}
};

struct AreaIesGoboLightLibrary {
	engine::render::lighting::AreaIesGoboLightsConfig config{};
	std::vector<engine::render::lighting::AreaLightGpu> lights{};
	std::vector<engine::render::lighting::IesProfile> iesProfiles{};

	explicit AreaIesGoboLightLibrary( const engine::render::lighting::AreaIesGoboLightsConfig& cfg )
		: config( cfg ) {
		lights.reserve( std::min<uint32_t>( cfg.maxLights, 256u ) );
		iesProfiles.reserve( std::min<uint32_t>( cfg.maxIesProfiles, 64u ) );
	}

	uint32_t addLight( const engine::render::lighting::AreaLightGpu& light ) {
		const uint32_t idx = static_cast<uint32_t>( lights.size() );
		lights.push_back( light );
		return idx;
	}

	uint32_t addIesProfile( engine::render::lighting::IesProfile profile ) {
		const uint32_t idx = static_cast<uint32_t>( iesProfiles.size() );
		iesProfiles.push_back( std::move( profile ) );
		return idx;
	}

	[[nodiscard]] StudioResult<uint32_t> parseAndAddIes( std::string_view iesLm63Text ) {
		auto parsed = engine::render::lighting::parseIesLm63( iesLm63Text );
		if ( !parsed ) {
			return studioErr<uint32_t>( StudioError{ StudioErrorCode::VisualsFailure,
													 "VisualsAndMaterialsStudio.AreaIesGoboLights",
													 parsed.error().message } );
		}
		return studioOk<uint32_t>( addIesProfile( std::move( parsed ).value() ) );
	}
};

// ============================================================================
// Opt-In OrraShader Waves 1-4 Runtime Facades (Pure C++20, Zero-Overhead)
// ============================================================================
struct OrraShaderIrRuntime {
	engine::shaders::OrraShaderIRConfig config{};
	engine::shaders::IrValidator validator;
	engine::shaders::IrCodegenMetal codegenMetal;
	engine::shaders::IrCodegenHlsl codegenHlsl;

	explicit OrraShaderIrRuntime( const engine::shaders::OrraShaderIRConfig& cfg ) noexcept
		: config( cfg ), validator( cfg ), codegenMetal( cfg ), codegenHlsl( cfg ) {}

	[[nodiscard]] engine::shaders::ShaderIrValidationReport
	validate( const engine::shaders::IrGraph& graph ) const {
		return validator.validate( graph );
	}

	[[nodiscard]] engine::shaders::IrCodegenOutput
	emitMetal( const engine::shaders::IrGraph& graph,
			   engine::shaders::ProtocolLoweringMode loweringMode =
				   engine::shaders::ProtocolLoweringMode::FunctionConstant,
			   engine::shaders::IrTargetStage stage = engine::shaders::IrTargetStage::Compute,
			   std::string_view entryPointName = "orraIrGeneratedKernel" ) const {
		return codegenMetal.emit( graph, loweringMode, stage, entryPointName );
	}

	[[nodiscard]] engine::shaders::IrCodegenOutput
	emitHlsl( const engine::shaders::IrGraph& graph,
			  std::string_view entryPointName = "OrraIrEvaluateHlsl" ) const {
		return codegenHlsl.emit( graph, entryPointName );
	}

	[[nodiscard]] engine::shaders::CompiledIrProgram
	compileToBytecode( const engine::shaders::IrGraph& graph ) const {
		return engine::shaders::compileIrGraphToBytecode( graph, config );
	}

	[[nodiscard]] size_t allocatedCpuBytes() const noexcept { return sizeof( *this ); }
};

struct OrraShaderExchangeHub {
	engine::shaders::OrraShaderExchangeConfig config{};

	explicit OrraShaderExchangeHub( const engine::shaders::OrraShaderExchangeConfig& cfg ) noexcept
		: config( cfg ) {}

	[[nodiscard]] engine::shaders::ExchangeReport importBlenderJson( std::string_view jsonText ) const {
		return engine::shaders::importBlenderNodeTreeJson( jsonText, config );
	}
	[[nodiscard]] engine::shaders::ExchangeReport importMayaMa( std::string_view maText ) const {
		return engine::shaders::importMayaAsciiMa( maText, config );
	}
	[[nodiscard]] engine::shaders::ExchangeReport importMayaJson( std::string_view jsonText ) const {
		return engine::shaders::importMayaJson( jsonText, config );
	}
	[[nodiscard]] engine::shaders::ExchangeReport importMaterialX( std::string_view mtlxXml ) const {
		return engine::shaders::importMaterialX( mtlxXml, config );
	}
	[[nodiscard]] engine::shaders::ExchangeReport importUsdShade( std::string_view usdaText ) const {
		return engine::shaders::importUsdShadeUsda( usdaText, config );
	}
	[[nodiscard]] engine::shaders::ExchangeReport importGltfPbr( std::string_view gltfJson ) const {
		return engine::shaders::importGltfPbrJson( gltfJson, config );
	}

	[[nodiscard]] engine::shaders::ExportArtifact
	exportMetal31( const engine::shaders::CanonicalShaderGraph& graph ) const {
		return engine::shaders::exportMetal31( graph, config );
	}
	[[nodiscard]] engine::shaders::ExportArtifact
	exportBlenderJson( const engine::shaders::CanonicalShaderGraph& graph ) const {
		return engine::shaders::exportBlenderNodeTreeJson( graph, config );
	}
	[[nodiscard]] engine::shaders::ExportArtifact
	exportMayaMa( const engine::shaders::CanonicalShaderGraph& graph ) const {
		return engine::shaders::exportMayaAsciiMa( graph, config );
	}
	[[nodiscard]] engine::shaders::ExportArtifact
	exportMayaOpenPbr( const engine::shaders::CanonicalShaderGraph& graph ) const {
		return engine::shaders::exportMayaLookdevXJson( graph, config );
	}
	[[nodiscard]] engine::shaders::ExportArtifact
	exportMaterialX( const engine::shaders::CanonicalShaderGraph& graph ) const {
		return engine::shaders::exportMaterialX( graph, config );
	}
	[[nodiscard]] engine::shaders::ExportArtifact
	exportUsdShade( const engine::shaders::CanonicalShaderGraph& graph ) const {
		return engine::shaders::exportUsdShadeUsda( graph, config );
	}
	[[nodiscard]] engine::shaders::ExportArtifact
	exportGltfPbr( const engine::shaders::CanonicalShaderGraph& graph ) const {
		return engine::shaders::exportGltfPbrJson( graph, config );
	}
	[[nodiscard]] engine::shaders::ExportArtifact
	exportUe5Hlsl( const engine::shaders::CanonicalShaderGraph& graph ) const {
		return engine::shaders::exportUe5HlslUsh( graph, config );
	}

	[[nodiscard]] engine::shaders::CrossDccParityReport
	evaluateFourWayParity( const engine::shaders::CanonicalShaderGraph& graph ) const {
		return engine::shaders::CrossDccParityHarness::evaluateFourWayUnified( graph, config );
	}
	[[nodiscard]] engine::shaders::PairwiseParityMetrics
	comparePair( engine::shaders::ParityBackendKind backendA,
				 const engine::shaders::CanonicalPbrMaterialParams& paramsA,
				 engine::shaders::ParityBackendKind backendB,
				 const engine::shaders::CanonicalPbrMaterialParams& paramsB ) const {
		return engine::shaders::CrossDccParityHarness::comparePair( backendA, paramsA, backendB, paramsB, config );
	}

	[[nodiscard]] size_t allocatedCpuBytes() const noexcept { return sizeof( *this ); }
};

struct CanonicalShaderLibraryRuntime {
	engine::shaders::OrraCanonicalShaderLibraryConfig config{};
	std::array<engine::shaders::CanonicalCartridgeParams, engine::shaders::kCanonicalCartridgeCount> gpuTable{};

	explicit CanonicalShaderLibraryRuntime( const engine::shaders::OrraCanonicalShaderLibraryConfig& cfg ) noexcept
		: config( cfg ), gpuTable( engine::shaders::buildCanonicalCartridgeGpuTable() ) {}

	[[nodiscard]] static const std::array<engine::shaders::CanonicalCartridgeDesc,
										  engine::shaders::kCanonicalCartridgeCount>&
	catalog() noexcept {
		return engine::shaders::canonicalCartridgeCatalog();
	}

	[[nodiscard]] static const engine::shaders::CanonicalCartridgeDesc*
	findById( engine::shaders::CanonicalCartridgeId id ) noexcept {
		return engine::shaders::findCartridgeById( id );
	}

	[[nodiscard]] static const engine::shaders::CanonicalCartridgeDesc*
	findByKey( std::string_view key ) noexcept {
		return engine::shaders::findCartridgeByKey( key );
	}

	[[nodiscard]] static engine::shaders::CanonicalCartridgeParams
	compose( const engine::shaders::CanonicalCartridgeParams& base,
			 const engine::shaders::CanonicalCartridgeParams& overlay, float blend01 ) noexcept {
		return engine::shaders::composeCartridges( base, overlay, blend01 );
	}

	[[nodiscard]] static engine::shaders::CartridgeEvalOutput
	evaluateCpu( const engine::shaders::CanonicalCartridgeParams& params,
				 const engine::shaders::CartridgeEvalInput& input ) noexcept {
		return engine::shaders::evaluateCartridgeCpu( params, input );
	}

	[[nodiscard]] static engine::shaders::CartridgeWhiteFurnaceResult
	evaluateWhiteFurnaceCpu( const engine::shaders::CanonicalCartridgeParams& params,
							 const engine::shaders::CartridgeWhiteFurnaceQuery& query ) noexcept {
		return engine::shaders::evaluateCartridgeWhiteFurnaceCpu( params, query );
	}

	[[nodiscard]] static engine::shaders::CartridgeReciprocityResult
	evaluateReciprocityCpu( const engine::shaders::CanonicalCartridgeParams& params,
							const engine::shaders::CartridgeEvalInput& input ) noexcept {
		return engine::shaders::evaluateCartridgeReciprocityCpu( params, input );
	}

	[[nodiscard]] size_t allocatedCpuBytes() const noexcept { return sizeof( *this ); }
};

struct SpectralPolarizedTransportRuntime {
	engine::shaders::frontier::SpectralPolarizedMultiBounceTransportConfig config{};
	engine::shaders::frontier::MicrofacetAlbedoLut microfacetAlbedoLut{};
	bool lutGenerated = false;

	explicit SpectralPolarizedTransportRuntime(
		const engine::shaders::frontier::SpectralPolarizedMultiBounceTransportConfig& cfg ) noexcept
		: config( cfg ) {}

	void ensureAlbedoLut( uint32_t samplesPerDim = 0u ) noexcept {
		if ( !lutGenerated ) {
			const uint32_t sDim = ( samplesPerDim > 0u ) ? samplesPerDim : config.lutVndfSamplesPerDim;
			engine::shaders::frontier::generateMicrofacetAlbedoLutCpu( microfacetAlbedoLut, sDim );
			lutGenerated = true;
		}
	}

	void evaluatePolarizedBatch( std::span<const engine::shaders::frontier::SpmtPolarizedQuery> queries,
								 std::span<engine::shaders::frontier::SpmtPolarizedResult> outputs ) const noexcept {
		engine::shaders::frontier::evaluatePolarizedBatchCpu( queries, outputs, config.cloudeEigenTolerance );
	}

	void evaluateAddingDoublingBatch(
		std::span<const engine::shaders::frontier::SpmtAddingDoublingQuery> queries,
		std::span<engine::shaders::frontier::SpmtAddingDoublingResult> outputs ) noexcept {
		ensureAlbedoLut();
		engine::shaders::frontier::evaluateAddingDoublingBatchCpu( queries, microfacetAlbedoLut, outputs,
																   config.whiteFurnaceCeiling );
	}

	void evaluateDonaldsonBatch( std::span<const engine::shaders::frontier::SpmtDonaldsonQuery> queries,
								 std::span<engine::shaders::frontier::SpmtDonaldsonResult> outputs ) const noexcept {
		engine::shaders::frontier::evaluateDonaldsonBatchCpu( queries, outputs );
	}

	[[nodiscard]] size_t allocatedCpuBytes() const noexcept { return sizeof( *this ); }
};

struct SimdgroupNeuralBrdfAnd4DgsRuntime {
	engine::shaders::frontier::SimdgroupNeuralBrdfAndRelightable4DgsConfig config{};
	engine::shaders::frontier::SimdgroupNeuralBrdfEngine neuralBrdf{};
	engine::shaders::frontier::Relightable4DgsShadingEngine gaussian4Dgs{};
	engine::shaders::frontier::GpuDifferentiableLookdevFitter lookdevFitter{};
	bool gpuInitialized = false;

	[[nodiscard]] bool
	initialize( const engine::shaders::frontier::SimdgroupNeuralBrdfAndRelightable4DgsConfig& cfg ) {
		shutdown();
		config = cfg;
		if ( !neuralBrdf.initialize( cfg ) || !gaussian4Dgs.initialize( cfg ) || !lookdevFitter.initialize( cfg ) ) {
			shutdown();
			return false;
		}
		return true;
	}

#ifdef __OBJC__
	[[nodiscard]] bool
	initializeGpu( id<MTLDevice> dev, id<MTLLibrary> lib,
				   const engine::shaders::frontier::SimdgroupNeuralBrdfAndRelightable4DgsConfig& cfg,
				   std::string* errOut = nullptr ) {
		shutdown();
		config = cfg;
		if ( !neuralBrdf.initializeGpu( dev, lib, cfg, errOut ) ||
			 !gaussian4Dgs.initializeGpu( dev, lib, cfg, errOut ) ||
			 !lookdevFitter.initializeGpu( dev, lib, cfg, errOut ) ) {
			shutdown();
			return false;
		}
		gpuInitialized = true;
		return true;
	}

	[[nodiscard]] size_t gpuAllocatedBytes() const noexcept {
		return neuralBrdf.gpuAllocatedBytes() + gaussian4Dgs.gpuAllocatedBytes() +
			   lookdevFitter.gpuAllocatedBytes();
	}
#endif

	void shutdown() noexcept {
		lookdevFitter.shutdown();
		gaussian4Dgs.shutdown();
		neuralBrdf.shutdown();
		gpuInitialized = false;
	}

	[[nodiscard]] size_t cpuAllocatedBytes() const noexcept {
		return sizeof( *this ) + neuralBrdf.cpuAllocatedBytes() + gaussian4Dgs.cpuAllocatedBytes() +
			   lookdevFitter.cpuAllocatedBytes();
	}
};

struct TbdrWaveCompactionSerRuntime {
	engine::shaders::frontier::TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig config{};
	engine::shaders::frontier::TbdrWaveCompactionSerCpuEngine cpuEngine{};

	explicit TbdrWaveCompactionSerRuntime(
		const engine::shaders::frontier::TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig& cfg ) noexcept
		: config( cfg ) {}

	void prepare( uint32_t width, uint32_t height ) { cpuEngine.prepare( config, width, height ); }
	void release() noexcept { cpuEngine.release(); }

	[[nodiscard]] size_t allocatedCpuBytes() const noexcept { return sizeof( *this ) + cpuEngine.allocatedBytes(); }
};

struct VisualsStudioMemoryTelemetry {
	size_t optInCpuBytes = 0u;
	size_t optInGpuBytes = 0u;
	uint32_t enabledOptInCpuCount = 0u;
	uint32_t enabledOptInGpuCount = 0u;
};

// ============================================================================
// Coupled Stratified + Microstructure + Weathering + Substrate Fluent Records
// ============================================================================
struct ComposedStratifiedMaterial {
	uint32_t stratifiedProfileIndex = UINT32_MAX;
	uint32_t microstructureDescIndex = UINT32_MAX;
	uint32_t substrateRecordIndex = UINT32_MAX;
	engine::materials::SubstrateStack baseStack{};
	bool hasStratifiedProfile = false;
	bool hasMicrostructure = false;
};

struct WeatheredSurfaceQuery {
	engine::materials::LocationContext location{};
	std::optional<engine::materials::WeatheringEnvironment> environmentOverride{};
	engine::units::Millimeters depthMm{ 0.0f };
	float exposureTimeSec = 0.0f;
	float rainFlux = 0.0f;
	simd_float2 uvMm{ 0.0f, 0.0f };
	float pixelFootprintMm = 1.0f;
	simd_float3 halfVecTS{ 0.0f, 0.0f, 1.0f };
};

struct WeatheredSurfaceEval {
	engine::materials::SubstrateStack evolvedStack{};
	engine::materials::EvaluatedSubstrate substrate{};
	engine::materials::GpuMaterialRecord gpuRecord{};
	engine::materials::frontier::StratifiedInteriorEval interior{};
	engine::materials::frontier::MicrostructureEval microstructure{};
	bool usedStratifiedInterior = false;
	bool usedMicrostructure = false;
};

#ifndef ORRA_ENGINE_API_OPAQUE_GPU_SLOT_DEFINED
#define ORRA_ENGINE_API_OPAQUE_GPU_SLOT_DEFINED
struct OpaqueGpuSlot {
	void* ptr = nullptr;
	void ( *destroy )( void* ) noexcept = nullptr;

	OpaqueGpuSlot() noexcept = default;
	~OpaqueGpuSlot() noexcept { reset(); }
	OpaqueGpuSlot( const OpaqueGpuSlot& ) = delete;
	OpaqueGpuSlot& operator=( const OpaqueGpuSlot& ) = delete;
	OpaqueGpuSlot( OpaqueGpuSlot&& other ) noexcept
		: ptr( std::exchange( other.ptr, nullptr ) ), destroy( std::exchange( other.destroy, nullptr ) ) {}
	OpaqueGpuSlot& operator=( OpaqueGpuSlot&& other ) noexcept {
		if ( this != &other ) {
			reset();
			ptr = std::exchange( other.ptr, nullptr );
			destroy = std::exchange( other.destroy, nullptr );
		}
		return *this;
	}

	void reset() noexcept {
		if ( ptr != nullptr ) {
			void* const p = std::exchange( ptr, nullptr );
			void ( *const fn )( void* ) noexcept = std::exchange( destroy, nullptr );
			if ( fn != nullptr ) {
				fn( p );
			}
		} else {
			destroy = nullptr;
		}
	}

	[[nodiscard]] bool hasValue() const noexcept { return ptr != nullptr; }
};
static_assert( sizeof( OpaqueGpuSlot ) == 2u * sizeof( void* ),
			   "OpaqueGpuSlot must have identical 16-byte layout across C++ and ObjC++ TUs" );
#endif

// ============================================================================
// VisualsAndMaterialsStudio: Unified Unit-Safe Facade Over All Settled
// Rendering, Lighting, Color, Camera, Materials & World Systems
// ============================================================================
class VisualsAndMaterialsStudio {
	engine::core::ConfigRegistry* configRegistry_ = nullptr;
	VisualsAndMaterialsStudioConfig studioCfg_{};

	// Loaded mirrored subsystem configs
	engine::render::visuals::HybridReflectionsConfig hybridReflCfg_{};
	engine::render::visuals::AaaShadingModelsConfig aaaShadingCfg_{};
	engine::render::visuals::GtaoAndTemporalVisualsConfig gtaoTemporalCfg_{};
	engine::render::post::PostProcessConfig postProcessCfg_{};
	engine::render::lighting::LightStudioConfig lightStudioCfg_{};
	engine::render::lighting::PhysicalSkyAtmosphereConfig skyCfg_{};
	engine::render::lighting::SoftCachedShadowsConfig softShadowsCfg_{};
	engine::render::lighting::RadianceCascadesConfig radianceCascadesCfg_{};
	engine::render::lighting::RestirGiConfig restirGiCfg_{};
	engine::render::lighting::SpectralCausticsConfig causticsCfg_{};
	engine::color::ColorManagementConfig colorMgmtCfg_{};
	engine::color::SpectralEngineConfig spectralCfg_{};
	engine::color::HdrDisplayAndGradingConfig hdrGradingCfg_{};
	engine::camera::PhysicalLensConfig physicalLensCfg_{};
	engine::camera::OpticalFiltersAndFilmConfig opticalFiltersCfg_{};
	engine::camera::CameraDirectorConfig cameraDirectorCfg_{};
	engine::materials::MaterialTraitsConfig materialTraitsCfg_{};
	engine::materials::SubstrateMaterialConfig substrateCfg_{};
	engine::materials::WeatheringFieldConfig weatheringCfg_{};
	engine::materials::frontier::ThermomechanicalPhaseConfig thermoPhaseCfg_{};
	engine::world::WorldPartitionConfig worldPartitionCfg_{};
	engine::world::ClusterLodDagConfig clusterLodCfg_{};
	engine::world::terrain::volumetric::VolumetricTerrainSdfConfig terrainSdfCfg_{};
	engine::world::clouds::NubisCloudConfig nubisCloudsCfg_{};

	// Live CPU/Shared runtime instances
	engine::render::lighting::LightStudio lightStudio_{};
	engine::color::SpectralEngineCpu spectralEngine_{};
	engine::camera::CameraDirector cameraDirector_{};
	engine::materials::MaterialLibrary materialLibrary_{};
	engine::materials::SubstrateMaterialTable substrateTable_{};
	engine::world::WorldPartitionGrid worldPartition_{};
	engine::world::terrain::volumetric::VolumetricTerrainSdfSystem terrainSdf_{};
	engine::world::clouds::NubisCloudSystem clouds_{};
	engine::world::clouds::NubisLightingState cloudLightingState_{};

	// Opt-in exotic/frontier material & photometric area/IES lighting slots (nullptr -> 0 B allocated!)
	std::unique_ptr<ExoticMaterialsCatalog> exoticMaterials_{};
	std::unique_ptr<engine::materials::frontier::InverseBrdfFitter> inverseBrdfFitter_{};
	std::unique_ptr<ProceduralMicrostructureLibrary> microstructure_{};
	std::unique_ptr<StratifiedInteriorLibrary> stratifiedInterior_{};
	std::unique_ptr<AreaIesGoboLightLibrary> areaIesLights_{};

	// Opt-in OrraShader Waves 1-4 CPU runtime slots (nullptr -> 0 B heap & 0 B VRAM!)
	std::unique_ptr<OrraShaderIrRuntime> orraShaderIr_{};
	std::unique_ptr<engine::shaders::OrraMaterialComposer> orraMaterialComposer_{};
	size_t orraMaterialComposerReservedBytes_ = 0u;
	std::unique_ptr<OrraShaderExchangeHub> orraShaderExchange_{};
	std::unique_ptr<CanonicalShaderLibraryRuntime> canonicalShaderLibrary_{};
	std::unique_ptr<engine::shaders::OrraShaderChecker> orraShaderChecker_{};
	std::unique_ptr<engine::shaders::OrraPixelDebugger> orraPixelDebugger_{};
	std::unique_ptr<engine::shaders::TransactionalShaderHotReloader> orraHotReloader_{};
	std::unique_ptr<engine::shaders::OrraPsoGovernance> orraPsoGovernance_{};
	std::unique_ptr<SpectralPolarizedTransportRuntime> spectralPolarizedTransport_{};
	std::unique_ptr<engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefEngine>
		microFiberGlintsVolumetrics_{};
	std::unique_ptr<SimdgroupNeuralBrdfAnd4DgsRuntime> simdgroupNeural4Dgs_{};
	std::unique_ptr<TbdrWaveCompactionSerRuntime> tbdrWaveCompactionSer_{};
	OpaqueGpuSlot metalGpu_{};

#ifdef __OBJC__
	struct MetalGpuState {
		std::unique_ptr<engine::materials::exotic::ExoticMaterialsGpuEngine> exoticMaterialsGpu{};
		std::unique_ptr<engine::render::lighting::AreaIesGoboLightsEngine> areaIesLightsGpu{};
		std::unique_ptr<engine::shaders::OrraCanonicalShaderLibraryGpuEngine> canonicalShaderLibraryGpu{};
		std::unique_ptr<engine::shaders::frontier::SpectralPolarizedMultiBounceTransportGpu>
			spectralPolarizedTransportGpu{};
		std::unique_ptr<engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefGpuEngine>
			microFiberGlintsVolumetricsGpu{};
		std::unique_ptr<engine::shaders::frontier::TbdrWaveCompactionSerMetalRuntime> tbdrWaveCompactionSerGpu{};

		~MetalGpuState() noexcept {
			if ( tbdrWaveCompactionSerGpu != nullptr ) {
				tbdrWaveCompactionSerGpu->releaseMetalResources();
			}
			tbdrWaveCompactionSerGpu.reset();
			if ( microFiberGlintsVolumetricsGpu != nullptr ) {
				microFiberGlintsVolumetricsGpu->shutdown();
			}
			microFiberGlintsVolumetricsGpu.reset();
			if ( spectralPolarizedTransportGpu != nullptr ) {
				spectralPolarizedTransportGpu->releaseMetalResources();
			}
			spectralPolarizedTransportGpu.reset();
			canonicalShaderLibraryGpu.reset();
			exoticMaterialsGpu.reset();
			areaIesLightsGpu.reset();
		}
	};

	[[nodiscard]] MetalGpuState* metalGpuState() noexcept {
		return static_cast<MetalGpuState*>( metalGpu_.ptr );
	}
	[[nodiscard]] const MetalGpuState* metalGpuState() const noexcept {
		return static_cast<const MetalGpuState*>( metalGpu_.ptr );
	}
	[[nodiscard]] MetalGpuState& ensureMetalGpuState() {
		if ( metalGpu_.ptr == nullptr ) {
			metalGpu_.ptr = new MetalGpuState();
			metalGpu_.destroy = +[]( void* p ) noexcept { delete static_cast<MetalGpuState*>( p ); };
		}
		return *static_cast<MetalGpuState*>( metalGpu_.ptr );
	}
#endif

	void resetOptInSubsystems() noexcept {
		metalGpu_.reset();
#ifdef __OBJC__
		if ( orraPixelDebugger_ != nullptr ) {
			orraPixelDebugger_->releaseMetalCache();
		}
#endif
		if ( tbdrWaveCompactionSer_ != nullptr ) {
			tbdrWaveCompactionSer_->release();
		}
		tbdrWaveCompactionSer_.reset();
		if ( simdgroupNeural4Dgs_ != nullptr ) {
			simdgroupNeural4Dgs_->shutdown();
		}
		simdgroupNeural4Dgs_.reset();
		microFiberGlintsVolumetrics_.reset();
		spectralPolarizedTransport_.reset();
		orraPsoGovernance_.reset();
		orraHotReloader_.reset();
		orraPixelDebugger_.reset();
		orraShaderChecker_.reset();
		canonicalShaderLibrary_.reset();
		orraShaderExchange_.reset();
		orraMaterialComposer_.reset();
		orraMaterialComposerReservedBytes_ = 0u;
		orraShaderIr_.reset();

		exoticMaterials_.reset();
		inverseBrdfFitter_.reset();
		microstructure_.reset();
		stratifiedInterior_.reset();
		areaIesLights_.reset();
	}

	// Unified Mastering & Tone-Mapper State
	ToneMapperKind activeToneMapper_ = ToneMapperKind::AgX;
	DisplayTarget activeDisplayTarget_ = DisplayTarget::AppleXDR_1600Nit;
	float liveEdrHeadroom_ = 4.0f;
	uint32_t nextCustomMaterialSeq_ = 1u;
	uint32_t nextPresetLightSeq_ = 1u;
	bool initialized_ = false;

	[[nodiscard]] static engine::core::Uuid synthesizeDeterministicUuid( std::string_view label,
																		 uint32_t seq ) noexcept {
		uint64_t h0 = 14695981039346656037ull ^ ( uint64_t( seq ) * 0x9E3779B97F4A7C15ull );
		uint64_t h1 = 0x517CC1B727220A95ull ^ uint64_t( label.size() );
		for ( const unsigned char ch : label ) {
			h0 ^= static_cast<uint64_t>( ch );
			h0 *= 1099511628211ull;
			h1 = ( h1 ^ static_cast<uint64_t>( ch ) ) * 0xBF58476D1CE4E5B9ull;
			h1 ^= h1 >> 31u;
		}
		h0 ^= h0 >> 33u;
		h0 *= 0xFF51AFD7ED558CCDull;
		h0 ^= h0 >> 33u;
		if ( h0 == 0ull && h1 == 0ull ) {
			h0 = 1ull;
		}
		engine::core::Uuid u{};
		std::memcpy( u.bytes.data(), &h0, 8u );
		std::memcpy( u.bytes.data() + 8u, &h1, 8u );
		return u;
	}

public:
	VisualsAndMaterialsStudio() = default;
	~VisualsAndMaterialsStudio() noexcept { shutdown(); }
	VisualsAndMaterialsStudio( const VisualsAndMaterialsStudio& ) = delete;
	VisualsAndMaterialsStudio& operator=( const VisualsAndMaterialsStudio& ) = delete;
	VisualsAndMaterialsStudio( VisualsAndMaterialsStudio&& ) = delete;
	VisualsAndMaterialsStudio& operator=( VisualsAndMaterialsStudio&& ) = delete;

	void shutdown() noexcept {
		resetOptInSubsystems();
		initialized_ = false;
	}

	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( engine::core::ConfigRegistry& registry ) {
		initialized_ = false;
		configRegistry_ = &registry;
		resetOptInSubsystems();

		auto sCfg = engine::core::loadConfig<VisualsAndMaterialsStudioConfig>( registry );
		if ( !sCfg ) {
			return studioConfigErr<engine::fx::Unit>( "VisualsAndMaterialsStudio", std::move( sCfg ).error() );
		}
		studioCfg_ = std::move( sCfg ).value();

		auto loadAll = engine::core::loadConfigBundle<
			engine::render::visuals::HybridReflectionsConfig, engine::render::visuals::AaaShadingModelsConfig,
			engine::render::visuals::GtaoAndTemporalVisualsConfig, engine::render::post::PostProcessConfig,
			engine::render::lighting::LightStudioConfig, engine::render::lighting::PhysicalSkyAtmosphereConfig,
			engine::render::lighting::SoftCachedShadowsConfig, engine::render::lighting::RadianceCascadesConfig,
			engine::render::lighting::RestirGiConfig, engine::render::lighting::SpectralCausticsConfig,
			engine::color::ColorManagementConfig, engine::color::SpectralEngineConfig,
			engine::color::HdrDisplayAndGradingConfig, engine::camera::PhysicalLensConfig,
			engine::camera::OpticalFiltersAndFilmConfig, engine::camera::CameraDirectorConfig>( registry );
		if ( !loadAll ) {
			return studioConfigErr<engine::fx::Unit>( "VisualsAndMaterialsStudio.RenderColorCamera",
													  std::move( loadAll ).error() );
		}
		std::tie( hybridReflCfg_, aaaShadingCfg_, gtaoTemporalCfg_, postProcessCfg_, lightStudioCfg_, skyCfg_,
				  softShadowsCfg_, radianceCascadesCfg_, restirGiCfg_, causticsCfg_, colorMgmtCfg_,
				  spectralCfg_, hdrGradingCfg_, physicalLensCfg_, opticalFiltersCfg_, cameraDirectorCfg_ ) =
			std::move( loadAll ).value();

		auto loadMatWorld = engine::core::loadConfigBundle<
			engine::materials::MaterialTraitsConfig, engine::materials::SubstrateMaterialConfig,
			engine::materials::WeatheringFieldConfig, engine::materials::frontier::ThermomechanicalPhaseConfig,
			engine::world::WorldPartitionConfig, engine::world::ClusterLodDagConfig,
			engine::world::terrain::volumetric::VolumetricTerrainSdfConfig,
			engine::world::clouds::NubisCloudConfig>( registry );
		if ( !loadMatWorld ) {
			return studioConfigErr<engine::fx::Unit>( "VisualsAndMaterialsStudio.MaterialsWorld",
													  std::move( loadMatWorld ).error() );
		}
		std::tie( materialTraitsCfg_, substrateCfg_, weatheringCfg_, thermoPhaseCfg_, worldPartitionCfg_,
				  clusterLodCfg_, terrainSdfCfg_, nubisCloudsCfg_ ) = std::move( loadMatWorld ).value();

		// Configure unbounded material growth when requested so >256 custom materials never fail!
		if ( studioCfg_.allowUnboundedMaterials ) {
			materialTraitsCfg_.registry.maxMaterials = 0u;
			substrateCfg_.allowUnboundedTableGrowth = true;
			substrateCfg_.maxBindlessRecords = 0u;
		}

		lightStudio_ = engine::render::lighting::LightStudio( lightStudioCfg_ );
		spectralEngine_.initialize( spectralCfg_, colorMgmtCfg_.defaultWorkingSpace );
		cameraDirector_ = engine::camera::CameraDirector( cameraDirectorCfg_ );
		cameraDirector_.physicalLens().focalLengthMm = studioCfg_.defaultCameraFocalMm;
		cameraDirector_.physicalLens().apertureFStop = studioCfg_.defaultCameraFStop;

		materialLibrary_.configure( materialTraitsCfg_ );
		materialLibrary_.reserveMaterials(
			std::max<size_t>( materialLibrary_.count(), studioCfg_.initialMaterialReserve ) );

		substrateTable_ = engine::materials::SubstrateMaterialTable( substrateCfg_ );
		worldPartition_.reset( worldPartitionCfg_ );
		terrainSdf_.reset( terrainSdfCfg_ );
		clouds_.config() = nubisCloudsCfg_;

		liveEdrHeadroom_ = studioCfg_.defaultEdrHeadroom;
		setToneMapper( studioCfg_.defaultToneMapper );
		setMasteringTarget( studioCfg_.defaultDisplayTarget, liveEdrHeadroom_ );
		setSkyTimeOfDay( studioCfg_.defaultSolarHour, engine::units::Degrees( studioCfg_.defaultLatitudeDeg ),
						 studioCfg_.defaultDayOfYear );

		initialized_ = true;

		auto failOptIn = [&]( StudioError err ) -> StudioResult<engine::fx::Unit> {
			initialized_ = false;
			resetOptInSubsystems();
			return studioErr<engine::fx::Unit>( std::move( err ) );
		};

		if ( studioCfg_.enableExoticMaterials ) {
			if ( auto r = enableExoticMaterials(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableInverseBrdfFitter ) {
			if ( auto r = enableInverseBrdfFitter(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableProceduralMicrostructure ) {
			if ( auto r = enableProceduralMicrostructure(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableStratifiedInterior ) {
			if ( auto r = enableStratifiedInterior(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableAreaIesGoboLights ) {
			if ( auto r = enableAreaIesGoboLights(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableOrraShaderIr ) {
			if ( auto r = enableOrraShaderIr(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableOrraMaterialComposer ) {
			if ( auto r = enableOrraMaterialComposer(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableOrraShaderExchange ) {
			if ( auto r = enableOrraShaderExchange(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableCanonicalShaderLibrary ) {
			if ( auto r = enableCanonicalShaderLibrary(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableOrraShaderChecker ) {
			if ( auto r = enableOrraShaderChecker(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableOrraPixelDebugger ) {
			if ( auto r = enableOrraPixelDebugger(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableOrraHotReloader ) {
			if ( auto r = enableOrraHotReloader(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableOrraPsoGovernance ) {
			if ( auto r = enableOrraPsoGovernance(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableSpectralPolarizedTransport ) {
			if ( auto r = enableSpectralPolarizedTransport(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableMicroFiberGlintsVolumetrics ) {
			if ( auto r = enableMicroFiberGlintsVolumetrics(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableSimdgroupNeuralBrdf4Dgs ) {
			if ( auto r = enableSimdgroupNeuralBrdf4Dgs(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}
		if ( studioCfg_.enableTbdrWaveCompactionSer ) {
			if ( auto r = enableTbdrWaveCompactionSer(); !r ) {
				return failOptIn( std::move( r ).error() );
			}
		}

		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] VisualsStudioMemoryTelemetry memoryTelemetry() const noexcept {
		VisualsStudioMemoryTelemetry t{};
		if ( exoticMaterials_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += sizeof( ExoticMaterialsCatalog ) +
							   exoticMaterials_->materials.capacity() *
								   sizeof( engine::materials::exotic::ExoticMaterialDesc );
		}
		if ( inverseBrdfFitter_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += sizeof( engine::materials::frontier::InverseBrdfFitter );
		}
		if ( microstructure_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += sizeof( ProceduralMicrostructureLibrary ) +
							   microstructure_->descriptors.capacity() *
								   sizeof( engine::materials::frontier::MicrostructureDesc );
		}
		if ( stratifiedInterior_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += sizeof( StratifiedInteriorLibrary ) +
							   stratifiedInterior_->profiles.capacity() *
								   sizeof( engine::materials::frontier::StratifiedMaterialProfile );
		}
		if ( areaIesLights_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += sizeof( AreaIesGoboLightLibrary ) +
							   areaIesLights_->lights.capacity() * sizeof( engine::render::lighting::AreaLightGpu );
		}
		if ( orraShaderIr_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += orraShaderIr_->allocatedCpuBytes();
		}
		if ( orraMaterialComposer_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += sizeof( engine::shaders::OrraMaterialComposer ) + orraMaterialComposerReservedBytes_;
		}
		if ( orraShaderExchange_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += orraShaderExchange_->allocatedCpuBytes();
		}
		if ( canonicalShaderLibrary_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += canonicalShaderLibrary_->allocatedCpuBytes();
		}
		if ( orraShaderChecker_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += sizeof( engine::shaders::OrraShaderChecker );
		}
		if ( orraPixelDebugger_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += sizeof( engine::shaders::OrraPixelDebugger );
		}
		if ( orraHotReloader_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += sizeof( engine::shaders::TransactionalShaderHotReloader );
		}
		if ( orraPsoGovernance_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += sizeof( engine::shaders::OrraPsoGovernance );
		}
		if ( spectralPolarizedTransport_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += spectralPolarizedTransport_->allocatedCpuBytes();
		}
		if ( microFiberGlintsVolumetrics_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += sizeof( engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefEngine ) +
							   microFiberGlintsVolumetrics_->allocatedCpuBytes();
		}
		if ( simdgroupNeural4Dgs_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += simdgroupNeural4Dgs_->cpuAllocatedBytes();
		}
		if ( tbdrWaveCompactionSer_ != nullptr ) {
			++t.enabledOptInCpuCount;
			t.optInCpuBytes += tbdrWaveCompactionSer_->allocatedCpuBytes();
		}
#ifdef __OBJC__
		if ( const auto* g = metalGpuState(); g != nullptr ) {
			if ( g->exoticMaterialsGpu != nullptr ) {
				++t.enabledOptInGpuCount;
			}
			if ( g->areaIesLightsGpu != nullptr ) {
				++t.enabledOptInGpuCount;
			}
			if ( g->canonicalShaderLibraryGpu != nullptr ) {
				++t.enabledOptInGpuCount;
			}
			if ( g->spectralPolarizedTransportGpu != nullptr ) {
				++t.enabledOptInGpuCount;
				t.optInGpuBytes += g->spectralPolarizedTransportGpu->gpuAllocatedBytes();
			}
			if ( g->microFiberGlintsVolumetricsGpu != nullptr ) {
				++t.enabledOptInGpuCount;
				t.optInGpuBytes += g->microFiberGlintsVolumetricsGpu->residentGpuBytes();
			}
			if ( g->tbdrWaveCompactionSerGpu != nullptr ) {
				++t.enabledOptInGpuCount;
				t.optInGpuBytes += g->tbdrWaveCompactionSerGpu->allocatedGpuBytes();
			}
		}
		if ( simdgroupNeural4Dgs_ != nullptr && simdgroupNeural4Dgs_->gpuInitialized ) {
			++t.enabledOptInGpuCount;
			t.optInGpuBytes += simdgroupNeural4Dgs_->gpuAllocatedBytes();
		}
#endif
		return t;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] const VisualsAndMaterialsStudioConfig& config() const noexcept { return studioCfg_; }

	// ---- Synchronized Unified Tone-Mapper & Mastering Target ----

	void setToneMapper( ToneMapperKind kind ) noexcept {
		activeToneMapper_ = kind;
		hdrGradingCfg_.defaultToneMapper = toHdrGradingToneMapper( kind );
	}

	[[nodiscard]] ToneMapperKind toneMapper() const noexcept { return activeToneMapper_; }

	void setMasteringTarget( DisplayTarget target, float liveEdrHeadroom = 0.0f ) noexcept {
		activeDisplayTarget_ = target;
		if ( liveEdrHeadroom >= 1.0f ) {
			liveEdrHeadroom_ = liveEdrHeadroom;
		}
		hdrGradingCfg_.defaultDisplayTarget = toHdrDisplayTargetId( target );
		if ( target == DisplayTarget::AppleXDR_1600Nit ) {
			hdrGradingCfg_.xdrPeakNits = targetPeakNits( target ).raw();
		} else if ( target == DisplayTarget::Hdr10_1000Nit || target == DisplayTarget::Hdr10_4000Nit ) {
			hdrGradingCfg_.hdr10MasteringPeakNits = targetPeakNits( target ).raw();
		} else if ( target == DisplayTarget::Hlg_Rec2020 ) {
			hdrGradingCfg_.hlgSystemPeakNits = targetPeakNits( target ).raw();
		}
	}

	[[nodiscard]] DisplayTarget masteringTarget() const noexcept { return activeDisplayTarget_; }
	[[nodiscard]] float edrHeadroom() const noexcept { return liveEdrHeadroom_; }

	[[nodiscard]] engine::render::post::PostCompositeUniforms
	buildPostCompositeUniforms( uint32_t width = 0u, uint32_t height = 0u ) const noexcept {
		const uint32_t w = ( width > 0u ) ? width : studioCfg_.defaultWidth;
		const uint32_t h = ( height > 0u ) ? height : studioCfg_.defaultHeight;
		engine::render::post::PostCompositeUniforms u{};
		u.width = w;
		u.height = h;
		u.toneMapperMode = static_cast<uint32_t>( toPostProcessToneMapper( activeToneMapper_ ) );
		u.colorSpaceMode = static_cast<uint32_t>( toPostOutputColorSpace( activeDisplayTarget_ ) );
		u.edrHeadroom =
			( u.colorSpaceMode == engine::render::post::kColorSpaceDisplayP3Edr ) ? liveEdrHeadroom_ : 1.0f;
		u.bloomIntensity = postProcessCfg_.bloomIntensity;
		u.lutStrength = postProcessCfg_.lutStrength;
		u.vignetteStrength = postProcessCfg_.vignetteStrength;
		u.dofFocusDistCm = cameraDirector_.physicalLens().focusDistanceM * 100.0f;
		u.dofApertureFStop = cameraDirector_.physicalLens().apertureFStop;
		u.dofFocalLengthMm = cameraDirector_.physicalLens().focalLengthMm;
		u.dofSensorWidthMm = cameraDirector_.physicalLens().sensor.widthMm;
		u.dofMaxCoCPx = postProcessCfg_.dofMaxCoCPx;
		u.motionBlurScale = postProcessCfg_.motionBlurScale;
		u.nearPlaneCm = cameraDirector_.physicalLens().nearPlaneCm;
		u.farPlaneCm = cameraDirector_.physicalLens().farPlaneCm;
		u.fogNearCm = postProcessCfg_.fogNearCm;
		u.fogFarCm = postProcessCfg_.fogFarCm;
		u.fogEnable =
			( postProcessCfg_.fogBaseDensity > 0.0f && postProcessCfg_.fogFarCm > postProcessCfg_.fogNearCm )
				? 1.0f
				: 0.0f;
		u.froxelDimsCa = simd_make_float4( static_cast<float>( engine::render::post::kFogFroxelW ),
										   static_cast<float>( engine::render::post::kFogFroxelH ),
										   static_cast<float>( engine::render::post::kFogFroxelD ),
										   postProcessCfg_.chromaticAberration );
		return u;
	}

	[[nodiscard]] engine::color::HdrGradingUniforms
	buildHdrGradingUniforms( uint32_t width = 0u, uint32_t height = 0u,
							 const engine::color::AdobeCubeLut3D* lut = nullptr ) const noexcept {
		const uint32_t w = ( width > 0u ) ? width : studioCfg_.defaultWidth;
		const uint32_t h = ( height > 0u ) ? height : studioCfg_.defaultHeight;
		return engine::color::buildHdrGradingUniforms(
			hdrGradingCfg_, colorMgmtCfg_, w, h, colorMgmtCfg_.defaultWorkingSpace,
			toHdrDisplayTargetId( activeDisplayTarget_ ), toHdrGradingToneMapper( activeToneMapper_ ),
			liveEdrHeadroom_, lut, false );
	}

	// ---- Motion Vector Space Adapter Factory ----

	[[nodiscard]] MotionVectorAdapter motionVectorAdapter( uint32_t width = 0u,
														   uint32_t height = 0u ) const noexcept {
		return MotionVectorAdapter( width > 0u ? width : studioCfg_.defaultWidth,
									height > 0u ? height : studioCfg_.defaultHeight );
	}

	// ---- 1-Line Studio Lighting & Astronomical Physical Sky ----

	engine::render::lighting::StudioLightHandle
	addStudioLight( LightPreset preset,
					engine::units::Pos3Meters posM = engine::units::Pos3Meters( 2.0f, -2.0f, 2.5f ),
					engine::units::Pos3Meters aimAtM = engine::units::Pos3Meters( 0.0f, 0.0f, 1.4f ) ) {
		const std::string tag = "PresetLight_" + std::to_string( nextPresetLightSeq_++ );
		const simd_float3 posCm = posM.toCm().raw();
		const simd_float3 aimCm = aimAtM.toCm().raw();

		switch ( preset ) {
			case LightPreset::WarmKeySun:
				return lightStudio_.addDirectionalLight( tag )
					.direction( aimCm - posCm )
					.lux( 18000.0f )
					.kelvin( 3800.0f )
					.castShadows( true )
					.commit();
			case LightPreset::SoftboxKey:
				return lightStudio_.addRectLight( tag )
					.at( posCm )
					.aimAt( aimCm )
					.size( 140.0f, 100.0f )
					.nits( 650.0f )
					.kelvin( 5600.0f )
					.castShadows( true )
					.commit();
			case LightPreset::RimBacklight:
				return lightStudio_.addSpotLight( tag )
					.at( posCm )
					.aimAt( aimCm )
					.cone( 18.0f, 34.0f )
					.lumens( 2200.0f )
					.kelvin( 6500.0f )
					.castShadows( true )
					.commit();
			case LightPreset::CandlePoint:
				return lightStudio_.addPointLight( tag )
					.at( posCm )
					.radius( 2.0f )
					.range( 600.0f )
					.lumens( 14.0f )
					.kelvin( 1900.0f )
					.castShadows( true )
					.commit();
			case LightPreset::StreetlampSpot:
				return lightStudio_.addSpotLight( tag )
					.at( posCm )
					.aimAt( aimCm )
					.cone( 28.0f, 52.0f )
					.range( 1800.0f )
					.lumens( 9500.0f )
					.kelvin( 2700.0f )
					.castShadows( true )
					.commit();
			case LightPreset::SkyPortalWindow:
				return lightStudio_.addSkyPortal( tag )
					.at( posCm )
					.aimAt( aimCm )
					.size( 160.0f, 220.0f )
					.commit();
			case LightPreset::BounceCardFill:
				return lightStudio_.addBounceCard( tag )
					.at( posCm )
					.aimAt( aimCm )
					.size( 180.0f, 120.0f )
					.nits( 40.0f )
					.commit();
			case LightPreset::NegativeFillFlag:
				return lightStudio_.addNegativeFillFlag( tag )
					.at( posCm )
					.aimAt( aimCm )
					.size( 180.0f, 180.0f )
					.commit();
		}
		return engine::render::lighting::StudioLightHandle{};
	}

	void applyLightingPreset( engine::render::lighting::LightingPreset preset ) {
		lightStudio_.applyPreset( preset );
	}

	// Synchronizes PhysicalSkyAtmosphere ephemeris AND NubisClouds lighting state in one call!
	engine::render::lighting::SkyAtmosphereUniforms
	setSkyTimeOfDay( float solarHour, engine::units::Degrees latitudeDeg, float dayOfYear = 172.0f ) noexcept {
		auto& sky = lightStudio_.sky();
		sky.useEphemeris = true;
		sky.solarHour = std::clamp( solarHour, 0.0f, 24.0f );
		sky.latitudeDeg = std::clamp( latitudeDeg.raw(), -90.0f, 90.0f );
		sky.dayOfYear = std::clamp( dayOfYear, 1.0f, 366.0f );
		const auto uniforms = sky.toUniforms( skyCfg_ );
		cloudLightingState_.sunDir =
			simd_make_float3( uniforms.sunDirAndLux.x, uniforms.sunDirAndLux.y, uniforms.sunDirAndLux.z );
		cloudLightingState_.sunColor = simd_make_float3(
			uniforms.sunColorAndEclipse.x, uniforms.sunColorAndEclipse.y, uniforms.sunColorAndEclipse.z );
		const float eclipseScale = std::clamp( 1.0f - uniforms.sunColorAndEclipse.w, 0.0f, 1.0f );
		const float elev01 = std::clamp( uniforms.sunDirAndLux.z, 0.0f, 1.0f );
		const float normLux = std::max( 0.0f, uniforms.sunDirAndLux.w ) /
							  std::max( engine::render::lighting::kSkySolarIlluminanceLux, 1.0f );
		cloudLightingState_.sunIntensity =
			std::clamp( normLux * eclipseScale * ( 0.25f + 6.25f * elev01 ), 0.0f, 12.0f );
		cloudLightingState_.ambientTop =
			simd_make_float3( 0.10f + 0.38f * elev01, 0.14f + 0.48f * elev01, 0.22f + 0.64f * elev01 );
		cloudLightingState_.ambientBottom =
			simd_make_float3( 0.04f + 0.10f * elev01, 0.05f + 0.12f * elev01, 0.08f + 0.14f * elev01 );
		return uniforms;
	}

	[[nodiscard]] const engine::world::clouds::NubisLightingState& cloudLighting() const noexcept {
		return cloudLightingState_;
	}

	// ---- Unbounded (>256) Custom Material Registration ----

	[[nodiscard]] StudioResult<engine::materials::MaterialId>
	registerCustomMaterial( const CustomMaterialDesc& desc ) {
		if ( !initialized_ ) {
			return studioErr<engine::materials::MaterialId>(
				StudioError{ StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.Materials",
							 "VisualsAndMaterialsStudio must be initialized before registerCustomMaterial" } );
		}
		try {
			const uint32_t seq = nextCustomMaterialSeq_++;
			const engine::core::Uuid uid =
				static_cast<bool>( desc.uuid ) ? desc.uuid : synthesizeDeterministicUuid( desc.name, seq );

			const float rho = std::max( 1.0f, desc.densityKgM3 );
			const float bulkPa = std::max( 1.0e5f, desc.youngsModulusPa * 0.65f );
			const float soundSpeed = std::sqrt( bulkPa / rho );
			const engine::materials::BulkTrait bulk{ rho, bulkPa, rho * soundSpeed, soundSpeed };

			const engine::materials::MechanicalTrait mech{
				std::max( 1.0e5f, desc.youngsModulusPa ),
				0.26f,
				std::max( 1.0e5f, desc.youngsModulusPa * 0.005f ),
				120.0f,
				std::clamp( desc.friction, 0.01f, 2.0f ),
				std::clamp( desc.friction * 0.78f, 0.01f, 2.0f ),
				std::clamp( desc.friction * 0.90f, 0.01f, 2.0f ),
				std::clamp( desc.restitution, 0.0f, 1.0f ),
				500.0f,
				1.0f / std::max( 1.0e5f, desc.youngsModulusPa ),
				std::max( 1.0e5f, desc.youngsModulusPa * 0.005f ),
				std::max( 1.0e4f, desc.youngsModulusPa * 0.001f ),
			};

			const engine::materials::ThermalTrait thermal{
				rho > 5000.0f ? 460.0f : 900.0f,
				rho > 5000.0f ? 50.0f : 1.5f,
				0.90f,
				0.0f,
				1500.0f,
				2800.0f,
				0.0f,
				1.0e-5f,
			};

			const engine::materials::OpticalTrait optical{
				engine::materials::Vec4{ desc.linearAlbedo.x, desc.linearAlbedo.y, desc.linearAlbedo.z,
										 std::clamp( desc.roughness, 0.02f, 1.0f ) },
				engine::materials::Vec4{ 1.0f, 1.0f, 1.0f, std::clamp( desc.ior, 1.0f, 4.0f ) },
				0.0002f,
				std::clamp( desc.metallic, 0.0f, 1.0f ),
				0.0f,
				0.55f,
			};

			const engine::materials::MaterialId matId = materialLibrary_.registerCustomMaterial(
				uid, &bulk, &mech, &thermal, &optical, nullptr, nullptr, nullptr, engine::materials::TraitNone,
				desc.groupId );

			if ( desc.registerSubstrateGpuRecord ) {
				const uint32_t presetIdx = ( desc.metallic > 0.5f ) ? 1u : 0u;
				engine::materials::SubstrateStack stack = engine::materials::makePresetStack( presetIdx );
				stack.base.albedoTint[0] = desc.linearAlbedo.x;
				stack.base.albedoTint[1] = desc.linearAlbedo.y;
				stack.base.albedoTint[2] = desc.linearAlbedo.z;
				stack.base.roughnessOverride = std::clamp( desc.roughness, 0.02f, 1.0f );
				(void)substrateTable_.appendStack( stack );
			}
			return studioOk<engine::materials::MaterialId>( matId );
		} catch ( const std::exception& ex ) {
			return studioErr<engine::materials::MaterialId>( StudioError{
				StudioErrorCode::MaterialFailure, "VisualsAndMaterialsStudio.Materials", ex.what() } );
		}
	}

	// ---- Camera Optics Convenience ----

	void setCameraLens( engine::camera::LensPresetId presetId ) noexcept {
		cameraDirector_.physicalLens() = engine::camera::PhysicalLensState::preset( presetId );
	}

	void setCameraLens( engine::units::Millimeters focalLength, float fStop,
						engine::units::Meters focusDist ) noexcept {
		auto& lens = cameraDirector_.physicalLens();
		lens.focalLengthMm =
			std::clamp( focalLength.raw(), engine::camera::kLensMinFocalMm, engine::camera::kLensMaxFocalMm );
		lens.apertureFStop = std::clamp( fStop, 0.7f, 64.0f );
		lens.focusDistanceM = std::max( focusDist.raw(), 0.1f );
	}

	void setFilmStock( engine::camera::FilmStockId stockId, float blendWeight = 1.0f ) noexcept {
		cameraDirector_.setFilmStock( stockId, blendWeight );
	}

	// ---- Direct Accessors to All Settled Subsystems & Configs ----
	[[nodiscard]] engine::render::lighting::LightStudio& lightStudio() noexcept { return lightStudio_; }
	[[nodiscard]] const engine::render::lighting::LightStudio& lightStudio() const noexcept {
		return lightStudio_;
	}
	[[nodiscard]] engine::color::SpectralEngineCpu& spectralEngine() noexcept { return spectralEngine_; }
	[[nodiscard]] engine::camera::CameraDirector& cameraDirector() noexcept { return cameraDirector_; }
	[[nodiscard]] engine::materials::MaterialLibrary& materials() noexcept { return materialLibrary_; }
	[[nodiscard]] const engine::materials::MaterialLibrary& materials() const noexcept {
		return materialLibrary_;
	}
	[[nodiscard]] engine::materials::SubstrateMaterialTable& substrateMaterials() noexcept {
		return substrateTable_;
	}
	[[nodiscard]] engine::world::WorldPartitionGrid& worldPartition() noexcept { return worldPartition_; }
	[[nodiscard]] engine::world::terrain::volumetric::VolumetricTerrainSdfSystem& terrainSdf() noexcept {
		return terrainSdf_;
	}
	[[nodiscard]] engine::world::clouds::NubisCloudSystem& clouds() noexcept { return clouds_; }

	[[nodiscard]] const engine::render::visuals::HybridReflectionsConfig&
	hybridReflectionsConfig() const noexcept {
		return hybridReflCfg_;
	}
	[[nodiscard]] const engine::render::visuals::AaaShadingModelsConfig& aaaShadingConfig() const noexcept {
		return aaaShadingCfg_;
	}
	[[nodiscard]] const engine::render::visuals::GtaoAndTemporalVisualsConfig&
	gtaoTemporalConfig() const noexcept {
		return gtaoTemporalCfg_;
	}
	[[nodiscard]] const engine::render::post::PostProcessConfig& postProcessConfig() const noexcept {
		return postProcessCfg_;
	}
	[[nodiscard]] const engine::render::lighting::PhysicalSkyAtmosphereConfig& skyConfig() const noexcept {
		return skyCfg_;
	}
	[[nodiscard]] const engine::render::lighting::SoftCachedShadowsConfig& softShadowsConfig() const noexcept {
		return softShadowsCfg_;
	}
	[[nodiscard]] const engine::render::lighting::RadianceCascadesConfig&
	radianceCascadesConfig() const noexcept {
		return radianceCascadesCfg_;
	}
	[[nodiscard]] const engine::render::lighting::RestirGiConfig& restirGiConfig() const noexcept {
		return restirGiCfg_;
	}
	[[nodiscard]] const engine::render::lighting::SpectralCausticsConfig&
	spectralCausticsConfig() const noexcept {
		return causticsCfg_;
	}
	[[nodiscard]] const engine::color::ColorManagementConfig& colorManagementConfig() const noexcept {
		return colorMgmtCfg_;
	}
	[[nodiscard]] const engine::color::HdrDisplayAndGradingConfig& hdrGradingConfig() const noexcept {
		return hdrGradingCfg_;
	}
	[[nodiscard]] const engine::materials::WeatheringFieldConfig& weatheringConfig() const noexcept {
		return weatheringCfg_;
	}
	[[nodiscard]] const engine::materials::frontier::ThermomechanicalPhaseConfig&
	thermoPhaseConfig() const noexcept {
		return thermoPhaseCfg_;
	}
	[[nodiscard]] const engine::world::ClusterLodDagConfig& clusterLodConfig() const noexcept {
		return clusterLodCfg_;
	}

	// ---- Zero-Cost Opt-In Exotic Materials, Inverse BRDF, Microstructure,
	//      Stratified Interior & Photometric Area/IES/Gobo Lighting ----

	[[nodiscard]] StudioResult<ExoticMaterialsCatalog*> enableExoticMaterials() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<ExoticMaterialsCatalog*>(
				StudioError{ StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.ExoticMaterials",
							 "VisualsAndMaterialsStudio must be initialized before enableExoticMaterials()" } );
		}
		if ( exoticMaterials_ == nullptr ) {
			auto cfg = engine::core::loadConfig<
				engine::materials::exotic::ExoticMaterialsAndSpecialtyColorConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<ExoticMaterialsCatalog*>( "VisualsAndMaterialsStudio.ExoticMaterials",
																 std::move( cfg ).error() );
			}
			exoticMaterials_ = std::make_unique<ExoticMaterialsCatalog>( cfg.value() );
		}
		return studioOk<ExoticMaterialsCatalog*>( exoticMaterials_.get() );
	}
	[[nodiscard]] bool hasExoticMaterials() const noexcept { return exoticMaterials_ != nullptr; }
	[[nodiscard]] ExoticMaterialsCatalog* exoticMaterials() noexcept { return exoticMaterials_.get(); }
	[[nodiscard]] const ExoticMaterialsCatalog* exoticMaterials() const noexcept {
		return exoticMaterials_.get();
	}

#ifdef __OBJC__
	[[nodiscard]] StudioResult<engine::materials::exotic::ExoticMaterialsGpuEngine*>
	enableExoticMaterialsGpu( id<MTLDevice> dev, id<MTLLibrary> lib ) {
		auto catRes = enableExoticMaterials();
		if ( !catRes ) {
			return studioErr<engine::materials::exotic::ExoticMaterialsGpuEngine*>( std::move( catRes ).error() );
		}
		auto& g = ensureMetalGpuState();
		if ( g.exoticMaterialsGpu == nullptr ) {
			auto gpu = std::make_unique<engine::materials::exotic::ExoticMaterialsGpuEngine>();
			std::string errMsg;
			if ( !gpu->initialize( dev, lib, catRes.value()->config, 0u, 0u, &errMsg ) ) {
				return studioErr<engine::materials::exotic::ExoticMaterialsGpuEngine*>( StudioError{
					StudioErrorCode::MaterialFailure, "VisualsAndMaterialsStudio.ExoticMaterialsGpu",
					errMsg.empty() ? "ExoticMaterialsGpuEngine::initialize failed" : errMsg } );
			}
			g.exoticMaterialsGpu = std::move( gpu );
		}
		return studioOk<engine::materials::exotic::ExoticMaterialsGpuEngine*>( g.exoticMaterialsGpu.get() );
	}
	[[nodiscard]] engine::materials::exotic::ExoticMaterialsGpuEngine* exoticMaterialsGpu() noexcept {
		auto* g = metalGpuState();
		return g != nullptr ? g->exoticMaterialsGpu.get() : nullptr;
	}
	[[nodiscard]] const engine::materials::exotic::ExoticMaterialsGpuEngine*
	exoticMaterialsGpu() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr ? g->exoticMaterialsGpu.get() : nullptr;
	}
#endif
	[[nodiscard]] bool hasExoticMaterialsGpu() const noexcept {
#ifdef __OBJC__
		const auto* g = metalGpuState();
		return g != nullptr && g->exoticMaterialsGpu != nullptr;
#else
		return false;
#endif
	}

	[[nodiscard]] StudioResult<engine::materials::frontier::InverseBrdfFitter*> enableInverseBrdfFitter() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::materials::frontier::InverseBrdfFitter*>(
				StudioError{ StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.InverseBrdfFitter",
							 "VisualsAndMaterialsStudio must be initialized before enableInverseBrdfFitter()" } );
		}
		if ( inverseBrdfFitter_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::materials::frontier::InverseBrdfFitterConfig>(
				*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::materials::frontier::InverseBrdfFitter*>(
					"VisualsAndMaterialsStudio.InverseBrdfFitter", std::move( cfg ).error() );
			}
			inverseBrdfFitter_ = std::make_unique<engine::materials::frontier::InverseBrdfFitter>( cfg.value() );
		}
		return studioOk<engine::materials::frontier::InverseBrdfFitter*>( inverseBrdfFitter_.get() );
	}
	[[nodiscard]] bool hasInverseBrdfFitter() const noexcept { return inverseBrdfFitter_ != nullptr; }
	[[nodiscard]] engine::materials::frontier::InverseBrdfFitter* inverseBrdfFitter() noexcept {
		return inverseBrdfFitter_.get();
	}
	[[nodiscard]] const engine::materials::frontier::InverseBrdfFitter* inverseBrdfFitter() const noexcept {
		return inverseBrdfFitter_.get();
	}

	[[nodiscard]] StudioResult<ProceduralMicrostructureLibrary*> enableProceduralMicrostructure() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<ProceduralMicrostructureLibrary*>( StudioError{
				StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.ProceduralMicrostructure",
				"VisualsAndMaterialsStudio must be initialized before enableProceduralMicrostructure()" } );
		}
		if ( microstructure_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::materials::frontier::ProceduralMicrostructureConfig>(
				*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<ProceduralMicrostructureLibrary*>(
					"VisualsAndMaterialsStudio.ProceduralMicrostructure", std::move( cfg ).error() );
			}
			microstructure_ = std::make_unique<ProceduralMicrostructureLibrary>( cfg.value() );
		}
		return studioOk<ProceduralMicrostructureLibrary*>( microstructure_.get() );
	}
	[[nodiscard]] bool hasProceduralMicrostructure() const noexcept { return microstructure_ != nullptr; }
	[[nodiscard]] ProceduralMicrostructureLibrary* proceduralMicrostructure() noexcept {
		return microstructure_.get();
	}
	[[nodiscard]] const ProceduralMicrostructureLibrary* proceduralMicrostructure() const noexcept {
		return microstructure_.get();
	}

	[[nodiscard]] StudioResult<StratifiedInteriorLibrary*> enableStratifiedInterior() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<StratifiedInteriorLibrary*>(
				StudioError{ StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.StratifiedInterior",
							 "VisualsAndMaterialsStudio must be initialized before enableStratifiedInterior()" } );
		}
		if ( stratifiedInterior_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::materials::frontier::StratifiedInteriorConfig>(
				*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<StratifiedInteriorLibrary*>(
					"VisualsAndMaterialsStudio.StratifiedInterior", std::move( cfg ).error() );
			}
			stratifiedInterior_ = std::make_unique<StratifiedInteriorLibrary>( cfg.value() );
		}
		return studioOk<StratifiedInteriorLibrary*>( stratifiedInterior_.get() );
	}
	[[nodiscard]] bool hasStratifiedInterior() const noexcept { return stratifiedInterior_ != nullptr; }
	[[nodiscard]] StratifiedInteriorLibrary* stratifiedInterior() noexcept { return stratifiedInterior_.get(); }
	[[nodiscard]] const StratifiedInteriorLibrary* stratifiedInterior() const noexcept {
		return stratifiedInterior_.get();
	}

	[[nodiscard]] StudioResult<AreaIesGoboLightLibrary*> enableAreaIesGoboLights() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<AreaIesGoboLightLibrary*>(
				StudioError{ StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.AreaIesGoboLights",
							 "VisualsAndMaterialsStudio must be initialized before enableAreaIesGoboLights()" } );
		}
		if ( areaIesLights_ == nullptr ) {
			auto cfg =
				engine::core::loadConfig<engine::render::lighting::AreaIesGoboLightsConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<AreaIesGoboLightLibrary*>(
					"VisualsAndMaterialsStudio.AreaIesGoboLights", std::move( cfg ).error() );
			}
			areaIesLights_ = std::make_unique<AreaIesGoboLightLibrary>( cfg.value() );
		}
		return studioOk<AreaIesGoboLightLibrary*>( areaIesLights_.get() );
	}
	[[nodiscard]] bool hasAreaIesGoboLights() const noexcept { return areaIesLights_ != nullptr; }
	[[nodiscard]] AreaIesGoboLightLibrary* areaIesGoboLights() noexcept { return areaIesLights_.get(); }
	[[nodiscard]] const AreaIesGoboLightLibrary* areaIesGoboLights() const noexcept {
		return areaIesLights_.get();
	}

#ifdef __OBJC__
	[[nodiscard]] StudioResult<engine::render::lighting::AreaIesGoboLightsEngine*>
	enableAreaIesGoboLightsGpu( id<MTLDevice> dev, id<MTLLibrary> lib ) {
		auto libRes = enableAreaIesGoboLights();
		if ( !libRes ) {
			return studioErr<engine::render::lighting::AreaIesGoboLightsEngine*>( std::move( libRes ).error() );
		}
		auto& g = ensureMetalGpuState();
		if ( g.areaIesLightsGpu == nullptr ) {
			auto gpu = std::make_unique<engine::render::lighting::AreaIesGoboLightsEngine>();
			std::string errMsg;
			if ( !gpu->initialize( dev, lib, libRes.value()->config, &errMsg ) ) {
				return studioErr<engine::render::lighting::AreaIesGoboLightsEngine*>( StudioError{
					StudioErrorCode::VisualsFailure, "VisualsAndMaterialsStudio.AreaIesGoboLightsGpu",
					errMsg.empty() ? "AreaIesGoboLightsEngine::initialize failed" : errMsg } );
			}
			g.areaIesLightsGpu = std::move( gpu );
		}
		return studioOk<engine::render::lighting::AreaIesGoboLightsEngine*>( g.areaIesLightsGpu.get() );
	}
	[[nodiscard]] engine::render::lighting::AreaIesGoboLightsEngine* areaIesGoboLightsGpu() noexcept {
		auto* g = metalGpuState();
		return g != nullptr ? g->areaIesLightsGpu.get() : nullptr;
	}
	[[nodiscard]] const engine::render::lighting::AreaIesGoboLightsEngine* areaIesGoboLightsGpu() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr ? g->areaIesLightsGpu.get() : nullptr;
	}
#endif
	[[nodiscard]] bool hasAreaIesGoboLightsGpu() const noexcept {
#ifdef __OBJC__
		const auto* g = metalGpuState();
		return g != nullptr && g->areaIesLightsGpu != nullptr;
#else
		return false;
#endif
	}

	// ---- Opt-In OrraShader Waves 1-4 Accessors (0 B VRAM & 0 B Heap When Disabled!) ----

	// Wave 1A: OrraShaderIR (IrGraph, IrValidator, IrCodegenMetal, IrCodegenHlsl, Bytecode)
	[[nodiscard]] StudioResult<OrraShaderIrRuntime*> enableOrraShaderIr() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<OrraShaderIrRuntime*>(
				StudioError{ StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.OrraShaderIR",
							 "VisualsAndMaterialsStudio must be initialized before enableOrraShaderIr()" } );
		}
		if ( orraShaderIr_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::shaders::OrraShaderIRConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<OrraShaderIrRuntime*>( "VisualsAndMaterialsStudio.OrraShaderIR",
															  std::move( cfg ).error() );
			}
			orraShaderIr_ = std::make_unique<OrraShaderIrRuntime>( cfg.value() );
		}
		return studioOk<OrraShaderIrRuntime*>( orraShaderIr_.get() );
	}
	[[nodiscard]] bool hasOrraShaderIr() const noexcept { return orraShaderIr_ != nullptr; }
	[[nodiscard]] OrraShaderIrRuntime* orraShaderIr() noexcept { return orraShaderIr_.get(); }
	[[nodiscard]] const OrraShaderIrRuntime* orraShaderIr() const noexcept { return orraShaderIr_.get(); }

	// Wave 1B: OrraMaterialComposer (5-layer energy-conserving substrate/optics/decay/liquid/hooks composer)
	[[nodiscard]] StudioResult<engine::shaders::OrraMaterialComposer*>
	enableOrraMaterialComposer( uint32_t reserveMaterials = 256u ) {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::shaders::OrraMaterialComposer*>( StudioError{
				StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.OrraMaterialComposer",
				"VisualsAndMaterialsStudio must be initialized before enableOrraMaterialComposer()" } );
		}
		if ( orraMaterialComposer_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::shaders::OrraMaterialComposerConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::shaders::OrraMaterialComposer*>(
					"VisualsAndMaterialsStudio.OrraMaterialComposer", std::move( cfg ).error() );
			}
			auto composer = std::make_unique<engine::shaders::OrraMaterialComposer>();
			const uint32_t cap = std::min( reserveMaterials, cfg.value().maxMaterials );
			composer->initialize( cfg.value(), cap );
			orraMaterialComposerReservedBytes_ =
				static_cast<size_t>( cap ) * sizeof( engine::shaders::ComposedMaterialGpuBlock );
			orraMaterialComposer_ = std::move( composer );
		}
		return studioOk<engine::shaders::OrraMaterialComposer*>( orraMaterialComposer_.get() );
	}
	[[nodiscard]] bool hasOrraMaterialComposer() const noexcept { return orraMaterialComposer_ != nullptr; }
	[[nodiscard]] engine::shaders::OrraMaterialComposer* orraMaterialComposer() noexcept {
		return orraMaterialComposer_.get();
	}
	[[nodiscard]] const engine::shaders::OrraMaterialComposer* orraMaterialComposer() const noexcept {
		return orraMaterialComposer_.get();
	}

	// Wave 2A: OrraShaderExchange (Blender Metal Cycles, Maya .ma/OpenPBR/LookdevX, MaterialX, USD, glTF, Metal 3.1, UE5)
	[[nodiscard]] StudioResult<OrraShaderExchangeHub*> enableOrraShaderExchange() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<OrraShaderExchangeHub*>(
				StudioError{ StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.OrraShaderExchange",
							 "VisualsAndMaterialsStudio must be initialized before enableOrraShaderExchange()" } );
		}
		if ( orraShaderExchange_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::shaders::OrraShaderExchangeConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<OrraShaderExchangeHub*>( "VisualsAndMaterialsStudio.OrraShaderExchange",
																std::move( cfg ).error() );
			}
			orraShaderExchange_ = std::make_unique<OrraShaderExchangeHub>( cfg.value() );
		}
		return studioOk<OrraShaderExchangeHub*>( orraShaderExchange_.get() );
	}
	[[nodiscard]] bool hasOrraShaderExchange() const noexcept { return orraShaderExchange_ != nullptr; }
	[[nodiscard]] OrraShaderExchangeHub* orraShaderExchange() noexcept { return orraShaderExchange_.get(); }
	[[nodiscard]] const OrraShaderExchangeHub* orraShaderExchange() const noexcept {
		return orraShaderExchange_.get();
	}

	// Wave 2B: CanonicalShaderLibrary (64 canonical feature cartridges, CPU + optional Metal 3.1 GPU engine)
	[[nodiscard]] StudioResult<CanonicalShaderLibraryRuntime*> enableCanonicalShaderLibrary() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<CanonicalShaderLibraryRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.CanonicalShaderLibrary",
				"VisualsAndMaterialsStudio must be initialized before enableCanonicalShaderLibrary()" } );
		}
		if ( canonicalShaderLibrary_ == nullptr ) {
			auto cfg =
				engine::core::loadConfig<engine::shaders::OrraCanonicalShaderLibraryConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<CanonicalShaderLibraryRuntime*>(
					"VisualsAndMaterialsStudio.CanonicalShaderLibrary", std::move( cfg ).error() );
			}
			canonicalShaderLibrary_ = std::make_unique<CanonicalShaderLibraryRuntime>( cfg.value() );
		}
		return studioOk<CanonicalShaderLibraryRuntime*>( canonicalShaderLibrary_.get() );
	}
	[[nodiscard]] bool hasCanonicalShaderLibrary() const noexcept { return canonicalShaderLibrary_ != nullptr; }
	[[nodiscard]] CanonicalShaderLibraryRuntime* canonicalShaderLibrary() noexcept {
		return canonicalShaderLibrary_.get();
	}
	[[nodiscard]] const CanonicalShaderLibraryRuntime* canonicalShaderLibrary() const noexcept {
		return canonicalShaderLibrary_.get();
	}
#ifdef __OBJC__
	[[nodiscard]] StudioResult<engine::shaders::OrraCanonicalShaderLibraryGpuEngine*>
	enableCanonicalShaderLibraryGpu( id<MTLDevice> dev, id<MTLLibrary> lib, uint32_t cartridgeCapOverride = 0u,
									 uint32_t batchCapOverride = 0u ) {
		auto cpuRes = enableCanonicalShaderLibrary();
		if ( !cpuRes ) {
			return studioErr<engine::shaders::OrraCanonicalShaderLibraryGpuEngine*>( std::move( cpuRes ).error() );
		}
		auto& g = ensureMetalGpuState();
		if ( g.canonicalShaderLibraryGpu == nullptr ) {
			auto gpu = std::make_unique<engine::shaders::OrraCanonicalShaderLibraryGpuEngine>();
			std::string errMsg;
			if ( !gpu->initialize( dev, lib, cpuRes.value()->config, cartridgeCapOverride, batchCapOverride,
								   &errMsg ) ) {
				return studioErr<engine::shaders::OrraCanonicalShaderLibraryGpuEngine*>( StudioError{
					StudioErrorCode::VisualsFailure, "VisualsAndMaterialsStudio.CanonicalShaderLibraryGpu",
					errMsg.empty() ? "OrraCanonicalShaderLibraryGpuEngine::initialize failed" : errMsg } );
			}
			g.canonicalShaderLibraryGpu = std::move( gpu );
		}
		return studioOk<engine::shaders::OrraCanonicalShaderLibraryGpuEngine*>( g.canonicalShaderLibraryGpu.get() );
	}
	[[nodiscard]] engine::shaders::OrraCanonicalShaderLibraryGpuEngine* canonicalShaderLibraryGpu() noexcept {
		auto* g = metalGpuState();
		return g != nullptr ? g->canonicalShaderLibraryGpu.get() : nullptr;
	}
	[[nodiscard]] const engine::shaders::OrraCanonicalShaderLibraryGpuEngine*
	canonicalShaderLibraryGpu() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr ? g->canonicalShaderLibraryGpu.get() : nullptr;
	}
#endif
	[[nodiscard]] bool hasCanonicalShaderLibraryGpu() const noexcept {
#ifdef __OBJC__
		const auto* g = metalGpuState();
		return g != nullptr && g->canonicalShaderLibraryGpu != nullptr;
#else
		return false;
#endif
	}

	// Wave 3A: OrraShaderChecker (7-gate static + GPU shader verification suite)
	[[nodiscard]] StudioResult<engine::shaders::OrraShaderChecker*> enableOrraShaderChecker() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::shaders::OrraShaderChecker*>(
				StudioError{ StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.OrraShaderChecker",
							 "VisualsAndMaterialsStudio must be initialized before enableOrraShaderChecker()" } );
		}
		if ( orraShaderChecker_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::shaders::OrraShaderCheckerConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::shaders::OrraShaderChecker*>(
					"VisualsAndMaterialsStudio.OrraShaderChecker", std::move( cfg ).error() );
			}
			orraShaderChecker_ = std::make_unique<engine::shaders::OrraShaderChecker>( cfg.value() );
		}
		return studioOk<engine::shaders::OrraShaderChecker*>( orraShaderChecker_.get() );
	}
	[[nodiscard]] bool hasOrraShaderChecker() const noexcept { return orraShaderChecker_ != nullptr; }
	[[nodiscard]] engine::shaders::OrraShaderChecker* orraShaderChecker() noexcept {
		return orraShaderChecker_.get();
	}
	[[nodiscard]] const engine::shaders::OrraShaderChecker* orraShaderChecker() const noexcept {
		return orraShaderChecker_.get();
	}

	// Wave 3B: OrraPixelDebugger, TransactionalShaderHotReloader & OrraPsoGovernance
	[[nodiscard]] StudioResult<engine::shaders::OrraPixelDebugger*> enableOrraPixelDebugger() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::shaders::OrraPixelDebugger*>(
				StudioError{ StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.OrraPixelDebugger",
							 "VisualsAndMaterialsStudio must be initialized before enableOrraPixelDebugger()" } );
		}
		if ( orraPixelDebugger_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::shaders::OrraPixelDebuggerAndPsoGovernanceConfig>(
				*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::shaders::OrraPixelDebugger*>(
					"VisualsAndMaterialsStudio.OrraPixelDebugger", std::move( cfg ).error() );
			}
			orraPixelDebugger_ = std::make_unique<engine::shaders::OrraPixelDebugger>( cfg.value() );
		}
		return studioOk<engine::shaders::OrraPixelDebugger*>( orraPixelDebugger_.get() );
	}
	[[nodiscard]] bool hasOrraPixelDebugger() const noexcept { return orraPixelDebugger_ != nullptr; }
	[[nodiscard]] engine::shaders::OrraPixelDebugger* orraPixelDebugger() noexcept {
		return orraPixelDebugger_.get();
	}
	[[nodiscard]] const engine::shaders::OrraPixelDebugger* orraPixelDebugger() const noexcept {
		return orraPixelDebugger_.get();
	}

	[[nodiscard]] StudioResult<engine::shaders::TransactionalShaderHotReloader*> enableOrraHotReloader() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::shaders::TransactionalShaderHotReloader*>(
				StudioError{ StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.OrraHotReloader",
							 "VisualsAndMaterialsStudio must be initialized before enableOrraHotReloader()" } );
		}
		if ( orraHotReloader_ == nullptr ) {
			auto dbgCfg = engine::core::loadConfig<engine::shaders::OrraPixelDebuggerAndPsoGovernanceConfig>(
				*configRegistry_ );
			if ( !dbgCfg ) {
				return studioConfigErr<engine::shaders::TransactionalShaderHotReloader*>(
					"VisualsAndMaterialsStudio.OrraHotReloader", std::move( dbgCfg ).error() );
			}
			auto chkCfg = engine::core::loadConfig<engine::shaders::OrraShaderCheckerConfig>( *configRegistry_ );
			if ( !chkCfg ) {
				return studioConfigErr<engine::shaders::TransactionalShaderHotReloader*>(
					"VisualsAndMaterialsStudio.OrraHotReloader", std::move( chkCfg ).error() );
			}
			auto reloader = std::make_unique<engine::shaders::TransactionalShaderHotReloader>();
			reloader->configure( dbgCfg.value(), chkCfg.value() );
			orraHotReloader_ = std::move( reloader );
		}
		return studioOk<engine::shaders::TransactionalShaderHotReloader*>( orraHotReloader_.get() );
	}
	[[nodiscard]] bool hasOrraHotReloader() const noexcept { return orraHotReloader_ != nullptr; }
	[[nodiscard]] engine::shaders::TransactionalShaderHotReloader* orraHotReloader() noexcept {
		return orraHotReloader_.get();
	}
	[[nodiscard]] const engine::shaders::TransactionalShaderHotReloader* orraHotReloader() const noexcept {
		return orraHotReloader_.get();
	}

	[[nodiscard]] StudioResult<engine::shaders::OrraPsoGovernance*> enableOrraPsoGovernance() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::shaders::OrraPsoGovernance*>(
				StudioError{ StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.OrraPsoGovernance",
							 "VisualsAndMaterialsStudio must be initialized before enableOrraPsoGovernance()" } );
		}
		if ( orraPsoGovernance_ == nullptr ) {
			auto cfg = engine::core::loadConfig<engine::shaders::OrraPixelDebuggerAndPsoGovernanceConfig>(
				*configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<engine::shaders::OrraPsoGovernance*>(
					"VisualsAndMaterialsStudio.OrraPsoGovernance", std::move( cfg ).error() );
			}
			orraPsoGovernance_ = std::make_unique<engine::shaders::OrraPsoGovernance>( cfg.value() );
		}
		return studioOk<engine::shaders::OrraPsoGovernance*>( orraPsoGovernance_.get() );
	}
	[[nodiscard]] bool hasOrraPsoGovernance() const noexcept { return orraPsoGovernance_ != nullptr; }
	[[nodiscard]] engine::shaders::OrraPsoGovernance* orraPsoGovernance() noexcept {
		return orraPsoGovernance_.get();
	}
	[[nodiscard]] const engine::shaders::OrraPsoGovernance* orraPsoGovernance() const noexcept {
		return orraPsoGovernance_.get();
	}

	// Wave 4A: Spectral Polarized Multi-Bounce Transport (Stokes-Mueller, Adding-Doubling, Donaldson Fluorescence)
	[[nodiscard]] StudioResult<SpectralPolarizedTransportRuntime*> enableSpectralPolarizedTransport() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<SpectralPolarizedTransportRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.SpectralPolarizedTransport",
				"VisualsAndMaterialsStudio must be initialized before enableSpectralPolarizedTransport()" } );
		}
		if ( spectralPolarizedTransport_ == nullptr ) {
			auto cfg = engine::core::loadConfig<
				engine::shaders::frontier::SpectralPolarizedMultiBounceTransportConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<SpectralPolarizedTransportRuntime*>(
					"VisualsAndMaterialsStudio.SpectralPolarizedTransport", std::move( cfg ).error() );
			}
			spectralPolarizedTransport_ = std::make_unique<SpectralPolarizedTransportRuntime>( cfg.value() );
		}
		return studioOk<SpectralPolarizedTransportRuntime*>( spectralPolarizedTransport_.get() );
	}
	[[nodiscard]] bool hasSpectralPolarizedTransport() const noexcept {
		return spectralPolarizedTransport_ != nullptr;
	}
	[[nodiscard]] SpectralPolarizedTransportRuntime* spectralPolarizedTransport() noexcept {
		return spectralPolarizedTransport_.get();
	}
	[[nodiscard]] const SpectralPolarizedTransportRuntime* spectralPolarizedTransport() const noexcept {
		return spectralPolarizedTransport_.get();
	}
#ifdef __OBJC__
	[[nodiscard]] StudioResult<engine::shaders::frontier::SpectralPolarizedMultiBounceTransportGpu*>
	enableSpectralPolarizedTransportGpu( id<MTLDevice> dev, id<MTLLibrary> lib ) {
		auto cpuRes = enableSpectralPolarizedTransport();
		if ( !cpuRes ) {
			return studioErr<engine::shaders::frontier::SpectralPolarizedMultiBounceTransportGpu*>(
				std::move( cpuRes ).error() );
		}
		auto& g = ensureMetalGpuState();
		if ( g.spectralPolarizedTransportGpu == nullptr ) {
			auto gpu = std::make_unique<engine::shaders::frontier::SpectralPolarizedMultiBounceTransportGpu>();
			std::string errMsg;
			if ( !gpu->initialize( dev, lib, cpuRes.value()->config, &errMsg ) ) {
				return studioErr<engine::shaders::frontier::SpectralPolarizedMultiBounceTransportGpu*>(
					StudioError{ StudioErrorCode::VisualsFailure,
								 "VisualsAndMaterialsStudio.SpectralPolarizedTransportGpu",
								 errMsg.empty() ? "SpectralPolarizedMultiBounceTransportGpu::initialize failed"
												: errMsg } );
			}
			g.spectralPolarizedTransportGpu = std::move( gpu );
		}
		return studioOk<engine::shaders::frontier::SpectralPolarizedMultiBounceTransportGpu*>(
			g.spectralPolarizedTransportGpu.get() );
	}
	[[nodiscard]] engine::shaders::frontier::SpectralPolarizedMultiBounceTransportGpu*
	spectralPolarizedTransportGpu() noexcept {
		auto* g = metalGpuState();
		return g != nullptr ? g->spectralPolarizedTransportGpu.get() : nullptr;
	}
	[[nodiscard]] const engine::shaders::frontier::SpectralPolarizedMultiBounceTransportGpu*
	spectralPolarizedTransportGpu() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr ? g->spectralPolarizedTransportGpu.get() : nullptr;
	}
#endif
	[[nodiscard]] bool hasSpectralPolarizedTransportGpu() const noexcept {
#ifdef __OBJC__
		const auto* g = metalGpuState();
		return g != nullptr && g->spectralPolarizedTransportGpu != nullptr;
#else
		return false;
#endif
	}

	// Wave 4B: Micro-Fiber Yarn/Ply, vMF Micro-Glints, Correlated Vol-SSS & Prismatic Shell Relief
	[[nodiscard]] StudioResult<engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefEngine*>
	enableMicroFiberGlintsVolumetrics() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefEngine*>(
				StudioError{ StudioErrorCode::NotInitialized,
							 "VisualsAndMaterialsStudio.MicroFiberGlintsVolumetrics",
							 "VisualsAndMaterialsStudio must be initialized before enableMicroFiberGlintsVolumetrics()" } );
		}
		if ( microFiberGlintsVolumetrics_ == nullptr ) {
			auto cfg = engine::core::loadConfig<
				engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<
					engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefEngine*>(
					"VisualsAndMaterialsStudio.MicroFiberGlintsVolumetrics", std::move( cfg ).error() );
			}
			microFiberGlintsVolumetrics_ =
				std::make_unique<engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefEngine>(
					cfg.value() );
		}
		return studioOk<engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefEngine*>(
			microFiberGlintsVolumetrics_.get() );
	}
	[[nodiscard]] bool hasMicroFiberGlintsVolumetrics() const noexcept {
		return microFiberGlintsVolumetrics_ != nullptr;
	}
	[[nodiscard]] engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefEngine*
	microFiberGlintsVolumetrics() noexcept {
		return microFiberGlintsVolumetrics_.get();
	}
	[[nodiscard]] const engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefEngine*
	microFiberGlintsVolumetrics() const noexcept {
		return microFiberGlintsVolumetrics_.get();
	}
#ifdef __OBJC__
	[[nodiscard]] StudioResult<engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefGpuEngine*>
	enableMicroFiberGlintsVolumetricsGpu( id<MTLDevice> dev, id<MTLCommandQueue> queue, id<MTLLibrary> lib ) {
		auto cpuRes = enableMicroFiberGlintsVolumetrics();
		if ( !cpuRes ) {
			return studioErr<engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefGpuEngine*>(
				std::move( cpuRes ).error() );
		}
		auto& g = ensureMetalGpuState();
		if ( g.microFiberGlintsVolumetricsGpu == nullptr ) {
			auto gpu =
				std::make_unique<engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefGpuEngine>();
			try {
				gpu->init( dev, queue, lib, cpuRes.value()->config() );
			} catch ( const std::exception& ex ) {
				gpu->shutdown();
				return studioErr<engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefGpuEngine*>(
					StudioError{ StudioErrorCode::VisualsFailure,
								 "VisualsAndMaterialsStudio.MicroFiberGlintsVolumetricsGpu", ex.what() } );
			}
			g.microFiberGlintsVolumetricsGpu = std::move( gpu );
		}
		return studioOk<engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefGpuEngine*>(
			g.microFiberGlintsVolumetricsGpu.get() );
	}
	[[nodiscard]] engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefGpuEngine*
	microFiberGlintsVolumetricsGpu() noexcept {
		auto* g = metalGpuState();
		return g != nullptr ? g->microFiberGlintsVolumetricsGpu.get() : nullptr;
	}
	[[nodiscard]] const engine::shaders::frontier::MicroFiberGlintsVolumetricsAndShellReliefGpuEngine*
	microFiberGlintsVolumetricsGpu() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr ? g->microFiberGlintsVolumetricsGpu.get() : nullptr;
	}
#endif
	[[nodiscard]] bool hasMicroFiberGlintsVolumetricsGpu() const noexcept {
#ifdef __OBJC__
		const auto* g = metalGpuState();
		return g != nullptr && g->microFiberGlintsVolumetricsGpu != nullptr;
#else
		return false;
#endif
	}

	// Wave 4C: Simdgroup Neural BRDF, Relightable 4D Gaussian Splatting & Differentiable Lookdev Fitter
	[[nodiscard]] StudioResult<SimdgroupNeuralBrdfAnd4DgsRuntime*> enableSimdgroupNeuralBrdf4Dgs() {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<SimdgroupNeuralBrdfAnd4DgsRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.SimdgroupNeuralBrdf4Dgs",
				"VisualsAndMaterialsStudio must be initialized before enableSimdgroupNeuralBrdf4Dgs()" } );
		}
		if ( simdgroupNeural4Dgs_ == nullptr ) {
			auto cfg = engine::core::loadConfig<
				engine::shaders::frontier::SimdgroupNeuralBrdfAndRelightable4DgsConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<SimdgroupNeuralBrdfAnd4DgsRuntime*>(
					"VisualsAndMaterialsStudio.SimdgroupNeuralBrdf4Dgs", std::move( cfg ).error() );
			}
			auto rt = std::make_unique<SimdgroupNeuralBrdfAnd4DgsRuntime>();
			if ( !rt->initialize( cfg.value() ) ) {
				return studioErr<SimdgroupNeuralBrdfAnd4DgsRuntime*>( StudioError{
					StudioErrorCode::VisualsFailure, "VisualsAndMaterialsStudio.SimdgroupNeuralBrdf4Dgs",
					"SimdgroupNeuralBrdfAnd4DgsRuntime::initialize failed" } );
			}
			simdgroupNeural4Dgs_ = std::move( rt );
		}
		return studioOk<SimdgroupNeuralBrdfAnd4DgsRuntime*>( simdgroupNeural4Dgs_.get() );
	}
	[[nodiscard]] bool hasSimdgroupNeuralBrdf4Dgs() const noexcept { return simdgroupNeural4Dgs_ != nullptr; }
	[[nodiscard]] SimdgroupNeuralBrdfAnd4DgsRuntime* simdgroupNeuralBrdf4Dgs() noexcept {
		return simdgroupNeural4Dgs_.get();
	}
	[[nodiscard]] const SimdgroupNeuralBrdfAnd4DgsRuntime* simdgroupNeuralBrdf4Dgs() const noexcept {
		return simdgroupNeural4Dgs_.get();
	}
#ifdef __OBJC__
	[[nodiscard]] StudioResult<SimdgroupNeuralBrdfAnd4DgsRuntime*>
	enableSimdgroupNeuralBrdf4DgsGpu( id<MTLDevice> dev, id<MTLLibrary> lib ) {
		auto cpuRes = enableSimdgroupNeuralBrdf4Dgs();
		if ( !cpuRes ) {
			return studioErr<SimdgroupNeuralBrdfAnd4DgsRuntime*>( std::move( cpuRes ).error() );
		}
		if ( !simdgroupNeural4Dgs_->gpuInitialized ) {
			const auto cfgCopy = simdgroupNeural4Dgs_->config;
			auto gpuRt = std::make_unique<SimdgroupNeuralBrdfAnd4DgsRuntime>();
			std::string errMsg;
			if ( !gpuRt->initializeGpu( dev, lib, cfgCopy, &errMsg ) ) {
				return studioErr<SimdgroupNeuralBrdfAnd4DgsRuntime*>( StudioError{
					StudioErrorCode::VisualsFailure, "VisualsAndMaterialsStudio.SimdgroupNeuralBrdf4DgsGpu",
					errMsg.empty() ? "SimdgroupNeuralBrdfAnd4DgsRuntime::initializeGpu failed" : errMsg } );
			}
			simdgroupNeural4Dgs_->shutdown();
			simdgroupNeural4Dgs_ = std::move( gpuRt );
		}
		return studioOk<SimdgroupNeuralBrdfAnd4DgsRuntime*>( simdgroupNeural4Dgs_.get() );
	}
#endif
	[[nodiscard]] bool hasSimdgroupNeuralBrdf4DgsGpu() const noexcept {
#ifdef __OBJC__
		return simdgroupNeural4Dgs_ != nullptr && simdgroupNeural4Dgs_->gpuInitialized;
#else
		return false;
#endif
	}

	// Wave 4D: TBDR Wave Compaction, Shader Execution Reordering & Cross-Physics Optics
	[[nodiscard]] StudioResult<TbdrWaveCompactionSerRuntime*>
	enableTbdrWaveCompactionSer( uint32_t width = 0u, uint32_t height = 0u ) {
		if ( !initialized_ || configRegistry_ == nullptr ) {
			return studioErr<TbdrWaveCompactionSerRuntime*>( StudioError{
				StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.TbdrWaveCompactionSer",
				"VisualsAndMaterialsStudio must be initialized before enableTbdrWaveCompactionSer()" } );
		}
		if ( tbdrWaveCompactionSer_ == nullptr ) {
			auto cfg = engine::core::loadConfig<
				engine::shaders::frontier::TbdrWaveCompactionSerAndCrossPhysicsOpticsConfig>( *configRegistry_ );
			if ( !cfg ) {
				return studioConfigErr<TbdrWaveCompactionSerRuntime*>(
					"VisualsAndMaterialsStudio.TbdrWaveCompactionSer", std::move( cfg ).error() );
			}
			auto rt = std::make_unique<TbdrWaveCompactionSerRuntime>( cfg.value() );
			if ( width > 0u && height > 0u ) {
				rt->prepare( width, height );
			}
			tbdrWaveCompactionSer_ = std::move( rt );
		}
		return studioOk<TbdrWaveCompactionSerRuntime*>( tbdrWaveCompactionSer_.get() );
	}
	[[nodiscard]] bool hasTbdrWaveCompactionSer() const noexcept { return tbdrWaveCompactionSer_ != nullptr; }
	[[nodiscard]] TbdrWaveCompactionSerRuntime* tbdrWaveCompactionSer() noexcept {
		return tbdrWaveCompactionSer_.get();
	}
	[[nodiscard]] const TbdrWaveCompactionSerRuntime* tbdrWaveCompactionSer() const noexcept {
		return tbdrWaveCompactionSer_.get();
	}
#ifdef __OBJC__
	[[nodiscard]] StudioResult<engine::shaders::frontier::TbdrWaveCompactionSerMetalRuntime*>
	enableTbdrWaveCompactionSerGpu( id<MTLDevice> dev, id<MTLCommandQueue> queue,
									const std::filesystem::path& headerPath,
									const std::filesystem::path& metalPath ) {
		auto cpuRes = enableTbdrWaveCompactionSer();
		if ( !cpuRes ) {
			return studioErr<engine::shaders::frontier::TbdrWaveCompactionSerMetalRuntime*>(
				std::move( cpuRes ).error() );
		}
		auto& g = ensureMetalGpuState();
		if ( g.tbdrWaveCompactionSerGpu == nullptr ) {
			auto gpu = std::make_unique<engine::shaders::frontier::TbdrWaveCompactionSerMetalRuntime>();
			std::string errMsg;
			if ( !gpu->initialize( dev, queue, cpuRes.value()->config, headerPath, metalPath, &errMsg ) ) {
				return studioErr<engine::shaders::frontier::TbdrWaveCompactionSerMetalRuntime*>( StudioError{
					StudioErrorCode::VisualsFailure, "VisualsAndMaterialsStudio.TbdrWaveCompactionSerGpu",
					errMsg.empty() ? "TbdrWaveCompactionSerMetalRuntime::initialize failed" : errMsg } );
			}
			g.tbdrWaveCompactionSerGpu = std::move( gpu );
		}
		return studioOk<engine::shaders::frontier::TbdrWaveCompactionSerMetalRuntime*>(
			g.tbdrWaveCompactionSerGpu.get() );
	}
	[[nodiscard]] engine::shaders::frontier::TbdrWaveCompactionSerMetalRuntime*
	tbdrWaveCompactionSerGpu() noexcept {
		auto* g = metalGpuState();
		return g != nullptr ? g->tbdrWaveCompactionSerGpu.get() : nullptr;
	}
	[[nodiscard]] const engine::shaders::frontier::TbdrWaveCompactionSerMetalRuntime*
	tbdrWaveCompactionSerGpu() const noexcept {
		const auto* g = metalGpuState();
		return g != nullptr ? g->tbdrWaveCompactionSerGpu.get() : nullptr;
	}
#endif
	[[nodiscard]] bool hasTbdrWaveCompactionSerGpu() const noexcept {
#ifdef __OBJC__
		const auto* g = metalGpuState();
		return g != nullptr && g->tbdrWaveCompactionSerGpu != nullptr;
#else
		return false;
#endif
	}

	// ---- Fluent Coupled Recipes: StratifiedInterior + ProceduralMicrostructure +
	//      WeatheringField + SubstrateMaterial ----

	[[nodiscard]] StudioResult<ComposedStratifiedMaterial> composeStratifiedMaterial(
		const engine::materials::frontier::StratifiedMaterialProfile& profile,
		const engine::materials::frontier::MicrostructureDesc& microDesc, uint32_t baseSubstratePresetId = 0u,
		bool registerSubstrateGpuRecord = true ) {
		if ( !initialized_ ) {
			return studioErr<ComposedStratifiedMaterial>( StudioError{
				StudioErrorCode::NotInitialized, "VisualsAndMaterialsStudio.Materials",
				"VisualsAndMaterialsStudio must be initialized before composeStratifiedMaterial()" } );
		}
		auto stratRes = enableStratifiedInterior();
		if ( !stratRes ) {
			return studioErr<ComposedStratifiedMaterial>( std::move( stratRes ).error() );
		}
		auto microRes = enableProceduralMicrostructure();
		if ( !microRes ) {
			return studioErr<ComposedStratifiedMaterial>( std::move( microRes ).error() );
		}

		ComposedStratifiedMaterial out{};
		out.stratifiedProfileIndex = stratRes.value()->addProfile( profile );
		out.microstructureDescIndex = microRes.value()->addDescriptor( microDesc );
		out.hasStratifiedProfile = true;
		out.hasMicrostructure = true;

		const auto surfEval = stratRes.value()->evaluate(
			out.stratifiedProfileIndex, simd_float3{ 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f, 0.0f );
		const auto microBulk =
			microRes.value()->evaluate( out.microstructureDescIndex, simd_float2{ 0.0f, 0.0f },
										microRes.value()->config.farFootprintMm );

		engine::materials::SubstrateStack stack = engine::materials::makePresetStack( baseSubstratePresetId );
		stack.base.albedoTint[0] =
			std::clamp( surfEval.albedoAndRoughness.x * microBulk.albedoTintAndSheen.x, 0.01f, 1.0f );
		stack.base.albedoTint[1] =
			std::clamp( surfEval.albedoAndRoughness.y * microBulk.albedoTintAndSheen.y, 0.01f, 1.0f );
		stack.base.albedoTint[2] =
			std::clamp( surfEval.albedoAndRoughness.z * microBulk.albedoTintAndSheen.z, 0.01f, 1.0f );
		const float microMeanRough =
			0.5f * ( microBulk.roughGlintLodEnergy.x + microBulk.roughGlintLodEnergy.y );
		stack.base.roughnessOverride =
			std::clamp( 0.5f * ( surfEval.albedoAndRoughness.w + microMeanRough ), 0.02f, 1.0f );
		out.baseStack = stack;

		if ( registerSubstrateGpuRecord ) {
			out.substrateRecordIndex = substrateTable_.appendStack( stack );
		}
		return studioOk<ComposedStratifiedMaterial>( out );
	}

	// Zero-allocation coupled evaluation of WeatheringField + StratifiedInterior +
	// ProceduralMicrostructure + SubstrateMaterial into an exact GpuMaterialRecord!
	[[nodiscard]] WeatheredSurfaceEval
	evaluateWeatheredSurface( const ComposedStratifiedMaterial& material,
							  const WeatheredSurfaceQuery& query ) const noexcept {
		WeatheredSurfaceEval out{};
		const engine::materials::WeatheringEnvironment env =
			query.environmentOverride.value_or( weatheringCfg_.defaults );

		// 1. Evolve 5-layer SubstrateStack through WeatheringField physics.
		out.evolvedStack =
			engine::materials::evolveWeatheringStack( query.location, material.baseStack, env );

		// 2. Evaluate volumetric StratifiedInterior when exposed by cuts, fracture depth or scratches.
		const float totalDepthMm = std::max( 0.0f, query.depthMm.raw() ) +
								   std::clamp( query.location.impactScratch01, 0.0f, 1.0f ) * 2.0f;
		if ( material.hasStratifiedProfile && stratifiedInterior_ != nullptr &&
			 material.stratifiedProfileIndex < stratifiedInterior_->profiles.size() ) {
			const simd_float3 posMm{
				query.location.worldPosM.x * 1000.0f,
				query.location.worldPosM.y * 1000.0f,
				query.location.worldPosM.z * 1000.0f,
			};
			out.interior = stratifiedInterior_->evaluate( material.stratifiedProfileIndex, posMm, totalDepthMm,
														  query.exposureTimeSec, query.rainFlux );
			out.usedStratifiedInterior = engine::materials::frontier::isStratifiedInteriorEvalValid( out.interior );
		}

		// 3. Evaluate scale-aware analytic ProceduralMicrostructure for sub-mm detail & anisotropic variance.
		if ( material.hasMicrostructure && microstructure_ != nullptr &&
			 material.microstructureDescIndex < microstructure_->descriptors.size() ) {
			out.microstructure = microstructure_->evaluate( material.microstructureDescIndex, query.uvMm,
															query.pixelFootprintMm, query.halfVecTS );
			out.usedMicrostructure = true;
		}

		// 4. Resolve SubstrateMaterial and fuse stratified interior + microstructure optical/mechanical response.
		out.substrate = engine::materials::evaluateSubstrateStack( out.evolvedStack, substrateCfg_.physics );

		if ( out.usedStratifiedInterior ) {
			const float depthBlend = std::clamp( totalDepthMm * 0.5f, 0.0f, 1.0f );
			const simd_float3 interiorAlbedo{
				out.interior.albedoAndRoughness.x,
				out.interior.albedoAndRoughness.y,
				out.interior.albedoAndRoughness.z,
			};
			out.substrate.albedo = out.substrate.albedo * ( 1.0f - depthBlend ) + interiorAlbedo * depthBlend;
			out.substrate.roughness = std::clamp(
				out.substrate.roughness * ( 1.0f - depthBlend ) + out.interior.albedoAndRoughness.w * depthBlend,
				0.02f, 1.0f );
			const float f0 = std::clamp( out.interior.f0MetalSatStratum.x, 0.01f, 1.0f );
			out.substrate.f0 = out.substrate.f0 * ( 1.0f - depthBlend ) + simd_float3{ f0, f0, f0 } * depthBlend;
			out.substrate.metallic = std::clamp(
				out.substrate.metallic * ( 1.0f - depthBlend ) + out.interior.f0MetalSatStratum.y * depthBlend,
				0.0f, 1.0f );
			out.substrate.poreSaturation01 = std::max(
				out.substrate.poreSaturation01, std::clamp( out.interior.f0MetalSatStratum.z, 0.0f, 1.0f ) );
			out.substrate.wetness01 =
				std::max( out.substrate.wetness01, out.substrate.poreSaturation01 * 0.85f );
			out.substrate.fractureToughnessJm2 = std::max( 1.0f, out.interior.mechAcousticParams.x );
			out.substrate.acousticImpedanceRayl =
				std::max( 100.0f, out.interior.mechAcousticParams.y * 1.0e6f );
			out.substrate.porosity = std::clamp( out.interior.mechAcousticParams.z, 0.0f, 0.95f );
		}

		if ( out.usedMicrostructure ) {
			const float energyScale = std::clamp( out.microstructure.roughGlintLodEnergy.w, 0.5f, 1.0f );
			const simd_float3 microTint{
				std::clamp( out.microstructure.albedoTintAndSheen.x, 0.0f, 1.25f ),
				std::clamp( out.microstructure.albedoTintAndSheen.y, 0.0f, 1.25f ),
				std::clamp( out.microstructure.albedoTintAndSheen.z, 0.0f, 1.25f ),
			};
			out.substrate.albedo = simd_clamp( out.substrate.albedo * microTint * energyScale,
											   simd_float3{ 0.0f, 0.0f, 0.0f }, simd_float3{ 1.0f, 1.0f, 1.0f } );
			const float rx = std::clamp( out.microstructure.roughGlintLodEnergy.x, 0.02f, 1.0f );
			const float ry = std::clamp( out.microstructure.roughGlintLodEnergy.y, 0.02f, 1.0f );
			const float microMean = 0.5f * ( rx + ry );
			// Quadrature roughness composition preserves micro-facet slope variance under weathering.
			out.substrate.roughness = std::clamp(
				std::sqrt( out.substrate.roughness * out.substrate.roughness * 0.5f + microMean * microMean * 0.5f ),
				0.02f, 1.0f );
			const float denom = std::max( rx + ry, 0.04f );
			out.substrate.anisotropy = std::clamp( ( rx - ry ) / denom, -0.95f, 0.95f );
			out.substrate.sheenWeight = std::clamp(
				std::max( out.substrate.sheenWeight, out.microstructure.albedoTintAndSheen.w ), 0.0f, 1.0f );
			out.substrate.glintWeight01 = std::clamp(
				std::max( out.substrate.glintWeight01, out.microstructure.roughGlintLodEnergy.z ), 0.0f, 1.0f );
		}

		out.gpuRecord = engine::materials::packGpuMaterialRecord( out.substrate );
		return out;
	}
};

} // namespace engine::api
