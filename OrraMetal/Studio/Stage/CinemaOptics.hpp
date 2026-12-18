#pragma once

// Wave-optics cinema lenses and photochemical film sensors: backed by the engine's
// WaveOpticsLensesAndPhotochemicalSensor, CinemaSensorAndPrint and PhysicalLens CPU physics.
// Emits live bokeh CoC, focus breathing, diffraction/MTF, thin-film ghosting, dynamic range,
// highlight roll-off, halation, gate weave and Selwyn grain telemetry curves.

#include "Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.hpp"
#include "Engine/Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor.hpp"
#include "Engine/Camera/PhysicalLens.hpp"
#include "Show.hpp"
#include "Stage.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace orra::stage {

namespace optics = ::engine::camera::cinema_frontier;

enum class LensCoatingPreset : uint8_t {
	UncoatedVintage = 0,
	SingleMgF2 = 1,
	DualVCoat = 2,
	MultiLayerBBAR = 3,
	SuperMultiCoat = 4,
};

struct WaveOpticsLensDesc {
	float focalLengthMm = 50.f;
	float tStop = 2.0f;
	float focusDistanceM = 3.5f;
	float anamorphicSqueeze = 1.0f;
	uint32_t bladeCount = 9u;
	LensCoatingPreset coatingPreset = LensCoatingPreset::MultiLayerBBAR;
	float focusBreathingGain = 0.08f;
	float anamorphicMumpsCoeff = 0.12f;
	float petzvalCurvatureCoeff = 0.0f;
	float barrelLengthMm = 55.f;
	float probeDepthM = 12.0f;
	float sensorWidthMm = 36.f;
	float sensorHeightMm = 24.f;
	float rainContamination01 = 0.f;
	float fogContamination01 = 0.f;
	bool followCamera = true;
};

struct PhotochemSensorDesc {
	optics::NegativeStockId stockId = optics::NegativeStockId::Kodak5219_500T;
	float iso = 800.f;
	float exposureEv = 0.f;
	float halationStrength = 0.38f;
	float gateWeave = 0.25f;
	optics::FilmFormatGateId filmGauge = optics::FilmFormatGateId::Super35_3Perf;
	optics::PrintStockId printStock = optics::PrintStockId::Kodak2383_D65;
	float shutterAngleDeg = 180.f;
	float readoutTimeMs = 16.f;
	float pushPullStops = 0.f;
	float bleachBypass01 = 0.f;
	bool enableDualGain = true;
};

class CinemaOptics final : public System {
public:
	static void describe( std::vector<Kind>& kinds, const optics::WaveOpticsAndPhotochemConfig& cfg,
						  const optics::CinemaSensorAndPrintConfig& sensorCfg ) {
		{
			WaveOpticsLensDesc usual{};
			usual.focalLengthMm = cfg.defaultFocalLengthMm;
			usual.tStop = cfg.defaultApertureTStop;
			usual.focusDistanceM = cfg.defaultFocusDistM;
			usual.focusBreathingGain = cfg.defaultFocusBreathingGain;
			usual.barrelLengthMm = cfg.defaultBarrelLengthMm;
			usual.sensorWidthMm = cfg.defaultSensorWidthMm;
			usual.sensorHeightMm = cfg.defaultSensorHeightMm;
			Kind lens = Kind::of<WaveOpticsLensDesc>( "lens", "wave_optics" );
			lens.rules = describe::rules( usual );
			kinds.push_back( std::move( lens )
								 .link( "camera", { "camera.camera" } )
								 .reach( "focusDistanceM", { .from = "camera", .other = "followCamera", .values = { "false" } } )
								 .looks( "picture", "glass" )
								 .first( { "focalLengthMm", "tStop", "focusDistanceM", "anamorphicSqueeze",
										   "bladeCount", "coatingPreset" } ) );
		}
		{
			PhotochemSensorDesc usual{};
			usual.stockId = sensorCfg.film.negative.id;
			usual.iso = sensorCfg.sensor.iso;
			usual.halationStrength = cfg.defaultHalationIntensity;
			usual.gateWeave = cfg.defaultGateWeaveAmpPx;
			usual.filmGauge = sensorCfg.film.formatGate;
			usual.printStock = sensorCfg.film.print.id;
			usual.shutterAngleDeg = cfg.defaultShutterAngleDeg;
			usual.readoutTimeMs = cfg.defaultReadoutTimeMs;
			usual.enableDualGain = sensorCfg.sensor.enableDualGain;
			Kind sensor = Kind::of<PhotochemSensorDesc>( "sensor", "photochem" );
			sensor.rules = describe::rules( usual );
			kinds.push_back( std::move( sensor )
								 .looks( "picture", "glass" )
								 .first( { "stockId", "iso", "exposureEv", "halationStrength", "gateWeave" } ) );
		}
	}

	void build( Setting& setting, Recorder& ) override {
		cfg_ = configured<optics::WaveOpticsAndPhotochemConfig>(
			setting, "Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor" );
		sensorCfg_ = configured<optics::CinemaSensorAndPrintConfig>(
			setting, "Camera/CinemaFrontier/CinemaSensorAndPrint" );

		WaveOpticsLensDesc usualLens{};
		usualLens.focalLengthMm = cfg_.defaultFocalLengthMm;
		usualLens.tStop = cfg_.defaultApertureTStop;
		usualLens.focusDistanceM = cfg_.defaultFocusDistM;
		usualLens.focusBreathingGain = cfg_.defaultFocusBreathingGain;
		usualLens.barrelLengthMm = cfg_.defaultBarrelLengthMm;
		usualLens.sensorWidthMm = cfg_.defaultSensorWidthMm;
		usualLens.sensorHeightMm = cfg_.defaultSensorHeightMm;

		PhotochemSensorDesc usualSensor{};
		usualSensor.stockId = sensorCfg_.film.negative.id;
		usualSensor.iso = sensorCfg_.sensor.iso;
		usualSensor.halationStrength = cfg_.defaultHalationIntensity;
		usualSensor.gateWeave = cfg_.defaultGateWeaveAmpPx;
		usualSensor.filmGauge = sensorCfg_.film.formatGate;
		usualSensor.printStock = sensorCfg_.film.print.id;
		usualSensor.shutterAngleDeg = cfg_.defaultShutterAngleDeg;
		usualSensor.readoutTimeMs = cfg_.defaultReadoutTimeMs;
		usualSensor.enableDualGain = sensorCfg_.sensor.enableDualGain;

		for ( const Item& item : setting.document.items ) {
			if ( item.kind == "lens.wave_optics" ) {
				const auto desc = made<WaveOpticsLensDesc>( item, setting.faults, {}, { "camera" }, usualLens );
				if ( !desc )
					continue;
				if ( desc->focalLengthMm < 4.f || desc->focalLengthMm > 2000.f ) {
					setting.faults.push_back( { item.id, "focalLengthMm", "must be 4 to 2000 mm" } );
					continue;
				}
				if ( desc->tStop < 0.7f || desc->tStop > 64.f ) {
					setting.faults.push_back( { item.id, "tStop", "must be 0.7 to 64" } );
					continue;
				}
				if ( desc->focusDistanceM < 0.05f ) {
					setting.faults.push_back( { item.id, "focusDistanceM", "must be at least 0.05 m" } );
					continue;
				}
				if ( desc->anamorphicSqueeze < 0.5f || desc->anamorphicSqueeze > 4.f ) {
					setting.faults.push_back( { item.id, "anamorphicSqueeze", "must be 0.5 to 4.0" } );
					continue;
				}
				if ( desc->bladeCount > 24u ) {
					setting.faults.push_back( { item.id, "bladeCount", "must be 0 to 24 blades" } );
					continue;
				}
				lenses_.push_back( { item.id, std::string( item.values.at( "camera" ).string() ), *desc } );
			} else if ( item.kind == "sensor.photochem" ) {
				const auto desc = made<PhotochemSensorDesc>( item, setting.faults, {}, {}, usualSensor );
				if ( !desc )
					continue;
				if ( desc->iso < 25.f || desc->iso > 102400.f ) {
					setting.faults.push_back( { item.id, "iso", "must be 25 to 102400" } );
					continue;
				}
				if ( desc->halationStrength < 0.f || desc->halationStrength > 10.f ) {
					setting.faults.push_back( { item.id, "halationStrength", "must be 0 to 10" } );
					continue;
				}
				if ( desc->gateWeave < 0.f || desc->gateWeave > 16.f ) {
					setting.faults.push_back( { item.id, "gateWeave", "must be 0 to 16 px" } );
					continue;
				}
				sensors_.push_back( { item.id, *desc } );
			}
		}

		if ( !lenses_.empty() || !sensors_.empty() ) {
			optics::WaveOpticsAndPhotochemConfig hostCfg = cfg_;
			hostCfg.sensorViewportWidth = 8u;
			hostCfg.sensorViewportHeight = 8u;
			hostCfg.maxGhostSpots = 256u;
			hostCfg.maxSpecialtyQueries = 16u;
			engine_.reconfigure( hostCfg );
		}
	}

	void step( Frame& frame, Recorder& record ) override {
		if ( lenses_.empty() && sensors_.empty() )
			return;
		stepLenses( frame, record );
		stepSensors( frame, record );
	}

private:
	struct LensEntry {
		std::string id, camera;
		WaveOpticsLensDesc desc;
	};
	struct SensorEntry {
		std::string id;
		PhotochemSensorDesc desc;
	};

	[[nodiscard]] static uint32_t coatingLayersOf( LensCoatingPreset preset ) noexcept {
		switch ( preset ) {
			case LensCoatingPreset::UncoatedVintage:
				return 0u;
			case LensCoatingPreset::SingleMgF2:
				return 1u;
			case LensCoatingPreset::DualVCoat:
				return 2u;
			case LensCoatingPreset::MultiLayerBBAR:
				return 3u;
			case LensCoatingPreset::SuperMultiCoat:
				return 4u;
		}
		return 3u;
	}

	[[nodiscard]] static uint32_t gaugeKindOf( optics::FilmFormatGateId gate ) noexcept {
		switch ( gate ) {
			case optics::FilmFormatGateId::IMAX_15Perf_65mm:
				return optics::kGaugeImax70mm15Perf;
			case optics::FilmFormatGateId::MediumFormat_645:
				return optics::kGauge65mm5Perf;
			case optics::FilmFormatGateId::FullFrame_36x24:
				return optics::kGaugeVistaVision;
			case optics::FilmFormatGateId::Super35_3Perf:
				return optics::kGauge35mm3Perf;
			case optics::FilmFormatGateId::Super16:
				return optics::kGaugeSuper16;
		}
		return optics::kGauge35mm4Perf;
	}

	[[nodiscard]] static uint32_t printStockOf( optics::PrintStockId stock ) noexcept {
		switch ( stock ) {
			case optics::PrintStockId::Kodak2383_D65:
			case optics::PrintStockId::Kodak2383_D55:
				return optics::kPrintKodak2383;
			case optics::PrintStockId::Fuji3513:
				return optics::kPrintFuji3513;
			case optics::PrintStockId::SilverGelatin_BW:
			case optics::PrintStockId::Custom:
				return optics::kPrintNeutral;
		}
		return optics::kPrintKodak2383;
	}

	[[nodiscard]] static double diffractionMtfAt( double freqLpMm, double fNumber, double lambdaNm ) noexcept {
		const double lamMm = lambdaNm * 1.e-6;
		const double cutoff = 1. / std::max( lamMm * std::max( fNumber, 0.5 ), 1.e-6 );
		const double u = freqLpMm / cutoff;
		if ( u <= 0. )
			return 1.;
		if ( u >= 1. )
			return 0.;
		return ( 2. / 3.14159265358979323846 ) * ( std::acos( u ) - u * std::sqrt( std::max( 1. - u * u, 0. ) ) );
	}

	void stepLenses( const Frame& frame, Recorder& record ) {
		const double distCm = std::hypot( frame.subjectCm.x - frame.cameraCm.x,
										  frame.subjectCm.y - frame.cameraCm.y,
										  frame.subjectCm.z - frame.cameraCm.z );
		const float subjectDistM = distCm > 10. ? float( distCm * 0.01 ) : 0.f;

		for ( const LensEntry& entry : lenses_ ) {
			const WaveOpticsLensDesc& d = entry.desc;
			float focalMm = d.focalLengthMm;
			float tStop = d.tStop;
			float focusM = d.focusDistanceM;

			if ( d.followCamera && !frame.camera.empty() && ( entry.camera.empty() || entry.camera == frame.camera ) ) {
				if ( frame.cameraFocalLengthMm > 1. )
					focalMm = float( frame.cameraFocalLengthMm );
				if ( frame.cameraApertureFStop > 0.5 )
					tStop = float( frame.cameraApertureFStop );
				if ( subjectDistM > 0.25f )
					focusM = subjectDistM;
				else if ( frame.cameraFocusDistanceM > 0.1 )
					focusM = float( frame.cameraFocusDistanceM );
			}
			if ( const auto it = frame.shown.find( "CameraFocalLengthMm" );
				 it != frame.shown.end() && std::abs( it->second - 35. ) > 1.e-3 )
				focalMm = float( it->second );
			if ( const auto it = frame.shown.find( "CameraApertureFStop" );
				 it != frame.shown.end() && std::abs( it->second - 2.8 ) > 1.e-3 )
				tStop = float( it->second );
			if ( const auto it = frame.shown.find( "CameraFocusDistanceM" );
				 it != frame.shown.end() && std::abs( it->second - 3.5 ) > 1.e-3 )
				focusM = float( it->second );

			const uint32_t layers = coatingLayersOf( d.coatingPreset );
			const auto prescription = optics::makeReferenceCinemaPrimePrescription(
				layers, cfg_.defaultArCoatingIor, cfg_.defaultArDesignLambdaNm );
			engine_.setLensElements( prescription );

			// Single bright off-axis practical emitter for 2-bounce spectral ghost & veiling glare physics.
			const float emitterX = 0.72f + 0.08f * std::sin( float( frame.seconds ) * 0.7f );
			const optics::SpectralEmitterGpu emitter{
				simd_make_float2( emitterX, 0.28f ), 0.012f, 2.5f, simd_make_float3( 1.0f, 0.94f, 0.85f )
			};
			engine_.setSpectralEmitters( std::span<const optics::SpectralEmitterGpu>( &emitter, 1u ) );
			optics::SpectralGhostTraceUniforms ghostU = optics::makeDefaultGhostTraceUniforms( cfg_ );
			ghostU.focalLengthMm = focalMm;
			ghostU.apertureTStop = tStop;
			ghostU.sensorWidthMm = d.sensorWidthMm;
			ghostU.sensorHeightMm = d.sensorHeightMm;
			ghostU.anamorphicSqueeze = d.anamorphicSqueeze;
			ghostU.barrelLengthMm = d.barrelLengthMm;
			engine_.traceSpectralGhostsCpu( ghostU );

			double ghostRadiance = 0.;
			double veilingGlare = 0.;
			uint32_t activeGhosts = 0u;
			for ( const optics::SpectralGhostSpotGpu& spot : engine_.ghostSpots() ) {
				if ( ( spot.flags & optics::kGhostFlagActive ) != 0u ) {
					++activeGhosts;
					ghostRadiance += 0.2126 * spot.rgbRadiance.x + 0.7152 * spot.rgbRadiance.y +
									 0.0722 * spot.rgbRadiance.z;
				}
				veilingGlare += spot.veilingGlareContrib;
			}

			// Single-surface thin-film AR reflectance at 532 nm green reference.
			const float qwNm = layers > 0u ? ( cfg_.defaultArDesignLambdaNm / ( 4.f * cfg_.defaultArCoatingIor ) ) : 0.f;
			const float arReflG = optics::evalThinFilmArReflectance(
				cfg_.heroLambdaGNm, 1.0f, 1.5168f, qwNm, cfg_.defaultArCoatingIor, layers, cfg_.bbarHighIndexIor );

			// Specialty optics evaluation: bokeh CoC, focus breathing, anamorphic mumps, cat's-eye & contamination.
			optics::SpecialtyLensParamsGpu params = optics::makeDefaultSpecialtyLensParams( cfg_ );
			params.focalLengthMm = focalMm;
			params.apertureTStop = tStop;
			params.focusDistM = std::max( focusM, cfg_.minFocusDistM );
			params.focusBreathingGain = d.focusBreathingGain;
			params.petzvalCurvatureCoeff = d.petzvalCurvatureCoeff;
			params.barrelLengthMm = d.barrelLengthMm;
			params.nominalAnamorphicSqueeze = d.anamorphicSqueeze;
			params.anamorphicMumpsCoeff = d.anamorphicSqueeze > 1.01f ? d.anamorphicMumpsCoeff : 0.f;
			params.lensKind = d.anamorphicSqueeze > 1.01f ? optics::kSpecialtyVintageAnamorphic
														  : optics::kSpecialtyStandard;
			params.sensorWidthMm = d.sensorWidthMm;
			params.sensorHeightMm = d.sensorHeightMm;
			params.contaminationRain01 =
				std::clamp( d.rainContamination01 + float( frame.hasWeather ? frame.weatherRainRateMmHr / 40. : 0. ),
							0.f, 1.f );
			params.contaminationFog01 =
				std::clamp( d.fogContamination01 + float( frame.hasWeather ? frame.weatherFogExtinctionPerM * 8. : 0. ),
							0.f, 1.f );
			params.flags = optics::kSpecialtyFlagAll;

			const optics::SpecialtyOpticsDispatchUniforms disp = optics::makeDefaultSpecialtyDispatchUniforms( cfg_ );
			const float bgDepthM = std::max( d.probeDepthM, focusM * 2.0f + 1.0f );
			optics::SpecialtyOpticsQueryGpu centerQ{};
			centerQ.uv = simd_make_float2( 0.5f, 0.5f );
			centerQ.sceneDepthM = bgDepthM;
			optics::SpecialtyOpticsQueryGpu edgeQ = centerQ;
			edgeQ.uv = simd_make_float2( 0.92f, 0.5f );

			const optics::SpecialtyOpticsSampleGpu centerS = optics::evalSpecialtyLensSample( centerQ, params, disp );
			const optics::SpecialtyOpticsSampleGpu edgeS = optics::evalSpecialtyLensSample( edgeQ, params, disp );

			// Fraunhofer Airy disk & N-blade diffraction starburst via PhysicalLensState.
			::engine::camera::PhysicalLensState phys{};
			phys.focalLengthMm = focalMm;
			phys.apertureFStop = tStop;
			phys.focusDistanceM = params.focusDistM;
			phys.anamorphicSqueeze = d.anamorphicSqueeze;
			phys.irisBladeCount = uint8_t( std::min( d.bladeCount, 24u ) );
			phys.sensor.widthMm = d.sensorWidthMm;
			phys.sensor.heightMm = d.sensorHeightMm;
			const ::engine::camera::DiffractionPsfParams diffPsf = phys.diffractionPsf( 1920u );

			// Diffraction-limited MTF modulated by coating veiling contrast transfer.
			const double glareContrast = 1. / ( 1. + veilingGlare * 0.15 );
			const double cutoffLpMm = 1. / std::max( double( cfg_.heroLambdaGNm ) * 1.e-6 * double( tStop ), 1.e-6 );
			const double mtf10 = diffractionMtfAt( 10., tStop, cfg_.heroLambdaGNm ) * glareContrast;
			const double mtf30 = diffractionMtfAt( 30., tStop, cfg_.heroLambdaGNm ) * glareContrast;
			const double mtf50 = diffractionMtfAt( 50., tStop, cfg_.heroLambdaGNm ) * glareContrast;

			const double breathRatio = double( centerS.effectiveFocalLengthMm ) / std::max( double( focalMm ), 1. );
			record.value( entry.id, "focalLengthMm", focalMm );
			record.value( entry.id, "tStop", tStop );
			record.value( entry.id, "focusDistanceM", params.focusDistM );
			record.value( entry.id, "effectiveFocalLengthMm", centerS.effectiveFocalLengthMm );
			record.value( entry.id, "focusBreathingPct", ( breathRatio - 1. ) * 100. );
			record.value( entry.id, "bokehCocMm", std::abs( double( centerS.signedCocMm ) ) );
			record.value( entry.id, "signedCocMm", centerS.signedCocMm );
			record.value( entry.id, "localAnamorphicSqueeze", centerS.localAnamorphicSqueeze );
			record.value( entry.id, "catsEyeTransmission01", edgeS.catsEyeTransmission01 );
			record.value( entry.id, "contaminationBlurPx", centerS.contaminationBlurRadiusPx );
			record.value( entry.id, "airyDiskRadiusUm", diffPsf.airyDiskRadiusUm );
			record.value( entry.id, "diffractionSpikes", double( diffPsf.spikeCount ) );
			record.value( entry.id, "diffractionSpikeIntensity", diffPsf.spikeIntensity );
			record.value( entry.id, "diffractionCutoffLpMm", cutoffLpMm );
			record.value( entry.id, "mtf10LpMm", mtf10 );
			record.value( entry.id, "mtf30LpMm", mtf30 );
			record.value( entry.id, "mtf50LpMm", mtf50 );
			record.value( entry.id, "arReflectancePct", double( arReflG ) * 100. );
			record.value( entry.id, "activeGhostCount", double( activeGhosts ) );
			record.value( entry.id, "ghostRadiance", ghostRadiance );
			record.value( entry.id, "veilingGlare", veilingGlare );
			record.value( entry.id, "hyperfocalDistanceM", phys.hyperfocalDistanceM() );
		}
	}

	void stepSensors( const Frame& frame, Recorder& record ) {
		for ( const SensorEntry& entry : sensors_ ) {
			const PhotochemSensorDesc& d = entry.desc;
			const optics::NegativeEmulsionProfile neg = optics::NegativeEmulsionProfile::preset( d.stockId );

			double expEv = d.exposureEv;
			if ( const auto it = frame.shown.find( "CameraExposureBiasEv" ); it != frame.shown.end() )
				expEv += it->second;
			double iso = d.iso;
			if ( const auto it = frame.shown.find( "CinemaDualIsoGainEv" ); it != frame.shown.end() )
				iso = std::clamp( iso * std::exp2( it->second ), 25., 102400. );
			double showGrainBoost = 0.;
			if ( const auto it = frame.shown.find( "CinemaFilmGrain01" ); it != frame.shown.end() )
				showGrainBoost = std::max( it->second, 0. );

			// Dual-gain sensor dynamic range & midtone SNR.
			optics::DualGainSensorState dg = sensorCfg_.sensor;
			dg.iso = float( iso );
			dg.enableDualGain = d.enableDualGain;
			dg.shutterAngleDeg = d.shutterAngleDeg;
			dg.rollingReadoutMs = d.readoutTimeMs;
			const double baseDrStops = dg.dynamicRangeStops();
			const double isoRatio = std::max( iso / std::max( double( dg.baseIso ), 25. ), 0.125 );
			const double isoDrLoss =
				isoRatio > 1. ? std::log2( isoRatio ) * ( d.enableDualGain ? 0.55 : 0.95 ) : 0.;
			const double effectiveDrStops = std::max( baseDrStops - isoDrLoss, 4. );
			const double midSnrDb = dg.computeSnrDb( 0.18f, d.enableDualGain );

			// Photochemical highlight roll-off & darkroom halation via WaveOpticsAndPhotochem + HNCS.
			const float expGain = float( std::exp2( expEv ) );
			const optics::HncsColorState& hncs = sensorCfg_.hncs;
			const simd_float3 midHncs = hncs.evaluateCpu( simd_make_float3( 0.18f * expGain, 0.18f * expGain, 0.18f * expGain ) );
			const simd_float3 hiHncs = hncs.evaluateCpu( simd_make_float3( 4.0f * expGain, 4.0f * expGain, 4.0f * expGain ) );
			const double midHncsLuma = 0.2126 * midHncs.x + 0.7152 * midHncs.y + 0.0722 * midHncs.z;
			const double hiHncsLuma = 0.2126 * hiHncs.x + 0.7152 * hiHncs.y + 0.0722 * hiHncs.z;

			// Run exact single-source CPU pixel kernel on a tiny 5x5 HDR highlight patch.
			std::array<simd_float4, 25> patch{};
			for ( size_t i = 0; i < 25; ++i )
				patch[i] = simd_make_float4( 0.18f, 0.18f, 0.18f, 1.0f );
			patch[12] = simd_make_float4( 3.2f, 3.0f, 2.8f, 1.0f ); // bright specular center

			optics::DarkroomPhotochemUniforms u = optics::makeDefaultDarkroomPhotochemUniforms( cfg_ );
			u.gaugeKind = gaugeKindOf( d.filmGauge );
			u.printStock = printStockOf( d.printStock );
			u.shutterAngleDeg = d.shutterAngleDeg;
			u.readoutTimeMs = d.readoutTimeMs;
			u.frameDurationMs = frame.dt > 0.f ? frame.dt * 1000.f : cfg_.defaultFrameDurationMs;
			u.halationIntensity = d.halationStrength;
			u.pushPullStops = d.pushPullStops;
			u.bleachBypass01 = d.bleachBypass01;
			u.gateWeaveAmpPx = d.gateWeave;
			u.timeSec = float( frame.seconds );
			u.frameIndex = frame.index;
			u.viewportDims = simd_make_uint2( 5u, 5u );
			u.baseGrainSigma = neg.baseGrainAmplitude + float( showGrainBoost * 0.03 );
			u.sensorIsoRatio = float( isoRatio );
			u.exposureGain = expGain;
			u.flags = optics::kDarkroomFlagHalation | optics::kDarkroomFlagDyeCloudGrain |
					  optics::kDarkroomFlagPrintStock | optics::kDarkroomFlagBleachBypass |
					  optics::kDarkroomFlagPushPull | optics::kDarkroomFlagGateWeave | optics::kDarkroomFlagDualIso;

			const simd_float4 pxMid = optics::evalRollingShutterAndPhotochemPixel( 0u, 0u, patch.data(), nullptr, u );
			const simd_float4 pxHi = optics::evalRollingShutterAndPhotochemPixel( 2u, 2u, patch.data(), nullptr, u );
			optics::DarkroomPhotochemUniforms uNoHal = u;
			uNoHal.halationIntensity = 0.f;
			const simd_float4 pxNoHal =
				optics::evalRollingShutterAndPhotochemPixel( 1u, 2u, patch.data(), nullptr, uNoHal );
			const simd_float4 pxWithHal =
				optics::evalRollingShutterAndPhotochemPixel( 1u, 2u, patch.data(), nullptr, u );

			const double selwynScale = optics::evalFilmGaugeSelwynGrainScale( u.gaugeKind );
			const double pushGrainMult = std::max( 1. + double( d.pushPullStops ) * double( u.pushGrainPerStop ), 0.25 );
			const double grainRmsSigma = double( u.baseGrainSigma ) * selwynScale * pushGrainMult *
										 std::sqrt( std::max( isoRatio, 0.25 ) );
			const double halationEnergy = std::max( double( pxWithHal.x - pxNoHal.x ), 0. );
			const simd_float2 weave = optics::evalGateWeaveOffsetPx( frame.index, d.gateWeave );
			const double shutterMs = double( optics::evalShutterExposureSec( u.frameDurationMs, d.shutterAngleDeg ) ) * 1000.;
			const double printHiLuma = 0.2126 * pxHi.x + 0.7152 * pxHi.y + 0.0722 * pxHi.z;
			const double printMidLuma = 0.2126 * pxMid.x + 0.7152 * pxMid.y + 0.0722 * pxMid.z;

			record.value( entry.id, "iso", iso );
			record.value( entry.id, "effectiveExposureEv", expEv );
			record.value( entry.id, "dynamicRangeStops", effectiveDrStops );
			record.value( entry.id, "midtoneSnrDb", midSnrDb );
			record.value( entry.id, "highlightRolloff01", 0.5 * ( hiHncsLuma + printHiLuma ) );
			record.value( entry.id, "midtoneLuma01", 0.5 * ( midHncsLuma + printMidLuma ) );
			record.value( entry.id, "grainRmsSigma", grainRmsSigma );
			record.value( entry.id, "selwynGrainScale", selwynScale );
			record.value( entry.id, "halationEnergy", halationEnergy );
			record.value( entry.id, "gateWeavePx.x", weave.x );
			record.value( entry.id, "gateWeavePx.y", weave.y );
			record.value( entry.id, "shutterExposureMs", shutterMs );
		}
	}

	optics::WaveOpticsAndPhotochemConfig cfg_{};
	optics::CinemaSensorAndPrintConfig sensorCfg_{};
	optics::WaveOpticsAndPhotochemEngine engine_{};
	std::vector<LensEntry> lenses_;
	std::vector<SensorEntry> sensors_;
};

} // namespace orra::stage
