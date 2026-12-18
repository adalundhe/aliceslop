#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/API/CinemaAndAutomationStudio.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Core/Units.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <span>
#include <string>
#include <vector>

namespace {

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( std::fabs( _a - _b ) > _e ) {                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

bool sampleSyntheticWindProducer( void* /*ctx*/, simd_float3 /*worldPosM*/,
								  engine::core::fields::VelocityPressureSample& outSample ) noexcept {
	outSample = engine::core::fields::VelocityPressureSample{};
	outSample.velX = 11.5f;
	outSample.velY = 2.0f;
	outSample.velZ = 0.0f;
	outSample.overpressurePa = 45.0f;
	outSample.mediumFlags = engine::core::fields::kMediumGas;
	return true;
}

bool sampleSyntheticWeatherProducer( void* /*ctx*/, simd_float3 /*worldPosM*/,
									 engine::core::fields::ThermalSample& outSample ) noexcept {
	outSample = engine::core::fields::ThermalSample{};
	outSample.temperatureK = 286.15f;
	outSample.heatFluxWm2 = 320.0f;
	outSample.relativeHumidity01 = 0.85f;
	outSample.ambientWindMps = 9.0f;
	outSample.rainRateMmHr = 14.0f;
	outSample.thermalFlags = engine::core::fields::kThermalNone;
	return true;
}

// ============================================================================
// 1. Strict Engine-Only Config Load, Positive Overrides & Negative Controls
// ============================================================================
void testStrictConfigAndNegativeControls() {
	using namespace engine::api;
	using namespace engine::core;

	ConfigRegistry reg;
	auto defRes = loadConfig<CinemaAndAutomationStudioConfig>( reg );
	CHECK( static_cast<bool>( defRes ) );
	if ( defRes ) {
		const auto& c = defRes.value();
		CHECK( c.schemaVersion == 1u );
		CHECK_NEAR( c.defaultFocalLengthMm, 50.0f, 1e-4f );
		CHECK_NEAR( c.defaultApertureTStop, 2.0f, 1e-4f );
		CHECK_NEAR( c.defaultFocusDistanceM, 3.5f, 1e-4f );
		CHECK_NEAR( c.defaultKeyToFillRatio, 4.0f, 1e-4f );
		CHECK_NEAR( c.defaultFrameRateFps, 24.0f, 1e-4f );
		CHECK_NEAR( c.defaultViewportAspect, 2.39f, 1e-4f );
		CHECK_NEAR( c.defaultMaxFlashesPerSec, 3.0f, 1e-4f );
		CHECK_NEAR( c.defaultFlashLuminanceDeltaThreshold, 0.10f, 1e-4f );
		CHECK_NEAR( c.defaultMaxAudioPeakSplDb, 98.0f, 1e-4f );
		CHECK( !c.defaultReducedMotion );
		CHECK( c.defaultDmxUniverse == 1u );

		// Strictly zero-cost opt-in defaults: ALL 22 subsystem booleans default false!
		CHECK( !c.enableWaveOptics );
		CHECK( !c.enableMultiElementLens );
		CHECK( !c.enableCinemaSensorAndPrint );
		CHECK( !c.enableCinemaRig );
		CHECK( !c.enableCameraController );
		CHECK( !c.enableOpticalBench );
		CHECK( !c.enableFilmAndFilterLab );
		CHECK( !c.enableGenreCameras );
		CHECK( !c.enableAutonomousDirector );
		CHECK( !c.enableCameraTracks );
		CHECK( !c.enableCameraZonesAndOneShot );
		CHECK( !c.enableSmartFollow );
		CHECK( !c.enableCameraTrackAutomation );
		CHECK( !c.enableSequencer );
		CHECK( !c.enableMasterGaffer );
		CHECK( !c.enableCinematicLightShaping );
		CHECK( !c.enableHeroLookDevOptics );
		CHECK( !c.enableStageCraft );
		CHECK( !c.enableLightingTracks );
		CHECK( !c.enableLiveLink );
		CHECK( !c.enableUniversalAutomation );
		CHECK( !c.enablePredictiveAutomation );
	}

	// Positive partial override honors opt-in subsystem activation during initialize()
	{
		ConfigRegistry ovReg;
		ovReg.setEngineOverrideJson(
			"API/CinemaAndAutomationStudio",
			R"({"default_focal_length_mm": 35.0, "default_dmx_universe": 7, "enable_wave_optics": true})" );
		CinemaAndAutomationStudio studio;
		auto initRes = studio.initialize( ovReg );
		CHECK( static_cast<bool>( initRes ) );
		CHECK( studio.initialized() );
		CHECK_NEAR( studio.config().defaultFocalLengthMm, 35.0f, 1e-4f );
		CHECK( studio.config().defaultDmxUniverse == 7u );
		CHECK( studio.hasWaveOptics() );
		CHECK( studio.waveOptics() != nullptr );
		CHECK( !studio.hasAutonomousDirector() );
		CHECK( !studio.hasMasterGaffer() );
		CHECK( !studio.hasLiveLink() );
		CHECK( !studio.hasUniversalAutomation() );
		CHECK( !studio.hasPredictiveAutomation() );
	}

	// Negative controls: UnknownKey, RangeViolation (WCAG flash cap > 3 Hz), SchemaVersionMismatch, ParseError
	{
		ConfigRegistry negReg;

		negReg.setEngineOverrideJson( "API/CinemaAndAutomationStudio", R"({"unknown_cinema_key": 42})" );
		auto rUnknown = loadConfig<CinemaAndAutomationStudioConfig>( negReg );
		CHECK( !static_cast<bool>( rUnknown ) );
		CHECK( rUnknown.error().code == ConfigErrorCode::UnknownKey );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/CinemaAndAutomationStudio", R"({"default_max_flashes_per_sec": 5.0})" );
		auto rRange = loadConfig<CinemaAndAutomationStudioConfig>( negReg );
		CHECK( !static_cast<bool>( rRange ) );
		CHECK( rRange.error().code == ConfigErrorCode::RangeViolation );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/CinemaAndAutomationStudio", R"({"schema_version": 99})" );
		auto rSchema = loadConfig<CinemaAndAutomationStudioConfig>( negReg );
		CHECK( !static_cast<bool>( rSchema ) );
		CHECK( rSchema.error().code == ConfigErrorCode::SchemaVersionMismatch );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/CinemaAndAutomationStudio", R"({"default_focal_length_mm": NaN})" );
		auto rParse = loadConfig<CinemaAndAutomationStudioConfig>( negReg );
		CHECK( !static_cast<bool>( rParse ) );
		CHECK( rParse.error().code == ConfigErrorCode::ParseError );

		// Studio initialize() must reject invalid config override with StudioErrorCode::ConfigFailure!
		CinemaAndAutomationStudio badStudio;
		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "API/CinemaAndAutomationStudio", R"({"default_dmx_universe": 0})" );
		auto badInit = badStudio.initialize( negReg );
		CHECK( !static_cast<bool>( badInit ) );
		CHECK( badInit.error().code == StudioErrorCode::ConfigFailure );
		CHECK( !badStudio.initialized() );
	}

	std::cout << "[PASS] 1. Strict Engine-only config load, positive overrides & negative controls\n";
}

// ============================================================================
// 2. Zero-Cost Opt-In, Suite Bundles & Lazy enable*() Across All 22 Subsystems
// ============================================================================
void testZeroCostOptInAndAllSubsystems() {
	using namespace engine::api;
	using namespace engine::core;

	ConfigRegistry reg;

	// A. Fresh studio allocates 0 opt-in subsystems until explicitly enabled
	CinemaAndAutomationStudio studio;
	auto initRes = studio.initialize( reg );
	CHECK( static_cast<bool>( initRes ) );
	CHECK( !studio.hasWaveOptics() && studio.waveOptics() == nullptr );
	CHECK( !studio.hasMultiElementLens() && studio.multiElementLens() == nullptr );
	CHECK( !studio.hasCinemaSensorAndPrint() && studio.cinemaSensorAndPrint() == nullptr );
	CHECK( !studio.hasCinemaRig() && studio.cinemaRig() == nullptr );
	CHECK( !studio.hasCameraController() && studio.cameraController() == nullptr );
	CHECK( !studio.hasOpticalBench() && studio.opticalBench() == nullptr );
	CHECK( !studio.hasFilmAndFilterLab() && studio.filmAndFilterLab() == nullptr );
	CHECK( !studio.hasGenreCameras() && studio.genreCameras() == nullptr );
	CHECK( !studio.hasAutonomousDirector() && studio.autonomousDirector() == nullptr );
	CHECK( !studio.hasCameraTracks() && studio.cameraTracks() == nullptr );
	CHECK( !studio.hasCameraZonesAndOneShot() && studio.cameraZonesAndOneShot() == nullptr );
	CHECK( !studio.hasSmartFollow() && studio.smartFollow() == nullptr );
	CHECK( !studio.hasCameraTrackAutomation() && studio.cameraTrackAutomation() == nullptr );
	CHECK( !studio.hasSequencer() && studio.sequencer() == nullptr );
	CHECK( !studio.hasMasterGaffer() && studio.masterGaffer() == nullptr );
	CHECK( !studio.hasCinematicLightShaping() && studio.cinematicLightShaping() == nullptr );
	CHECK( !studio.hasHeroLookDevOptics() && studio.heroLookDevOptics() == nullptr );
	CHECK( !studio.hasStageCraft() && studio.stageCraft() == nullptr );
	CHECK( !studio.hasLightingTracks() && studio.lightingTracks() == nullptr );
	CHECK( !studio.hasLiveLink() && studio.liveLink() == nullptr );
	CHECK( !studio.hasUniversalAutomation() && studio.universalAutomation() == nullptr );
	CHECK( !studio.hasPredictiveAutomation() && studio.predictiveAutomation() == nullptr );

	// B. Ergonomic bundle: enableCinemaFrontierSuite() enables exactly the 5 Frontier pillars
	auto frontierRes = studio.enableCinemaFrontierSuite();
	CHECK( static_cast<bool>( frontierRes ) );
	CHECK( studio.hasWaveOptics() && studio.waveOptics() != nullptr );
	CHECK( studio.hasAutonomousDirector() && studio.autonomousDirector() != nullptr );
	CHECK( studio.hasMasterGaffer() && studio.masterGaffer() != nullptr );
	CHECK( studio.hasPredictiveAutomation() && studio.predictiveAutomation() != nullptr );
	CHECK( studio.hasUniversalAutomation() && studio.universalAutomation() != nullptr );
	// Unrequested subsystems remain strictly nullptr!
	CHECK( !studio.hasLiveLink() );
	CHECK( !studio.hasStageCraft() );
	CHECK( !studio.hasSequencer() );
	CHECK( !studio.hasGenreCameras() );

	// C. Ergonomic bundle: enableVirtualProductionSuite() on a fresh studio enables LiveLink + StageCraft +
	//    MasterGaffer + CinemaRig while leaving all other 18 subsystems nullptr!
	{
		CinemaAndAutomationStudio vpStudio;
		CHECK( static_cast<bool>( vpStudio.initialize( reg ) ) );
		auto vpRes = vpStudio.enableVirtualProductionSuite();
		CHECK( static_cast<bool>( vpRes ) );
		CHECK( vpStudio.hasLiveLink() && vpStudio.liveLink() != nullptr );
		CHECK( vpStudio.hasStageCraft() && vpStudio.stageCraft() != nullptr );
		CHECK( vpStudio.hasMasterGaffer() && vpStudio.masterGaffer() != nullptr );
		CHECK( vpStudio.hasCinemaRig() && vpStudio.cinemaRig() != nullptr );
		CHECK( !vpStudio.hasWaveOptics() );
		CHECK( !vpStudio.hasAutonomousDirector() );
		CHECK( !vpStudio.hasPredictiveAutomation() );
		CHECK( !vpStudio.hasUniversalAutomation() );
	}

	// D. Lazily enable ALL remaining 17 subsystems and verify idempotency (same pointer on 2nd call!)
	auto* w1 = studio.waveOptics();
	auto w2 = studio.enableWaveOptics();
	CHECK( static_cast<bool>( w2 ) && w2.value() == w1 );

	auto rMulti = studio.enableMultiElementLens();
	CHECK( static_cast<bool>( rMulti ) && rMulti.value() == studio.multiElementLens() &&
		   !rMulti.value()->prescription.surfaces.empty() );
	CHECK( studio.enableMultiElementLens().value() == rMulti.value() );

	auto rSensor = studio.enableCinemaSensorAndPrint();
	CHECK( static_cast<bool>( rSensor ) && rSensor.value() == studio.cinemaSensorAndPrint() );

	auto rRig = studio.enableCinemaRig();
	CHECK( static_cast<bool>( rRig ) && rRig.value() == studio.cinemaRig() );

	auto rCtrl = studio.enableCameraController();
	CHECK( static_cast<bool>( rCtrl ) && rCtrl.value() == studio.cameraController() );

	auto rBench = studio.enableOpticalBench();
	CHECK( static_cast<bool>( rBench ) && rBench.value() == studio.opticalBench() );

	auto rFilmLab = studio.enableFilmAndFilterLab();
	CHECK( static_cast<bool>( rFilmLab ) && rFilmLab.value() == studio.filmAndFilterLab() );

	auto rGenre = studio.enableGenreCameras();
	CHECK( static_cast<bool>( rGenre ) && rGenre.value() == studio.genreCameras() &&
		   rGenre.value()->suite.sideScroller == &rGenre.value()->sideScroller );

	auto rTracks = studio.enableCameraTracks();
	CHECK( static_cast<bool>( rTracks ) && rTracks.value() == studio.cameraTracks() );

	auto rZones = studio.enableCameraZonesAndOneShot();
	CHECK( static_cast<bool>( rZones ) && rZones.value() == studio.cameraZonesAndOneShot() );

	auto rFollow = studio.enableSmartFollow();
	CHECK( static_cast<bool>( rFollow ) && rFollow.value() == studio.smartFollow() );

	auto rTrackAuto = studio.enableCameraTrackAutomation();
	CHECK( static_cast<bool>( rTrackAuto ) && rTrackAuto.value() == studio.cameraTrackAutomation() );

	auto rSeq = studio.enableSequencer();
	CHECK( static_cast<bool>( rSeq ) && rSeq.value() == studio.sequencer() );

	auto rShaping = studio.enableCinematicLightShaping();
	CHECK( static_cast<bool>( rShaping ) && rShaping.value() == studio.cinematicLightShaping() );

	auto rHero = studio.enableHeroLookDevOptics();
	CHECK( static_cast<bool>( rHero ) && rHero.value() == studio.heroLookDevOptics() );

	auto rStage = studio.enableStageCraft();
	CHECK( static_cast<bool>( rStage ) && rStage.value() == studio.stageCraft() );

	auto rLightTracks = studio.enableLightingTracks();
	CHECK( static_cast<bool>( rLightTracks ) && rLightTracks.value() == studio.lightingTracks() );

	auto rLiveLink = studio.enableLiveLink();
	CHECK( static_cast<bool>( rLiveLink ) && rLiveLink.value() == studio.liveLink() );

	// Confirm all 22 has*() predicates are now true
	CHECK( studio.hasWaveOptics() && studio.hasMultiElementLens() && studio.hasCinemaSensorAndPrint() &&
		   studio.hasCinemaRig() && studio.hasCameraController() && studio.hasOpticalBench() &&
		   studio.hasFilmAndFilterLab() && studio.hasGenreCameras() && studio.hasAutonomousDirector() &&
		   studio.hasCameraTracks() && studio.hasCameraZonesAndOneShot() && studio.hasSmartFollow() &&
		   studio.hasCameraTrackAutomation() && studio.hasSequencer() && studio.hasMasterGaffer() &&
		   studio.hasCinematicLightShaping() && studio.hasHeroLookDevOptics() && studio.hasStageCraft() &&
		   studio.hasLightingTracks() && studio.hasLiveLink() && studio.hasUniversalAutomation() &&
		   studio.hasPredictiveAutomation() );

	std::cout << "[PASS] 2. Zero-cost opt-in, suite bundles & lazy enable*() across all 22 subsystems\n";
}

// ============================================================================
// 3. End-to-End Unified evaluateFrame() Cross-Subsystem Synergy Pipeline
// ============================================================================
void testEndToEndUnifiedDirectorPipeline() {
	using namespace engine::api;
	using namespace engine::core;
	using namespace engine::core::fields;
	using namespace engine::events;
	using namespace engine::units;
	using namespace engine::cinematics::cinema_frontier;
	using namespace engine::cinematics::vp;

	ConfigRegistry reg;

	// Set up shared PhysicalFieldBus + EventBus
	auto pfbCfgRes = loadConfig<PhysicalFieldBusConfig>( reg );
	CHECK( static_cast<bool>( pfbCfgRes ) );
	PhysicalFieldBus fieldBus( pfbCfgRes.value() );
	const auto windHandle = fieldBus.velocityPressure().registerProducer( &sampleSyntheticWindProducer, nullptr );
	const auto weatherHandle = fieldBus.thermalPhase().registerProducer( &sampleSyntheticWeatherProducer, nullptr );
	CHECK( windHandle != kInvalidProducerHandle );
	CHECK( weatherHandle != kInvalidProducerHandle );

	// Inject a blast overpressure impulse onto the shared PhysicalFieldBus
	fieldBus.beginFrame();
	PressureImpulseEventGpu blastEv{};
	blastEv.worldX = 0.0f;
	blastEv.worldY = -2.0f;
	blastEv.worldZ = 1.5f;
	blastEv.overpressurePa = 1800.0f;
	blastEv.impulseDirX = 1.0f;
	blastEv.impulseDirY = 0.0f;
	blastEv.impulseDirZ = 0.0f;
	blastEv.sourceAndFlags = packPressureImpulseMeta( kPressureSourceBlastShock, kPressureFlagNone );
	CHECK( fieldBus.velocityPressure().pushPressureImpulse( blastEv ) );

	auto ebCfgRes = loadConfig<EventBusConfig>( reg );
	CHECK( static_cast<bool>( ebCfgRes ) );
	EventBus eventBus( ebCfgRes.value() );

	// Initialize CinemaAndAutomationStudio with Frontier Suite + VP/Tracks/Rig/Controller
	CinemaAndAutomationStudio studio;
	CHECK( static_cast<bool>( studio.initialize( reg ) ) );
	studio.bindBuses( &fieldBus, &eventBus );
	CHECK( studio.physicalFieldBus() == &fieldBus );
	CHECK( studio.eventBus() == &eventBus );

	CHECK( static_cast<bool>( studio.enableCinemaFrontierSuite() ) );
	CHECK( static_cast<bool>( studio.enableLiveLink() ) );
	CHECK( static_cast<bool>( studio.enableStageCraft() ) );
	CHECK( static_cast<bool>( studio.enableCameraController() ) );
	CHECK( static_cast<bool>( studio.enableCameraTrackAutomation() ) );
	CHECK( static_cast<bool>( studio.enableLightingTracks() ) );
	CHECK( static_cast<bool>( studio.enableCinemaRig() ) );
	CHECK( static_cast<bool>( studio.enableSequencer() ) );

	// Synthetic 48 kHz voiced PCM speech block for real-time Audio-to-FACS lip-sync
	std::array<float, 512> pcmSpeech{};
	for ( size_t i = 0u; i < pcmSpeech.size(); ++i ) {
		const float t = static_cast<float>( i ) / 48000.0f;
		pcmSpeech[i] = 0.45f * std::sin( 2.0f * 3.14159265f * 440.0f * t );
	}

	// Two-subject ensemble scene for AutonomousDirector & Attention AF
	std::array<ActorStagePose, 2> actors{};
	actors[0].actorId = 10u;
	actors[0].worldPos = simd_make_float3( -0.8f, 0.0f, 0.0f );
	actors[0].eyePos = simd_make_float3( -0.8f, 0.0f, 1.62f );
	actors[0].lookDir = simd_make_float3( 1.0f, 0.0f, 0.0f );
	actors[0].speakingWeight01 = 0.85f;
	actors[0].threatWeight01 = 0.30f;

	actors[1].actorId = 20u;
	actors[1].worldPos = simd_make_float3( 0.8f, 0.0f, 0.0f );
	actors[1].eyePos = simd_make_float3( 0.8f, 0.0f, 1.60f );
	actors[1].lookDir = simd_make_float3( -1.0f, 0.0f, 0.0f );
	actors[1].speakingWeight01 = 0.15f;
	actors[1].threatWeight01 = 0.70f;

	CinemaFrameInput frameIn{};
	frameIn.cameraPosM = Pos3Meters{ 0.0f, -4.0f, 1.62f };
	frameIn.subjectPosM = Pos3Meters{ 0.0f, 0.0f, 1.62f };
	frameIn.subjectForward = simd_make_float3( 0.0f, -1.0f, 0.0f );
	frameIn.actors = actors;
	frameIn.audioSubjectId = 10u;
	frameIn.audioPcmBlock = pcmSpeech;
	frameIn.audioSampleRateHz = 48000.0f;
	frameIn.musicalBpm = 128.0f;
	frameIn.beatPulseThisFrame = true;
	frameIn.actionVelocityMps = 3.2f;
	frameIn.directorIntent = "intimate tension";
	frameIn.directorIntentIntensity01 = 1.0f;
	frameIn.requestedStrobeRateHz = 18.0f; // Illegal strobe rate -> must be clamped to <= 3.0 Hz!
	frameIn.audioPeakSplDb = 112.0f;       // Illegal peak SPL -> must be clamped to <= 98.0 dB!
	frameIn.syncDmxToLiveLink = true;

	auto frameRes = studio.evaluateFrame( Seconds{ 1.0f / 60.0f }, frameIn );
	CHECK( static_cast<bool>( frameRes ) );
	if ( frameRes ) {
		const auto& out = frameRes.value();

		// Stage 1: LiveLink Genlock + Audio-to-FACS + PhysicalFieldBus Blast/Wind/Rain
		CHECK( out.genlockValid );
		CHECK( out.audioFacsValid );
		CHECK( out.audioFacs.broadbandRms > 0.10f );
		CHECK( out.effectiveSpeechRms01 > 0.10f );
		CHECK( out.fieldBusSampled );
		CHECK( out.sampledWindSpeedMps >= 11.0f );
		CHECK( out.sampledBlastOverpressurePa >= 1799.0f );
		CHECK( out.sampledRainRateMmHr >= 13.9f );

		// Stage 2: Semantic Intent + STL Monitor Trigger -> UniversalAutomation MasterCue & Blast Fan-out
		CHECK( out.intentExpanded );
		CHECK( out.intentResult.bindingCount > 0u );
		CHECK( out.stlMonitorsEvaluated >= 1u );
		CHECK( out.stlTriggersFired >= 1u );
		CHECK( out.arbitrationRan );
		CHECK( out.arbitrationReport.wcagInvariantPreserved == 1u );
		CHECK( out.universalAutomationRan );
		CHECK( out.automationSummary.lastFiredCueId == CinemaAndAutomationStudio::kDefaultTensionCueId );
		CHECK( out.domain1.lightingRimDimmer01 >= 1.60f );

		// Stage 3: AutonomousDirector Multi-Cam + Grammar + CameraTrackAutomation
		CHECK( out.autonomousDirectorRan );
		CHECK( out.directorOutput.active );
		CHECK( out.cameraTrackAutomationRan );
		CHECK( out.resolvedFocalLengthMm >= 8.0f && out.resolvedFocalLengthMm <= 600.0f );
		CHECK( out.resolvedEffectiveFocalMm > 0.0f );

		// Stage 4: WaveOptics Lenses & Photochemical Sensor (with rain contamination from PhysicalFieldBus!)
		CHECK( out.waveOpticsRan );
		CHECK( out.activeGhostCount > 0u );
		CHECK( out.rainContaminationBlurPx > 0.0f );
		CHECK( out.waveOpticsAllFinite );
		CHECK( std::isfinite( out.meanPhotochemSensorRgb.x ) && std::isfinite( out.meanPhotochemSensorRgb.y ) &&
			   std::isfinite( out.meanPhotochemSensorRgb.z ) );

		// Stage 5: MasterGaffer Portrait / DI Color & Scopes + StageCraft + LiveLink sACN DMX Sync
		CHECK( out.masterGafferRan );
		CHECK( out.portraitSolution.achievedKeyLux > 0.0f );
		CHECK( out.portraitSolution.achievedKeyToFillRatio > 1.0f );
		CHECK( out.diScopes.totalPixels == 8u );
		CHECK( out.dmxSynced );
		CHECK( out.dmxSync.packetValid );
		CHECK( out.dmxSync.packetStatus == DmxPacketStatus::Ok );
		CHECK( out.dmxSync.protocol == DmxProtocolKind::SacnE131 );
		CHECK( out.dmxSync.encodedPacketBytes > 0u );
		CHECK( out.dmxSync.fixturesSynced >= 4u );
		CHECK( studio.stageCraft()->volumeState.outerWallKelvin >= 1667.0f );

		// Stage 6: Non-Bypassable WCAG 2.3.1 / ITU-R BT.1702 Safety Governor
		CHECK( out.safety.compliant );
		CHECK( out.safety.strobeRateClamped );
		CHECK( out.safety.audioSplClamped );
		CHECK( out.resolvedStrobeRateHz <= 3.0f + 1e-4f );
		CHECK( out.safety.governedStrobeRateHz <= 3.0f + 1e-4f );
		CHECK( out.safety.governedAudioPeakSplDb <= 98.0f + 1e-3f );
	}

	studio.unbindBuses();
	CHECK( studio.physicalFieldBus() == nullptr );
	CHECK( studio.eventBus() == nullptr );

	std::cout << "[PASS] 3. End-to-end unified evaluateFrame() synergy pipeline (all 6 stages + sACN)\n";
}

// ============================================================================
// 4. Non-Bypassable WCAG 2.3.1 / ITU-R BT.1702 Flash & Reduced-Motion Governor
// ============================================================================
void testWcagSafetyAndReducedMotionGovernor() {
	using namespace engine::api;
	using namespace engine::core;
	using namespace engine::core::automation;
	using namespace engine::units;

	ConfigRegistry reg;
	CinemaAndAutomationStudio studio;
	CHECK( static_cast<bool>( studio.initialize( reg ) ) );

	SafetyGovernorProfile prof{};
	prof.maxFlashesPerSec = 3.0f;
	prof.flashLuminanceDeltaThreshold = 0.10f;
	prof.maxAudioPeakSplDb = 96.0f;
	prof.reducedMotionEnabled = 1u;
	prof.reducedMotionMaxDutchRollDeg = 3.0f;
	prof.reducedMotionMaxFovWarpDelta = 0.05f;
	prof.reducedMotionMaxTrauma01 = 0.15f;
	studio.setSafetyProfile( prof );

	bool sawLuminanceClamp = false;
	uint32_t maxFlashesSuppressed = 0u;

	// Drive 12 rapid alternating high-contrast frames inside 0.20 s (well under 1.0 s window!)
	for ( uint32_t f = 0u; f < 12u; ++f ) {
		CinemaFrameInput in{};
		in.requestedStrobeRateHz = 20.0f;
		in.proposedLuminanceOverride01 = ( ( f % 2u ) == 0u ) ? 0.05f : 0.95f;
		in.requestedDutchRollDeg = 15.0f;
		in.requestedFovWarpFactor = 1.35f;
		in.requestedTrauma01 = 0.85f;
		in.audioPeakSplDb = 110.0f;

		auto res = studio.evaluateFrame( Seconds{ 1.0f / 60.0f }, in );
		CHECK( static_cast<bool>( res ) );
		if ( res ) {
			const auto& s = res.value().safety;
			CHECK( s.compliant );
			CHECK( s.strobeRateClamped );
			CHECK( s.audioSplClamped );
			CHECK( s.reducedMotionClamped );
			CHECK( s.governedStrobeRateHz <= 3.0f + 1e-4f );
			CHECK( s.flashesInRolling1Sec <= 3u );
			CHECK( s.governedDutchRollDeg <= 3.0f + 1e-4f );
			CHECK( s.governedFovWarpFactor <= 1.05f + 1e-4f );
			CHECK( s.governedTrauma01 <= 0.15f + 1e-4f );
			CHECK( s.governedAudioPeakSplDb <= 96.0f + 1e-3f );
			if ( s.luminanceFlashClamped ) {
				sawLuminanceClamp = true;
			}
			maxFlashesSuppressed = std::max( maxFlashesSuppressed, s.flashesSuppressedTotal );
		}
	}

	CHECK( sawLuminanceClamp );
	CHECK( maxFlashesSuppressed > 0u );

	// Direct standalone evaluateSafetyEnvelope() check
	SafetyEnvelopeInput envIn{};
	envIn.simTimeSec = 10.0;
	envIn.requestedStrobeRateHz = 12.0f;
	envIn.proposedCompositeLuminance01 = 0.50f;
	envIn.requestedDutchRollDeg = -18.0f;
	envIn.requestedFovWarpFactor = 0.70f;
	envIn.requestedTrauma01 = 0.65f;
	envIn.requestedAudioPeakSplDb = 104.0f;
	auto envRes = studio.evaluateSafetyEnvelope( envIn );
	CHECK( static_cast<bool>( envRes ) );
	if ( envRes ) {
		CHECK( envRes.value().compliant );
		CHECK( envRes.value().strobeRateClamped );
		CHECK( envRes.value().reducedMotionClamped );
		CHECK( envRes.value().audioSplClamped );
		CHECK_NEAR( envRes.value().governedStrobeRateHz, 3.0f, 1e-4f );
		CHECK_NEAR( envRes.value().governedDutchRollDeg, -3.0f, 1e-4f );
		CHECK_NEAR( envRes.value().governedFovWarpFactor, 0.95f, 1e-4f );
		CHECK_NEAR( envRes.value().governedTrauma01, 0.15f, 1e-4f );
		CHECK_NEAR( envRes.value().governedAudioPeakSplDb, 96.0f, 1e-3f );
	}

	std::cout << "[PASS] 4. WCAG 2.3.1 / ITU-R BT.1702 flash-pair & reduced-motion safety governor\n";
}

// ============================================================================
// 5. Fluent ShotComposer, Director Intent Parser, Master Cues & DMX Sync
// ============================================================================
void testFluentShotComposerMasterCueAndDmxSync() {
	using namespace engine::api;
	using namespace engine::core;
	using namespace engine::core::automation;
	using namespace engine::cinematics::vp;
	using namespace engine::units;

	// Verify semantic Director Intent parser across distinct moods
	{
		const auto storm = parseDirectorIntent( "superstorm dread" );
		CHECK( storm.preset == DirectorIntentPreset::SuperstormDread );
		CHECK( storm.tensionBias01 > 0.8f );

		const auto dawn = parseDirectorIntent( "pastoral golden dawn" );
		CHECK( dawn.preset == DirectorIntentPreset::PastoralDawn );
		CHECK( dawn.suggestedColorTempK < 4000.0f );

		const auto intimate = parseDirectorIntent( "intimate tension" );
		CHECK( intimate.preset == DirectorIntentPreset::NoirClimax );
		CHECK( intimate.tensionBias01 > 0.65f );
	}

	ConfigRegistry reg;
	CinemaAndAutomationStudio studio;
	CHECK( static_cast<bool>( studio.initialize( reg ) ) );
	CHECK( static_cast<bool>( studio.enableCinemaFrontierSuite() ) );
	CHECK( static_cast<bool>( studio.enableCameraController() ) );
	CHECK( static_cast<bool>( studio.enableLiveLink() ) );

	// Fluent chainable ShotComposer recipe
	auto shotRes = studio.composeShot()
					   .focusAt( Meters{ 2.4f } )
					   .apertureTStop( 2.0f )
					   .focalLengthMm( 50.0f )
					   .withIntent( "intimate tension" )
					   .withKeyToFillRatio( 4.0f )
					   .apply();
	CHECK( static_cast<bool>( shotRes ) );
	if ( shotRes ) {
		const auto& snap = shotRes.value();
		CHECK_NEAR( snap.focusDistanceM, 2.4f, 1e-4f );
		CHECK_NEAR( snap.apertureTStop, 2.0f, 1e-4f );
		CHECK_NEAR( snap.focalLengthMm, 50.0f, 1e-4f );
		CHECK_NEAR( snap.keyToFillRatio, 4.0f, 1e-4f );
		CHECK( snap.hasIntent );
		CHECK( snap.intentPreset == DirectorIntentPreset::NoirClimax );
		CHECK( snap.expandedIntentBindingCount > 0u );
	}

	// Verify ShotComposer recipe flows cleanly into evaluateFrame()
	CinemaFrameInput in{};
	auto f1 = studio.evaluateFrame( Seconds{ 1.0f / 60.0f }, in );
	CHECK( static_cast<bool>( f1 ) );
	if ( f1 ) {
		CHECK_NEAR( f1.value().resolvedFocusDistanceM, 2.4f, 1e-3f );
		CHECK_NEAR( f1.value().resolvedApertureTStop, 2.0f, 1e-3f );
		CHECK_NEAR( f1.value().resolvedFocalLengthMm, 50.0f, 1e-3f );
		CHECK_NEAR( f1.value().portraitSolution.targetKeyToFillRatio, 4.0f, 1e-3f );
	}

	// Register a custom Master Cue and trigger it via studio.triggerMasterCue()
	constexpr uint32_t kCustomCueId = 4201u;
	MasterCueDesc cue{};
	cue.cueId = kCustomCueId;
	cue.quantizeGrid = QuantizeGrid::Immediate;
	cue.enabled = 1u;
	std::array<MasterCueChannelTarget, 1> cueTargets{};
	cueTargets[0].param = AutomationParamId::LightingKeyDimmer01;
	cueTargets[0].blendMode = BlendMode::Override;
	cueTargets[0].priority = 140;
	cueTargets[0].fadeDurationSec = 0.0f;
	cueTargets[0].targetValue = 1.85f;
	CHECK( studio.universalAutomation()->addMasterCue( cue, cueTargets ) != kInvalidAutomationHandle );

	auto trigRes = studio.triggerMasterCue( kCustomCueId );
	CHECK( static_cast<bool>( trigRes ) );
	auto f2 = studio.evaluateFrame( Seconds{ 1.0f / 60.0f }, in );
	CHECK( static_cast<bool>( f2 ) );
	if ( f2 ) {
		CHECK( f2.value().automationSummary.lastFiredCueId == kCustomCueId );
		CHECK_NEAR( f2.value().domain1.lightingKeyDimmer01, 1.85f, 1e-2f );
	}

	// Standalone DMX sync across both Art-Net 4 and ANSI E1.31 sACN wire encodings
	auto artRes = studio.syncDmxToLiveLink( DmxProtocolKind::ArtNet4 );
	CHECK( static_cast<bool>( artRes ) );
	if ( artRes ) {
		CHECK( artRes.value().packetValid );
		CHECK( artRes.value().protocol == DmxProtocolKind::ArtNet4 );
		CHECK( artRes.value().encodedPacketBytes > 0u );
		CHECK( artRes.value().fixturesSynced >= 4u );
	}

	auto sacnRes = studio.syncDmxToLiveLink( DmxProtocolKind::SacnE131 );
	CHECK( static_cast<bool>( sacnRes ) );
	if ( sacnRes ) {
		CHECK( sacnRes.value().packetValid );
		CHECK( sacnRes.value().protocol == DmxProtocolKind::SacnE131 );
		CHECK( sacnRes.value().encodedPacketBytes > 0u );
		CHECK( sacnRes.value().fixturesSynced >= 4u );
	}

	std::cout << "[PASS] 5. Fluent ShotComposer, MasterCue trigger & Art-Net/sACN DMX sync\n";
}

// ============================================================================
// 6. Explicit Typed Error Diagnostics (NotInitialized / InvalidArgument /
//    CinemaFailure / AutomationFailure)
// ============================================================================
void testErrorPaths() {
	using namespace engine::api;
	using namespace engine::core;
	using namespace engine::units;

	// A. Uninitialized studio fails cleanly with StudioErrorCode::NotInitialized
	{
		CinemaAndAutomationStudio uninit;
		CHECK( !uninit.initialized() );

		auto eWave = uninit.enableWaveOptics();
		CHECK( !static_cast<bool>( eWave ) && eWave.error().code == StudioErrorCode::NotInitialized );

		auto eSuite = uninit.enableCinemaFrontierSuite();
		CHECK( !static_cast<bool>( eSuite ) && eSuite.error().code == StudioErrorCode::NotInitialized );

		auto eVp = uninit.enableVirtualProductionSuite();
		CHECK( !static_cast<bool>( eVp ) && eVp.error().code == StudioErrorCode::NotInitialized );

		CinemaFrameInput in{};
		auto eFrame = uninit.evaluateFrame( Seconds{ 1.0f / 60.0f }, in );
		CHECK( !static_cast<bool>( eFrame ) && eFrame.error().code == StudioErrorCode::NotInitialized );

		auto eShot = uninit.composeShot().focalLengthMm( 50.0f ).apply();
		CHECK( !static_cast<bool>( eShot ) && eShot.error().code == StudioErrorCode::NotInitialized );

		auto eCue = uninit.triggerMasterCue( 1u );
		CHECK( !static_cast<bool>( eCue ) && eCue.error().code == StudioErrorCode::NotInitialized );

		auto eDmx = uninit.syncDmxToLiveLink();
		CHECK( !static_cast<bool>( eDmx ) && eDmx.error().code == StudioErrorCode::NotInitialized );

		SafetyEnvelopeInput sIn{};
		auto eSafe = uninit.evaluateSafetyEnvelope( sIn );
		CHECK( !static_cast<bool>( eSafe ) && eSafe.error().code == StudioErrorCode::NotInitialized );
	}

	// B. Initialized studio validates arguments, optics bounds & subsystem preconditions
	{
		ConfigRegistry reg;
		CinemaAndAutomationStudio studio;
		CHECK( static_cast<bool>( studio.initialize( reg ) ) );

		// InvalidArgument checks
		CinemaFrameInput in{};
		auto eNegDt = studio.evaluateFrame( Seconds{ -0.01f }, in );
		CHECK( !static_cast<bool>( eNegDt ) && eNegDt.error().code == StudioErrorCode::InvalidArgument );

		auto eNanDt = studio.evaluateFrame( Seconds{ std::numeric_limits<float>::quiet_NaN() }, in );
		CHECK( !static_cast<bool>( eNanDt ) && eNanDt.error().code == StudioErrorCode::InvalidArgument );

		auto eBigDt = studio.evaluateFrame( Seconds{ 2.5f }, in );
		CHECK( !static_cast<bool>( eBigDt ) && eBigDt.error().code == StudioErrorCode::InvalidArgument );

		auto eZeroCue = studio.triggerMasterCue( 0u );
		CHECK( !static_cast<bool>( eZeroCue ) && eZeroCue.error().code == StudioErrorCode::InvalidArgument );

		SafetyEnvelopeInput badSafe{};
		badSafe.proposedCompositeLuminance01 = std::numeric_limits<float>::quiet_NaN();
		auto eNanSafe = studio.evaluateSafetyEnvelope( badSafe );
		CHECK( !static_cast<bool>( eNanSafe ) && eNanSafe.error().code == StudioErrorCode::InvalidArgument );

		// CinemaFailure checks (invalid optical recipe & disabled LiveLink DMX sync)
		auto eBadFocal = studio.composeShot().focalLengthMm( 1.0f ).apply();
		CHECK( !static_cast<bool>( eBadFocal ) && eBadFocal.error().code == StudioErrorCode::CinemaFailure );

		auto eBadAperture = studio.composeShot().apertureTStop( 0.2f ).apply();
		CHECK( !static_cast<bool>( eBadAperture ) &&
			   eBadAperture.error().code == StudioErrorCode::CinemaFailure );

		auto eBadRatio = studio.composeShot().withKeyToFillRatio( 0.5f ).apply();
		CHECK( !static_cast<bool>( eBadRatio ) && eBadRatio.error().code == StudioErrorCode::CinemaFailure );

		auto eNoLiveLink = studio.syncDmxToLiveLink();
		CHECK( !static_cast<bool>( eNoLiveLink ) && eNoLiveLink.error().code == StudioErrorCode::CinemaFailure );

		// AutomationFailure checks (disabled UniversalAutomation & unregistered MasterCue ID)
		auto eNoAuto = studio.triggerMasterCue( 77777u );
		CHECK( !static_cast<bool>( eNoAuto ) && eNoAuto.error().code == StudioErrorCode::AutomationFailure );

		CHECK( static_cast<bool>( studio.enableUniversalAutomation() ) );
		auto eMissingCue = studio.triggerMasterCue( 77777u );
		CHECK( !static_cast<bool>( eMissingCue ) &&
			   eMissingCue.error().code == StudioErrorCode::AutomationFailure );
	}

	std::cout << "[PASS] 6. Typed error diagnostics (NotInitialized / InvalidArgument / CinemaFailure / "
				 "AutomationFailure)\n";
}

} // namespace

int main() {
	@autoreleasepool {
		testStrictConfigAndNegativeControls();
		testZeroCostOptInAndAllSubsystems();
		testEndToEndUnifiedDirectorPipeline();
		testWcagSafetyAndReducedMotionGovernor();
		testFluentShotComposerMasterCueAndDmxSync();
		testErrorPaths();

		if ( gFailures != 0 ) {
			std::cerr << "[CinemaAndAutomationStudioTest] FAILED with " << gFailures << " failure(s)\n";
			return 1;
		}
		std::cout << "[CinemaAndAutomationStudioTest] ALL TESTS PASSED!\n";
		return 0;
	}
}
