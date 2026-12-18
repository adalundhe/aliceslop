#pragma once

// ============================================================================
// OrraMetal Studio #8: CinemaAndAutomationStudio
//
// Unified, zero-cost opt-in C++20 Director & Show-Control Studio API integrating:
//   1. Frontier Wave-Optics, Multi-Element Lenses, Photochemical Sensors & Rigging
//   2. Autonomous Multi-Cam Director, Film Grammar, Tracks, Smart Follow & Sequencer
//   3. Master Gaffer, Physical Grip, StageCraft LED Volume, DI Color & Scopes
//   4. Virtual Production / LiveLink (SMPTE 12M, OSC, Audio-to-FACS, OCIO, Art-Net/sACN)
//      + 4-Pillar Universal Automation & Predictive MPC / STL / Intent Show Control
//
// Design invariants:
//   - Compiles cleanly in BOTH pure C++20 and Objective-C++ (-std=c++20 -Wall -Wextra -Werror)
//   - Identical class layout across .cpp and .mm TUs (strict C++ ODR via type-erased GPU slots)
//   - 100% engine-generic (zero game/project dependencies or symbols)
//   - Strictly zero-cost opt-in (all 22 subsystems held in std::unique_ptr<T>, nullptr until enabled)
//   - Strict Engine-only mirrored JSON configuration (`API/CinemaAndAutomationStudio`)
//   - Non-bypassable WCAG 2.3.1 / ITU-R BT.1702 photosensitive flash & reduced-motion governor
// ============================================================================

#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/Camera/CinemaFrontier/CinemaRigAndMotionControl.hpp"
#include "Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.hpp"
#include "Engine/Camera/CinemaFrontier/MultiElementLensOptics.hpp"
#include "Engine/Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor.hpp"
#include "Engine/Camera/CinemaLab/CinemaCameraController.hpp"
#include "Engine/Camera/CinemaLab/OpticalBenchAndMtfLab.hpp"
#include "Engine/Camera/CinemaLab/PhotochemicalFilmAndFilterLab.hpp"
#include "Engine/Camera/Frontier/GenreCamerasAndFrontierCinematics.hpp"
#include "Engine/Camera/TracksAndFollow/CameraTrackAutomation.hpp"
#include "Engine/Camera/TracksAndFollow/CameraTrackSystem.hpp"
#include "Engine/Camera/TracksAndFollow/CameraZonesAndOneShotDirector.hpp"
#include "Engine/Camera/TracksAndFollow/SmartFollowAndFraming.hpp"
#include "Engine/Cinematics/CinemaFrontier/AutonomousDirectorAndMultiCamEditorial.hpp"
#include "Engine/Cinematics/Sequencer.hpp"
#include "Engine/Cinematics/VirtualProduction/LiveLinkAndVirtualProduction.hpp"
#include "Engine/Core/Automation/PredictiveControlStlConsoleAndIntentAutomation.hpp"
#include "Engine/Core/Automation/UniversalAutomationDirector.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Core/Units.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/CinematicLightShaping.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/HeroLookDevOptics.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/MasterGafferGripAndDiColorFinishing.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/StageCraftLedVolume.hpp"
#include "Engine/Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <initializer_list>
#include <limits>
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
// Strict Engine-Only Mirrored Config Schema
// (`OrraMetal/Engine/Config/API/cinema_and_automation_studio_config.json`)
// ============================================================================
struct CinemaAndAutomationStudioConfig {
	uint32_t schemaVersion = 1u;

	// Default director optics, lighting, framing & safety parameters
	float defaultFocalLengthMm = 50.0f;
	float defaultApertureTStop = 2.0f;
	float defaultFocusDistanceM = 3.5f;
	float defaultKeyToFillRatio = 4.0f;
	float defaultFrameRateFps = 24.0f;
	float defaultViewportAspect = 2.39f;

	// Non-bypassable WCAG 2.3.1 / ITU-R BT.1702 photosensitive & comfort safety defaults
	float defaultMaxFlashesPerSec = 3.0f;
	float defaultFlashLuminanceDeltaThreshold = 0.10f;
	float defaultMaxAudioPeakSplDb = 98.0f;
	bool defaultReducedMotion = false;
	float defaultReducedMotionMaxDutchRollDeg = 3.0f;
	float defaultReducedMotionMaxFovWarpDelta = 0.05f;
	float defaultReducedMotionMaxTrauma01 = 0.15f;
	uint16_t defaultDmxUniverse = 1u;

	// Zero-cost opt-in subsystem toggles (ALL default false -> 0 B until enabled)
	bool enableWaveOptics = false;
	bool enableMultiElementLens = false;
	bool enableCinemaSensorAndPrint = false;
	bool enableCinemaRig = false;
	bool enableCameraController = false;
	bool enableOpticalBench = false;
	bool enableFilmAndFilterLab = false;
	bool enableGenreCameras = false;
	bool enableAutonomousDirector = false;
	bool enableCameraTracks = false;
	bool enableCameraZonesAndOneShot = false;
	bool enableSmartFollow = false;
	bool enableCameraTrackAutomation = false;
	bool enableSequencer = false;
	bool enableMasterGaffer = false;
	bool enableCinematicLightShaping = false;
	bool enableHeroLookDevOptics = false;
	bool enableStageCraft = false;
	bool enableLightingTracks = false;
	bool enableLiveLink = false;
	bool enableUniversalAutomation = false;
	bool enablePredictiveAutomation = false;

	[[nodiscard]] static engine::core::ConfigResult<CinemaAndAutomationStudioConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		CinemaAndAutomationStudioConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );

		cfg.defaultFocalLengthMm = r.requireFloat( "default_focal_length_mm", 8.0f, 600.0f );
		cfg.defaultApertureTStop = r.requireFloat( "default_aperture_t_stop", 0.7f, 64.0f );
		cfg.defaultFocusDistanceM = r.requireFloat( "default_focus_distance_m", 0.05f, 10000.0f );
		cfg.defaultKeyToFillRatio = r.requireFloat( "default_key_to_fill_ratio", 1.05f, 64.0f );
		cfg.defaultFrameRateFps = r.requireFloat( "default_frame_rate_fps", 1.0f, 480.0f );
		cfg.defaultViewportAspect = r.requireFloat( "default_viewport_aspect", 0.5f, 4.0f );

		cfg.defaultMaxFlashesPerSec = r.requireFloat( "default_max_flashes_per_sec", 0.5f, 3.0f );
		cfg.defaultFlashLuminanceDeltaThreshold =
			r.requireFloat( "default_flash_luminance_delta_threshold", 0.02f, 0.5f );
		cfg.defaultMaxAudioPeakSplDb = r.requireFloat( "default_max_audio_peak_spl_db", 60.0f, 105.0f );
		cfg.defaultReducedMotion = r.requireBool( "default_reduced_motion" );
		cfg.defaultReducedMotionMaxDutchRollDeg =
			r.requireFloat( "default_reduced_motion_max_dutch_roll_deg", 0.0f, 30.0f );
		cfg.defaultReducedMotionMaxFovWarpDelta =
			r.requireFloat( "default_reduced_motion_max_fov_warp_delta", 0.0f, 0.5f );
		cfg.defaultReducedMotionMaxTrauma01 =
			r.requireFloat( "default_reduced_motion_max_trauma_01", 0.0f, 1.0f );
		cfg.defaultDmxUniverse = static_cast<uint16_t>( r.requireUint( "default_dmx_universe", 1u, 63999u ) );

		cfg.enableWaveOptics = r.requireBool( "enable_wave_optics" );
		cfg.enableMultiElementLens = r.requireBool( "enable_multi_element_lens" );
		cfg.enableCinemaSensorAndPrint = r.requireBool( "enable_cinema_sensor_and_print" );
		cfg.enableCinemaRig = r.requireBool( "enable_cinema_rig" );
		cfg.enableCameraController = r.requireBool( "enable_camera_controller" );
		cfg.enableOpticalBench = r.requireBool( "enable_optical_bench" );
		cfg.enableFilmAndFilterLab = r.requireBool( "enable_film_and_filter_lab" );
		cfg.enableGenreCameras = r.requireBool( "enable_genre_cameras" );
		cfg.enableAutonomousDirector = r.requireBool( "enable_autonomous_director" );
		cfg.enableCameraTracks = r.requireBool( "enable_camera_tracks" );
		cfg.enableCameraZonesAndOneShot = r.requireBool( "enable_camera_zones_and_one_shot" );
		cfg.enableSmartFollow = r.requireBool( "enable_smart_follow" );
		cfg.enableCameraTrackAutomation = r.requireBool( "enable_camera_track_automation" );
		cfg.enableSequencer = r.requireBool( "enable_sequencer" );
		cfg.enableMasterGaffer = r.requireBool( "enable_master_gaffer" );
		cfg.enableCinematicLightShaping = r.requireBool( "enable_cinematic_light_shaping" );
		cfg.enableHeroLookDevOptics = r.requireBool( "enable_hero_look_dev_optics" );
		cfg.enableStageCraft = r.requireBool( "enable_stage_craft" );
		cfg.enableLightingTracks = r.requireBool( "enable_lighting_tracks" );
		cfg.enableLiveLink = r.requireBool( "enable_live_link" );
		cfg.enableUniversalAutomation = r.requireBool( "enable_universal_automation" );
		cfg.enablePredictiveAutomation = r.requireBool( "enable_predictive_automation" );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CinemaAndAutomationStudioConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CinemaAndAutomationStudioConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CinemaAndAutomationStudioConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CinemaAndAutomationStudioConfig>( "API/CinemaAndAutomationStudio" );
	}
};

// ============================================================================
// Pure C++20 Opt-In Subsystem State Aggregates (Zero ObjC++ Dependencies!)
// ============================================================================

struct MultiElementLensState {
	engine::camera::cinema_frontier::MultiElementLensOpticsConfig config{};
	engine::camera::cinema_frontier::LensPrescription prescription{};
	engine::camera::cinema_frontier::OpticalTransferFit4D opticalFit{};
};

struct CinemaSensorAndPrintState {
	engine::camera::cinema_frontier::CinemaSensorAndPrintConfig config{};
	engine::camera::cinema_frontier::CustomFilmStockRegistry customStocks{};

	explicit CinemaSensorAndPrintState( const engine::camera::cinema_frontier::CinemaSensorAndPrintConfig& cfg )
		: config( cfg ), customStocks( cfg.maxCustomFilmStocks ) {}
};

struct FilmAndFilterLabState {
	engine::camera::lab::PhotochemicalFilmAndFilterLabConfig config{};
	engine::camera::lab::FilmEmulsionLab emulsionLab{};
	engine::camera::lab::PhysicalFilterCatalog filterCatalog{};
	engine::camera::lab::PhysicalFilterTray filterTray{};
};

struct GenreCameraRigSuite {
	engine::camera::frontier::GenreCamerasAndFrontierCinematicsConfig config{};
	engine::camera::frontier::SideScroller25DRig sideScroller{};
	engine::camera::frontier::IsometricRtsRig isometricRts{};
	engine::camera::frontier::TopDownTwinStickRig twinStick{};
	engine::camera::frontier::DynamicSplitScreenSolver splitScreen{};
	engine::camera::frontier::VehicleCameraRig vehicle{};
	engine::camera::frontier::PhotoModeStudioRig photoMode{};
	engine::camera::frontier::NonlinearCinematicSequencer sequencer{};
	engine::camera::frontier::AutomatedDialogueDirector dialogueDirector{};
	engine::camera::frontier::LiveTakeRecorder takeRecorder{};
	engine::camera::frontier::GenreCameraAndCinematicSuite suite{};

	explicit GenreCameraRigSuite( const engine::camera::frontier::GenreCamerasAndFrontierCinematicsConfig& cfg )
		: config( cfg ), sideScroller( cfg ), isometricRts( cfg ), twinStick( cfg ), splitScreen( cfg ),
		  vehicle( cfg ), photoMode( cfg ), sequencer( cfg ), dialogueDirector( cfg ), takeRecorder( cfg ) {
		rebindPointers();
	}

	GenreCameraRigSuite( const GenreCameraRigSuite& ) = delete;
	GenreCameraRigSuite& operator=( const GenreCameraRigSuite& ) = delete;
	GenreCameraRigSuite( GenreCameraRigSuite&& ) = delete;
	GenreCameraRigSuite& operator=( GenreCameraRigSuite&& ) = delete;

	void rebindPointers() noexcept {
		suite.sideScroller = &sideScroller;
		suite.isometricRts = &isometricRts;
		suite.twinStick = &twinStick;
		suite.splitScreen = &splitScreen;
		suite.vehicle = &vehicle;
		suite.photoMode = &photoMode;
		suite.sequencer = &sequencer;
		suite.dialogueDirector = &dialogueDirector;
		suite.takeRecorder = &takeRecorder;
	}
};

struct CameraZonesAndOneShotState {
	engine::camera::tracks::CameraZonesAndOneShotDirectorConfig config{};
	engine::camera::tracks::CameraZoneBlender zones{};
	engine::camera::tracks::OneShotCutsceneDirector oneShotDirector{};
	engine::camera::tracks::CinematographyContinuityGuard continuityGuard{};

	explicit CameraZonesAndOneShotState( const engine::camera::tracks::CameraZonesAndOneShotDirectorConfig& cfg )
		: config( cfg ), zones( cfg ), oneShotDirector( cfg ), continuityGuard( cfg ) {}
};

struct SmartFollowRigSet {
	engine::camera::tracks::SmartFollowAndFramingConfig config{};
	engine::camera::tracks::ScreenSpaceFollowController follow{};
	engine::camera::tracks::SurvivalHorrorCameraRig survivalHorror{};
	engine::camera::tracks::PrecisionBossLockOnRig bossLockOn{};

	explicit SmartFollowRigSet( const engine::camera::tracks::SmartFollowAndFramingConfig& cfg )
		: config( cfg ), follow( cfg ), survivalHorror( cfg ), bossLockOn( cfg ) {}
};

struct CinematicLightShapingState {
	engine::render::lighting::cinema_frontier::CinematicLightShapingConfig config{};
	engine::render::lighting::cinema_frontier::VolumetricCinemaHazeState hazeState{};
	std::vector<engine::render::lighting::cinema_frontier::ShapedCinemaFixture> fixtures{};
	std::vector<engine::render::lighting::cinema_frontier::GroundMistBank> mistBanks{};

	explicit CinematicLightShapingState(
		const engine::render::lighting::cinema_frontier::CinematicLightShapingConfig& cfg )
		: config( cfg ),
		  hazeState( engine::render::lighting::cinema_frontier::VolumetricCinemaHazeState::fromConfig( cfg ) ) {
		fixtures.reserve( cfg.maxShapedFixtures );
		mistBanks.reserve( cfg.maxMistBanks );
	}
};

struct HeroLookDevOpticsState {
	engine::render::lighting::cinema_frontier::HeroLookDevOpticsConfig config{};
	std::vector<engine::render::lighting::cinema_frontier::EyeLightGpu> eyeLights{};
	std::vector<engine::render::lighting::cinema_frontier::HeroEyeQuery> eyeQueries{};

	explicit HeroLookDevOpticsState( const engine::render::lighting::cinema_frontier::HeroLookDevOpticsConfig& cfg )
		: config( cfg ) {
		eyeLights.reserve( cfg.maxEyeLights );
		eyeQueries.reserve( cfg.maxEyeQueries );
	}
};

struct StageCraftVolumeState {
	engine::render::lighting::cinema_frontier::StageCraftLedVolumeConfig config{};
	engine::render::lighting::cinema_frontier::StageCraftState volumeState{};
	std::vector<engine::render::lighting::cinema_frontier::LedGafferCard> gafferCards{};

	explicit StageCraftVolumeState( const engine::render::lighting::cinema_frontier::StageCraftLedVolumeConfig& cfg )
		: config( cfg ),
		  volumeState( engine::render::lighting::cinema_frontier::StageCraftState::fromConfig( cfg ) ) {
		gafferCards.reserve( cfg.maxGafferCards );
	}
};

// ============================================================================
// Natural-Language Director Intent Parsing & Structured Director IO Types
// ============================================================================

struct ParsedDirectorIntent {
	std::string label{};
	engine::core::automation::DirectorIntentPreset preset =
		engine::core::automation::DirectorIntentPreset::NoirClimax;
	engine::render::lighting::cinema_frontier::PortraitLightingStyle portraitStyle =
		engine::render::lighting::cinema_frontier::kPortraitRembrandt;
	engine::cinematics::cinema_frontier::OperatorRigKind operatorRig =
		engine::cinematics::cinema_frontier::kRigSteadicamIsoElastic;
	float suggestedFocalLengthMm = 50.0f;
	float suggestedApertureTStop = 2.0f;
	float suggestedExposureBiasEv = 0.0f;
	float suggestedKeyToFillRatio = 4.0f;
	float suggestedColorTempK = 5200.0f;
	float suggestedTraumaBias01 = 0.0f;
	float suggestedHalation01 = 0.12f;
	float suggestedGrain01 = 0.18f;
	float tensionBias01 = 0.35f;
};

[[nodiscard]] inline ParsedDirectorIntent parseDirectorIntent( std::string_view phrase ) {
	ParsedDirectorIntent out{};
	out.label = std::string( phrase );

	std::string low;
	low.reserve( phrase.size() );
	for ( const char ch : phrase ) {
		low.push_back( static_cast<char>( std::tolower( static_cast<unsigned char>( ch ) ) ) );
	}

	const auto hasAny = [&]( std::initializer_list<std::string_view> needles ) -> bool {
		for ( const std::string_view n : needles ) {
			if ( low.find( n ) != std::string::npos ) {
				return true;
			}
		}
		return false;
	};

	if ( hasAny( { "storm", "superstorm", "dread", "terror", "horror", "panic", "chaos", "tempest" } ) ) {
		out.preset = engine::core::automation::DirectorIntentPreset::SuperstormDread;
		out.portraitStyle = engine::render::lighting::cinema_frontier::kPortraitChiaroscuro;
		out.operatorRig = engine::cinematics::cinema_frontier::kRigHandheldShoulder;
		out.suggestedFocalLengthMm = 32.0f;
		out.suggestedApertureTStop = 2.0f;
		out.suggestedExposureBiasEv = -0.95f;
		out.suggestedKeyToFillRatio = 8.0f;
		out.suggestedColorTempK = 7000.0f;
		out.suggestedTraumaBias01 = 0.25f;
		out.suggestedHalation01 = 0.22f;
		out.suggestedGrain01 = 0.42f;
		out.tensionBias01 = 0.88f;
	} else if ( hasAny( { "dawn", "pastoral", "warm", "serene", "calm", "golden", "lyric", "hopeful",
						  "high key", "high-key", "bright" } ) ) {
		out.preset = engine::core::automation::DirectorIntentPreset::PastoralDawn;
		out.portraitStyle = hasAny( { "high key", "high-key", "bright" } )
								? engine::render::lighting::cinema_frontier::kPortraitHighKey
								: engine::render::lighting::cinema_frontier::kPortraitButterfly;
		out.operatorRig = engine::cinematics::cinema_frontier::kRigDollyOnRails;
		out.suggestedFocalLengthMm = 40.0f;
		out.suggestedApertureTStop = 2.4f;
		out.suggestedExposureBiasEv = 0.25f;
		out.suggestedKeyToFillRatio = 2.0f;
		out.suggestedColorTempK = 3400.0f;
		out.suggestedTraumaBias01 = 0.0f;
		out.suggestedHalation01 = 0.16f;
		out.suggestedGrain01 = 0.12f;
		out.tensionBias01 = 0.15f;
	} else if ( hasAny( { "intimate", "tension", "noir", "climax", "interrogation", "suspense", "chiaroscuro",
						  "dramatic", "split" } ) ) {
		out.preset = engine::core::automation::DirectorIntentPreset::NoirClimax;
		out.portraitStyle = hasAny( { "split" } )
								? engine::render::lighting::cinema_frontier::kPortraitSplit
								: ( hasAny( { "chiaroscuro", "noir" } )
										? engine::render::lighting::cinema_frontier::kPortraitChiaroscuro
										: engine::render::lighting::cinema_frontier::kPortraitRembrandt );
		out.operatorRig = hasAny( { "intimate", "tension", "suspense" } )
							  ? engine::cinematics::cinema_frontier::kRigHandheldShoulder
							  : engine::cinematics::cinema_frontier::kRigSteadicamIsoElastic;
		out.suggestedFocalLengthMm = hasAny( { "intimate" } ) ? 55.0f : 65.0f;
		out.suggestedApertureTStop = 1.8f;
		out.suggestedExposureBiasEv = -0.55f;
		out.suggestedKeyToFillRatio = 5.0f;
		out.suggestedColorTempK = 4300.0f;
		out.suggestedTraumaBias01 = hasAny( { "tension", "suspense" } ) ? 0.12f : 0.06f;
		out.suggestedHalation01 = 0.20f;
		out.suggestedGrain01 = 0.36f;
		out.tensionBias01 = 0.72f;
	} else if ( hasAny( { "epic", "vista", "heroic", "monumental", "wide" } ) ) {
		out.preset = engine::core::automation::DirectorIntentPreset::PastoralDawn;
		out.portraitStyle = engine::render::lighting::cinema_frontier::kPortraitRembrandt;
		out.operatorRig = engine::cinematics::cinema_frontier::kRigTechnocrane;
		out.suggestedFocalLengthMm = 28.0f;
		out.suggestedApertureTStop = 4.0f;
		out.suggestedExposureBiasEv = 0.0f;
		out.suggestedKeyToFillRatio = 3.5f;
		out.suggestedColorTempK = 5400.0f;
		out.suggestedTraumaBias01 = 0.0f;
		out.suggestedHalation01 = 0.12f;
		out.suggestedGrain01 = 0.15f;
		out.tensionBias01 = 0.40f;
	}

	return out;
}

struct ShotRecipeSnapshot {
	float focusDistanceM = 3.5f;
	float apertureTStop = 2.0f;
	float focalLengthMm = 50.0f;
	float exposureBiasEv = 0.0f;
	float shutterAngleDeg = 180.0f;
	float dutchRollDeg = 0.0f;
	float keyToFillRatio = 4.0f;
	float colorTempKelvin = 5200.0f;
	float intentIntensity01 = 1.0f;
	std::string intentLabel{};
	engine::core::automation::DirectorIntentPreset intentPreset =
		engine::core::automation::DirectorIntentPreset::NoirClimax;
	engine::render::lighting::cinema_frontier::PortraitLightingStyle portraitStyle =
		engine::render::lighting::cinema_frontier::kPortraitRembrandt;
	engine::cinematics::cinema_frontier::OperatorRigKind operatorRig =
		engine::cinematics::cinema_frontier::kRigSteadicamIsoElastic;
	engine::cinematics::cinema_frontier::AspectRatioPreset aspectPreset =
		engine::cinematics::cinema_frontier::kAspect239Scope;
	bool hasIntent = false;
	bool hasExplicitFocus = false;
	bool hasExplicitAperture = false;
	bool hasExplicitFocal = false;
	bool hasExplicitExposure = false;
	bool hasExplicitKeyToFill = false;
	bool hasExplicitColorTemp = false;
	bool hasExplicitDutchRoll = false;
	bool hasExplicitPortraitStyle = false;
	bool hasExplicitOperatorRig = false;
	uint32_t expandedIntentBindingCount = 0u;
};

struct DmxLiveLinkSyncReport {
	uint16_t universe = 1u;
	uint32_t fixturesSynced = 0u;
	uint32_t sourceRigCount = 0u;
	size_t encodedPacketBytes = 0u;
	engine::cinematics::vp::DmxProtocolKind protocol = engine::cinematics::vp::DmxProtocolKind::SacnE131;
	engine::cinematics::vp::DmxPacketStatus packetStatus = engine::cinematics::vp::DmxPacketStatus::Ok;
	uint8_t keyDimmerDmxByte = 0u;
	uint8_t strobeDmxByte = 0u;
	bool packetValid = false;
};

struct SafetyEnvelopeInput {
	double simTimeSec = 0.0;
	float requestedStrobeRateHz = 0.0f;
	float proposedCompositeLuminance01 = 0.5f;
	float requestedDutchRollDeg = 0.0f;
	float requestedFovWarpFactor = 1.0f;
	float requestedTrauma01 = 0.0f;
	float requestedAudioPeakSplDb = 75.0f;
};

struct SafetyEnvelopeOutput {
	float governedStrobeRateHz = 0.0f;
	float governedCompositeLuminance01 = 0.5f;
	float governedDutchRollDeg = 0.0f;
	float governedFovWarpFactor = 1.0f;
	float governedTrauma01 = 0.0f;
	float governedAudioPeakSplDb = 75.0f;
	uint32_t flashesInRolling1Sec = 0u;
	uint32_t flashesSuppressedTotal = 0u;
	bool strobeRateClamped = false;
	bool luminanceFlashClamped = false;
	bool reducedMotionClamped = false;
	bool audioSplClamped = false;
	bool compliant = true;
};

struct CinemaFrameInput {
	uint32_t frameIndex = 0u;
	double houseSyncTimeSec = -1.0; // < 0 auto-advances internal studio clock

	// Spatial anchor points (unit-safe metres, right-handed Z-up)
	engine::units::Pos3Meters cameraPosM{ 0.0f, -4.0f, 1.60f };
	engine::units::Pos3Meters subjectPosM{ 0.0f, 0.0f, 1.60f };
	simd_float3 subjectForward{ 0.0f, -1.0f, 0.0f };
	float viewportAspect = 0.0f; // <= 0 uses studio config default

	// Scene ensemble actors for AutonomousDirector & Attention AF
	std::span<const engine::cinematics::cinema_frontier::ActorStagePose> actors{};

	// LiveLink / Audio beat & lip-sync inputs
	uint32_t audioSubjectId = 1u;
	std::span<const float> audioPcmBlock{};
	float audioSampleRateHz = 48000.0f;
	float speechRms01 = 0.0f;
	float audioPeakSplDb = 75.0f;
	float musicalBpm = 120.0f;
	bool beatPulseThisFrame = false;
	float actionVelocityMps = 0.0f;

	// Optional explicit overrides / external telemetry (augmented automatically by PhysicalFieldBus!)
	std::string_view directorIntent{};
	float directorIntentIntensity01 = 1.0f;
	float targetTension01 = 0.0f;
	float blastOverpressurePa = 0.0f;
	simd_float3 blastImpulseDir{ 1.0f, 0.0f, 0.0f };
	float windSpeedMps = 0.0f;
	float rainRateMmHr = 0.0f;
	float sceneLuminanceNits = 120.0f;
	float subjectLuminanceNits = 22.0f;
	float backgroundLuminanceNits = 10.0f;
	float ambientFillLux = 12.0f;
	float desiredKeyLux = 160.0f;
	float requestedStrobeRateHz = 0.0f;
	float requestedDutchRollDeg = 0.0f;
	float requestedFovWarpFactor = 1.0f;
	float requestedTrauma01 = 0.0f;
	float proposedLuminanceOverride01 = -1.0f; // >= 0 overrides composite luminance fed into flash governor

	// Optional custom bright emitters & DI sample pixels
	std::span<const engine::camera::cinema_frontier::SpectralEmitterGpu> spectralEmitters{};
	std::span<const engine::render::lighting::cinema_frontier::DiPixelInputGpu> diSamplePixels{};
	bool syncDmxToLiveLink = true;
};

struct CinemaFrameOutput {
	uint32_t frameIndex = 0u;
	double simTimeSec = 0.0;

	// Stage 1: LiveLink & PhysicalFieldBus telemetry
	bool genlockValid = false;
	engine::cinematics::vp::GenlockSample genlock{};
	bool audioFacsValid = false;
	engine::cinematics::vp::AudioToFacsFeatures audioFacs{};
	bool fieldBusSampled = false;
	float sampledWindSpeedMps = 0.0f;
	float sampledBlastOverpressurePa = 0.0f;
	float sampledRainRateMmHr = 0.0f;
	float effectiveSpeechRms01 = 0.0f;

	// Stage 2: Predictive MPC / STL / Arbitration / Intent + 4-Pillar Universal Automation
	bool intentExpanded = false;
	engine::core::automation::IntentExpansionResult intentResult{};
	uint32_t stlMonitorsEvaluated = 0u;
	uint32_t stlTriggersFired = 0u;
	bool arbitrationRan = false;
	engine::core::automation::ArbitrationBatchReport arbitrationReport{};
	bool universalAutomationRan = false;
	engine::core::automation::DirectorStepSummary automationSummary{};
	engine::core::automation::Domain1ChoreographyOutput domain1{};
	engine::core::automation::Domain2VirtualProductionOpticsOutput domain2{};

	// Stage 3: Autonomous Director / Multi-Cam Editorial + Active Camera Optics
	bool autonomousDirectorRan = false;
	engine::cinematics::cinema_frontier::AutonomousDirectorFrameOutput directorOutput{};
	bool cameraTrackAutomationRan = false;
	engine::camera::tracks::AutomatedCameraRigState cameraTrackState{};
	float resolvedFocalLengthMm = 50.0f;
	float resolvedEffectiveFocalMm = 50.0f;
	float resolvedApertureTStop = 2.0f;
	float resolvedFocusDistanceM = 3.5f;
	float resolvedExposureBiasEv = 0.0f;
	float resolvedDutchRollDeg = 0.0f;
	float resolvedFovWarpFactor = 1.0f;
	float resolvedTrauma01 = 0.0f;

	// Stage 4: Wave-Optics Lenses & Photochemical Sensor
	bool waveOpticsRan = false;
	uint32_t activeGhostCount = 0u;
	float centerSignedCocMm = 0.0f;
	float rainContaminationBlurPx = 0.0f;
	simd_float3 meanPhotochemSensorRgb{ 0.0f, 0.0f, 0.0f };
	bool waveOpticsAllFinite = true;

	// Stage 5: Master Gaffer, Grip, DI Color Finishing & DMX/sACN LiveLink Sync
	bool masterGafferRan = false;
	engine::render::lighting::cinema_frontier::PortraitGoalSolution portraitSolution{};
	engine::render::lighting::cinema_frontier::TechnicalScopesSummaryGpu diScopes{};
	float resolvedKeyToFillRatio = 4.0f;
	float resolvedColorTempKelvin = 5200.0f;
	float resolvedStrobeRateHz = 0.0f;
	bool dmxSynced = false;
	DmxLiveLinkSyncReport dmxSync{};

	// Stage 6: Non-Bypassable WCAG 2.3.1 / ITU-R BT.1702 Photosensitive Flash & Motion Safety Governor
	SafetyEnvelopeOutput safety{};
};

// ============================================================================
// CinemaAndAutomationStudio (Studio #8)
// ============================================================================
class CinemaAndAutomationStudio {
public:
	static constexpr uint32_t kDefaultKeyRigId = 101u;
	static constexpr uint32_t kDefaultFillRigId = 102u;
	static constexpr uint32_t kDefaultRimRigId = 103u;
	static constexpr uint32_t kDefaultMovingHeadRigId = 104u;
	static constexpr uint32_t kDefaultTensionCueId = 9001u;

	// ------------------------------------------------------------------------
	// Fluent Chainable ShotComposer Builder
	// Example:
	//   studio.composeShot()
	//         .focusAt(Meters{2.4f})
	//         .apertureTStop(2.0f)
	//         .focalLengthMm(50.0f)
	//         .withIntent("intimate tension")
	//         .withKeyToFillRatio(4.0f)
	//         .apply();
	// ------------------------------------------------------------------------
	class ShotComposer {
	public:
		explicit ShotComposer( CinemaAndAutomationStudio& studio ) noexcept : studio_( &studio ) {
			recipe_ = studio.currentShotRecipe();
		}

		ShotComposer& focusAt( engine::units::Meters distance ) noexcept {
			recipe_.focusDistanceM = distance.value();
			recipe_.hasExplicitFocus = true;
			return *this;
		}

		ShotComposer& apertureTStop( float tStop ) noexcept {
			recipe_.apertureTStop = tStop;
			recipe_.hasExplicitAperture = true;
			return *this;
		}

		ShotComposer& focalLengthMm( float focalMm ) noexcept {
			recipe_.focalLengthMm = focalMm;
			recipe_.hasExplicitFocal = true;
			return *this;
		}

		ShotComposer& exposureBiasEv( float biasEv ) noexcept {
			recipe_.exposureBiasEv = biasEv;
			recipe_.hasExplicitExposure = true;
			return *this;
		}

		ShotComposer& shutterAngleDeg( float angleDeg ) noexcept {
			recipe_.shutterAngleDeg = angleDeg;
			return *this;
		}

		ShotComposer& dutchRollDeg( float rollDeg ) noexcept {
			recipe_.dutchRollDeg = rollDeg;
			recipe_.hasExplicitDutchRoll = true;
			return *this;
		}

		ShotComposer& withIntent( std::string_view intentPhrase ) {
			const ParsedDirectorIntent parsed = parseDirectorIntent( intentPhrase );
			recipe_.hasIntent = !intentPhrase.empty();
			recipe_.intentLabel = parsed.label;
			recipe_.intentPreset = parsed.preset;
			if ( !recipe_.hasExplicitPortraitStyle ) {
				recipe_.portraitStyle = parsed.portraitStyle;
			}
			if ( !recipe_.hasExplicitOperatorRig ) {
				recipe_.operatorRig = parsed.operatorRig;
			}
			if ( !recipe_.hasExplicitFocal ) {
				recipe_.focalLengthMm = parsed.suggestedFocalLengthMm;
			}
			if ( !recipe_.hasExplicitAperture ) {
				recipe_.apertureTStop = parsed.suggestedApertureTStop;
			}
			if ( !recipe_.hasExplicitExposure ) {
				recipe_.exposureBiasEv = parsed.suggestedExposureBiasEv;
			}
			if ( !recipe_.hasExplicitKeyToFill ) {
				recipe_.keyToFillRatio = parsed.suggestedKeyToFillRatio;
			}
			if ( !recipe_.hasExplicitColorTemp ) {
				recipe_.colorTempKelvin = parsed.suggestedColorTempK;
			}
			return *this;
		}

		ShotComposer& withIntentIntensity( float intensity01 ) noexcept {
			recipe_.intentIntensity01 = intensity01;
			return *this;
		}

		ShotComposer& withKeyToFillRatio( float ratio ) noexcept {
			recipe_.keyToFillRatio = ratio;
			recipe_.hasExplicitKeyToFill = true;
			return *this;
		}

		ShotComposer& withPortraitStyle( engine::render::lighting::cinema_frontier::PortraitLightingStyle style ) noexcept {
			recipe_.portraitStyle = style;
			recipe_.hasExplicitPortraitStyle = true;
			return *this;
		}

		ShotComposer& withColorTempKelvin( float kelvin ) noexcept {
			recipe_.colorTempKelvin = kelvin;
			recipe_.hasExplicitColorTemp = true;
			return *this;
		}

		ShotComposer& withOperatorRig( engine::cinematics::cinema_frontier::OperatorRigKind rigKind ) noexcept {
			recipe_.operatorRig = rigKind;
			recipe_.hasExplicitOperatorRig = true;
			return *this;
		}

		ShotComposer& withAspectPreset( engine::cinematics::cinema_frontier::AspectRatioPreset preset ) noexcept {
			recipe_.aspectPreset = preset;
			return *this;
		}

		[[nodiscard]] StudioResult<ShotRecipeSnapshot> apply() {
			return studio_->applyShotRecipe( recipe_ );
		}

	private:
		CinemaAndAutomationStudio* studio_ = nullptr;
		ShotRecipeSnapshot recipe_{};
	};

	CinemaAndAutomationStudio() noexcept = default;
	~CinemaAndAutomationStudio() noexcept = default;
	CinemaAndAutomationStudio( const CinemaAndAutomationStudio& ) = delete;
	CinemaAndAutomationStudio& operator=( const CinemaAndAutomationStudio& ) = delete;
	CinemaAndAutomationStudio( CinemaAndAutomationStudio&& ) noexcept = default;
	CinemaAndAutomationStudio& operator=( CinemaAndAutomationStudio&& ) noexcept = default;

	// ------------------------------------------------------------------------
	// Lifecycle & Shared Bus Binding
	// ------------------------------------------------------------------------
	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( engine::core::ConfigRegistry& registry ) {
		auto cfgRes = engine::core::loadConfig<CinemaAndAutomationStudioConfig>( registry );
		if ( !cfgRes ) {
			return studioConfigErr<engine::fx::Unit>( "CinemaAndAutomationStudio", std::move( cfgRes ).error() );
		}

		resetAllSubsystems();
		initialized_ = false;
		initializing_ = true;
		registry_ = &registry;
		cfg_ = cfgRes.value();
		simTimeSec_ = 0.0;
		frameCounter_ = 0u;
		resetSafetyGovernorFromConfig();
		resetShotRecipeFromConfig();

		auto failInit = [&]( StudioError err ) -> StudioResult<engine::fx::Unit> {
			initializing_ = false;
			initialized_ = false;
			resetAllSubsystems();
			registry_ = nullptr;
			return studioErr<engine::fx::Unit>( std::move( err ) );
		};

		// Honor opt-in booleans declared in the Engine config (all default false -> 0 B overhead!)
		if ( cfg_.enableWaveOptics ) {
			if ( auto r = enableWaveOptics(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableMultiElementLens ) {
			if ( auto r = enableMultiElementLens(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableCinemaSensorAndPrint ) {
			if ( auto r = enableCinemaSensorAndPrint(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableCinemaRig ) {
			if ( auto r = enableCinemaRig(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableCameraController ) {
			if ( auto r = enableCameraController(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableOpticalBench ) {
			if ( auto r = enableOpticalBench(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableFilmAndFilterLab ) {
			if ( auto r = enableFilmAndFilterLab(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableGenreCameras ) {
			if ( auto r = enableGenreCameras(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableAutonomousDirector ) {
			if ( auto r = enableAutonomousDirector(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableCameraTracks ) {
			if ( auto r = enableCameraTracks(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableCameraZonesAndOneShot ) {
			if ( auto r = enableCameraZonesAndOneShot(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableSmartFollow ) {
			if ( auto r = enableSmartFollow(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableCameraTrackAutomation ) {
			if ( auto r = enableCameraTrackAutomation(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableSequencer ) {
			if ( auto r = enableSequencer(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableMasterGaffer ) {
			if ( auto r = enableMasterGaffer(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableCinematicLightShaping ) {
			if ( auto r = enableCinematicLightShaping(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableHeroLookDevOptics ) {
			if ( auto r = enableHeroLookDevOptics(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableStageCraft ) {
			if ( auto r = enableStageCraft(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableLightingTracks ) {
			if ( auto r = enableLightingTracks(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableLiveLink ) {
			if ( auto r = enableLiveLink(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enableUniversalAutomation ) {
			if ( auto r = enableUniversalAutomation(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}
		if ( cfg_.enablePredictiveAutomation ) {
			if ( auto r = enablePredictiveAutomation(); !r ) {
				return failInit( std::move( r ).error() );
			}
		}

		initializing_ = false;
		initialized_ = true;
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	void bindBuses( engine::core::fields::PhysicalFieldBus* fieldBus,
					engine::events::EventBus* eventBus ) noexcept {
		fieldBus_ = fieldBus;
		eventBus_ = eventBus;
		if ( sequencer_ != nullptr && eventBus_ != nullptr ) {
			sequencer_->registerEventChannelsForConfig( *eventBus_ );
		}
	}

	void unbindBuses() noexcept {
		fieldBus_ = nullptr;
		eventBus_ = nullptr;
	}

	[[nodiscard]] bool initialized() const noexcept { return initialized_; }
	[[nodiscard]] const CinemaAndAutomationStudioConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] engine::core::fields::PhysicalFieldBus* physicalFieldBus() noexcept { return fieldBus_; }
	[[nodiscard]] const engine::core::fields::PhysicalFieldBus* physicalFieldBus() const noexcept {
		return fieldBus_;
	}
	[[nodiscard]] engine::events::EventBus* eventBus() noexcept { return eventBus_; }
	[[nodiscard]] const engine::events::EventBus* eventBus() const noexcept { return eventBus_; }
	[[nodiscard]] const ShotRecipeSnapshot& currentShotRecipe() const noexcept { return activeRecipe_; }

	// ------------------------------------------------------------------------
	// Ergonomic Bundles
	// ------------------------------------------------------------------------
	[[nodiscard]] StudioResult<engine::fx::Unit> enableCinemaFrontierSuite() {
		if ( !initialized_ ) {
			return studioErr<engine::fx::Unit>(
				StudioError{ StudioErrorCode::NotInitialized, "CinemaAndAutomationStudio",
							 "Studio must be initialized before enableCinemaFrontierSuite()", std::nullopt } );
		}
		if ( auto r = enableWaveOptics(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		if ( auto r = enableAutonomousDirector(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		if ( auto r = enableMasterGaffer(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		if ( auto r = enablePredictiveAutomation(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		if ( auto r = enableUniversalAutomation(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] StudioResult<engine::fx::Unit> enableVirtualProductionSuite() {
		if ( !initialized_ ) {
			return studioErr<engine::fx::Unit>(
				StudioError{ StudioErrorCode::NotInitialized, "CinemaAndAutomationStudio",
							 "Studio must be initialized before enableVirtualProductionSuite()", std::nullopt } );
		}
		if ( auto r = enableLiveLink(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		if ( auto r = enableStageCraft(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		if ( auto r = enableMasterGaffer(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		if ( auto r = enableCinemaRig(); !r ) {
			return studioErr<engine::fx::Unit>( std::move( r ).error() );
		}
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	// ------------------------------------------------------------------------
	// Group 1: Frontier Wave-Optics, Multi-Element Lenses, Sensor & Rigging (8)
	// ------------------------------------------------------------------------
	[[nodiscard]] StudioResult<engine::camera::cinema_frontier::WaveOpticsAndPhotochemEngine*>
	enableWaveOptics() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<engine::camera::cinema_frontier::WaveOpticsAndPhotochemEngine*>(
				"CinemaAndAutomationStudio.WaveOptics" );
		}
		if ( waveOptics_ ) {
			return studioOk<engine::camera::cinema_frontier::WaveOpticsAndPhotochemEngine*>( waveOptics_.get() );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::camera::cinema_frontier::WaveOpticsAndPhotochemConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::camera::cinema_frontier::WaveOpticsAndPhotochemEngine*>(
				"CinemaAndAutomationStudio.WaveOptics", std::move( cfgRes ).error() );
		}
		auto eng = std::make_unique<engine::camera::cinema_frontier::WaveOpticsAndPhotochemEngine>( cfgRes.value() );
		// Preload a calibrated 6-surface BBAR cinema prime prescription so ghost tracing works out of the box.
		const auto prime = engine::camera::cinema_frontier::makeReferenceCinemaPrimePrescription(
			3u, cfgRes.value().defaultArCoatingIor, cfgRes.value().defaultArDesignLambdaNm );
		eng->setLensElements( prime );
		waveOptics_ = std::move( eng );
		return studioOk<engine::camera::cinema_frontier::WaveOpticsAndPhotochemEngine*>( waveOptics_.get() );
	}
	[[nodiscard]] bool hasWaveOptics() const noexcept { return waveOptics_ != nullptr; }
	[[nodiscard]] engine::camera::cinema_frontier::WaveOpticsAndPhotochemEngine* waveOptics() noexcept {
		return waveOptics_.get();
	}
	[[nodiscard]] const engine::camera::cinema_frontier::WaveOpticsAndPhotochemEngine* waveOptics() const noexcept {
		return waveOptics_.get();
	}

	[[nodiscard]] StudioResult<MultiElementLensState*> enableMultiElementLens() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<MultiElementLensState*>( "CinemaAndAutomationStudio.MultiElementLens" );
		}
		if ( multiElementLens_ ) {
			return studioOk<MultiElementLensState*>( multiElementLens_.get() );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::camera::cinema_frontier::MultiElementLensOpticsConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<MultiElementLensState*>( "CinemaAndAutomationStudio.MultiElementLens",
															std::move( cfgRes ).error() );
		}
		auto st = std::make_unique<MultiElementLensState>();
		st->config = cfgRes.value();
		st->prescription = engine::camera::cinema_frontier::LensPrescriptionLibrary::fromPresetId(
			st->config.defaultPrescription );
		if ( st->prescription.surfaces.empty() ) {
			st->prescription =
				engine::camera::cinema_frontier::LensPrescriptionLibrary::cookeSpeedPanchro_50mm_T2();
		}
		st->opticalFit = engine::camera::cinema_frontier::fitOpticalTransfer4D( st->prescription,
																				st->config.rayGridRings );
		multiElementLens_ = std::move( st );
		return studioOk<MultiElementLensState*>( multiElementLens_.get() );
	}
	[[nodiscard]] bool hasMultiElementLens() const noexcept { return multiElementLens_ != nullptr; }
	[[nodiscard]] MultiElementLensState* multiElementLens() noexcept { return multiElementLens_.get(); }
	[[nodiscard]] const MultiElementLensState* multiElementLens() const noexcept { return multiElementLens_.get(); }

	[[nodiscard]] StudioResult<CinemaSensorAndPrintState*> enableCinemaSensorAndPrint() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<CinemaSensorAndPrintState*>( "CinemaAndAutomationStudio.CinemaSensorAndPrint" );
		}
		if ( cinemaSensorAndPrint_ ) {
			return studioOk<CinemaSensorAndPrintState*>( cinemaSensorAndPrint_.get() );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::camera::cinema_frontier::CinemaSensorAndPrintConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<CinemaSensorAndPrintState*>( "CinemaAndAutomationStudio.CinemaSensorAndPrint",
																std::move( cfgRes ).error() );
		}
		cinemaSensorAndPrint_ = std::make_unique<CinemaSensorAndPrintState>( cfgRes.value() );
		return studioOk<CinemaSensorAndPrintState*>( cinemaSensorAndPrint_.get() );
	}
	[[nodiscard]] bool hasCinemaSensorAndPrint() const noexcept { return cinemaSensorAndPrint_ != nullptr; }
	[[nodiscard]] CinemaSensorAndPrintState* cinemaSensorAndPrint() noexcept { return cinemaSensorAndPrint_.get(); }
	[[nodiscard]] const CinemaSensorAndPrintState* cinemaSensorAndPrint() const noexcept {
		return cinemaSensorAndPrint_.get();
	}

	[[nodiscard]] StudioResult<engine::camera::cinema_frontier::CinemaRigController*> enableCinemaRig() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<engine::camera::cinema_frontier::CinemaRigController*>(
				"CinemaAndAutomationStudio.CinemaRig" );
		}
		if ( cinemaRig_ ) {
			return studioOk<engine::camera::cinema_frontier::CinemaRigController*>( cinemaRig_.get() );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::camera::cinema_frontier::CinemaRigAndMotionControlConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::camera::cinema_frontier::CinemaRigController*>(
				"CinemaAndAutomationStudio.CinemaRig", std::move( cfgRes ).error() );
		}
		cinemaRig_ = std::make_unique<engine::camera::cinema_frontier::CinemaRigController>( cfgRes.value() );
		return studioOk<engine::camera::cinema_frontier::CinemaRigController*>( cinemaRig_.get() );
	}
	[[nodiscard]] bool hasCinemaRig() const noexcept { return cinemaRig_ != nullptr; }
	[[nodiscard]] engine::camera::cinema_frontier::CinemaRigController* cinemaRig() noexcept {
		return cinemaRig_.get();
	}
	[[nodiscard]] const engine::camera::cinema_frontier::CinemaRigController* cinemaRig() const noexcept {
		return cinemaRig_.get();
	}

	[[nodiscard]] StudioResult<engine::camera::lab::CinemaCameraController*> enableCameraController() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<engine::camera::lab::CinemaCameraController*>(
				"CinemaAndAutomationStudio.CameraController" );
		}
		if ( cameraController_ ) {
			return studioOk<engine::camera::lab::CinemaCameraController*>( cameraController_.get() );
		}
		auto cfgRes = engine::core::loadConfig<engine::camera::lab::CinemaCameraControllerConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::camera::lab::CinemaCameraController*>(
				"CinemaAndAutomationStudio.CameraController", std::move( cfgRes ).error() );
		}
		cameraController_ = std::make_unique<engine::camera::lab::CinemaCameraController>( cfgRes.value() );
		return studioOk<engine::camera::lab::CinemaCameraController*>( cameraController_.get() );
	}
	[[nodiscard]] bool hasCameraController() const noexcept { return cameraController_ != nullptr; }
	[[nodiscard]] engine::camera::lab::CinemaCameraController* cameraController() noexcept {
		return cameraController_.get();
	}
	[[nodiscard]] const engine::camera::lab::CinemaCameraController* cameraController() const noexcept {
		return cameraController_.get();
	}

	[[nodiscard]] StudioResult<engine::camera::lab::OpticalBenchAnalyzer*> enableOpticalBench() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<engine::camera::lab::OpticalBenchAnalyzer*>(
				"CinemaAndAutomationStudio.OpticalBench" );
		}
		if ( opticalBench_ ) {
			return studioOk<engine::camera::lab::OpticalBenchAnalyzer*>( opticalBench_.get() );
		}
		auto cfgRes = engine::core::loadConfig<engine::camera::lab::OpticalBenchAndMtfLabConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::camera::lab::OpticalBenchAnalyzer*>(
				"CinemaAndAutomationStudio.OpticalBench", std::move( cfgRes ).error() );
		}
		opticalBench_ = std::make_unique<engine::camera::lab::OpticalBenchAnalyzer>( cfgRes.value() );
		return studioOk<engine::camera::lab::OpticalBenchAnalyzer*>( opticalBench_.get() );
	}
	[[nodiscard]] bool hasOpticalBench() const noexcept { return opticalBench_ != nullptr; }
	[[nodiscard]] engine::camera::lab::OpticalBenchAnalyzer* opticalBench() noexcept { return opticalBench_.get(); }
	[[nodiscard]] const engine::camera::lab::OpticalBenchAnalyzer* opticalBench() const noexcept {
		return opticalBench_.get();
	}

	[[nodiscard]] StudioResult<FilmAndFilterLabState*> enableFilmAndFilterLab() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<FilmAndFilterLabState*>( "CinemaAndAutomationStudio.FilmAndFilterLab" );
		}
		if ( filmAndFilterLab_ ) {
			return studioOk<FilmAndFilterLabState*>( filmAndFilterLab_.get() );
		}
		auto cfgRes = engine::core::loadConfig<engine::camera::lab::PhotochemicalFilmAndFilterLabConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<FilmAndFilterLabState*>( "CinemaAndAutomationStudio.FilmAndFilterLab",
															std::move( cfgRes ).error() );
		}
		auto st = std::make_unique<FilmAndFilterLabState>();
		st->config = cfgRes.value();
		filmAndFilterLab_ = std::move( st );
		return studioOk<FilmAndFilterLabState*>( filmAndFilterLab_.get() );
	}
	[[nodiscard]] bool hasFilmAndFilterLab() const noexcept { return filmAndFilterLab_ != nullptr; }
	[[nodiscard]] FilmAndFilterLabState* filmAndFilterLab() noexcept { return filmAndFilterLab_.get(); }
	[[nodiscard]] const FilmAndFilterLabState* filmAndFilterLab() const noexcept { return filmAndFilterLab_.get(); }

	[[nodiscard]] StudioResult<GenreCameraRigSuite*> enableGenreCameras() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<GenreCameraRigSuite*>( "CinemaAndAutomationStudio.GenreCameras" );
		}
		if ( genreCameras_ ) {
			return studioOk<GenreCameraRigSuite*>( genreCameras_.get() );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::camera::frontier::GenreCamerasAndFrontierCinematicsConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<GenreCameraRigSuite*>( "CinemaAndAutomationStudio.GenreCameras",
														  std::move( cfgRes ).error() );
		}
		genreCameras_ = std::make_unique<GenreCameraRigSuite>( cfgRes.value() );
		return studioOk<GenreCameraRigSuite*>( genreCameras_.get() );
	}
	[[nodiscard]] bool hasGenreCameras() const noexcept { return genreCameras_ != nullptr; }
	[[nodiscard]] GenreCameraRigSuite* genreCameras() noexcept { return genreCameras_.get(); }
	[[nodiscard]] const GenreCameraRigSuite* genreCameras() const noexcept { return genreCameras_.get(); }

	// ------------------------------------------------------------------------
	// Group 2: Autonomous Director, Tracks, Follow & Sequencer (6)
	// ------------------------------------------------------------------------
	[[nodiscard]] StudioResult<engine::cinematics::cinema_frontier::AutonomousDirectorAndMultiCamEditorialEngine*>
	enableAutonomousDirector() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<engine::cinematics::cinema_frontier::AutonomousDirectorAndMultiCamEditorialEngine*>(
				"CinemaAndAutomationStudio.AutonomousDirector" );
		}
		if ( autonomousDirector_ ) {
			return studioOk<engine::cinematics::cinema_frontier::AutonomousDirectorAndMultiCamEditorialEngine*>(
				autonomousDirector_.get() );
		}
		auto cfgRes = engine::core::loadConfig<
			engine::cinematics::cinema_frontier::AutonomousDirectorAndMultiCamEditorialConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<
				engine::cinematics::cinema_frontier::AutonomousDirectorAndMultiCamEditorialEngine*>(
				"CinemaAndAutomationStudio.AutonomousDirector", std::move( cfgRes ).error() );
		}
		auto eng = std::make_unique<
			engine::cinematics::cinema_frontier::AutonomousDirectorAndMultiCamEditorialEngine>();
		eng->initialize( cfgRes.value() );
		eng->switcher().setControlMode( engine::cinematics::cinema_frontier::kSwitcherAiGrammarDirector );
		autonomousDirector_ = std::move( eng );
		defaultMultiCamSeeded_ = false;
		return studioOk<engine::cinematics::cinema_frontier::AutonomousDirectorAndMultiCamEditorialEngine*>(
			autonomousDirector_.get() );
	}
	[[nodiscard]] bool hasAutonomousDirector() const noexcept { return autonomousDirector_ != nullptr; }
	[[nodiscard]] engine::cinematics::cinema_frontier::AutonomousDirectorAndMultiCamEditorialEngine*
	autonomousDirector() noexcept {
		return autonomousDirector_.get();
	}
	[[nodiscard]] const engine::cinematics::cinema_frontier::AutonomousDirectorAndMultiCamEditorialEngine*
	autonomousDirector() const noexcept {
		return autonomousDirector_.get();
	}

	[[nodiscard]] StudioResult<engine::camera::tracks::CameraTrackCart*> enableCameraTracks() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<engine::camera::tracks::CameraTrackCart*>(
				"CinemaAndAutomationStudio.CameraTracks" );
		}
		if ( cameraTracks_ ) {
			return studioOk<engine::camera::tracks::CameraTrackCart*>( cameraTracks_.get() );
		}
		auto cfgRes = engine::core::loadConfig<engine::camera::tracks::CameraTrackSystemConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::camera::tracks::CameraTrackCart*>(
				"CinemaAndAutomationStudio.CameraTracks", std::move( cfgRes ).error() );
		}
		cameraTracks_ = std::make_unique<engine::camera::tracks::CameraTrackCart>( cfgRes.value() );
		return studioOk<engine::camera::tracks::CameraTrackCart*>( cameraTracks_.get() );
	}
	[[nodiscard]] bool hasCameraTracks() const noexcept { return cameraTracks_ != nullptr; }
	[[nodiscard]] engine::camera::tracks::CameraTrackCart* cameraTracks() noexcept { return cameraTracks_.get(); }
	[[nodiscard]] const engine::camera::tracks::CameraTrackCart* cameraTracks() const noexcept {
		return cameraTracks_.get();
	}

	[[nodiscard]] StudioResult<CameraZonesAndOneShotState*> enableCameraZonesAndOneShot() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<CameraZonesAndOneShotState*>( "CinemaAndAutomationStudio.CameraZonesAndOneShot" );
		}
		if ( cameraZonesAndOneShot_ ) {
			return studioOk<CameraZonesAndOneShotState*>( cameraZonesAndOneShot_.get() );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::camera::tracks::CameraZonesAndOneShotDirectorConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<CameraZonesAndOneShotState*>(
				"CinemaAndAutomationStudio.CameraZonesAndOneShot", std::move( cfgRes ).error() );
		}
		cameraZonesAndOneShot_ = std::make_unique<CameraZonesAndOneShotState>( cfgRes.value() );
		return studioOk<CameraZonesAndOneShotState*>( cameraZonesAndOneShot_.get() );
	}
	[[nodiscard]] bool hasCameraZonesAndOneShot() const noexcept { return cameraZonesAndOneShot_ != nullptr; }
	[[nodiscard]] CameraZonesAndOneShotState* cameraZonesAndOneShot() noexcept {
		return cameraZonesAndOneShot_.get();
	}
	[[nodiscard]] const CameraZonesAndOneShotState* cameraZonesAndOneShot() const noexcept {
		return cameraZonesAndOneShot_.get();
	}

	[[nodiscard]] StudioResult<SmartFollowRigSet*> enableSmartFollow() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<SmartFollowRigSet*>( "CinemaAndAutomationStudio.SmartFollow" );
		}
		if ( smartFollow_ ) {
			return studioOk<SmartFollowRigSet*>( smartFollow_.get() );
		}
		auto cfgRes = engine::core::loadConfig<engine::camera::tracks::SmartFollowAndFramingConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<SmartFollowRigSet*>( "CinemaAndAutomationStudio.SmartFollow",
														std::move( cfgRes ).error() );
		}
		smartFollow_ = std::make_unique<SmartFollowRigSet>( cfgRes.value() );
		return studioOk<SmartFollowRigSet*>( smartFollow_.get() );
	}
	[[nodiscard]] bool hasSmartFollow() const noexcept { return smartFollow_ != nullptr; }
	[[nodiscard]] SmartFollowRigSet* smartFollow() noexcept { return smartFollow_.get(); }
	[[nodiscard]] const SmartFollowRigSet* smartFollow() const noexcept { return smartFollow_.get(); }

	[[nodiscard]] StudioResult<engine::camera::tracks::CameraTrackAutomationEngine*>
	enableCameraTrackAutomation() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<engine::camera::tracks::CameraTrackAutomationEngine*>(
				"CinemaAndAutomationStudio.CameraTrackAutomation" );
		}
		if ( cameraTrackAutomation_ ) {
			return studioOk<engine::camera::tracks::CameraTrackAutomationEngine*>( cameraTrackAutomation_.get() );
		}
		auto cfgRes = engine::core::loadConfig<engine::camera::tracks::CameraTrackAutomationConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::camera::tracks::CameraTrackAutomationEngine*>(
				"CinemaAndAutomationStudio.CameraTrackAutomation", std::move( cfgRes ).error() );
		}
		cameraTrackAutomation_ =
			std::make_unique<engine::camera::tracks::CameraTrackAutomationEngine>( cfgRes.value() );
		cameraTrackAutomation_->setEnabled( true );
		return studioOk<engine::camera::tracks::CameraTrackAutomationEngine*>( cameraTrackAutomation_.get() );
	}
	[[nodiscard]] bool hasCameraTrackAutomation() const noexcept { return cameraTrackAutomation_ != nullptr; }
	[[nodiscard]] engine::camera::tracks::CameraTrackAutomationEngine* cameraTrackAutomation() noexcept {
		return cameraTrackAutomation_.get();
	}
	[[nodiscard]] const engine::camera::tracks::CameraTrackAutomationEngine* cameraTrackAutomation() const noexcept {
		return cameraTrackAutomation_.get();
	}

	[[nodiscard]] StudioResult<engine::cinematics::SequencePlayer*> enableSequencer() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<engine::cinematics::SequencePlayer*>( "CinemaAndAutomationStudio.Sequencer" );
		}
		if ( sequencer_ ) {
			return studioOk<engine::cinematics::SequencePlayer*>( sequencer_.get() );
		}
		auto cfgRes = engine::core::loadConfig<engine::cinematics::SequencerConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::cinematics::SequencePlayer*>( "CinemaAndAutomationStudio.Sequencer",
																		 std::move( cfgRes ).error() );
		}
		sequencer_ = std::make_unique<engine::cinematics::SequencePlayer>( cfgRes.value() );
		if ( eventBus_ != nullptr ) {
			sequencer_->registerEventChannelsForConfig( *eventBus_ );
		}
		return studioOk<engine::cinematics::SequencePlayer*>( sequencer_.get() );
	}
	[[nodiscard]] bool hasSequencer() const noexcept { return sequencer_ != nullptr; }
	[[nodiscard]] engine::cinematics::SequencePlayer* sequencer() noexcept { return sequencer_.get(); }
	[[nodiscard]] const engine::cinematics::SequencePlayer* sequencer() const noexcept { return sequencer_.get(); }

	// ------------------------------------------------------------------------
	// Group 3: Master Gaffer, Grip, StageCraft LED Volume & DI Color (5)
	// ------------------------------------------------------------------------
	[[nodiscard]] StudioResult<engine::render::lighting::cinema_frontier::MasterGafferAndDiEngine*>
	enableMasterGaffer() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<engine::render::lighting::cinema_frontier::MasterGafferAndDiEngine*>(
				"CinemaAndAutomationStudio.MasterGaffer" );
		}
		if ( masterGaffer_ ) {
			return studioOk<engine::render::lighting::cinema_frontier::MasterGafferAndDiEngine*>(
				masterGaffer_.get() );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::render::lighting::cinema_frontier::MasterGafferAndDiConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::render::lighting::cinema_frontier::MasterGafferAndDiEngine*>(
				"CinemaAndAutomationStudio.MasterGaffer", std::move( cfgRes ).error() );
		}
		auto eng = std::make_unique<engine::render::lighting::cinema_frontier::MasterGafferAndDiEngine>();
		eng->init( cfgRes.value() );
		// Seed a default physically motivated practical & moving-head yoke so portrait & DMX pipelines work immediately.
		(void)eng->registerPractical( engine::render::lighting::cinema_frontier::makePracticalEmitter(
			engine::render::lighting::cinema_frontier::mgdMakeVec3( 2.2f, -2.0f, 2.8f ), 900.0f,
			engine::render::lighting::cinema_frontier::mgdMakeVec3( 1.0f, 0.96f, 0.90f ), 0.35f ) );
		(void)eng->registerMovingHead( engine::render::lighting::cinema_frontier::makeMovingHeadFixture(
			engine::render::lighting::cinema_frontier::mgdMakeVec3( -2.5f, 1.5f, 3.8f ), 0.0f, -0.45f, 2.8f, 2.2f,
			engine::render::lighting::cinema_frontier::mgdMakeVec3( 420.0f, 410.0f, 400.0f ) ) );
		masterGaffer_ = std::move( eng );
		return studioOk<engine::render::lighting::cinema_frontier::MasterGafferAndDiEngine*>( masterGaffer_.get() );
	}
	[[nodiscard]] bool hasMasterGaffer() const noexcept { return masterGaffer_ != nullptr; }
	[[nodiscard]] engine::render::lighting::cinema_frontier::MasterGafferAndDiEngine* masterGaffer() noexcept {
		return masterGaffer_.get();
	}
	[[nodiscard]] const engine::render::lighting::cinema_frontier::MasterGafferAndDiEngine*
	masterGaffer() const noexcept {
		return masterGaffer_.get();
	}

	[[nodiscard]] StudioResult<CinematicLightShapingState*> enableCinematicLightShaping() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<CinematicLightShapingState*>( "CinemaAndAutomationStudio.CinematicLightShaping" );
		}
		if ( cinematicLightShaping_ ) {
			return studioOk<CinematicLightShapingState*>( cinematicLightShaping_.get() );
		}
		auto cfgRes = engine::core::loadConfig<
			engine::render::lighting::cinema_frontier::CinematicLightShapingConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<CinematicLightShapingState*>(
				"CinemaAndAutomationStudio.CinematicLightShaping", std::move( cfgRes ).error() );
		}
		cinematicLightShaping_ = std::make_unique<CinematicLightShapingState>( cfgRes.value() );
		return studioOk<CinematicLightShapingState*>( cinematicLightShaping_.get() );
	}
	[[nodiscard]] bool hasCinematicLightShaping() const noexcept { return cinematicLightShaping_ != nullptr; }
	[[nodiscard]] CinematicLightShapingState* cinematicLightShaping() noexcept {
		return cinematicLightShaping_.get();
	}
	[[nodiscard]] const CinematicLightShapingState* cinematicLightShaping() const noexcept {
		return cinematicLightShaping_.get();
	}

	[[nodiscard]] StudioResult<HeroLookDevOpticsState*> enableHeroLookDevOptics() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<HeroLookDevOpticsState*>( "CinemaAndAutomationStudio.HeroLookDevOptics" );
		}
		if ( heroLookDevOptics_ ) {
			return studioOk<HeroLookDevOpticsState*>( heroLookDevOptics_.get() );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::render::lighting::cinema_frontier::HeroLookDevOpticsConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<HeroLookDevOpticsState*>( "CinemaAndAutomationStudio.HeroLookDevOptics",
															 std::move( cfgRes ).error() );
		}
		heroLookDevOptics_ = std::make_unique<HeroLookDevOpticsState>( cfgRes.value() );
		return studioOk<HeroLookDevOpticsState*>( heroLookDevOptics_.get() );
	}
	[[nodiscard]] bool hasHeroLookDevOptics() const noexcept { return heroLookDevOptics_ != nullptr; }
	[[nodiscard]] HeroLookDevOpticsState* heroLookDevOptics() noexcept { return heroLookDevOptics_.get(); }
	[[nodiscard]] const HeroLookDevOpticsState* heroLookDevOptics() const noexcept {
		return heroLookDevOptics_.get();
	}

	[[nodiscard]] StudioResult<StageCraftVolumeState*> enableStageCraft() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<StageCraftVolumeState*>( "CinemaAndAutomationStudio.StageCraft" );
		}
		if ( stageCraft_ ) {
			return studioOk<StageCraftVolumeState*>( stageCraft_.get() );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::render::lighting::cinema_frontier::StageCraftLedVolumeConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<StageCraftVolumeState*>( "CinemaAndAutomationStudio.StageCraft",
															std::move( cfgRes ).error() );
		}
		stageCraft_ = std::make_unique<StageCraftVolumeState>( cfgRes.value() );
		return studioOk<StageCraftVolumeState*>( stageCraft_.get() );
	}
	[[nodiscard]] bool hasStageCraft() const noexcept { return stageCraft_ != nullptr; }
	[[nodiscard]] StageCraftVolumeState* stageCraft() noexcept { return stageCraft_.get(); }
	[[nodiscard]] const StageCraftVolumeState* stageCraft() const noexcept { return stageCraft_.get(); }

	[[nodiscard]] StudioResult<engine::render::lighting::tracks::LightingTrackAndAutomationEngine*>
	enableLightingTracks() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<engine::render::lighting::tracks::LightingTrackAndAutomationEngine*>(
				"CinemaAndAutomationStudio.LightingTracks" );
		}
		if ( lightingTracks_ ) {
			return studioOk<engine::render::lighting::tracks::LightingTrackAndAutomationEngine*>(
				lightingTracks_.get() );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::render::lighting::tracks::LightingTrackAndAutomationConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::render::lighting::tracks::LightingTrackAndAutomationEngine*>(
				"CinemaAndAutomationStudio.LightingTracks", std::move( cfgRes ).error() );
		}
		lightingTracks_ =
			std::make_unique<engine::render::lighting::tracks::LightingTrackAndAutomationEngine>( cfgRes.value() );
		return studioOk<engine::render::lighting::tracks::LightingTrackAndAutomationEngine*>( lightingTracks_.get() );
	}
	[[nodiscard]] bool hasLightingTracks() const noexcept { return lightingTracks_ != nullptr; }
	[[nodiscard]] engine::render::lighting::tracks::LightingTrackAndAutomationEngine* lightingTracks() noexcept {
		return lightingTracks_.get();
	}
	[[nodiscard]] const engine::render::lighting::tracks::LightingTrackAndAutomationEngine*
	lightingTracks() const noexcept {
		return lightingTracks_.get();
	}

	// ------------------------------------------------------------------------
	// Group 4: Virtual Production / LiveLink & Show-Control Automation (3)
	// ------------------------------------------------------------------------
	[[nodiscard]] StudioResult<engine::cinematics::vp::VirtualProductionHub*> enableLiveLink() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<engine::cinematics::vp::VirtualProductionHub*>(
				"CinemaAndAutomationStudio.LiveLink" );
		}
		if ( liveLink_ ) {
			return studioOk<engine::cinematics::vp::VirtualProductionHub*>( liveLink_.get() );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::cinematics::vp::LiveLinkAndVirtualProductionConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::cinematics::vp::VirtualProductionHub*>(
				"CinemaAndAutomationStudio.LiveLink", std::move( cfgRes ).error() );
		}
		auto hub = std::make_unique<engine::cinematics::vp::VirtualProductionHub>();
		hub->initialize( cfgRes.value() );
		registerDefaultDmxPatches( *hub, cfg_.defaultDmxUniverse );
		liveLink_ = std::move( hub );
		return studioOk<engine::cinematics::vp::VirtualProductionHub*>( liveLink_.get() );
	}
	[[nodiscard]] bool hasLiveLink() const noexcept { return liveLink_ != nullptr; }
	[[nodiscard]] engine::cinematics::vp::VirtualProductionHub* liveLink() noexcept { return liveLink_.get(); }
	[[nodiscard]] const engine::cinematics::vp::VirtualProductionHub* liveLink() const noexcept {
		return liveLink_.get();
	}

	[[nodiscard]] StudioResult<engine::core::automation::UniversalAutomationDirector*>
	enableUniversalAutomation() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<engine::core::automation::UniversalAutomationDirector*>(
				"CinemaAndAutomationStudio.UniversalAutomation" );
		}
		if ( universalAutomation_ ) {
			return studioOk<engine::core::automation::UniversalAutomationDirector*>( universalAutomation_.get() );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::core::automation::UniversalAutomationDirectorConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::core::automation::UniversalAutomationDirector*>(
				"CinemaAndAutomationStudio.UniversalAutomation", std::move( cfgRes ).error() );
		}
		auto dir = std::make_unique<engine::core::automation::UniversalAutomationDirector>();
		dir->initialize( cfgRes.value() );
		dir->enableDomainPortPull( engine::core::automation::AutomationDomain::ChoreographyAndTracks );
		dir->enableDomainPortPull( engine::core::automation::AutomationDomain::VirtualProductionAndOptics );
		dir->enableDomainPortPull( engine::core::automation::AutomationDomain::AcousticsVocalFoleyMusic );
		dir->enableDomainPortPull( engine::core::automation::AutomationDomain::GameplayHapticsSafety );
		dir->setSafetyProfile( safetyProfile_ );

		// Seed a default tension Master Cue so STL triggers can fire an observable cue immediately.
		engine::core::automation::MasterCueDesc tensionCue{};
		tensionCue.cueId = kDefaultTensionCueId;
		tensionCue.quantizeGrid = engine::core::automation::QuantizeGrid::Immediate;
		tensionCue.enabled = 1u;
		std::array<engine::core::automation::MasterCueChannelTarget, 2> targets{};
		targets[0].param = engine::core::automation::AutomationParamId::LightingRimDimmer01;
		targets[0].blendMode = engine::core::automation::BlendMode::Max;
		targets[0].priority = 135;
		targets[0].fadeDurationSec = 0.0f;
		targets[0].targetValue = 1.65f;
		targets[1].param = engine::core::automation::AutomationParamId::CameraHandheldTrauma01;
		targets[1].blendMode = engine::core::automation::BlendMode::Max;
		targets[1].priority = 135;
		targets[1].fadeDurationSec = 0.0f;
		targets[1].targetValue = 0.20f;
		(void)dir->addMasterCue( tensionCue, targets );

		universalAutomation_ = std::move( dir );
		return studioOk<engine::core::automation::UniversalAutomationDirector*>( universalAutomation_.get() );
	}
	[[nodiscard]] bool hasUniversalAutomation() const noexcept { return universalAutomation_ != nullptr; }
	[[nodiscard]] engine::core::automation::UniversalAutomationDirector* universalAutomation() noexcept {
		return universalAutomation_.get();
	}
	[[nodiscard]] const engine::core::automation::UniversalAutomationDirector*
	universalAutomation() const noexcept {
		return universalAutomation_.get();
	}

	[[nodiscard]] StudioResult<engine::core::automation::PredictiveAutomationSuite*>
	enablePredictiveAutomation() {
		if ( !canEnableSubsystems() ) {
			return notInitErr<engine::core::automation::PredictiveAutomationSuite*>(
				"CinemaAndAutomationStudio.PredictiveAutomation" );
		}
		if ( predictiveAutomation_ ) {
			return studioOk<engine::core::automation::PredictiveAutomationSuite*>( predictiveAutomation_.get() );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::core::automation::PredictiveAutomationConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::core::automation::PredictiveAutomationSuite*>(
				"CinemaAndAutomationStudio.PredictiveAutomation", std::move( cfgRes ).error() );
		}
		auto suite = std::make_unique<engine::core::automation::PredictiveAutomationSuite>();
		suite->initialize( cfgRes.value() );
		suite->addDefaultWcagSafetyConstraints();

		mpcFocusHandle_ = suite->addMpcChannel(
			1u, engine::core::automation::AutomationParamId::CameraFocusDistanceM, activeRecipe_.focusDistanceM );
		mpcFocalHandle_ = suite->addMpcChannel(
			2u, engine::core::automation::AutomationParamId::CameraFocalLengthMm, activeRecipe_.focalLengthMm );
		mpcExposureHandle_ = suite->addMpcChannel(
			3u, engine::core::automation::AutomationParamId::CameraExposureBiasEv, activeRecipe_.exposureBiasEv );

		// Seed a default STL tension/blast formal monitor -> triggers kDefaultTensionCueId when tension > 0.65 OR blast > 500 Pa.
		engine::core::automation::StlFormulaNode blastAtom{};
		blastAtom.op = engine::core::automation::StlOpKind::AtomGT;
		blastAtom.signalSlot = 0u;
		blastAtom.threshold = 500.0f;
		const uint32_t blastNode = suite->addStlNode( blastAtom );

		engine::core::automation::StlFormulaNode tensionAtom{};
		tensionAtom.op = engine::core::automation::StlOpKind::AtomGT;
		tensionAtom.signalSlot = 1u;
		tensionAtom.threshold = 0.65f;
		const uint32_t tensionNode = suite->addStlNode( tensionAtom );

		if ( blastNode != engine::core::automation::kInvalidStlNodeIndex &&
			 tensionNode != engine::core::automation::kInvalidStlNodeIndex ) {
			engine::core::automation::StlFormulaNode orNode{};
			orNode.op = engine::core::automation::StlOpKind::Or;
			orNode.childA = blastNode;
			orNode.childB = tensionNode;
			const uint32_t rootNode = suite->addStlNode( orNode );
			if ( rootNode != engine::core::automation::kInvalidStlNodeIndex ) {
				engine::core::automation::StlMonitorDesc mon{};
				mon.monitorId = 1u;
				mon.rootNodeIndex = rootNode;
				mon.targetCueId = kDefaultTensionCueId;
				mon.risingThreshold = 0.0f;
				mon.fallingHysteresis = -0.10f;
				mon.cooldownSec = 0.5f;
				mon.enabled = 1u;
				(void)suite->addStlMonitor( mon );
			}
		}

		predictiveAutomation_ = std::move( suite );
		return studioOk<engine::core::automation::PredictiveAutomationSuite*>( predictiveAutomation_.get() );
	}
	[[nodiscard]] bool hasPredictiveAutomation() const noexcept { return predictiveAutomation_ != nullptr; }
	[[nodiscard]] engine::core::automation::PredictiveAutomationSuite* predictiveAutomation() noexcept {
		return predictiveAutomation_.get();
	}
	[[nodiscard]] const engine::core::automation::PredictiveAutomationSuite* predictiveAutomation() const noexcept {
		return predictiveAutomation_.get();
	}

	// ------------------------------------------------------------------------
	// Optional Metal 3.1 GPU Companion Engines (Objective-C++ Only; Identical ODR!)
	// ------------------------------------------------------------------------
#if defined( __OBJC__ ) && defined( __APPLE__ )
	[[nodiscard]] StudioResult<engine::camera::cinema_frontier::WaveOpticsAndPhotochemGpuEngine*>
	enableWaveOpticsGpu( id<MTLDevice> device, id<MTLCommandQueue> queue, id<MTLLibrary> library ) {
		if ( !initialized_ ) {
			return notInitErr<engine::camera::cinema_frontier::WaveOpticsAndPhotochemGpuEngine*>(
				"CinemaAndAutomationStudio.WaveOpticsGpu" );
		}
		if ( auto* existing = waveOpticsGpu(); existing != nullptr ) {
			return studioOk<engine::camera::cinema_frontier::WaveOpticsAndPhotochemGpuEngine*>( existing );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::camera::cinema_frontier::WaveOpticsAndPhotochemConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::camera::cinema_frontier::WaveOpticsAndPhotochemGpuEngine*>(
				"CinemaAndAutomationStudio.WaveOpticsGpu", std::move( cfgRes ).error() );
		}
		try {
			auto gpu = std::make_shared<engine::camera::cinema_frontier::WaveOpticsAndPhotochemGpuEngine>();
			gpu->init( device, queue, library, cfgRes.value() );
			gpuSlots_[kGpuSlotWaveOptics] = gpu;
			return studioOk<engine::camera::cinema_frontier::WaveOpticsAndPhotochemGpuEngine*>( gpu.get() );
		} catch ( const std::exception& ex ) {
			return studioErr<engine::camera::cinema_frontier::WaveOpticsAndPhotochemGpuEngine*>(
				StudioError{ StudioErrorCode::CinemaFailure, "CinemaAndAutomationStudio.WaveOpticsGpu",
							 ex.what(), std::nullopt } );
		}
	}
	[[nodiscard]] bool hasWaveOpticsGpu() const noexcept { return gpuSlots_[kGpuSlotWaveOptics] != nullptr; }
	[[nodiscard]] engine::camera::cinema_frontier::WaveOpticsAndPhotochemGpuEngine* waveOpticsGpu() noexcept {
		return static_cast<engine::camera::cinema_frontier::WaveOpticsAndPhotochemGpuEngine*>(
			gpuSlots_[kGpuSlotWaveOptics].get() );
	}

	[[nodiscard]] StudioResult<engine::camera::cinema_frontier::MultiElementLensPipeline*>
	enableMultiElementLensGpu( engine::streaming::ResidentPrograms& programs, uint32_t width, uint32_t height ) {
		if ( !initialized_ ) {
			return notInitErr<engine::camera::cinema_frontier::MultiElementLensPipeline*>(
				"CinemaAndAutomationStudio.MultiElementLensGpu" );
		}
		if ( auto* existing = multiElementLensGpu(); existing != nullptr ) {
			return studioOk<engine::camera::cinema_frontier::MultiElementLensPipeline*>( existing );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::camera::cinema_frontier::MultiElementLensOpticsConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::camera::cinema_frontier::MultiElementLensPipeline*>(
				"CinemaAndAutomationStudio.MultiElementLensGpu", std::move( cfgRes ).error() );
		}
		auto gpu = std::make_shared<engine::camera::cinema_frontier::MultiElementLensPipeline>();
		std::string err{};
		if ( !gpu->initialize( programs, width, height, cfgRes.value().maxGhostPairs, &err ) ) {
			return studioErr<engine::camera::cinema_frontier::MultiElementLensPipeline*>(
				StudioError{ StudioErrorCode::CinemaFailure, "CinemaAndAutomationStudio.MultiElementLensGpu",
							 err.empty() ? "MultiElementLensPipeline::initialize failed" : err, std::nullopt } );
		}
		gpuSlots_[kGpuSlotMultiElementLens] = gpu;
		return studioOk<engine::camera::cinema_frontier::MultiElementLensPipeline*>( gpu.get() );
	}
	[[nodiscard]] bool hasMultiElementLensGpu() const noexcept {
		return gpuSlots_[kGpuSlotMultiElementLens] != nullptr;
	}
	[[nodiscard]] engine::camera::cinema_frontier::MultiElementLensPipeline* multiElementLensGpu() noexcept {
		return static_cast<engine::camera::cinema_frontier::MultiElementLensPipeline*>(
			gpuSlots_[kGpuSlotMultiElementLens].get() );
	}

	[[nodiscard]] StudioResult<engine::camera::cinema_frontier::CinemaSensorAndPrintPipeline*>
	enableCinemaSensorAndPrintGpu( engine::streaming::ResidentPrograms& programs, uint32_t width, uint32_t height ) {
		if ( !initialized_ ) {
			return notInitErr<engine::camera::cinema_frontier::CinemaSensorAndPrintPipeline*>(
				"CinemaAndAutomationStudio.CinemaSensorAndPrintGpu" );
		}
		if ( auto* existing = cinemaSensorAndPrintGpu(); existing != nullptr ) {
			return studioOk<engine::camera::cinema_frontier::CinemaSensorAndPrintPipeline*>( existing );
		}
		auto gpu = std::make_shared<engine::camera::cinema_frontier::CinemaSensorAndPrintPipeline>();
		std::string err{};
		if ( !gpu->initialize( programs, width, height, &err ) ) {
			return studioErr<engine::camera::cinema_frontier::CinemaSensorAndPrintPipeline*>(
				StudioError{ StudioErrorCode::CinemaFailure, "CinemaAndAutomationStudio.CinemaSensorAndPrintGpu",
							 err.empty() ? "CinemaSensorAndPrintPipeline::initialize failed" : err, std::nullopt } );
		}
		gpuSlots_[kGpuSlotCinemaSensorAndPrint] = gpu;
		return studioOk<engine::camera::cinema_frontier::CinemaSensorAndPrintPipeline*>( gpu.get() );
	}
	[[nodiscard]] bool hasCinemaSensorAndPrintGpu() const noexcept {
		return gpuSlots_[kGpuSlotCinemaSensorAndPrint] != nullptr;
	}
	[[nodiscard]] engine::camera::cinema_frontier::CinemaSensorAndPrintPipeline*
	cinemaSensorAndPrintGpu() noexcept {
		return static_cast<engine::camera::cinema_frontier::CinemaSensorAndPrintPipeline*>(
			gpuSlots_[kGpuSlotCinemaSensorAndPrint].get() );
	}

	[[nodiscard]] StudioResult<engine::render::lighting::cinema_frontier::MasterGafferAndDiGpuEngine*>
	enableMasterGafferGpu( id<MTLDevice> device, id<MTLCommandQueue> queue, id<MTLLibrary> library ) {
		if ( !initialized_ ) {
			return notInitErr<engine::render::lighting::cinema_frontier::MasterGafferAndDiGpuEngine*>(
				"CinemaAndAutomationStudio.MasterGafferGpu" );
		}
		if ( auto* existing = masterGafferGpu(); existing != nullptr ) {
			return studioOk<engine::render::lighting::cinema_frontier::MasterGafferAndDiGpuEngine*>( existing );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::render::lighting::cinema_frontier::MasterGafferAndDiConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::render::lighting::cinema_frontier::MasterGafferAndDiGpuEngine*>(
				"CinemaAndAutomationStudio.MasterGafferGpu", std::move( cfgRes ).error() );
		}
		try {
			auto gpu = std::make_shared<engine::render::lighting::cinema_frontier::MasterGafferAndDiGpuEngine>();
			gpu->init( device, queue, library, cfgRes.value() );
			gpuSlots_[kGpuSlotMasterGaffer] = gpu;
			return studioOk<engine::render::lighting::cinema_frontier::MasterGafferAndDiGpuEngine*>( gpu.get() );
		} catch ( const std::exception& ex ) {
			return studioErr<engine::render::lighting::cinema_frontier::MasterGafferAndDiGpuEngine*>(
				StudioError{ StudioErrorCode::CinemaFailure, "CinemaAndAutomationStudio.MasterGafferGpu",
							 ex.what(), std::nullopt } );
		}
	}
	[[nodiscard]] bool hasMasterGafferGpu() const noexcept { return gpuSlots_[kGpuSlotMasterGaffer] != nullptr; }
	[[nodiscard]] engine::render::lighting::cinema_frontier::MasterGafferAndDiGpuEngine* masterGafferGpu() noexcept {
		return static_cast<engine::render::lighting::cinema_frontier::MasterGafferAndDiGpuEngine*>(
			gpuSlots_[kGpuSlotMasterGaffer].get() );
	}

	[[nodiscard]] StudioResult<engine::render::lighting::cinema_frontier::CinematicLightShapingEngine*>
	enableCinematicLightShapingGpu( id<MTLDevice> device, id<MTLLibrary> library ) {
		if ( !initialized_ ) {
			return notInitErr<engine::render::lighting::cinema_frontier::CinematicLightShapingEngine*>(
				"CinemaAndAutomationStudio.CinematicLightShapingGpu" );
		}
		if ( auto* existing = cinematicLightShapingGpu(); existing != nullptr ) {
			return studioOk<engine::render::lighting::cinema_frontier::CinematicLightShapingEngine*>( existing );
		}
		auto cfgRes = engine::core::loadConfig<
			engine::render::lighting::cinema_frontier::CinematicLightShapingConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::render::lighting::cinema_frontier::CinematicLightShapingEngine*>(
				"CinemaAndAutomationStudio.CinematicLightShapingGpu", std::move( cfgRes ).error() );
		}
		auto gpu = std::make_shared<engine::render::lighting::cinema_frontier::CinematicLightShapingEngine>();
		std::string err{};
		if ( !gpu->initialize( device, library, cfgRes.value(), &err ) ) {
			return studioErr<engine::render::lighting::cinema_frontier::CinematicLightShapingEngine*>(
				StudioError{ StudioErrorCode::CinemaFailure, "CinemaAndAutomationStudio.CinematicLightShapingGpu",
							 err.empty() ? "CinematicLightShapingEngine::initialize failed" : err, std::nullopt } );
		}
		gpuSlots_[kGpuSlotCinematicLightShaping] = gpu;
		return studioOk<engine::render::lighting::cinema_frontier::CinematicLightShapingEngine*>( gpu.get() );
	}
	[[nodiscard]] bool hasCinematicLightShapingGpu() const noexcept {
		return gpuSlots_[kGpuSlotCinematicLightShaping] != nullptr;
	}
	[[nodiscard]] engine::render::lighting::cinema_frontier::CinematicLightShapingEngine*
	cinematicLightShapingGpu() noexcept {
		return static_cast<engine::render::lighting::cinema_frontier::CinematicLightShapingEngine*>(
			gpuSlots_[kGpuSlotCinematicLightShaping].get() );
	}

	[[nodiscard]] StudioResult<engine::render::lighting::cinema_frontier::HeroLookDevOpticsEngine*>
	enableHeroLookDevOpticsGpu( id<MTLDevice> device, id<MTLLibrary> library ) {
		if ( !initialized_ ) {
			return notInitErr<engine::render::lighting::cinema_frontier::HeroLookDevOpticsEngine*>(
				"CinemaAndAutomationStudio.HeroLookDevOpticsGpu" );
		}
		if ( auto* existing = heroLookDevOpticsGpu(); existing != nullptr ) {
			return studioOk<engine::render::lighting::cinema_frontier::HeroLookDevOpticsEngine*>( existing );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::render::lighting::cinema_frontier::HeroLookDevOpticsConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::render::lighting::cinema_frontier::HeroLookDevOpticsEngine*>(
				"CinemaAndAutomationStudio.HeroLookDevOpticsGpu", std::move( cfgRes ).error() );
		}
		auto gpu = std::make_shared<engine::render::lighting::cinema_frontier::HeroLookDevOpticsEngine>();
		std::string err{};
		if ( !gpu->initialize( device, library, cfgRes.value(), &err ) ) {
			return studioErr<engine::render::lighting::cinema_frontier::HeroLookDevOpticsEngine*>(
				StudioError{ StudioErrorCode::CinemaFailure, "CinemaAndAutomationStudio.HeroLookDevOpticsGpu",
							 err.empty() ? "HeroLookDevOpticsEngine::initialize failed" : err, std::nullopt } );
		}
		gpuSlots_[kGpuSlotHeroLookDevOptics] = gpu;
		return studioOk<engine::render::lighting::cinema_frontier::HeroLookDevOpticsEngine*>( gpu.get() );
	}
	[[nodiscard]] bool hasHeroLookDevOpticsGpu() const noexcept {
		return gpuSlots_[kGpuSlotHeroLookDevOptics] != nullptr;
	}
	[[nodiscard]] engine::render::lighting::cinema_frontier::HeroLookDevOpticsEngine*
	heroLookDevOpticsGpu() noexcept {
		return static_cast<engine::render::lighting::cinema_frontier::HeroLookDevOpticsEngine*>(
			gpuSlots_[kGpuSlotHeroLookDevOptics].get() );
	}

	[[nodiscard]] StudioResult<engine::render::lighting::cinema_frontier::StageCraftLedVolumeEngine*>
	enableStageCraftGpu( id<MTLDevice> device, id<MTLLibrary> library ) {
		if ( !initialized_ ) {
			return notInitErr<engine::render::lighting::cinema_frontier::StageCraftLedVolumeEngine*>(
				"CinemaAndAutomationStudio.StageCraftGpu" );
		}
		if ( auto* existing = stageCraftGpu(); existing != nullptr ) {
			return studioOk<engine::render::lighting::cinema_frontier::StageCraftLedVolumeEngine*>( existing );
		}
		auto cfgRes =
			engine::core::loadConfig<engine::render::lighting::cinema_frontier::StageCraftLedVolumeConfig>( *registry_ );
		if ( !cfgRes ) {
			return studioConfigErr<engine::render::lighting::cinema_frontier::StageCraftLedVolumeEngine*>(
				"CinemaAndAutomationStudio.StageCraftGpu", std::move( cfgRes ).error() );
		}
		auto gpu = std::make_shared<engine::render::lighting::cinema_frontier::StageCraftLedVolumeEngine>();
		std::string err{};
		if ( !gpu->initialize( device, library, cfgRes.value(), &err ) ) {
			return studioErr<engine::render::lighting::cinema_frontier::StageCraftLedVolumeEngine*>(
				StudioError{ StudioErrorCode::CinemaFailure, "CinemaAndAutomationStudio.StageCraftGpu",
							 err.empty() ? "StageCraftLedVolumeEngine::initialize failed" : err, std::nullopt } );
		}
		gpuSlots_[kGpuSlotStageCraft] = gpu;
		return studioOk<engine::render::lighting::cinema_frontier::StageCraftLedVolumeEngine*>( gpu.get() );
	}
	[[nodiscard]] bool hasStageCraftGpu() const noexcept { return gpuSlots_[kGpuSlotStageCraft] != nullptr; }
	[[nodiscard]] engine::render::lighting::cinema_frontier::StageCraftLedVolumeEngine* stageCraftGpu() noexcept {
		return static_cast<engine::render::lighting::cinema_frontier::StageCraftLedVolumeEngine*>(
			gpuSlots_[kGpuSlotStageCraft].get() );
	}
#endif // defined(__OBJC__) && defined(__APPLE__)

	// ------------------------------------------------------------------------
	// Fluent Director Recipes & Show-Control Commands
	// ------------------------------------------------------------------------
	[[nodiscard]] ShotComposer composeShot() noexcept { return ShotComposer( *this ); }

	void setSafetyProfile( const engine::core::automation::SafetyGovernorProfile& profile ) noexcept {
		safetyProfile_ = sanitizeSafetyProfile( profile );
		if ( universalAutomation_ != nullptr ) {
			universalAutomation_->setSafetyProfile( safetyProfile_ );
		}
	}

	[[nodiscard]] const engine::core::automation::SafetyGovernorProfile& safetyProfile() const noexcept {
		return safetyProfile_;
	}

	[[nodiscard]] StudioResult<engine::fx::Unit> triggerMasterCue( uint32_t cueId ) {
		if ( !initialized_ ) {
			return notInitErr<engine::fx::Unit>( "CinemaAndAutomationStudio.triggerMasterCue" );
		}
		if ( cueId == 0u ) {
			return studioErr<engine::fx::Unit>(
				StudioError{ StudioErrorCode::InvalidArgument, "CinemaAndAutomationStudio.triggerMasterCue",
							 "cueId must be non-zero", std::nullopt } );
		}
		if ( universalAutomation_ == nullptr ) {
			return studioErr<engine::fx::Unit>(
				StudioError{ StudioErrorCode::AutomationFailure, "CinemaAndAutomationStudio.triggerMasterCue",
							 "UniversalAutomationDirector is not enabled; call enableUniversalAutomation() first",
							 std::nullopt } );
		}
		if ( !universalAutomation_->triggerMasterCue( cueId ) ) {
			return studioErr<engine::fx::Unit>(
				StudioError{ StudioErrorCode::AutomationFailure, "CinemaAndAutomationStudio.triggerMasterCue",
							 "MasterCue ID " + std::to_string( cueId ) + " not registered or automation disabled",
							 std::nullopt } );
		}
		if ( lightingTracks_ != nullptr ) {
			(void)lightingTracks_->goDmxCue( cueId );
		}
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] StudioResult<DmxLiveLinkSyncReport>
	syncDmxToLiveLink( engine::cinematics::vp::DmxProtocolKind protocol =
						   engine::cinematics::vp::DmxProtocolKind::SacnE131,
					   uint16_t universeOverride = 0u ) {
		if ( !initialized_ ) {
			return notInitErr<DmxLiveLinkSyncReport>( "CinemaAndAutomationStudio.syncDmxToLiveLink" );
		}
		if ( liveLink_ == nullptr || !liveLink_->isEnabled() ) {
			return studioErr<DmxLiveLinkSyncReport>(
				StudioError{ StudioErrorCode::CinemaFailure, "CinemaAndAutomationStudio.syncDmxToLiveLink",
							 "LiveLink / VirtualProductionHub is not enabled; call enableLiveLink() first",
							 std::nullopt } );
		}

		const uint16_t targetUniverse = ( universeOverride > 0u ) ? universeOverride : cfg_.defaultDmxUniverse;
		DmxLiveLinkSyncReport report{};
		report.universe = targetUniverse;
		report.protocol = protocol;

		// Prefer evaluated LightingTrackAndAutomation rigs when present; otherwise synthesize from MasterGaffer/Studio state.
		uint32_t synced = 0u;
		if ( lightingTracks_ != nullptr && lightingTracks_->rigCount() > 0u ) {
			const auto states = lightingTracks_->evaluatedRigStates();
			report.sourceRigCount = static_cast<uint32_t>( states.size() );
			synced += liveLink_->syncRigStatesToDmx( states );
		}

		// Mirror MasterGaffer / Studio key-fill-rim + moving head fixture states cleanly with safety-governed strobe!
		std::array<engine::render::lighting::tracks::AutomatedLightRigState, 4> synthStates{};
		const float safeStrobeHz =
			std::clamp( lastResolvedStrobeHz_, 0.0f, safetyProfile_.maxFlashesPerSec );
		const float keyDim = std::clamp( lastKeyDimmer01_, 0.0f, 1.0f );
		const float fillDim = std::clamp( lastFillDimmer01_, 0.0f, 1.0f );
		const float rimDim = std::clamp( lastRimDimmer01_, 0.0f, 1.0f );

		synthStates[0].rigId = kDefaultKeyRigId;
		synthStates[0].enabled = true;
		synthStates[0].dimmerCommand01 = keyDim;
		synthStates[0].colorTemperatureK = lastResolvedCctK_;
		synthStates[0].gelTintRgb = simd_make_float3( 1.0f, 0.96f, 0.90f );
		synthStates[0].spotOuterConeDeg = 35.0f;
		synthStates[0].strobeRateHz = safeStrobeHz;

		synthStates[1].rigId = kDefaultFillRigId;
		synthStates[1].enabled = true;
		synthStates[1].dimmerCommand01 = fillDim;
		synthStates[1].colorTemperatureK = lastResolvedCctK_;
		synthStates[1].gelTintRgb = simd_make_float3( 0.92f, 0.95f, 1.0f );
		synthStates[1].spotOuterConeDeg = 55.0f;
		synthStates[1].strobeRateHz = 0.0f;

		synthStates[2].rigId = kDefaultRimRigId;
		synthStates[2].enabled = true;
		synthStates[2].dimmerCommand01 = rimDim;
		synthStates[2].colorTemperatureK = std::clamp( lastResolvedCctK_ + 600.0f, 2000.0f, 10000.0f );
		synthStates[2].gelTintRgb = simd_make_float3( 0.88f, 0.94f, 1.0f );
		synthStates[2].spotOuterConeDeg = 28.0f;
		synthStates[2].strobeRateHz = 0.0f;

		synthStates[3].rigId = kDefaultMovingHeadRigId;
		synthStates[3].enabled = true;
		if ( masterGaffer_ != nullptr && !masterGaffer_->movingHeads().empty() ) {
			const auto& mh = masterGaffer_->movingHeads()[0];
			synthStates[3].dimmerCommand01 = std::clamp( mh.dimmer01, 0.0f, 1.0f );
			synthStates[3].spotOuterConeDeg =
				std::clamp( mh.zoomAngleRad * ( 180.0f / 3.14159265f ), 10.0f, 70.0f );
			synthStates[3].strobeRateHz =
				std::clamp( mh.strobeHz, 0.0f, safetyProfile_.maxFlashesPerSec );
		} else {
			synthStates[3].dimmerCommand01 = keyDim * 0.75f;
			synthStates[3].spotOuterConeDeg = 28.0f;
			synthStates[3].strobeRateHz = safeStrobeHz;
		}
		synthStates[3].colorTemperatureK = lastResolvedCctK_;
		synthStates[3].gelTintRgb = simd_make_float3( 1.0f, 1.0f, 1.0f );

		const uint32_t synthSynced = liveLink_->syncRigStatesToDmx( synthStates );
		synced += synthSynced;
		if ( report.sourceRigCount == 0u ) {
			report.sourceRigCount = static_cast<uint32_t>( synthStates.size() );
		}
		report.fixturesSynced = synced;

		if ( const auto* univ = liveLink_->findUniverse( targetUniverse ); univ != nullptr ) {
			report.keyDimmerDmxByte = univ->channel1Based( uint16_t( 1u ) );
			report.strobeDmxByte = univ->channel1Based( uint16_t( 23u ) ); // Moving head ch 16 + offset 7 = ch 23
			std::array<uint8_t, 680> wireBuf{};
			size_t bytesWritten = 0u;
			report.packetStatus =
				liveLink_->emitUniversePacket( targetUniverse, protocol, wireBuf, bytesWritten );
			report.encodedPacketBytes = bytesWritten;
			report.packetValid =
				( report.packetStatus == engine::cinematics::vp::DmxPacketStatus::Ok && bytesWritten > 0u );
		}

		return studioOk<DmxLiveLinkSyncReport>( report );
	}

	// Non-Bypassable WCAG 2.3.1 / ITU-R BT.1702 Photosensitive Flash & Reduced-Motion Safety Governor
	[[nodiscard]] StudioResult<SafetyEnvelopeOutput>
	evaluateSafetyEnvelope( const SafetyEnvelopeInput& in ) {
		if ( !initialized_ ) {
			return notInitErr<SafetyEnvelopeOutput>( "CinemaAndAutomationStudio.evaluateSafetyEnvelope" );
		}
		if ( !std::isfinite( in.simTimeSec ) || !std::isfinite( in.requestedStrobeRateHz ) ||
			 !std::isfinite( in.proposedCompositeLuminance01 ) || !std::isfinite( in.requestedDutchRollDeg ) ||
			 !std::isfinite( in.requestedFovWarpFactor ) || !std::isfinite( in.requestedTrauma01 ) ||
			 !std::isfinite( in.requestedAudioPeakSplDb ) ) {
			return studioErr<SafetyEnvelopeOutput>(
				StudioError{ StudioErrorCode::InvalidArgument, "CinemaAndAutomationStudio.evaluateSafetyEnvelope",
							 "SafetyEnvelopeInput fields must all be finite", std::nullopt } );
		}

		SafetyEnvelopeOutput out{};

		// 1. Hard strobe frequency clamp (<= safetyProfile_.maxFlashesPerSec <= 3.0 Hz)
		const float hardMaxHz = std::clamp( safetyProfile_.maxFlashesPerSec, 0.5f, 3.0f );
		const float reqStrobe = std::max( in.requestedStrobeRateHz, 0.0f );
		out.governedStrobeRateHz = std::min( reqStrobe, hardMaxHz );
		out.strobeRateClamped = ( reqStrobe > hardMaxHz + 1e-5f );

		// 2. Rolling 1.0-second opposing luminance flash-pair limiter (WCAG 2.3.1 / ITU-R BT.1702)
		const double nowT = std::max( in.simTimeSec, 0.0 );
		const float proposedLum = std::clamp( in.proposedCompositeLuminance01, 0.0f, 1.0f );
		const float deltaThresh = std::clamp( safetyProfile_.flashLuminanceDeltaThreshold, 0.02f, 0.5f );
		const uint32_t maxFlashesInWindow =
			static_cast<uint32_t>( std::max( 1.0f, std::floor( hardMaxHz + 1e-4f ) ) );

		// Count flashes within [nowT - 1.0, nowT]
		uint32_t rollingCount = 0u;
		for ( uint32_t i = 0u; i < safetyFlash_.ringCount; ++i ) {
			const double dtAgo = nowT - safetyFlash_.flashTimestampsSec[i];
			if ( dtAgo >= -1e-6 && dtAgo <= 1.0 ) {
				++rollingCount;
			}
		}

		float finalLum = proposedLum;
		if ( safetyFlash_.initialized == 0u ) {
			safetyFlash_.initialized = 1u;
			safetyFlash_.prevCompositeLum01 = proposedLum;
			safetyFlash_.lastSafeLum01 = proposedLum;
			safetyFlash_.prevDeltaSign = 0;
		} else {
			const float delta = proposedLum - safetyFlash_.prevCompositeLum01;
			const float absDelta = std::fabs( delta );
			if ( absDelta >= deltaThresh ) {
				const int8_t curSign = ( delta > 0.0f ) ? int8_t( 1 ) : int8_t( -1 );
				const bool isOpposingTransition =
					( safetyFlash_.prevDeltaSign != 0 && curSign != safetyFlash_.prevDeltaSign );
				if ( isOpposingTransition ) {
					if ( rollingCount >= maxFlashesInWindow ) {
						// Suppress flash transition past the 3 flashes/sec WCAG budget!
						const float maxSafeStep = deltaThresh * 0.45f;
						finalLum = std::clamp(
							safetyFlash_.prevCompositeLum01 +
								static_cast<float>( curSign ) * maxSafeStep,
							0.0f, 1.0f );
						out.luminanceFlashClamped = true;
						++safetyFlash_.flashesSuppressedTotal;
					} else {
						// Record this permitted flash transition into the rolling ring
						const uint32_t slot = safetyFlash_.ringHead;
						safetyFlash_.flashTimestampsSec[slot] = nowT;
						safetyFlash_.ringHead =
							( slot + 1u ) % engine::core::automation::kMaxSafetyFlashTimestamps;
						if ( safetyFlash_.ringCount < engine::core::automation::kMaxSafetyFlashTimestamps ) {
							++safetyFlash_.ringCount;
						}
						++rollingCount;
						safetyFlash_.prevDeltaSign = curSign;
					}
				} else {
					safetyFlash_.prevDeltaSign = curSign;
				}
			}
			safetyFlash_.prevCompositeLum01 = finalLum;
			safetyFlash_.lastSafeLum01 = finalLum;
		}
		out.governedCompositeLuminance01 = finalLum;
		out.flashesInRolling1Sec = rollingCount;
		out.flashesSuppressedTotal = safetyFlash_.flashesSuppressedTotal;

		// 3. Reduced-motion accessibility governor (Dutch roll, FOV warp, handheld trauma)
		out.governedDutchRollDeg = in.requestedDutchRollDeg;
		out.governedFovWarpFactor = in.requestedFovWarpFactor;
		out.governedTrauma01 = std::max( in.requestedTrauma01, 0.0f );
		if ( safetyProfile_.reducedMotionEnabled != 0u ) {
			const float maxRoll = std::max( safetyProfile_.reducedMotionMaxDutchRollDeg, 0.0f );
			const float clampedRoll = std::clamp( out.governedDutchRollDeg, -maxRoll, maxRoll );
			if ( std::fabs( clampedRoll - out.governedDutchRollDeg ) > 1e-5f ) {
				out.governedDutchRollDeg = clampedRoll;
				out.reducedMotionClamped = true;
			}
			const float maxWarpDelta = std::max( safetyProfile_.reducedMotionMaxFovWarpDelta, 0.0f );
			const float clampedWarp =
				std::clamp( out.governedFovWarpFactor, 1.0f - maxWarpDelta, 1.0f + maxWarpDelta );
			if ( std::fabs( clampedWarp - out.governedFovWarpFactor ) > 1e-5f ) {
				out.governedFovWarpFactor = clampedWarp;
				out.reducedMotionClamped = true;
			}
			const float maxTrauma = std::max( safetyProfile_.reducedMotionMaxTrauma01, 0.0f );
			if ( out.governedTrauma01 > maxTrauma + 1e-5f ) {
				out.governedTrauma01 = maxTrauma;
				out.reducedMotionClamped = true;
			}
		}

		// 4. Audio peak SPL hearing-safety ceiling
		const float maxSpl = std::clamp( safetyProfile_.maxAudioPeakSplDb, 60.0f, 105.0f );
		out.governedAudioPeakSplDb = std::min( in.requestedAudioPeakSplDb, maxSpl );
		out.audioSplClamped = ( in.requestedAudioPeakSplDb > maxSpl + 1e-4f );

		out.compliant = ( out.governedStrobeRateHz <= 3.0f + 1e-4f ) &&
						( out.flashesInRolling1Sec <= maxFlashesInWindow ) &&
						( out.governedAudioPeakSplDb <= maxSpl + 1e-3f );
		return studioOk<SafetyEnvelopeOutput>( out );
	}

	// ------------------------------------------------------------------------
	// Unified End-to-End Director Frame Pipeline
	//   1. LiveLink genlock / Audio-to-FACS + PhysicalFieldBus blast/wind/rain
	//   2. Predictive MPC / STL / Arbitration / Intent + 4-Pillar UniversalAutomation
	//   3. AutonomousDirector Multi-Cam + Grammar + Tracks/Controller/Rig
	//   4. WaveOptics Lenses & Photochemical Sensor
	//   5. MasterGaffer Portrait / Grip / DI Color & Scopes + StageCraft + LiveLink DMX
	//   6. Non-Bypassable WCAG 2.3.1 / ITU-R BT.1702 Safety Governor
	// ------------------------------------------------------------------------
	[[nodiscard]] StudioResult<CinemaFrameOutput>
	evaluateFrame( engine::units::Seconds dt, const CinemaFrameInput& in ) {
		if ( !initialized_ ) {
			return notInitErr<CinemaFrameOutput>( "CinemaAndAutomationStudio.evaluateFrame" );
		}
		const float dtSec = dt.value();
		if ( !std::isfinite( dtSec ) || dtSec < 0.0f || dtSec > 1.0f ) {
			return studioErr<CinemaFrameOutput>(
				StudioError{ StudioErrorCode::InvalidArgument, "CinemaAndAutomationStudio.evaluateFrame",
							 "dt must be finite and in [0.0, 1.0] seconds", std::nullopt } );
		}

		simTimeSec_ += static_cast<double>( dtSec );
		const uint32_t frameIdx = ( in.frameIndex > 0u ) ? in.frameIndex : ++frameCounter_;
		const float viewportAspect =
			( std::isfinite( in.viewportAspect ) && in.viewportAspect > 0.1f ) ? in.viewportAspect
																			  : cfg_.defaultViewportAspect;

		CinemaFrameOutput out{};
		out.frameIndex = frameIdx;
		out.simTimeSec = simTimeSec_;

		// ====================================================================
		// STAGE 1: LiveLink Genlock / Audio-to-FACS + PhysicalFieldBus Telemetry
		// ====================================================================
		float effectiveSpeechRms = std::clamp( in.speechRms01, 0.0f, 1.0f );
		if ( liveLink_ != nullptr && liveLink_->isEnabled() ) {
			const double houseSyncSec = ( in.houseSyncTimeSec >= 0.0 ) ? in.houseSyncTimeSec : simTimeSec_;
			out.genlockValid = liveLink_->stepGenlock( houseSyncSec, out.genlock );
			if ( !in.audioPcmBlock.empty() && in.audioSampleRateHz > 100.0f ) {
				out.audioFacsValid = liveLink_->ingestAudioBlock( in.audioSubjectId, in.audioPcmBlock,
																  in.audioSampleRateHz, &out.audioFacs );
				if ( out.audioFacsValid ) {
					effectiveSpeechRms =
						std::clamp( std::max( effectiveSpeechRms, out.audioFacs.broadbandRms ), 0.0f, 1.0f );
				}
			}
		}
		out.effectiveSpeechRms01 = effectiveSpeechRms;

		float blastPa = std::max( in.blastOverpressurePa, 0.0f );
		simd_float3 blastDir = in.blastImpulseDir;
		float windSpeedMps = std::max( in.windSpeedMps, 0.0f );
		float rainRateMmHr = std::max( in.rainRateMmHr, 0.0f );
		float humidity01 = 0.45f;
		float heatFluxWm2 = 0.0f;

		if ( fieldBus_ != nullptr && fieldBus_->isInitialized() ) {
			out.fieldBusSampled = true;
			const simd_float3 camPosRaw = in.cameraPosM.raw();
			const auto vpSample = fieldBus_->velocityPressure().sampleVelocityPressure( camPosRaw );
			const float sampleWind =
				std::sqrt( vpSample.velX * vpSample.velX + vpSample.velY * vpSample.velY +
						   vpSample.velZ * vpSample.velZ );
			windSpeedMps = std::max( windSpeedMps, sampleWind );
			blastPa = std::max( blastPa, std::max( vpSample.overpressurePa, 0.0f ) );

			const auto impulses = fieldBus_->velocityPressure().drainPressureImpulses();
			for ( const auto& imp : impulses ) {
				if ( std::isfinite( imp.overpressurePa ) && imp.overpressurePa > blastPa ) {
					blastPa = imp.overpressurePa;
					blastDir = simd_make_float3( imp.impulseDirX, imp.impulseDirY, imp.impulseDirZ );
				}
			}

			const auto therm = fieldBus_->thermalPhase().sampleThermal( camPosRaw );
			windSpeedMps = std::max( windSpeedMps, std::max( therm.ambientWindMps, 0.0f ) );
			rainRateMmHr = std::max( rainRateMmHr, std::max( therm.rainRateMmHr, 0.0f ) );
			humidity01 = std::clamp( therm.relativeHumidity01, 0.0f, 1.0f );
			heatFluxWm2 = std::max( therm.heatFluxWm2, 0.0f );
		}
		out.sampledWindSpeedMps = windSpeedMps;
		out.sampledBlastOverpressurePa = blastPa;
		out.sampledRainRateMmHr = rainRateMmHr;

		// ====================================================================
		// STAGE 2: Predictive Automation (Intent / STL / MPC / Arbitration) +
		//          4-Pillar UniversalAutomationDirector
		// ====================================================================
		const bool hasFrameIntent = !in.directorIntent.empty();
		const ParsedDirectorIntent parsedIntent =
			hasFrameIntent ? parseDirectorIntent( in.directorIntent )
						   : ( activeRecipe_.hasIntent ? parseDirectorIntent( activeRecipe_.intentLabel )
													   : ParsedDirectorIntent{} );
		const bool intentActive = hasFrameIntent || activeRecipe_.hasIntent;

		float targetFocusM = activeRecipe_.focusDistanceM;
		float targetFocalMm = activeRecipe_.focalLengthMm;
		float targetApertureT = activeRecipe_.apertureTStop;
		float targetExposureEv = activeRecipe_.exposureBiasEv;
		float targetKeyToFill = activeRecipe_.keyToFillRatio;
		float targetCctK = activeRecipe_.colorTempKelvin;
		float targetKeyDimmer = 1.0f;
		float targetFillDimmer = 1.0f / std::max( targetKeyToFill, 1.05f );
		float targetRimDimmer = 0.55f;
		float targetStrobeHz = std::max( in.requestedStrobeRateHz, 0.0f );
		float targetDutchRollDeg =
			activeRecipe_.hasExplicitDutchRoll ? activeRecipe_.dutchRollDeg : in.requestedDutchRollDeg;
		float targetFovWarp = in.requestedFovWarpFactor;
		float targetTrauma01 =
			std::clamp( std::max( in.requestedTrauma01, intentActive ? parsedIntent.suggestedTraumaBias01 : 0.0f ),
						0.0f, 2.0f );
		float targetHalation01 = intentActive ? parsedIntent.suggestedHalation01 : 0.12f;
		float targetGrain01 = intentActive ? parsedIntent.suggestedGrain01 : 0.16f;
		float targetAudioSplDb = in.audioPeakSplDb;
		auto portraitStyle = activeRecipe_.hasExplicitPortraitStyle
								 ? activeRecipe_.portraitStyle
								 : ( intentActive ? parsedIntent.portraitStyle
												  : engine::render::lighting::cinema_frontier::kPortraitRembrandt );
		auto operatorRig = activeRecipe_.hasExplicitOperatorRig
							   ? activeRecipe_.operatorRig
							   : ( intentActive ? parsedIntent.operatorRig
												: engine::cinematics::cinema_frontier::kRigSteadicamIsoElastic );

		const float effectiveTension01 =
			std::clamp( std::max( in.targetTension01, intentActive ? parsedIntent.tensionBias01 : 0.0f ),
						0.0f, 1.0f );

		if ( predictiveAutomation_ != nullptr && predictiveAutomation_->isEnabled() ) {
			// 2A. Semantic Director Intent Macro Expansion
			if ( intentActive ) {
				engine::core::automation::DirectorIntentRequest ireq{};
				ireq.preset = hasFrameIntent ? parsedIntent.preset : activeRecipe_.intentPreset;
				ireq.applyLeafOverrides = 1u;
				ireq.intensity01 =
					hasFrameIntent ? std::clamp( in.directorIntentIntensity01, 0.0f, 1.0f )
								   : std::clamp( activeRecipe_.intentIntensity01, 0.0f, 1.0f );
				ireq.blendDurationSec = 0.75f;
				out.intentResult = predictiveAutomation_->expandDirectorIntentInternal( ireq );
				out.intentExpanded = ( out.intentResult.deterministicValid != 0u );

				const auto bindings =
					predictiveAutomation_->lastExpandedIntentBindings( out.intentResult.bindingCount );
				for ( const auto& b : bindings ) {
					if ( b.isExtendedTarget != 0u ) {
						continue;
					}
					switch ( b.targetParam ) {
						case engine::core::automation::AutomationParamId::CameraFocalLengthMm:
							if ( !activeRecipe_.hasExplicitFocal ) {
								targetFocalMm = b.resolvedValue;
							}
							break;
						case engine::core::automation::AutomationParamId::CameraApertureFStop:
							if ( !activeRecipe_.hasExplicitAperture ) {
								targetApertureT = b.resolvedValue;
							}
							break;
						case engine::core::automation::AutomationParamId::CameraExposureBiasEv:
							if ( !activeRecipe_.hasExplicitExposure ) {
								targetExposureEv = b.resolvedValue;
							}
							break;
						case engine::core::automation::AutomationParamId::CameraHandheldTrauma01:
							targetTrauma01 = std::max( targetTrauma01, b.resolvedValue );
							break;
						case engine::core::automation::AutomationParamId::LightingKeyDimmer01:
							targetKeyDimmer = b.resolvedValue;
							break;
						case engine::core::automation::AutomationParamId::LightingFillDimmer01:
							targetFillDimmer = b.resolvedValue;
							break;
						case engine::core::automation::AutomationParamId::LightingRimDimmer01:
							targetRimDimmer = b.resolvedValue;
							break;
						case engine::core::automation::AutomationParamId::LightingCctKelvin:
							if ( !activeRecipe_.hasExplicitColorTemp ) {
								targetCctK = b.resolvedValue;
							}
							break;
						case engine::core::automation::AutomationParamId::LightingStrobeRateHz:
							targetStrobeHz = std::max( targetStrobeHz, b.resolvedValue );
							break;
						case engine::core::automation::AutomationParamId::CinemaHalation01:
							targetHalation01 = b.resolvedValue;
							break;
						case engine::core::automation::AutomationParamId::CinemaFilmGrain01:
							targetGrain01 = b.resolvedValue;
							break;
						default:
							break;
					}
				}
				if ( !activeRecipe_.hasExplicitKeyToFill && targetFillDimmer > 1e-3f &&
					 targetKeyDimmer > targetFillDimmer ) {
					targetKeyToFill = std::clamp( targetKeyDimmer / targetFillDimmer, 1.05f, 32.0f );
				}
			}

			// 2B. Online STL Formal Specification Monitors
			const std::array<float, 4> stlSignals{ { blastPa, effectiveTension01, effectiveSpeechRms,
													 rainRateMmHr } };
			std::array<engine::core::automation::StlEvalResult, 16> stlResults{};
			out.stlMonitorsEvaluated =
				predictiveAutomation_->stepStlSample( dtSec, stlSignals, stlResults );
			for ( uint32_t i = 0u; i < out.stlMonitorsEvaluated; ++i ) {
				if ( stlResults[i].triggeredThisStep != 0u ) {
					++out.stlTriggersFired;
					if ( stlResults[i].targetCueId != 0u && universalAutomation_ != nullptr ) {
						(void)universalAutomation_->triggerMasterCue( stlResults[i].targetCueId );
					}
				}
			}

			// 2C. Receding-Horizon MPC Lookahead (Focus, Focal Length, Exposure)
			if ( dtSec > 0.0f ) {
				if ( mpcFocusHandle_ != engine::core::automation::kInvalidAutomationHandle ) {
					const std::array<engine::core::automation::MpcPreviewPoint, 2> pts{ {
						{ 0.0f, targetFocusM, 1.0f, 0u },
						{ 0.25f, targetFocusM, 1.0f, 0u },
					} };
					const auto diag = predictiveAutomation_->stepMpcChannel( mpcFocusHandle_, dtSec, pts );
					if ( diag.valid != 0u && !activeRecipe_.hasExplicitFocus ) {
						targetFocusM = diag.appliedValue;
					}
				}
				if ( mpcFocalHandle_ != engine::core::automation::kInvalidAutomationHandle ) {
					const std::array<engine::core::automation::MpcPreviewPoint, 2> pts{ {
						{ 0.0f, targetFocalMm, 1.0f, 0u },
						{ 0.25f, targetFocalMm, 1.0f, 0u },
					} };
					const auto diag = predictiveAutomation_->stepMpcChannel( mpcFocalHandle_, dtSec, pts );
					if ( diag.valid != 0u && !activeRecipe_.hasExplicitFocal ) {
						targetFocalMm = diag.appliedValue;
					}
				}
				if ( mpcExposureHandle_ != engine::core::automation::kInvalidAutomationHandle ) {
					const std::array<engine::core::automation::MpcPreviewPoint, 2> pts{ {
						{ 0.0f, targetExposureEv, 1.0f, 0u },
						{ 0.25f, targetExposureEv, 1.0f, 0u },
					} };
					const auto diag = predictiveAutomation_->stepMpcChannel( mpcExposureHandle_, dtSec, pts );
					if ( diag.valid != 0u && !activeRecipe_.hasExplicitExposure ) {
						targetExposureEv = diag.appliedValue;
					}
				}
			}

			// 2D. Lexicographic Null-Space Priority Constraint Arbitration (WCAG Tier-0 first!)
			const std::array<engine::core::automation::AutomationParamId, 4> arbChannels{ {
				engine::core::automation::AutomationParamId::LightingStrobeRateHz,
				engine::core::automation::AutomationParamId::AudioMasterPeakSplDb,
				engine::core::automation::AutomationParamId::CameraExposureBiasEv,
				engine::core::automation::AutomationParamId::CameraFocalLengthMm,
			} };
			const std::array<float, 4> arbInit{ { targetStrobeHz, targetAudioSplDb, targetExposureEv,
												  targetFocalMm } };
			std::array<engine::core::automation::ArbitratedChannelResult, 4> arbOut{};
			if ( predictiveAutomation_->solveArbitration( arbChannels, arbInit, arbOut, out.arbitrationReport ) ) {
				out.arbitrationRan = true;
				targetStrobeHz = arbOut[0].resolvedValue;
				targetAudioSplDb = arbOut[1].resolvedValue;
				targetExposureEv = arbOut[2].resolvedValue;
				targetFocalMm = arbOut[3].resolvedValue;
			}
		}

		// 2E. 4-Pillar UniversalAutomationDirector (Location / Event / Temporal / Effect + MasterCues + Blast Fan-out)
		if ( universalAutomation_ != nullptr && universalAutomation_->isEnabled() ) {
			using namespace engine::core::automation;
			universalAutomation_->configureMusicalClock( std::clamp( in.musicalBpm, 20.0f, 360.0f ),
														 static_cast<uint32_t>(
															 std::clamp( in.audioSampleRateHz, 8000.0f, 384000.0f ) ) );

			auto pushRemote = [&]( AutomationParamId param, float value, int32_t priority ) noexcept {
				RemoteShowControlCommand cmd{};
				cmd.kind = RemoteCommandKind::SetParamOverride;
				cmd.blendMode = BlendMode::Override;
				cmd.param = param;
				cmd.priority = priority;
				cmd.value = value;
				(void)universalAutomation_->applyRemoteCommandImmediate( cmd );
			};

			// Priority 60 keeps Show-Control Master Cues (prio 110..135) & Safety Governor (final stage) authoritative!
			pushRemote( AutomationParamId::CameraFocusDistanceM, targetFocusM, 60 );
			pushRemote( AutomationParamId::CameraFocalLengthMm, targetFocalMm, 60 );
			pushRemote( AutomationParamId::CameraApertureFStop, targetApertureT, 60 );
			pushRemote( AutomationParamId::CameraExposureBiasEv, targetExposureEv, 60 );
			pushRemote( AutomationParamId::CameraDutchRollDeg, targetDutchRollDeg, 60 );
			pushRemote( AutomationParamId::CameraFovWarpFactor, targetFovWarp, 60 );
			pushRemote( AutomationParamId::CameraHandheldTrauma01, targetTrauma01, 60 );
			pushRemote( AutomationParamId::LightingKeyDimmer01, targetKeyDimmer, 60 );
			pushRemote( AutomationParamId::LightingFillDimmer01, targetFillDimmer, 60 );
			pushRemote( AutomationParamId::LightingRimDimmer01, targetRimDimmer, 60 );
			pushRemote( AutomationParamId::LightingCctKelvin, targetCctK, 60 );
			pushRemote( AutomationParamId::LightingStrobeRateHz, targetStrobeHz, 60 );
			pushRemote( AutomationParamId::CinemaHalation01, targetHalation01, 60 );
			pushRemote( AutomationParamId::CinemaFilmGrain01, targetGrain01, 60 );
			pushRemote( AutomationParamId::AudioMasterPeakSplDb, targetAudioSplDb, 60 );

			DirectorFrameInput dIn{};
			dIn.dtSec = dtSec;
			dIn.frameIndex = frameIdx;
			const simd_float3 camCm = in.cameraPosM.toCm().raw();
			const simd_float3 subCm = in.subjectPosM.toCm().raw();
			dIn.cameraPosCm = Vec3f{ camCm.x, camCm.y, camCm.z };
			dIn.subjectPosCm = Vec3f{ subCm.x, subCm.y, subCm.z };
			dIn.effects.blastOverpressurePa = blastPa;
			dIn.effects.blastImpulseDir = Vec3f{ blastDir.x, blastDir.y, blastDir.z };
			dIn.effects.wetnessAndFog01 = std::clamp( rainRateMmHr / 25.0f, 0.0f, 1.0f );
			dIn.effects.thermalFireFluxWm2 = heatFluxWm2;
			dIn.effects.audioSplDb = targetAudioSplDb;
			dIn.effects.speechRms01 = effectiveSpeechRms;
			dIn.effects.npcEmotionalArousal01 = effectiveTension01;
			dIn.effects.sceneLuminanceNits = in.sceneLuminanceNits;
			dIn.effects.subjectLuminanceNits = in.subjectLuminanceNits;
			dIn.effects.backgroundLuminanceNits = in.backgroundLuminanceNits;

			const uint32_t attN =
				std::min<uint32_t>( static_cast<uint32_t>( in.actors.size() ), kMaxAttentionCandidates );
			dIn.effects.attentionCandidateCount = attN;
			for ( uint32_t i = 0u; i < attN; ++i ) {
				const auto& a = in.actors[i];
				dIn.effects.attentionCandidates[i] = ActorAttentionSample{
					a.actorId,
					Vec3f{ a.eyePos.x * 100.0f, a.eyePos.y * 100.0f, a.eyePos.z * 100.0f },
					a.speakingWeight01,
					a.threatWeight01,
					1.0f,
				};
			}

			out.automationSummary = universalAutomation_->step( dIn );
			out.universalAutomationRan = ( out.automationSummary.enabled != 0u );
			out.domain1 = universalAutomation_->domain1Output();
			out.domain2 = universalAutomation_->domain2Output();

			targetFocusM = out.domain1.cameraFocusDistanceM;
			targetFocalMm = out.domain1.cameraFocalLengthMm;
			targetApertureT = out.domain1.cameraApertureFStop;
			targetExposureEv = out.domain1.cameraExposureBiasEv;
			targetDutchRollDeg = out.domain1.cameraDutchRollDeg;
			targetFovWarp = out.domain1.cameraFovWarpFactor;
			targetTrauma01 = out.domain1.cameraHandheldTrauma01;
			targetKeyDimmer = out.domain1.lightingKeyDimmer01;
			targetFillDimmer = out.domain1.lightingFillDimmer01;
			targetRimDimmer = out.domain1.lightingRimDimmer01;
			targetCctK = out.domain1.lightingCctKelvin;
			targetStrobeHz = out.domain1.lightingStrobeRateHz;
			targetHalation01 = out.domain2.cinemaHalation01;
			targetGrain01 = out.domain2.cinemaFilmGrain01;
			targetAudioSplDb = universalAutomation_->domain9Output().audioMasterPeakSplDb;
		}

		// ====================================================================
		// STAGE 3: AutonomousDirector Multi-Cam Editorial + Active Camera Rigs
		// ====================================================================
		float resolvedFocusM = std::clamp( targetFocusM, 0.05f, 10000.0f );
		float resolvedFocalMm = std::clamp( targetFocalMm, 8.0f, 600.0f );
		float resolvedApertureT = std::clamp( targetApertureT, 0.7f, 64.0f );
		float resolvedEffFocalMm = resolvedFocalMm;
		simd_float3 activeCamPosM = in.cameraPosM.raw();
		simd_float3 activeCamFwd =
			simd_normalize( in.subjectPosM.raw() - in.cameraPosM.raw() + simd_make_float3( 0.0f, 1e-4f, 0.0f ) );

		if ( autonomousDirector_ != nullptr && autonomousDirector_->isEnabled() ) {
			using namespace engine::cinematics::cinema_frontier;
			const float rollRad = targetDutchRollDeg * kCinemaDegToRad;
			const simd_float3 targetEyeM =
				!in.actors.empty() ? in.actors[0].eyePos : in.subjectPosM.raw();

			// Auto-seed A/B multi-cam setup if caller hasn't registered custom rigs yet.
			if ( !defaultMultiCamSeeded_ && autonomousDirector_->switcher().activeVideoRigId() == 0u ) {
				const auto poseA = CinemaCameraPose::lookAt( in.cameraPosM.raw(), targetEyeM, resolvedFocalMm,
															 36.0f, viewportAspect, resolvedApertureT, rollRad );
				const simd_float3 camBPos =
					in.cameraPosM.raw() + simd_make_float3( 2.2f, 0.8f, 0.15f );
				const auto poseB = CinemaCameraPose::lookAt(
					camBPos, targetEyeM, std::clamp( resolvedFocalMm * 1.45f, 12.0f, 200.0f ), 36.0f,
					viewportAspect, resolvedApertureT, rollRad );
				const uint32_t subjA = !in.actors.empty() ? in.actors[0].actorId : 1u;
				const uint32_t subjB = ( in.actors.size() >= 2u ) ? in.actors[1].actorId : subjA;
				(void)autonomousDirector_->switcher().registerOrUpdateRig( 1u, "CamA_Master", poseA, operatorRig,
																		   subjA );
				(void)autonomousDirector_->switcher().registerOrUpdateRig( 2u, "CamB_Close", poseB, operatorRig,
																		   subjB );
				if ( in.actors.size() >= 2u ) {
					autonomousDirector_->grammarSolver().establishLineOfAction( poseA, in.actors[0], in.actors[1] );
				}
				defaultMultiCamSeeded_ = true;
			} else if ( defaultMultiCamSeeded_ ) {
				const auto poseA = CinemaCameraPose::lookAt( in.cameraPosM.raw(), targetEyeM, resolvedFocalMm,
															 36.0f, viewportAspect, resolvedApertureT, rollRad );
				(void)autonomousDirector_->switcher().updateRigPose( 1u, poseA );
			}

			AutonomousDirectorFrameInput adIn{};
			adIn.dtSec = dtSec;
			adIn.viewportAspect = viewportAspect;
			adIn.actors = in.actors;
			adIn.activeOperatorRig = operatorRig;
			adIn.operatorRigInput.breathStress01 =
				std::clamp( targetTrauma01 + effectiveTension01 * 0.35f, 0.0f, 1.0f );
			adIn.operatorRigInput.footstepImpulse = std::clamp( blastPa / 2000.0f, 0.0f, 3.0f );
			adIn.operatorRigInput.groundRoughness01 = std::clamp( windSpeedMps / 25.0f, 0.0f, 1.0f );
			adIn.switcherInput.dtSec = dtSec;
			adIn.switcherInput.actionVelocityMps = in.actionVelocityMps;
			adIn.switcherInput.beatIntervalSec = 60.0f / std::clamp( in.musicalBpm, 20.0f, 360.0f );
			adIn.switcherInput.hasBeatPulse = in.beatPulseThisFrame;
			adIn.runEnsembleSolver = !in.actors.empty();

			out.directorOutput = autonomousDirector_->stepFrame( adIn );
			out.autonomousDirectorRan = out.directorOutput.active;
			if ( out.autonomousDirectorRan ) {
				activeCamPosM = out.directorOutput.finalPose.positionM;
				activeCamFwd = out.directorOutput.finalPose.forward();
				if ( !activeRecipe_.hasExplicitFocus && !in.actors.empty() &&
					 out.directorOutput.focusState.currentFocusM > 0.05f ) {
					resolvedFocusM = out.directorOutput.focusState.currentFocusM;
				}
				if ( !activeRecipe_.hasExplicitFocal && out.directorOutput.finalPose.focalLengthMm > 8.0f ) {
					resolvedFocalMm = out.directorOutput.finalPose.focalLengthMm;
				}
			}
		}

		// Sync optional CameraTrackAutomationEngine
		if ( cameraTrackAutomation_ != nullptr && cameraTrackAutomation_->isEnabled() ) {
			using namespace engine::camera::tracks;
			cameraTrackAutomation_->setBaseParam( CameraParamId::FocusDistanceM, resolvedFocusM );
			cameraTrackAutomation_->setBaseParam( CameraParamId::FocalLengthMm, resolvedFocalMm );
			cameraTrackAutomation_->setBaseParam( CameraParamId::ApertureFStop, resolvedApertureT );
			cameraTrackAutomation_->setBaseParam( CameraParamId::ExposureBiasEv, targetExposureEv );
			cameraTrackAutomation_->setBaseParam( CameraParamId::DutchRollDeg, targetDutchRollDeg );

			AutomationFrameInput ctIn{};
			ctIn.dtSec = dtSec;
			ctIn.frameIndex = frameIdx;
			ctIn.cameraPosCm = activeCamPosM * 100.0f;
			ctIn.subjectPosCm = in.subjectPosM.toCm().raw();
			ctIn.hasSubject = true;
			ctIn.frameRateFps = cfg_.defaultFrameRateFps;
			ctIn.effects.blastOverpressurePa = blastPa;
			ctIn.effects.wetnessAndFog01 = std::clamp( rainRateMmHr / 25.0f, 0.0f, 1.0f );
			ctIn.effects.audioSplDb = targetAudioSplDb;
			ctIn.effects.sceneLuminanceNits = in.sceneLuminanceNits;
			out.cameraTrackState = cameraTrackAutomation_->step( ctIn, eventBus_ );
			out.cameraTrackAutomationRan = true;
			resolvedEffFocalMm = out.cameraTrackState.effectiveFocalLengthMm;
		}

		// Sync optional CinemaCameraController
		if ( cameraController_ != nullptr ) {
			cameraController_->zoomToMm( resolvedFocalMm, true );
			cameraController_->setApertureTStop( resolvedApertureT );
			cameraController_->rackFocusTo( resolvedFocusM, 0.0f );
			cameraController_->setExposureBiasEv( targetExposureEv );
			(void)cameraController_->step( dtSec );
			resolvedEffFocalMm = cameraController_->currentEffectiveFocalMm();
		}

		// Sync optional CinemaRigController
		if ( cinemaRig_ != nullptr ) {
			engine::camera::cinema_frontier::CameraMountTargetInput mIn{};
			mIn.targetPositionM = simd_make_double3( static_cast<double>( activeCamPosM.x ),
													 static_cast<double>( activeCamPosM.y ),
													 static_cast<double>( activeCamPosM.z ) );
			mIn.externalAccelMps2 = simd_make_double3( static_cast<double>( blastDir.x ) * ( blastPa * 0.001 ),
													   static_cast<double>( blastDir.y ) * ( blastPa * 0.001 ),
													   static_cast<double>( blastDir.z ) * ( blastPa * 0.001 ) );
			mIn.focalLengthMm = static_cast<double>( resolvedFocalMm );
			mIn.focusDistanceM = static_cast<double>( resolvedFocusM );
			mIn.apertureFStop = static_cast<double>( resolvedApertureT );
			(void)cinemaRig_->stepMount( mIn, static_cast<double>( dtSec ) );
		}

		// ====================================================================
		// STAGE 4: WaveOpticsLensesAndPhotochemicalSensor
		// ====================================================================
		const float rainContam01 = std::clamp( rainRateMmHr / 20.0f, 0.0f, 1.0f );
		const float fogContam01 = std::clamp( ( humidity01 - 0.65f ) * 2.0f, 0.0f, 1.0f );
		simd_float3 sensorSampleRgb = simd_make_float3( 0.22f, 0.19f, 0.17f );

		if ( waveOptics_ != nullptr && waveOptics_->isActive() ) {
			using namespace engine::camera::cinema_frontier;
			const auto& wCfg = waveOptics_->config();

			// Feed spectral emitters (caller-supplied or motivated default key source)
			if ( !in.spectralEmitters.empty() ) {
				waveOptics_->setSpectralEmitters( in.spectralEmitters );
			} else {
				const SpectralEmitterGpu defaultEmitter{
					simd_make_float2( 0.72f, 0.28f ),
					0.012f,
					std::max( targetKeyDimmer, 0.25f ) * 4.5f,
					simd_make_float3( 1.0f, 0.94f, 0.86f ),
				};
				waveOptics_->setSpectralEmitters( std::span<const SpectralEmitterGpu>( &defaultEmitter, 1u ) );
			}

			SpectralGhostTraceUniforms ghostU = makeDefaultGhostTraceUniforms( wCfg );
			ghostU.focalLengthMm = resolvedFocalMm;
			ghostU.apertureTStop = resolvedApertureT;
			waveOptics_->traceSpectralGhostsCpu( ghostU );

			const float subjectDistM =
				std::max( simd_length( in.subjectPosM.raw() - activeCamPosM ), 0.15f );
			const std::array<SpecialtyOpticsQueryGpu, 2> queries{ {
				SpecialtyOpticsQueryGpu{ simd_make_float2( 0.5f, 0.5f ), subjectDistM, 0.0f, 0.1f, 1.0f, 0.1f, 0u },
				SpecialtyOpticsQueryGpu{ simd_make_float2( 0.85f, 0.85f ), subjectDistM * 1.4f, 0.35f, 0.2f, 1.0f,
										 0.2f, 0u },
			} };
			waveOptics_->setSpecialtyQueries( queries );

			SpecialtyLensParamsGpu specP = makeDefaultSpecialtyLensParams( wCfg );
			specP.focalLengthMm = resolvedFocalMm;
			specP.apertureTStop = resolvedApertureT;
			specP.focusDistM = resolvedFocusM;
			specP.contaminationRain01 = rainContam01;
			specP.contaminationFog01 = fogContam01;
			SpecialtyOpticsDispatchUniforms specD = makeDefaultSpecialtyDispatchUniforms( wCfg );
			waveOptics_->evalSpecialtyOpticsCpu( specP, specD );

			// Fill sensor HDR input proportional to metered subject luminance & exposure bias
			const float baseLin =
				std::clamp( in.subjectLuminanceNits / 100.0f, 0.02f, 4.0f ) * std::exp2( targetExposureEv );
			waveOptics_->fillSensorHdrInput(
				simd_make_float4( baseLin * 1.06f, baseLin * 0.98f, baseLin * 0.92f, 1.0f ) );

			DarkroomPhotochemUniforms darkU = makeDefaultDarkroomPhotochemUniforms( wCfg );
			darkU.shutterAngleDeg = activeRecipe_.shutterAngleDeg;
			darkU.frameDurationMs = 1000.0f / std::clamp( cfg_.defaultFrameRateFps, 1.0f, 480.0f );
			darkU.halationIntensity = std::clamp( targetHalation01, 0.0f, 2.0f );
			darkU.baseGrainSigma = std::clamp( targetGrain01 * 0.06f, 0.0f, 0.12f );
			darkU.exposureGain = std::exp2( std::clamp( targetExposureEv, -6.0f, 6.0f ) );
			darkU.timeSec = static_cast<float>( simTimeSec_ );
			darkU.frameIndex = frameIdx;
			waveOptics_->applyRollingShutterAndPhotochemCpu( darkU );

			out.waveOpticsRan = true;
			out.activeGhostCount = waveOptics_->activeGhostCount();
			out.waveOpticsAllFinite = !waveOptics_->hasAnyNonFinite();

			const auto specOut = waveOptics_->specialtyOutputs();
			if ( !specOut.empty() ) {
				out.centerSignedCocMm = specOut[0].signedCocMm;
				out.rainContaminationBlurPx = specOut[0].contaminationBlurRadiusPx;
				if ( std::isfinite( specOut[0].effectiveFocalLengthMm ) &&
					 specOut[0].effectiveFocalLengthMm > 1.0f ) {
					resolvedEffFocalMm = specOut[0].effectiveFocalLengthMm;
				}
			}

			const auto sensorOut = waveOptics_->sensorRgbaOut();
			if ( !sensorOut.empty() ) {
				const size_t stride = std::max<size_t>( 1u, sensorOut.size() / 64u );
				simd_float3 acc = simd_make_float3( 0.0f, 0.0f, 0.0f );
				uint32_t sampled = 0u;
				for ( size_t i = 0u; i < sensorOut.size(); i += stride ) {
					acc += simd_make_float3( sensorOut[i].x, sensorOut[i].y, sensorOut[i].z );
					++sampled;
				}
				if ( sampled > 0u ) {
					sensorSampleRgb = acc / static_cast<float>( sampled );
				}
			}
			out.meanPhotochemSensorRgb = sensorSampleRgb;
		}

		// ====================================================================
		// STAGE 5: MasterGaffer, Grip, DI Color & Scopes + StageCraft + LiveLink DMX
		// ====================================================================
		float proposedCompositeLum01 = std::clamp(
			0.2126f * sensorSampleRgb.x + 0.7152f * sensorSampleRgb.y + 0.0722f * sensorSampleRgb.z, 0.0f, 1.0f );

		if ( masterGaffer_ != nullptr && masterGaffer_->isEnabled() ) {
			using namespace engine::render::lighting::cinema_frontier;
			masterGaffer_->stepMovingHeads( dtSec );

			PortraitGoalRequest pReq{};
			pReq.subjectHeadPos =
				mgdMakeVec3( in.subjectPosM.raw().x, in.subjectPosM.raw().y, in.subjectPosM.raw().z );
			pReq.headRadiusM = 0.11f;
			pReq.subjectForward =
				mgdMakeVec3( in.subjectForward.x, in.subjectForward.y, in.subjectForward.z );
			pReq.targetKeyToFillRatio = std::clamp( targetKeyToFill, 1.05f, 32.0f );
			pReq.cameraPos = mgdMakeVec3( activeCamPosM.x, activeCamPosM.y, activeCamPosM.z );
			pReq.ambientFillLux = std::max( in.ambientFillLux, 0.5f );
			pReq.style = static_cast<uint32_t>( portraitStyle );
			pReq.keySideSign = 1.0f;
			pReq.desiredKeyLux = std::max( in.desiredKeyLux * std::max( targetKeyDimmer, 0.15f ), 10.0f );

			out.portraitSolution =
				masterGaffer_->solvePortraitLightingGoal( pReq, static_cast<float>( simTimeSec_ ) );

			// Update cached dimmer states for DMX mirroring
			const float normKey =
				std::clamp( out.portraitSolution.achievedKeyLux / std::max( pReq.desiredKeyLux, 1.0f ), 0.0f, 1.0f );
			lastKeyDimmer01_ = std::clamp( normKey * targetKeyDimmer, 0.0f, 1.0f );
			lastFillDimmer01_ =
				std::clamp( lastKeyDimmer01_ / std::max( out.portraitSolution.achievedKeyToFillRatio, 1.0f ), 0.0f,
							1.0f );
			lastRimDimmer01_ = std::clamp( targetRimDimmer * 0.5f, 0.0f, 1.0f );

			// Evaluate DI Color Finishing + Technical Scopes over caller pixels or photochemical sensor probes
			std::array<DiPixelInputGpu, 8> defaultPixels{};
			std::span<const DiPixelInputGpu> srcPixels = in.diSamplePixels;
			if ( srcPixels.empty() ) {
				for ( size_t i = 0u; i < defaultPixels.size(); ++i ) {
					const float scale = 0.45f + 0.14f * static_cast<float>( i );
					defaultPixels[i].sceneLinearRgb = mgdMakeVec3(
						sensorSampleRgb.x * scale, sensorSampleRgb.y * scale, sensorSampleRgb.z * scale );
					defaultPixels[i].alphaOrMask = 1.0f;
					defaultPixels[i].worldPos = pReq.subjectHeadPos;
					defaultPixels[i].pixelFlags = kDiPixelFlagHasWorldPos;
				}
				srcPixels = defaultPixels;
			}

			const size_t nPix = std::min<size_t>( srcPixels.size(), diScratchOut_.size() );
			DiGradeUniforms diU = makeNeutralDiGradeUniforms( masterGaffer_->config(),
															  static_cast<uint32_t>( std::max<size_t>( nPix, 1u ) ),
															  1u );
			diU.globalExposureEv = std::clamp( targetExposureEv, -6.0f, 6.0f );
			diU.globalContrast =
				( portraitStyle == kPortraitChiaroscuro || portraitStyle == kPortraitSplit ) ? 1.12f : 1.03f;
			masterGaffer_->evalDiPixelsBatchCpu(
				srcPixels.first( nPix ), std::span<DiPixelOutputGpu>( diScratchOut_.data(), nPix ), diU );
			out.diScopes = masterGaffer_->accumulateTechnicalScopesCpu(
				std::span<const DiPixelOutputGpu>( diScratchOut_.data(), nPix ), diU );
			out.masterGafferRan = true;

			if ( out.diScopes.totalPixels > 0u && std::isfinite( out.diScopes.meanLumaIre ) ) {
				proposedCompositeLum01 = std::clamp( out.diScopes.meanLumaIre * 0.01f, 0.0f, 1.0f );
			}
		} else {
			lastKeyDimmer01_ = std::clamp( targetKeyDimmer, 0.0f, 1.0f );
			lastFillDimmer01_ = std::clamp( targetFillDimmer, 0.0f, 1.0f );
			lastRimDimmer01_ = std::clamp( targetRimDimmer, 0.0f, 1.0f );
		}

		// Sync optional LightingTrackAndAutomationEngine
		if ( lightingTracks_ != nullptr ) {
			engine::render::lighting::tracks::LightingSceneFrameInput lIn{};
			lIn.subjectPosCm = in.subjectPosM.toCm().raw();
			lIn.subjectForwardDir = in.subjectForward;
			lIn.cameraPosCm = activeCamPosM * 100.0f;
			lIn.cameraForwardDir = activeCamFwd;
			lIn.dtSec = dtSec;
			lIn.frameIndex = frameIdx;
			lIn.effects.blastOverpressurePa = blastPa;
			lIn.effects.blastImpulseDir = blastDir;
			lIn.effects.wetnessAndFog01 = std::clamp( rainRateMmHr / 25.0f, 0.0f, 1.0f );
			lIn.effects.thermalFireFluxWpm2 = heatFluxWm2;
			lIn.effects.audioSplDb = targetAudioSplDb;
			lIn.effects.stealthTension01 = effectiveTension01;
			lIn.eventBus = eventBus_;
			lightingTracks_->evaluateFrame( lIn );
		}

		// Sync optional StageCraft LED Volume state
		if ( stageCraft_ != nullptr ) {
			stageCraft_->volumeState.cameraPosCm = activeCamPosM * 100.0f;
			stageCraft_->volumeState.cameraForward = activeCamFwd;
			stageCraft_->volumeState.cameraAspect = viewportAspect;
			stageCraft_->volumeState.outerWallKelvin = std::clamp( targetCctK, 1667.0f, 25000.0f );
			stageCraft_->volumeState.outerWallBrightness =
				std::clamp( lastKeyDimmer01_ * 1.15f, 0.05f, 4.0f );
			stageCraft_->volumeState.timeSec = static_cast<float>( simTimeSec_ );
			stageCraft_->volumeState.frameSeed = frameIdx;
		}

		// ====================================================================
		// STAGE 6: Non-Bypassable WCAG 2.3.1 / ITU-R BT.1702 Safety Governor
		// ====================================================================
		SafetyEnvelopeInput safeIn{};
		safeIn.simTimeSec = simTimeSec_;
		safeIn.requestedStrobeRateHz = targetStrobeHz;
		safeIn.proposedCompositeLuminance01 = ( in.proposedLuminanceOverride01 >= 0.0f )
												  ? std::clamp( in.proposedLuminanceOverride01, 0.0f, 1.0f )
												  : proposedCompositeLum01;
		safeIn.requestedDutchRollDeg = targetDutchRollDeg;
		safeIn.requestedFovWarpFactor = targetFovWarp;
		safeIn.requestedTrauma01 = targetTrauma01;
		safeIn.requestedAudioPeakSplDb = targetAudioSplDb;

		auto safeRes = evaluateSafetyEnvelope( safeIn );
		if ( !safeRes ) {
			return studioErr<CinemaFrameOutput>( std::move( safeRes ).error() );
		}
		out.safety = safeRes.value();
		const float hardMaxHz = std::clamp( safetyProfile_.maxFlashesPerSec, 0.5f, 3.0f );
		const float maxSpl = std::clamp( safetyProfile_.maxAudioPeakSplDb, 60.0f, 105.0f );
		if ( in.requestedStrobeRateHz > hardMaxHz + 1e-5f ) {
			out.safety.strobeRateClamped = true;
		}
		if ( in.audioPeakSplDb > maxSpl + 1e-4f ) {
			out.safety.audioSplClamped = true;
		}
		if ( safetyProfile_.reducedMotionEnabled != 0u ) {
			const float reqRoll =
				activeRecipe_.hasExplicitDutchRoll ? activeRecipe_.dutchRollDeg : in.requestedDutchRollDeg;
			if ( std::fabs( reqRoll ) > safetyProfile_.reducedMotionMaxDutchRollDeg + 1e-5f ||
				 std::fabs( in.requestedFovWarpFactor - 1.0f ) >
					 safetyProfile_.reducedMotionMaxFovWarpDelta + 1e-5f ||
				 in.requestedTrauma01 > safetyProfile_.reducedMotionMaxTrauma01 + 1e-5f ) {
				out.safety.reducedMotionClamped = true;
			}
		}

		// Populate final governed telemetry
		out.resolvedFocalLengthMm = resolvedFocalMm;
		out.resolvedEffectiveFocalMm = resolvedEffFocalMm;
		out.resolvedApertureTStop = resolvedApertureT;
		out.resolvedFocusDistanceM = resolvedFocusM;
		out.resolvedExposureBiasEv = targetExposureEv;
		out.resolvedDutchRollDeg = out.safety.governedDutchRollDeg;
		out.resolvedFovWarpFactor = out.safety.governedFovWarpFactor;
		out.resolvedTrauma01 = out.safety.governedTrauma01;
		out.resolvedKeyToFillRatio =
			( out.masterGafferRan && out.portraitSolution.achievedKeyToFillRatio > 0.0f )
				? out.portraitSolution.achievedKeyToFillRatio
				: targetKeyToFill;
		out.resolvedColorTempKelvin = targetCctK;
		out.resolvedStrobeRateHz = out.safety.governedStrobeRateHz;

		lastResolvedCctK_ = targetCctK;
		lastResolvedStrobeHz_ = out.resolvedStrobeRateHz;

		// Mirror governed DMX/sACN patch states cleanly to LiveLink if active!
		if ( in.syncDmxToLiveLink && liveLink_ != nullptr && liveLink_->isEnabled() ) {
			auto dmxRes = syncDmxToLiveLink( engine::cinematics::vp::DmxProtocolKind::SacnE131,
											 cfg_.defaultDmxUniverse );
			if ( dmxRes ) {
				out.dmxSync = dmxRes.value();
				out.dmxSynced = true;
			}
		}

		return studioOk<CinemaFrameOutput>( out );
	}

private:
	static constexpr size_t kGpuSlotWaveOptics = 0u;
	static constexpr size_t kGpuSlotMultiElementLens = 1u;
	static constexpr size_t kGpuSlotCinemaSensorAndPrint = 2u;
	static constexpr size_t kGpuSlotMasterGaffer = 3u;
	static constexpr size_t kGpuSlotCinematicLightShaping = 4u;
	static constexpr size_t kGpuSlotHeroLookDevOptics = 5u;
	static constexpr size_t kGpuSlotStageCraft = 6u;
	static constexpr size_t kGpuSlotCount = 7u;

	template <class T>
	[[nodiscard]] static StudioResult<T> notInitErr( std::string_view subsystem ) {
		return studioErr<T>( StudioError{ StudioErrorCode::NotInitialized, std::string( subsystem ),
										  "CinemaAndAutomationStudio must be initialized before use",
										  std::nullopt } );
	}

	[[nodiscard]] static engine::core::automation::SafetyGovernorProfile
	sanitizeSafetyProfile( const engine::core::automation::SafetyGovernorProfile& p ) noexcept {
		engine::core::automation::SafetyGovernorProfile out{};
		out.maxFlashesPerSec =
			std::isfinite( p.maxFlashesPerSec ) ? std::clamp( p.maxFlashesPerSec, 0.5f, 3.0f ) : 3.0f;
		out.flashLuminanceDeltaThreshold = std::isfinite( p.flashLuminanceDeltaThreshold )
											   ? std::clamp( p.flashLuminanceDeltaThreshold, 0.02f, 0.5f )
											   : 0.10f;
		out.maxAudioPeakSplDb =
			std::isfinite( p.maxAudioPeakSplDb ) ? std::clamp( p.maxAudioPeakSplDb, 60.0f, 105.0f ) : 98.0f;
		out.reducedMotionEnabled = ( p.reducedMotionEnabled != 0u ) ? 1u : 0u;
		out.cvdMode = p.cvdMode;
		out.reducedMotionMaxDutchRollDeg = std::isfinite( p.reducedMotionMaxDutchRollDeg )
											   ? std::clamp( p.reducedMotionMaxDutchRollDeg, 0.0f, 30.0f )
											   : 3.0f;
		out.reducedMotionMaxFovWarpDelta = std::isfinite( p.reducedMotionMaxFovWarpDelta )
											   ? std::clamp( p.reducedMotionMaxFovWarpDelta, 0.0f, 0.5f )
											   : 0.05f;
		out.reducedMotionMaxTrauma01 = std::isfinite( p.reducedMotionMaxTrauma01 )
										   ? std::clamp( p.reducedMotionMaxTrauma01, 0.0f, 1.0f )
										   : 0.15f;
		out.cvdStrength01 = std::isfinite( p.cvdStrength01 ) ? std::clamp( p.cvdStrength01, 0.0f, 1.0f ) : 0.0f;
		return out;
	}

	void resetSafetyGovernorFromConfig() noexcept {
		engine::core::automation::SafetyGovernorProfile p{};
		p.maxFlashesPerSec = cfg_.defaultMaxFlashesPerSec;
		p.flashLuminanceDeltaThreshold = cfg_.defaultFlashLuminanceDeltaThreshold;
		p.maxAudioPeakSplDb = cfg_.defaultMaxAudioPeakSplDb;
		p.reducedMotionEnabled = cfg_.defaultReducedMotion ? 1u : 0u;
		p.reducedMotionMaxDutchRollDeg = cfg_.defaultReducedMotionMaxDutchRollDeg;
		p.reducedMotionMaxFovWarpDelta = cfg_.defaultReducedMotionMaxFovWarpDelta;
		p.reducedMotionMaxTrauma01 = cfg_.defaultReducedMotionMaxTrauma01;
		safetyProfile_ = sanitizeSafetyProfile( p );
		safetyFlash_ = engine::core::automation::SafetyFlashRuntimeState{};
	}

	void resetShotRecipeFromConfig() {
		activeRecipe_ = ShotRecipeSnapshot{};
		activeRecipe_.focusDistanceM = cfg_.defaultFocusDistanceM;
		activeRecipe_.apertureTStop = cfg_.defaultApertureTStop;
		activeRecipe_.focalLengthMm = cfg_.defaultFocalLengthMm;
		activeRecipe_.keyToFillRatio = cfg_.defaultKeyToFillRatio;
		lastResolvedCctK_ = activeRecipe_.colorTempKelvin;
		lastResolvedStrobeHz_ = 0.0f;
	}

	static void registerDefaultDmxPatches( engine::cinematics::vp::VirtualProductionHub& hub,
										   uint16_t universe ) noexcept {
		using namespace engine::cinematics::vp;
		auto makePatch = [&]( uint32_t rigId, uint16_t startCh, DmxFixturePersonality pers ) noexcept {
			DmxFixturePatch p{};
			p.rigId = rigId;
			p.universe = universe;
			p.startChannel1Based = startCh;
			p.personality = pers;
			p.minCctKelvin = 2000.0f;
			p.maxCctKelvin = 10000.0f;
			p.minSpotConeDeg = 10.0f;
			p.maxSpotConeDeg = 70.0f;
			p.maxStrobeHz = 25.0f;
			return p;
		};
		(void)hub.registerDmxFixture(
			makePatch( kDefaultKeyRigId, 1u, DmxFixturePersonality::DimmerCctRgb5Ch ) );
		(void)hub.registerDmxFixture(
			makePatch( kDefaultFillRigId, 6u, DmxFixturePersonality::DimmerCctRgb5Ch ) );
		(void)hub.registerDmxFixture(
			makePatch( kDefaultRimRigId, 11u, DmxFixturePersonality::DimmerCctRgb5Ch ) );
		(void)hub.registerDmxFixture(
			makePatch( kDefaultMovingHeadRigId, 16u, DmxFixturePersonality::CinemaMovingHead8Ch ) );
	}

	[[nodiscard]] StudioResult<ShotRecipeSnapshot> applyShotRecipe( ShotRecipeSnapshot recipe ) {
		if ( !initialized_ ) {
			return notInitErr<ShotRecipeSnapshot>( "CinemaAndAutomationStudio.ShotComposer" );
		}
		if ( !std::isfinite( recipe.focusDistanceM ) || recipe.focusDistanceM < 0.05f ||
			 recipe.focusDistanceM > 10000.0f ) {
			return studioErr<ShotRecipeSnapshot>(
				StudioError{ StudioErrorCode::CinemaFailure, "CinemaAndAutomationStudio.ShotComposer",
							 "focusDistanceM must be finite and within [0.05, 10000.0] m", std::nullopt } );
		}
		if ( !std::isfinite( recipe.apertureTStop ) || recipe.apertureTStop < 0.7f ||
			 recipe.apertureTStop > 64.0f ) {
			return studioErr<ShotRecipeSnapshot>(
				StudioError{ StudioErrorCode::CinemaFailure, "CinemaAndAutomationStudio.ShotComposer",
							 "apertureTStop must be finite and within [0.7, 64.0]", std::nullopt } );
		}
		if ( !std::isfinite( recipe.focalLengthMm ) || recipe.focalLengthMm < 8.0f ||
			 recipe.focalLengthMm > 600.0f ) {
			return studioErr<ShotRecipeSnapshot>(
				StudioError{ StudioErrorCode::CinemaFailure, "CinemaAndAutomationStudio.ShotComposer",
							 "focalLengthMm must be finite and within [8.0, 600.0] mm", std::nullopt } );
		}
		if ( !std::isfinite( recipe.keyToFillRatio ) || recipe.keyToFillRatio < 1.05f ||
			 recipe.keyToFillRatio > 64.0f ) {
			return studioErr<ShotRecipeSnapshot>(
				StudioError{ StudioErrorCode::CinemaFailure, "CinemaAndAutomationStudio.ShotComposer",
							 "keyToFillRatio must be finite and within [1.05, 64.0]", std::nullopt } );
		}
		if ( !std::isfinite( recipe.exposureBiasEv ) || recipe.exposureBiasEv < -12.0f ||
			 recipe.exposureBiasEv > 12.0f ) {
			return studioErr<ShotRecipeSnapshot>(
				StudioError{ StudioErrorCode::CinemaFailure, "CinemaAndAutomationStudio.ShotComposer",
							 "exposureBiasEv must be finite and within [-12.0, 12.0] EV", std::nullopt } );
		}
		if ( !std::isfinite( recipe.shutterAngleDeg ) || recipe.shutterAngleDeg < 1.0f ||
			 recipe.shutterAngleDeg > 360.0f ) {
			return studioErr<ShotRecipeSnapshot>(
				StudioError{ StudioErrorCode::CinemaFailure, "CinemaAndAutomationStudio.ShotComposer",
							 "shutterAngleDeg must be finite and within [1.0, 360.0] deg", std::nullopt } );
		}
		if ( !std::isfinite( recipe.colorTempKelvin ) || recipe.colorTempKelvin < 1500.0f ||
			 recipe.colorTempKelvin > 25000.0f ) {
			return studioErr<ShotRecipeSnapshot>(
				StudioError{ StudioErrorCode::CinemaFailure, "CinemaAndAutomationStudio.ShotComposer",
							 "colorTempKelvin must be finite and within [1500.0, 25000.0] K", std::nullopt } );
		}
		if ( !std::isfinite( recipe.intentIntensity01 ) || recipe.intentIntensity01 < 0.0f ||
			 recipe.intentIntensity01 > 2.0f ) {
			return studioErr<ShotRecipeSnapshot>(
				StudioError{ StudioErrorCode::CinemaFailure, "CinemaAndAutomationStudio.ShotComposer",
							 "intentIntensity01 must be finite and within [0.0, 2.0]", std::nullopt } );
		}

		// Push explicit overrides & intent cleanly into active subsystems!
		if ( cameraController_ != nullptr ) {
			cameraController_->zoomToMm( recipe.focalLengthMm, true );
			cameraController_->setApertureTStop( recipe.apertureTStop );
			cameraController_->rackFocusTo( recipe.focusDistanceM, 0.0f );
			cameraController_->setExposureBiasEv( recipe.exposureBiasEv );
			cameraController_->snapShutterAngleDeg( recipe.shutterAngleDeg );
		}
		if ( cameraTrackAutomation_ != nullptr ) {
			using namespace engine::camera::tracks;
			cameraTrackAutomation_->setBaseParam( CameraParamId::FocusDistanceM, recipe.focusDistanceM );
			cameraTrackAutomation_->setBaseParam( CameraParamId::FocalLengthMm, recipe.focalLengthMm );
			cameraTrackAutomation_->setBaseParam( CameraParamId::ApertureFStop, recipe.apertureTStop );
			cameraTrackAutomation_->setBaseParam( CameraParamId::ExposureBiasEv, recipe.exposureBiasEv );
			cameraTrackAutomation_->setBaseParam( CameraParamId::ShutterAngleDeg, recipe.shutterAngleDeg );
			cameraTrackAutomation_->setBaseParam( CameraParamId::DutchRollDeg, recipe.dutchRollDeg );
		}
		if ( autonomousDirector_ != nullptr && autonomousDirector_->isEnabled() ) {
			autonomousDirector_->aspectMorpher().setImmediateAspect( recipe.aspectPreset );
		}
		if ( predictiveAutomation_ != nullptr && predictiveAutomation_->isEnabled() ) {
			using namespace engine::core::automation;
			predictiveAutomation_->clearIntentLeafOverrides();
			if ( recipe.hasExplicitFocus ) {
				(void)predictiveAutomation_->setIntentLeafOverride( AutomationParamId::CameraFocusDistanceM,
																	recipe.focusDistanceM );
			}
			if ( recipe.hasExplicitFocal ) {
				(void)predictiveAutomation_->setIntentLeafOverride( AutomationParamId::CameraFocalLengthMm,
																	recipe.focalLengthMm );
			}
			if ( recipe.hasExplicitAperture ) {
				(void)predictiveAutomation_->setIntentLeafOverride( AutomationParamId::CameraApertureFStop,
																	recipe.apertureTStop );
			}
			if ( recipe.hasExplicitExposure ) {
				(void)predictiveAutomation_->setIntentLeafOverride( AutomationParamId::CameraExposureBiasEv,
																	recipe.exposureBiasEv );
			}
			if ( recipe.hasIntent ) {
				DirectorIntentRequest ireq{};
				ireq.preset = recipe.intentPreset;
				ireq.applyLeafOverrides = 1u;
				ireq.intensity01 = recipe.intentIntensity01;
				const auto expRes = predictiveAutomation_->expandDirectorIntentInternal( ireq );
				recipe.expandedIntentBindingCount = expRes.bindingCount;
			}
		}

		activeRecipe_ = recipe;
		lastResolvedCctK_ = recipe.colorTempKelvin;
		return studioOk<ShotRecipeSnapshot>( activeRecipe_ );
	}

	void resetAllSubsystems() noexcept {
		waveOptics_.reset();
		multiElementLens_.reset();
		cinemaSensorAndPrint_.reset();
		cinemaRig_.reset();
		cameraController_.reset();
		opticalBench_.reset();
		filmAndFilterLab_.reset();
		genreCameras_.reset();
		autonomousDirector_.reset();
		cameraTracks_.reset();
		cameraZonesAndOneShot_.reset();
		smartFollow_.reset();
		cameraTrackAutomation_.reset();
		sequencer_.reset();
		masterGaffer_.reset();
		cinematicLightShaping_.reset();
		heroLookDevOptics_.reset();
		stageCraft_.reset();
		lightingTracks_.reset();
		liveLink_.reset();
		universalAutomation_.reset();
		predictiveAutomation_.reset();
		for ( auto& slot : gpuSlots_ ) {
			slot.reset();
		}
		mpcFocusHandle_ = engine::core::automation::kInvalidAutomationHandle;
		mpcFocalHandle_ = engine::core::automation::kInvalidAutomationHandle;
		mpcExposureHandle_ = engine::core::automation::kInvalidAutomationHandle;
		defaultMultiCamSeeded_ = false;
	}

	[[nodiscard]] bool canEnableSubsystems() const noexcept { return initialized_ || initializing_; }

	// Core handles & config
	engine::core::ConfigRegistry* registry_ = nullptr;
	engine::core::fields::PhysicalFieldBus* fieldBus_ = nullptr;
	engine::events::EventBus* eventBus_ = nullptr;
	CinemaAndAutomationStudioConfig cfg_{};
	bool initialized_ = false;
	bool initializing_ = false;

	// Zero-cost opt-in slots for ALL 22 integrated subsystems (nullptr until enabled)
	std::unique_ptr<engine::camera::cinema_frontier::WaveOpticsAndPhotochemEngine> waveOptics_{};
	std::unique_ptr<MultiElementLensState> multiElementLens_{};
	std::unique_ptr<CinemaSensorAndPrintState> cinemaSensorAndPrint_{};
	std::unique_ptr<engine::camera::cinema_frontier::CinemaRigController> cinemaRig_{};
	std::unique_ptr<engine::camera::lab::CinemaCameraController> cameraController_{};
	std::unique_ptr<engine::camera::lab::OpticalBenchAnalyzer> opticalBench_{};
	std::unique_ptr<FilmAndFilterLabState> filmAndFilterLab_{};
	std::unique_ptr<GenreCameraRigSuite> genreCameras_{};

	std::unique_ptr<engine::cinematics::cinema_frontier::AutonomousDirectorAndMultiCamEditorialEngine>
		autonomousDirector_{};
	std::unique_ptr<engine::camera::tracks::CameraTrackCart> cameraTracks_{};
	std::unique_ptr<CameraZonesAndOneShotState> cameraZonesAndOneShot_{};
	std::unique_ptr<SmartFollowRigSet> smartFollow_{};
	std::unique_ptr<engine::camera::tracks::CameraTrackAutomationEngine> cameraTrackAutomation_{};
	std::unique_ptr<engine::cinematics::SequencePlayer> sequencer_{};

	std::unique_ptr<engine::render::lighting::cinema_frontier::MasterGafferAndDiEngine> masterGaffer_{};
	std::unique_ptr<CinematicLightShapingState> cinematicLightShaping_{};
	std::unique_ptr<HeroLookDevOpticsState> heroLookDevOptics_{};
	std::unique_ptr<StageCraftVolumeState> stageCraft_{};
	std::unique_ptr<engine::render::lighting::tracks::LightingTrackAndAutomationEngine> lightingTracks_{};

	std::unique_ptr<engine::cinematics::vp::VirtualProductionHub> liveLink_{};
	std::unique_ptr<engine::core::automation::UniversalAutomationDirector> universalAutomation_{};
	std::unique_ptr<engine::core::automation::PredictiveAutomationSuite> predictiveAutomation_{};

	// Type-erased Metal GPU slots (identical layout in pure C++20 and ObjC++ TUs!)
	std::array<std::shared_ptr<void>, kGpuSlotCount> gpuSlots_{};

	// Pre-sized DI scratch buffer (zero heap allocations during evaluateFrame)
	std::array<engine::render::lighting::cinema_frontier::DiPixelOutputGpu, 64> diScratchOut_{};

	// Director runtime state, safety governor & DMX mirror cache
	ShotRecipeSnapshot activeRecipe_{};
	engine::core::automation::SafetyGovernorProfile safetyProfile_{};
	engine::core::automation::SafetyFlashRuntimeState safetyFlash_{};
	uint32_t mpcFocusHandle_ = engine::core::automation::kInvalidAutomationHandle;
	uint32_t mpcFocalHandle_ = engine::core::automation::kInvalidAutomationHandle;
	uint32_t mpcExposureHandle_ = engine::core::automation::kInvalidAutomationHandle;
	double simTimeSec_ = 0.0;
	uint32_t frameCounter_ = 0u;
	float lastKeyDimmer01_ = 1.0f;
	float lastFillDimmer01_ = 0.25f;
	float lastRimDimmer01_ = 0.55f;
	float lastResolvedCctK_ = 5200.0f;
	float lastResolvedStrobeHz_ = 0.0f;
	bool defaultMultiCamSeeded_ = false;
};

} // namespace engine::api
