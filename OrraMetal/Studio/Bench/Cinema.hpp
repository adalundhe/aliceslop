#pragma once

// Wave-optics cinema lenses, photochemical film sensor, autonomous film grammar,
// master gaffer portrait lighting, predictive MPC exposure, STL robustness and WCAG safety:
// live pure-C++20 evaluation of WaveOpticsLensesAndPhotochemicalSensor,
// AutonomousDirectorAndMultiCamEditorial, MasterGafferGripAndDiColorFinishing and
// PredictiveControlStlConsoleAndIntentAutomation.

#include "Bench.hpp"
#include "Engine/Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor.hpp"
#include "Engine/Cinematics/CinemaFrontier/AutonomousDirectorAndMultiCamEditorial.hpp"
#include "Engine/Core/Automation/PredictiveControlStlConsoleAndIntentAutomation.hpp"
#include "Engine/Render/Lighting/CinemaFrontier/MasterGafferGripAndDiColorFinishing.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace orra::bench {

class CinemaLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return { "cinema", "Cinema pipeline",
				 "wave-optics lenses, darkroom photochemistry, autonomous film grammar, master gaffer "
				 "portrait lighting, receding-horizon MPC exposure, STL monitors and WCAG arbitration.",
				 "OrraMetal/Engine/Camera/CinemaFrontier/WaveOpticsLensesAndPhotochemicalSensor.hpp" };
	}

protected:
	void describe( Knobs& knobs ) override {
		knobs.number( "focalLengthMm", focalLengthMm_, 16., 200.,
					  "Prime lens focal length in millimetres." );
		knobs.number( "tStop", tStop_, 1.2, 16., "Transmission aperture stop (lower lets in more light)." );
		knobs.number( "focusDistanceM", focusDistanceM_, .5, 25.,
					  "Lens focus plane distance in metres." );
		knobs.choice( "filmStock", filmStock_, { "kodak_2383", "fuji_3513", "neutral" },
					  "Darkroom photochemical print stock curve." );
		knobs.choice( "portraitStyle", portraitStyle_,
					  { "rembrandt", "butterfly", "split", "chiaroscuro", "high_key" },
					  "Closed-loop portrait key-to-fill lighting target." );
		knobs.number( "negativeFill", negativeFill_, 0., .96,
					  "Shadow-side black floppy negative-fill absorption factor." );
		knobs.number( "doorwayEvStep", doorwayEvStep_, -4., 4.,
					  "Exposure step in EV across a doorway transition for MPC vs PID tracking." );
		knobs.choice( "directorIntent", directorIntent_,
					  { "noir_climax", "pastoral_dawn", "superstorm_dread" },
					  "Semantic director intent macro expanded across camera, lighting and sky." );
		knobs.number( "strobeRequestHz", strobeRequestHz_, 0., 12.,
					  "Requested artistic flash rate in Hz audited against Tier-0 WCAG 2.3.1 (3 Hz cap)." );
	}

	void changed() override {
		if ( !initialized_ ) {
			reset();
			return;
		}
		evaluateAll();
		runMpcDoorwayRollout( 28u );
	}

	void results( Json& out ) const override {
		Json charts =
			Json::array()
				.push( chart( "Optical MTF (diffraction + defocus)", "Line pairs a millimetre",
							  "Modulation", { mtfAxisCurve_, mtfEdgeCurve_ } ) )
				.push( chart( "Radial PSF intensity", "Microns from centre", "Normalised intensity",
							  { psfAxisCurve_, psfEdgeCurve_ } ) )
				.push( chart( "Doorway exposure step: MPC vs PID", "Seconds", "Exposure EV",
							  { targetEvCurve_, mpcEvCurve_, pidEvCurve_ } ) );
		if ( stlCurve_.points.size() > 1 )
			charts.push( chart( "STL corridor robustness", "Seconds", "Robustness (EV margin)",
								{ stlCurve_ } ) );

		out.set( "effectiveFocalLengthMm", rounded( centerOptics_.effectiveFocalLengthMm, 100. ) )
			.set( "effectiveTStop", rounded( centerOptics_.effectiveTStop, 100. ) )
			.set( "onAxisMtf50", rounded( onAxisMtf50_, 1000. ) )
			.set( "edgeMtf50", rounded( edgeMtf50_, 1000. ) )
			.set( "edgeCocUm", rounded( std::fabs( double( edgeOptics_.signedCocMm ) ) * 1000., 10. ) )
			.set( "edgeCatsEyeTransmission", rounded( edgeOptics_.catsEyeTransmission01, 1000. ) )
			.set( "arReflectance532nm", rounded( arReflectanceGreen_, 10000. ) )
			.set( "activeGhostSpots", uint64_t( activeGhostCount_ ) )
			.set( "veilingGlare", rounded( totalVeilingGlare_, 10000. ) )
			.set( "filmMidGrayLuma", rounded( filmMidGrayLuma_, 1000. ) )
			.set( "portraitTargetRatio", rounded( portraitSol_.targetKeyToFillRatio, 100. ) )
			.set( "portraitAchievedRatio", rounded( portraitSol_.achievedKeyToFillRatio, 100. ) )
			.set( "portraitConverged", portraitSol_.converged != 0u )
			.set( "portraitIterations", uint64_t( portraitSol_.iterationsUsed ) )
			.set( "keyLightCandela", rounded( portraitSol_.keyCandela, 10. ) )
			.set( "fillLightCandela", rounded( portraitSol_.fillCandela, 10. ) )
			.set( "rimLightCandela", rounded( portraitSol_.rimCandela, 10. ) )
			.set( "solvedNegFillAbsorption", rounded( portraitSol_.negFillAbsorption01, 1000. ) )
			.set( "negativeFillOcclusion", rounded( shadowCheekRes_.negativeFillOcclusion01, 1000. ) )
			.set( "shadowCheekLux", rounded( shadowCheekRes_.totalIlluminanceLux, 100. ) )
			.set( "diMeanLumaIre", rounded( diScopes_.meanLumaIre, 100. ) )
			.set( "grammarScore", rounded( reverseAudit_.grammarScore01, 1000. ) )
			.set( "eyelineMismatchDeg", rounded( reverseAudit_.eyelineMismatchDeg, 100. ) )
			.set( "violates180Line", reverseAudit_.violates180Line )
			.set( "violates30DegJumpCut", reverseAudit_.violates30DegJumpCut )
			.set( "ensembleFramedActors", uint64_t( ensembleRes_.framedActorCount ) )
			.set( "ensembleHeadroomNdc", rounded( ensembleRes_.achievedHeadroomNdc, 1000. ) )
			.set( "mpcSteps", uint64_t( mpcStepIndex_ ) )
			.set( "mpcExposureEv", rounded( mpcLastEv_, 1000. ) )
			.set( "pidExposureEv", rounded( pidLastEv_, 1000. ) )
			.set( "mpcOvershootEv", rounded( mpcMaxOvershootEv_, 1000. ) )
			.set( "pidOvershootEv", rounded( pidMaxOvershootEv_, 1000. ) )
			.set( "mpcPeakAbsJerk", rounded( mpcPeakJerk_, 100. ) )
			.set( "stlRobustness", rounded( lastStl_.robustness, 1000. ) )
			.set( "stlSatisfied", lastStl_.satisfied != 0u )
			.set( "stlTriggerCount", uint64_t( lastStl_.triggerCount ) )
			.set( "wcagInvariantPreserved", arbReport_.wcagInvariantPreserved != 0u )
			.set( "wcagClampedStrobeHz", rounded( clampedStrobeHz_, 100. ) )
			.set( "wcagHigherTierClamps", uint64_t( arbReport_.higherTierClamps ) )
			.set( "wcagFlashViolation", autoScoutReport_.wcagFlashViolationCount > 0u )
			.set( "wcagExposureCorridorViolation",
				  autoScoutReport_.exposureCorridorViolationCount > 0u )
			.set( "autoScoutPassed", autoScoutReport_.failedCount == 0u )
			.set( "intentBindings", uint64_t( intentRes_.bindingCount ) )
			.set( "intentExposureEv", rounded( intentExposureEv_, 100. ) )
			.set( "intentCctKelvin", rounded( intentCctKelvin_, 10. ) )
			.set( "charts", std::move( charts ) )
			.set( "figure", stageFigure() );
	}

	void actions( Registry& methods, const std::string& owner ) override {
		methods.add( Method{ owner + ".evaluate",
							 "Re-evaluates optics, film stock, director grammar, portrait gaffer, "
							 "intent macro and WCAG arbitration.",
							 Access::Write, schema::nothing(), schema::any(),
							 [this]( const Json&, Call& ) {
								 evaluateAll();
								 return remote::ok( state() );
							 } } );
		methods.add( Method{
			owner + ".stepMpc",
			"Advances receding-horizon MPC vs PID exposure tracking and the online STL monitor.",
			Access::Write,
			schema::object(
				{ { "steps",
					from( schema::integer( 1, 60, "Number of 50 ms control steps to advance." ), 10 ),
					false } } ),
			schema::any(), [this]( const Json& params, Call& ) {
				const auto count =
					static_cast<uint32_t>( std::clamp<int64_t>( params.at( "steps" ).integer( 10 ), 1, 60 ) );
				advanceMpcSteps( count );
				return remote::ok( state() );
			} } );
		methods.add( Method{ owner + ".reset",
							 "Resets all cinema subsystems, MPC/PID traces and STL monitor history.",
							 Access::Write, schema::nothing(), schema::any(),
							 [this]( const Json&, Call& ) {
								 reset();
								 return remote::ok( state() );
							 } } );
	}

private:
	using WaveEngine = ::engine::camera::cinema_frontier::WaveOpticsAndPhotochemEngine;
	using WaveCfg = ::engine::camera::cinema_frontier::WaveOpticsAndPhotochemConfig;
	using SpecialtySample = ::engine::camera::cinema_frontier::SpecialtyOpticsSampleGpu;
	using DirectorEngine =
		::engine::cinematics::cinema_frontier::AutonomousDirectorAndMultiCamEditorialEngine;
	using DirectorCfg =
		::engine::cinematics::cinema_frontier::AutonomousDirectorAndMultiCamEditorialConfig;
	using FilmAudit = ::engine::cinematics::cinema_frontier::FilmGrammarAudit;
	using EnsembleRes = ::engine::cinematics::cinema_frontier::EnsembleFramingResult;
	using GafferEngine = ::engine::render::lighting::cinema_frontier::MasterGafferAndDiEngine;
	using GafferCfg = ::engine::render::lighting::cinema_frontier::MasterGafferAndDiConfig;
	using PortraitSol = ::engine::render::lighting::cinema_frontier::PortraitGoalSolution;
	using GafferRes = ::engine::render::lighting::cinema_frontier::GafferSurfaceLightingResultGpu;
	using ScopesSum = ::engine::render::lighting::cinema_frontier::TechnicalScopesSummaryGpu;
	using AutoSuite = ::engine::core::automation::PredictiveAutomationSuite;
	using AutoCfg = ::engine::core::automation::PredictiveAutomationConfig;
	using ArbReport = ::engine::core::automation::ArbitrationBatchReport;
	using ScoutReport = ::engine::core::automation::AutoScoutDailiesReport;
	using StlRes = ::engine::core::automation::StlEvalResult;
	using IntentRes = ::engine::core::automation::IntentExpansionResult;

	// Pure C++20 Bessel J1(x) (portable across Apple libc++, exact to <1e-7).
	[[nodiscard]] static double besselJ1( double x ) noexcept {
		const double ax = std::fabs( x );
		if ( ax < 1.e-8 )
			return .5 * x;
		if ( ax < 8.0 ) {
			const double y = x * x;
			const double num =
				x * ( 72362614232.0 +
					  y * ( -7895059235.0 +
							y * ( 242396853.1 +
								  y * ( -2972611.439 + y * ( 15704.48260 + y * ( -30.16036606 ) ) ) ) ) );
			const double den =
				144725228442.0 +
				y * ( 2300535178.0 +
					  y * ( 18583304.74 + y * ( 99447.43394 + y * ( 376.9991397 + y * 1.0 ) ) ) );
			return num / den;
		}
		const double z = 8.0 / ax;
		const double y = z * z;
		const double xx = ax - 2.356194491;
		const double p =
			1.0 + y * ( 0.183105e-2 +
						y * ( -0.3516396496e-4 + y * ( 0.2457520174e-5 + y * ( -0.240337019e-6 ) ) ) );
		const double q =
			0.04687499995 +
			y * ( -0.2002690873e-3 +
				  y * ( 0.8449199096e-5 + y * ( -0.88228987e-6 + y * 0.105787412e-6 ) ) );
		const double ans = std::sqrt( 0.636619772 / ax ) * ( std::cos( xx ) * p - z * std::sin( xx ) * q );
		return x < 0.0 ? -ans : ans;
	}

	[[nodiscard]] static double jinc( double x ) noexcept {
		const double ax = std::fabs( x );
		if ( ax < 1.e-6 )
			return 1.0 - ( x * x ) / 8.0;
		return 2.0 * besselJ1( x ) / x;
	}

	[[nodiscard]] static AutoCfg makeAutoConfig() noexcept {
		AutoCfg c{};
		c.schemaVersion = 1u;
		c.enabled = true;
		c.capacities.maxMpcChannels = 8u;
		c.capacities.maxMpcHorizonSteps = 32u;
		c.capacities.maxConstraints = 32u;
		c.capacities.maxStlSignals = 8u;
		c.capacities.maxStlNodes = 32u;
		c.capacities.maxStlRingHistory = 128u;
		c.capacities.maxDagNodes = 16u;
		c.capacities.maxDagEdges = 32u;
		c.capacities.maxConsoleTracks = 4u;
		c.capacities.maxConsoleKeyframesPerTrack = 64u;
		c.capacities.maxConsoleCaptureSamples = 128u;
		c.capacities.maxGrandMa3Cues = 16u;
		c.capacities.maxNetworkedCuePeers = 4u;
		c.capacities.maxNetworkedCueQueue = 8u;
		c.capacities.maxQaWaypoints = 32u;
		c.capacities.maxIntentMacros = 8u;
		c.capacities.maxIntentBindingsPerMacro = 24u;
		c.capacities.maxIntentLeafOverrides = 16u;

		c.mpc.defaultHorizonSteps = 20u;
		c.mpc.defaultStepDtSec = 0.05f;
		c.mpc.minHorizonSec = 0.25f;
		c.mpc.maxHorizonSec = 3.0f;
		c.mpc.weightTrackingQ = 12.0f;
		c.mpc.weightControlR = 0.35f;
		c.mpc.weightJerkJ = 4.5f;
		c.mpc.weightTerminalP = 18.0f;
		c.mpc.maxVelocity = 6.0f;
		c.mpc.maxAcceleration = 18.0f;
		c.mpc.maxJerk = 80.0f;
		c.mpc.solverIterations = 60u;
		c.mpc.stepSizeSafetyScale = 0.95f;
		c.mpc.convergenceTolerance = 1.e-5f;

		c.arbitration.wcagMaxFlashesPerSec = 3.0f;
		c.arbitration.wcagMaxLuminanceDelta = 0.1f;
		c.arbitration.wcagMaxAudioPeakSplDb = 98.0f;
		c.arbitration.minWallClearanceCm = 25.0f;
		c.arbitration.nullSpaceProjectionTolerance = 1.e-6f;
		c.arbitration.feasibilityRelaxationEps = 1.e-4f;

		c.stl.defaultSampleDtSec = 0.05f;
		c.stl.defaultRisingThreshold = 0.0f;
		c.stl.defaultFallingHysteresis = -0.05f;
		c.stl.defaultCooldownSec = 0.5f;
		c.stl.maxWindowSec = 10.0f;

		c.dagStability.maxSafeLoopGain = 0.95f;
		c.dagStability.dampingTargetGain = 0.75f;
		c.dagStability.defaultDelayFrames = 1u;
		c.dagStability.rejectUndampedPositiveFeedback = true;

		c.console.rdpThinningEpsilon = 0.01f;
		c.console.touchReleaseReturnSec = 0.35f;
		c.console.trimMaxOffset = 12.0f;

		c.networkSync.serverTickRateHz = 60u;
		c.networkSync.maxAcceptableTickSkew = 2u;
		c.networkSync.defaultLeadTicks = 6u;
		c.networkSync.deterministicRollbackWindowTicks = 64u;

		c.autoScout.exposureCorridorMinEv = -2.5f;
		c.autoScout.exposureCorridorMaxEv = 2.5f;
		c.autoScout.minCameraClearanceCm = 25.0f;
		c.autoScout.maxWcagFlashesPerSec = 3.0f;
		c.autoScout.maxLuminanceStepNits = 400.0f;
		c.autoScout.minSubjectContrastRatio = 1.8f;

		c.intent.defaultBlendDurationSec = 1.25f;
		c.intent.allowLeafOverrides = true;
		c.intent.maxIntensityScale = 2.0f;
		return c;
	}

	void reset() {
		WaveCfg wcfg{};
		wcfg.enabled = true;
		wcfg.maxLensElements = 12u;
		wcfg.maxSpectralEmitters = 4u;
		wcfg.maxGhostSpots = 64u;
		wcfg.maxSpecialtyQueries = 64u;
		wcfg.maxRollingFlashes = 4u;
		wcfg.sensorViewportWidth = 32u;
		wcfg.sensorViewportHeight = 16u;
		wave_.reconfigure( wcfg );

		DirectorCfg dcfg{};
		dcfg.enabled = true;
		dcfg.editorial.scoutingLensKitFocalMm = { 24.f, 35.f, 50.f, 85.f, 135.f };
		dcfg.editorial.scoutingLensKitMinTStop = { 1.8f, 1.4f, 1.4f, 1.8f, 2.0f };
		director_.initialize( dcfg );

		GafferCfg gcfg{};
		gcfg.enabled = true;
		gcfg.budgets.maxPracticals = 16u;
		gcfg.budgets.maxGripModifiers = 16u;
		gcfg.budgets.maxMovingHeads = 4u;
		gcfg.budgets.maxGafferSamples = 64u;
		gcfg.budgets.maxPowerWindows3D = 4u;
		gcfg.budgets.maxChromaQualifiers = 4u;
		gcfg.budgets.maxDiPixels = 256u;
		gcfg.budgets.scopeWidth = 64u;
		gcfg.budgets.scopeHeight = 32u;
		gcfg.budgets.vectorscopeSize = 32u;
		gaffer_.init( gcfg );

		auto_.initialize( makeAutoConfig() );
		initialized_ = true;

		evaluateAll();
		runMpcDoorwayRollout( 28u );
	}

	[[nodiscard]] uint32_t selectedPrintStock() const noexcept {
		namespace cf = ::engine::camera::cinema_frontier;
		if ( filmStock_ == "fuji_3513" )
			return cf::kPrintFuji3513;
		if ( filmStock_ == "neutral" )
			return cf::kPrintNeutral;
		return cf::kPrintKodak2383;
	}

	[[nodiscard]] uint32_t selectedPortraitStyle() const noexcept {
		namespace gf = ::engine::render::lighting::cinema_frontier;
		if ( portraitStyle_ == "butterfly" )
			return gf::kPortraitButterfly;
		if ( portraitStyle_ == "split" )
			return gf::kPortraitSplit;
		if ( portraitStyle_ == "chiaroscuro" )
			return gf::kPortraitChiaroscuro;
		if ( portraitStyle_ == "high_key" )
			return gf::kPortraitHighKey;
		return gf::kPortraitRembrandt;
	}

	[[nodiscard]] ::engine::core::automation::DirectorIntentPreset selectedIntentPreset() const noexcept {
		using P = ::engine::core::automation::DirectorIntentPreset;
		if ( directorIntent_ == "pastoral_dawn" )
			return P::PastoralDawn;
		if ( directorIntent_ == "superstorm_dread" )
			return P::SuperstormDread;
		return P::NoirClimax;
	}

	void evaluateOpticsAndPhotochem() {
		namespace cf = ::engine::camera::cinema_frontier;
		const auto& wcfg = wave_.config();

		// 1. 6-surface cinema prime with 3-layer BBAR coating + off-axis bright practical emitter
		const auto prime = cf::makeReferenceCinemaPrimePrescription( 3u, wcfg.defaultArCoatingIor,
																	 wcfg.defaultArDesignLambdaNm );
		wave_.setLensElements( prime );

		const std::array<cf::SpectralEmitterGpu, 1> emitters = { { cf::SpectralEmitterGpu{
			simd_make_float2( 0.82f, 0.24f ), 0.008f, 18.0f, simd_make_float3( 1.0f, 0.92f, 0.80f ) } } };
		wave_.setSpectralEmitters( emitters );

		cf::SpectralGhostTraceUniforms ghostU = cf::makeDefaultGhostTraceUniforms( wcfg );
		ghostU.focalLengthMm = float( focalLengthMm_ );
		ghostU.apertureTStop = float( tStop_ );
		wave_.traceSpectralGhostsCpu( ghostU );

		activeGhostCount_ = 0u;
		totalVeilingGlare_ = 0.0;
		for ( const auto& spot : wave_.ghostSpots() ) {
			if ( ( spot.flags & cf::kGhostFlagActive ) != 0u )
				++activeGhostCount_;
			totalVeilingGlare_ += double( spot.veilingGlareContrib );
		}
		arReflectanceGreen_ = cf::evalThinFilmArReflectance(
			wcfg.heroLambdaGNm, 1.0f, prime[0].iorDLine, prime[0].coatingThicknessNm, prime[0].coatingIor,
			prime[0].coatingLayers, wcfg.bbarHighIndexIor );

		// 2. Specialty lens evaluation at center (on-focus) and edge (Petzval field curvature + Cat's-Eye)
		cf::SpecialtyLensParamsGpu specP = cf::makeDefaultSpecialtyLensParams( wcfg );
		specP.focalLengthMm = float( focalLengthMm_ );
		specP.apertureTStop = float( tStop_ );
		specP.focusDistM = float( focusDistanceM_ );
		specP.petzvalCurvatureCoeff = 0.035f;
		specP.swirlBokehStrength = 0.22f;

		const std::array<cf::SpecialtyOpticsQueryGpu, 2> queries = {
			{ cf::SpecialtyOpticsQueryGpu{ simd_make_float2( 0.50f, 0.50f ), float( focusDistanceM_ ),
										   0.0f, 0.0f, 1.0f, 0.0f, 0u },
			  cf::SpecialtyOpticsQueryGpu{ simd_make_float2( 0.92f, 0.84f ), float( focusDistanceM_ ),
										   0.0f, 0.0f, 1.0f, 0.0f, 0u } }
		};
		wave_.setSpecialtyQueries( queries );
		const cf::SpecialtyOpticsDispatchUniforms specD = cf::makeDefaultSpecialtyDispatchUniforms( wcfg );
		wave_.evalSpecialtyOpticsCpu( specP, specD );
		const auto outs = wave_.specialtyOutputs();
		centerOptics_ = outs.size() > 0u ? outs[0] : SpecialtySample{};
		edgeOptics_ = outs.size() > 1u ? outs[1] : centerOptics_;

		// 3. Physical incoherent diffraction + defocus MTF & radial PSF from evaluated Engine outputs
		const double lambdaMm = double( wcfg.heroLambdaGNm ) * 1.e-6; // 532 nm -> 0.000532 mm
		const double nEff = std::max( double( centerOptics_.effectiveTStop ), 0.7 );
		const double fcLpMm = 1.0 / ( lambdaMm * nEff ); // Airy diffraction cutoff (lp/mm)
		const double axisCocMm = std::max( std::fabs( double( centerOptics_.signedCocMm ) ), 0.004 );
		const double edgeCocMm = std::max( std::fabs( double( edgeOptics_.signedCocMm ) ), 0.006 );
		const double edgeVignette = std::clamp( double( edgeOptics_.catsEyeTransmission01 ), 0.1, 1.0 );

		auto diffOtf = [fcLpMm]( double freqLpMm ) noexcept {
			const double u = freqLpMm / std::max( fcLpMm, 1.0 );
			if ( u >= 1.0 )
				return 0.0;
			return ( 2.0 / M_PI ) * ( std::acos( u ) - u * std::sqrt( std::max( 0.0, 1.0 - u * u ) ) );
		};

		mtfAxisCurve_ = { "On-axis MTF", {} };
		mtfEdgeCurve_ = { "Edge MTF (Petzval)", {} };
		for ( int f = 0; f <= 100; f += 5 ) {
			const double freq = double( f );
			const double d = diffOtf( freq );
			const double mAxis = std::clamp( d * std::fabs( jinc( M_PI * freq * axisCocMm ) ), 0.0, 1.0 );
			const double mEdge =
				std::clamp( d * std::fabs( jinc( M_PI * freq * edgeCocMm ) ) * ( 0.75 + 0.25 * edgeVignette ),
							0.0, 1.0 );
			mtfAxisCurve_.points.push_back( { freq, mAxis } );
			mtfEdgeCurve_.points.push_back( { freq, mEdge } );
			if ( f == 50 ) {
				onAxisMtf50_ = mAxis;
				edgeMtf50_ = mEdge;
			}
		}

		// Radial PSF across [0..24 um] combining Airy core and geometric defocus disc
		psfAxisCurve_ = { "On-axis PSF", {} };
		psfEdgeCurve_ = { "Edge PSF", {} };
		const double airyScale = M_PI / ( lambdaMm * 1000.0 * nEff ); // rad per micron
		const double axisSigmaUm = std::max( 0.5 * axisCocMm * 1000.0, 0.8 );
		const double edgeSigmaUm = std::max( 0.5 * edgeCocMm * 1000.0, 1.2 );
		for ( int i = 0; i <= 24; ++i ) {
			const double rUm = double( i );
			const double airy = jinc( airyScale * rUm );
			const double airyI = airy * airy;
			const double gAxis = std::exp( -0.5 * ( rUm / axisSigmaUm ) * ( rUm / axisSigmaUm ) );
			const double gEdge = std::exp( -0.5 * ( rUm / edgeSigmaUm ) * ( rUm / edgeSigmaUm ) );
			const double pAxis = 0.55 * airyI + 0.45 * gAxis;
			const double pEdge = ( 0.30 * airyI + 0.70 * gEdge ) * edgeVignette;
			psfAxisCurve_.points.push_back( { rUm, pAxis } );
			psfEdgeCurve_.points.push_back( { rUm, pEdge } );
		}

		// 4. Photochemical film stock evaluation on a 32x16 mid-gray + highlight test strip
		wave_.fillSensorHdrInput( simd_make_float4( 0.18f, 0.18f, 0.18f, 1.0f ) );
		wave_.setSensorHdrPixel( 16u, 8u, simd_make_float4( 3.2f, 2.8f, 2.4f, 1.0f ) );
		cf::DarkroomPhotochemUniforms darkU = cf::makeDefaultDarkroomPhotochemUniforms( wcfg );
		darkU.printStock = selectedPrintStock();
		darkU.flags = cf::kDarkroomFlagPrintStock | cf::kDarkroomFlagHalation;
		wave_.applyRollingShutterAndPhotochemCpu( darkU );
		const auto px = wave_.sensorRgbaOut();
		if ( !px.empty() ) {
			const auto& mid = px[4u * wcfg.sensorViewportWidth + 4u];
			filmMidGrayLuma_ = 0.2126 * mid.x + 0.7152 * mid.y + 0.0722 * mid.z;
		}
	}

	void evaluateDirectorGrammar() {
		namespace cd = ::engine::cinematics::cinema_frontier;
		auto& grammar = director_.grammarSolver();
		grammar.resetAxisLock();

		cd::ActorStagePose actorA{};
		actorA.actorId = 1u;
		actorA.worldPos = simd_make_float3( -1.2f, 0.0f, 0.0f );
		actorA.eyePos = simd_make_float3( -1.2f, 0.0f, 1.62f );
		actorA.lookDir = simd_make_float3( 1.0f, 0.0f, 0.0f );
		actorA.speakingWeight01 = 0.85f;

		cd::ActorStagePose actorB{};
		actorB.actorId = 2u;
		actorB.worldPos = simd_make_float3( 1.2f, 0.0f, 0.0f );
		actorB.eyePos = simd_make_float3( 1.2f, 0.0f, 1.58f );
		actorB.lookDir = simd_make_float3( -1.0f, 0.0f, 0.0f );
		actorB.speakingWeight01 = 0.25f;

		const std::array<cd::ActorStagePose, 2> cast = { { actorA, actorB } };
		const float camDist = std::clamp( float( focusDistanceM_ ), 1.4f, 8.0f );
		const cd::CinemaCameraPose shotA = cd::CinemaCameraPose::lookAt(
			simd_make_float3( 0.8f, -camDist, 1.60f ), actorA.eyePos, float( focalLengthMm_ ), 36.0f,
			2.39f, float( tStop_ ), 0.0f );
		grammar.establishLineOfAction( shotA, actorA, actorB );
		const cd::CinemaCameraPose shotB = grammar.solveLegalReverseShot( shotA, actorA, actorB );
		cd::CutBridgeContext bridge{};
		bridge.samePrimarySubject = false;
		reverseAudit_ = grammar.auditCut( shotA, shotB, actorA, actorB, cast, bridge );
		ensembleRes_ = grammar.solveEnsembleFraming( cast, simd_make_float3( 0.0f, -1.0f, 0.0f ), 2.39f,
													 cd::kShotScaleAutoEnsemble, true, &actorA, &actorB );
	}

	void evaluatePortraitGafferAndDi() {
		namespace gf = ::engine::render::lighting::cinema_frontier;
		gaffer_.clearScene();

		// Motivated practical window / tungsten key source so helper ceiling is physically grounded
		(void)gaffer_.registerPractical( gf::makePracticalEmitter(
			gf::mgdMakeVec3( 2.6f, 2.2f, 2.3f ), 1400.0f, gf::mgdMakeVec3( 1.0f, 0.94f, 0.86f ), 0.45f ) );

		// User-tuned black negative-fill floppy on the shadow cheek side (-Y)
		const gf::MgdVec3 headPos = gf::mgdMakeVec3( 0.0f, 0.0f, 1.60f );
		if ( negativeFill_ > 1.e-4 ) {
			(void)gaffer_.registerGripModifier( gf::makeGripNegativeFillFloppy(
				gf::mgdMakeVec3( 0.55f, -0.95f, 1.60f ), gf::mgdMakeVec3( -0.50f, 0.86f, 0.0f ),
				gf::mgdMakeVec2( 1.25f, 1.35f ), float( negativeFill_ ), true ) );
		}

		// Direct shadow-cheek negative-fill occlusion measurement
		gf::GafferSurfaceSampleGpu shadowCheek{};
		shadowCheek.worldPos = gf::mgdMakeVec3( 0.08f, -0.07f, 1.60f );
		shadowCheek.normal = gf::mgdNormalize3( gf::mgdMakeVec3( 0.78f, -0.62f, 0.0f ),
												gf::mgdMakeVec3( 1.0f, 0.0f, 0.0f ) );
		shadowCheek.roughness = 0.45f;
		shadowCheek.ambientFillLux = 28.0f;
		shadowCheek.viewDir = gf::mgdMakeVec3( 1.0f, 0.0f, 0.0f );
		shadowCheekRes_ = gaffer_.evalGafferSurfaceSingleCpu( shadowCheek, 0.0f, true );

		// Closed-loop Deakins portrait goal seeker
		gf::PortraitGoalRequest req{};
		req.subjectHeadPos = headPos;
		req.headRadiusM = 0.11f;
		req.subjectForward = gf::mgdMakeVec3( 1.0f, 0.0f, 0.0f );
		req.targetKeyToFillRatio = 0.0f; // use canonical ratio for selected style
		req.cameraPos = gf::mgdMakeVec3( float( std::clamp( focusDistanceM_, 1.2, 6.0 ) ), 0.0f, 1.60f );
		req.ambientFillLux = 28.0f;
		req.style = selectedPortraitStyle();
		req.keySideSign = 1.0f;
		req.desiredKeyLux = 180.0f;
		portraitSol_ = gaffer_.solvePortraitLightingGoal( req, 0.0f );

		// DI finishing + technical scopes over a 32-pixel portrait skin-tone patch strip
		std::array<gf::DiPixelInputGpu, 32> diIn{};
		std::array<gf::DiPixelOutputGpu, 32> diOut{};
		const float keyScale = std::clamp( portraitSol_.achievedKeyLux / 180.0f, 0.1f, 3.0f );
		const float fillScale = std::clamp( portraitSol_.achievedFillLux / 180.0f, 0.02f, 2.0f );
		for ( size_t i = 0; i < diIn.size(); ++i ) {
			const float u = float( i ) / float( diIn.size() - 1u );
			const float s = fillScale + ( keyScale - fillScale ) * u;
			diIn[i].sceneLinearRgb = gf::mgdMakeVec3( 0.44f * s, 0.28f * s, 0.20f * s );
			diIn[i].worldPos = headPos;
		}
		const gf::DiGradeUniforms diU = gf::makeNeutralDiGradeUniforms( gaffer_.config(), 32u, 1u );
		gaffer_.evalDiPixelsBatchCpu( diIn, diOut, diU );
		diScopes_ = gaffer_.accumulateTechnicalScopesCpu( diOut, diU );
	}

	void evaluateIntentAndWcag() {
		namespace au = ::engine::core::automation;

		// 1. Expand semantic Director Intent macro
		au::DirectorIntentRequest req{};
		req.preset = selectedIntentPreset();
		req.intensity01 = 1.0f;
		req.blendDurationSec = 1.25f;
		req.applyLeafOverrides = 0u;
		std::array<au::ExpandedIntentBinding, 24> bindings{};
		intentRes_ = auto_.expandDirectorIntent( req, bindings );
		intentExposureEv_ = 0.0;
		intentCctKelvin_ = 5600.0;
		for ( uint32_t i = 0u; i < intentRes_.bindingCount; ++i ) {
			if ( bindings[i].isExtendedTarget != 0u )
				continue;
			if ( bindings[i].targetParam == au::AutomationParamId::CameraExposureBiasEv )
				intentExposureEv_ = bindings[i].resolvedValue;
			else if ( bindings[i].targetParam == au::AutomationParamId::LightingCctKelvin )
				intentCctKelvin_ = bindings[i].resolvedValue;
		}

		// 2. Tier-0 WCAG 2.3.1 lexicographic priority constraint arbitration
		auto_.clearConstraints();
		auto_.addDefaultWcagSafetyConstraints();

		// Lower-tier artistic goal requests the user's strobeRequestHz
		au::PriorityConstraintRule artisticStrobe{};
		artisticStrobe.ruleId = 101u;
		artisticStrobe.tier = au::PriorityConstraintTier::ArtisticStyle;
		artisticStrobe.kind = au::PriorityConstraintKind::TargetGoal;
		artisticStrobe.targetParam = au::AutomationParamId::LightingStrobeRateHz;
		artisticStrobe.targetOrRhs = float( strobeRequestHz_ );
		(void)auto_.addConstraintRule( artisticStrobe );

		const std::array<au::AutomationParamId, 2> ch = {
			{ au::AutomationParamId::LightingStrobeRateHz, au::AutomationParamId::CameraExposureBiasEv }
		};
		const std::array<float, 2> initVals = { { float( strobeRequestHz_ ), float( doorwayEvStep_ ) } };
		std::array<au::ArbitratedChannelResult, 2> arbOut{};
		(void)auto_.solveArbitration( ch, initVals, arbOut, arbReport_ );
		clampedStrobeHz_ = arbOut[0].resolvedValue;

		// 3. Auto-Scout QA Bot audit over the active camera/exposure/strobe corridor
		au::AutoScoutWaypointSample wp{};
		wp.waypointId = 1u;
		wp.cameraPosCm = au::Vec3f{ float( focusDistanceM_ * 100.0 ), 0.0f, 160.0f };
		wp.wallClearanceCm = 90.0f;
		wp.measuredExposureEv = float( doorwayEvStep_ );
		wp.rollingFlashesPerSec = float( strobeRequestHz_ );
		wp.luminanceStepNits = float( std::fabs( doorwayEvStep_ ) * 90.0 );
		wp.subjectContrastRatio = std::max( portraitSol_.achievedKeyToFillRatio, 1.0f );
		const std::array<au::AutoScoutWaypointSample, 1> wps = { { wp } };
		autoScoutReport_ = auto_.runAutoScoutAudit( wps );
	}

	void evaluateAll() {
		evaluateOpticsAndPhotochem();
		evaluateDirectorGrammar();
		evaluatePortraitGafferAndDi();
		evaluateIntentAndWcag();
	}

	void resetMpcAndStl() {
		namespace au = ::engine::core::automation;
		// Re-initialize suite cleanly for MPC + STL + constraints
		auto_.initialize( makeAutoConfig() );
		evaluateIntentAndWcag();

		mpcChannelHandle_ = auto_.addMpcChannel( 1u, au::AutomationParamId::CameraExposureBiasEv, 0.0f );

		// STL formula: DwellAtLeast[0.15s] that |exposure - target| < 0.35 EV (tracking corridor)
		auto_.clearStl();
		au::StlFormulaNode atomErr{};
		atomErr.op = au::StlOpKind::AtomLT;
		atomErr.signalSlot = 0u;
		atomErr.threshold = 0.35f;
		const uint32_t nErr = auto_.addStlNode( atomErr );

		au::StlFormulaNode dwell{};
		dwell.op = au::StlOpKind::DwellAtLeast;
		dwell.childA = nErr;
		dwell.windowStartSec = 0.0f;
		dwell.windowEndSec = 0.15f;
		const uint32_t nDwell = auto_.addStlNode( dwell );

		au::StlMonitorDesc mon{};
		mon.monitorId = 1u;
		mon.rootNodeIndex = nDwell;
		mon.targetCueId = 42u;
		mon.risingThreshold = 0.0f;
		mon.fallingHysteresis = -0.05f;
		mon.cooldownSec = 0.5f;
		(void)auto_.addStlMonitor( mon );

		mpcStepIndex_ = 0u;
		mpcLastEv_ = 0.0;
		pidLastEv_ = 0.0;
		pidIntegral_ = 0.0;
		pidPrevErr_ = 0.0;
		mpcMaxOvershootEv_ = 0.0;
		pidMaxOvershootEv_ = 0.0;
		mpcPeakJerk_ = 0.0;
		lastStl_ = StlRes{};

		targetEvCurve_ = { "Doorway target EV", { { 0.0, 0.0 } } };
		mpcEvCurve_ = { "Predictive MPC", { { 0.0, 0.0 } } };
		pidEvCurve_ = { "Reactive PID", { { 0.0, 0.0 } } };
		stlCurve_ = { "STL corridor robustness", {} };
	}

	void runMpcDoorwayRollout( uint32_t steps ) {
		resetMpcAndStl();
		advanceMpcSteps( steps );
	}

	void advanceMpcSteps( uint32_t steps ) {
		namespace au = ::engine::core::automation;
		constexpr float kDt = 0.05f;
		constexpr float kDoorwayTimeSec = 0.40f;
		const double stepSign = doorwayEvStep_ >= 0.0 ? 1.0 : -1.0;
		const double stepMag = std::fabs( doorwayEvStep_ );

		for ( uint32_t s = 0u; s < steps; ++s ) {
			const float tNow = float( mpcStepIndex_ ) * kDt;
			const float tNext = float( mpcStepIndex_ + 1u ) * kDt;
			const float refNow = ( tNext >= kDoorwayTimeSec ) ? float( doorwayEvStep_ ) : 0.0f;

			// Build receding-horizon preview lookahead (sees doorway EV step up to 1.0 s ahead!)
			std::array<au::MpcPreviewPoint, 3> preview{};
			if ( tNow < kDoorwayTimeSec ) {
				const float rem = std::max( kDoorwayTimeSec - tNow, 0.001f );
				preview[0] = au::MpcPreviewPoint{ 0.0f, 0.0f, 1.0f, 0u };
				preview[1] = au::MpcPreviewPoint{ std::max( rem - 0.025f, 0.0f ), 0.0f, 1.0f, 0u };
				preview[2] = au::MpcPreviewPoint{ rem, float( doorwayEvStep_ ), 1.0f, 0u };
			} else {
				preview[0] = au::MpcPreviewPoint{ 0.0f, float( doorwayEvStep_ ), 1.0f, 0u };
				preview[1] = au::MpcPreviewPoint{ 0.5f, float( doorwayEvStep_ ), 1.0f, 0u };
				preview[2] = au::MpcPreviewPoint{ 1.0f, float( doorwayEvStep_ ), 1.0f, 0u };
			}

			const auto diag = auto_.stepMpcChannel( mpcChannelHandle_, kDt, preview );
			mpcLastEv_ = diag.appliedValue;
			if ( const auto* st = auto_.mpcChannelState( mpcChannelHandle_ ) )
				mpcPeakJerk_ = st->peakAbsJerk;

			// Causal baseline PID controller (reacts only once doorway step occurs, producing overshoot)
			const double pidErr = double( refNow ) - pidLastEv_;
			pidIntegral_ = std::clamp( pidIntegral_ + pidErr * kDt, -6.0, 6.0 );
			const double pidDeriv = ( pidErr - pidPrevErr_ ) / kDt;
			pidPrevErr_ = pidErr;
			const double pidRate = std::clamp( 3.2 * pidErr + 9.5 * pidIntegral_ + 0.08 * pidDeriv, -6.0, 6.0 );
			pidLastEv_ += pidRate * kDt;

			if ( stepMag > 1.e-4 ) {
				const double mpcOver = std::max( 0.0, stepSign * mpcLastEv_ - stepMag );
				const double pidOver = std::max( 0.0, stepSign * pidLastEv_ - stepMag );
				mpcMaxOvershootEv_ = std::max( mpcMaxOvershootEv_, mpcOver );
				pidMaxOvershootEv_ = std::max( pidMaxOvershootEv_, pidOver );
			}

			// Step online STL monitor with |MPC - ref| error
			const float absErr = static_cast<float>( std::fabs( mpcLastEv_ - double( refNow ) ) );
			const std::array<float, 1> sigs = { { absErr } };
			std::array<StlRes, 1> stlOut{};
			if ( auto_.stepStlSample( kDt, sigs, stlOut ) > 0u )
				lastStl_ = stlOut[0];

			++mpcStepIndex_;
			targetEvCurve_.points.push_back( { double( tNext ), double( refNow ) } );
			mpcEvCurve_.points.push_back( { double( tNext ), mpcLastEv_ } );
			pidEvCurve_.points.push_back( { double( tNext ), pidLastEv_ } );
			stlCurve_.points.push_back( { double( tNext ), double( lastStl_.robustness ) } );
		}
	}

	[[nodiscard]] Json stageFigure() const {
		Figure fig( "m" );
		// 180-degree line of action between Actor A and Actor B
		fig.line( "quiet", { { -1.2, 0.0 }, { 1.2, 0.0 } }, "Line of action" );
		fig.dot( "first", { -1.2, 0.0 }, "Actor A" );
		fig.dot( "second", { 1.2, 0.0 }, "Actor B" );
		// Portrait subject head & solved key/fill/rim/negative-fill positions
		fig.dot( "solid", { 0.0, 0.0 }, "Subject" );
		fig.dot( "third", { double( portraitSol_.keyLightPos.x ), double( portraitSol_.keyLightPos.y ) }, "Key" );
		fig.dot( "fourth", { double( portraitSol_.fillLightPos.x ), double( portraitSol_.fillLightPos.y ) }, "Fill" );
		fig.dot( "fifth", { double( portraitSol_.rimLightPos.x ), double( portraitSol_.rimLightPos.y ) }, "Rim" );
		fig.box( "quiet",
				 { double( portraitSol_.negFillPos.x ) - 0.12, double( portraitSol_.negFillPos.y ) - 0.55 },
				 { double( portraitSol_.negFillPos.x ) + 0.12, double( portraitSol_.negFillPos.y ) + 0.55 },
				 "Neg fill" );
		return std::move( fig ).json();
	}

	// Knobs
	double focalLengthMm_ = 50.0;
	double tStop_ = 2.0;
	double focusDistanceM_ = 3.5;
	std::string filmStock_ = "kodak_2383";
	std::string portraitStyle_ = "rembrandt";
	double negativeFill_ = 0.72;
	double doorwayEvStep_ = 2.5;
	std::string directorIntent_ = "noir_climax";
	double strobeRequestHz_ = 5.0;

	// Engine subsystems
	WaveEngine wave_{};
	DirectorEngine director_{};
	GafferEngine gaffer_{};
	AutoSuite auto_{};
	bool initialized_ = false;

	// Evaluated results
	SpecialtySample centerOptics_{};
	SpecialtySample edgeOptics_{};
	double onAxisMtf50_ = 0.0;
	double edgeMtf50_ = 0.0;
	double arReflectanceGreen_ = 0.0;
	uint32_t activeGhostCount_ = 0u;
	double totalVeilingGlare_ = 0.0;
	double filmMidGrayLuma_ = 0.0;
	FilmAudit reverseAudit_{};
	EnsembleRes ensembleRes_{};
	PortraitSol portraitSol_{};
	GafferRes shadowCheekRes_{};
	ScopesSum diScopes_{};
	ArbReport arbReport_{};
	double clampedStrobeHz_ = 0.0;
	ScoutReport autoScoutReport_{};
	IntentRes intentRes_{};
	double intentExposureEv_ = 0.0;
	double intentCctKelvin_ = 5600.0;

	// MPC vs PID + STL trajectory state
	uint32_t mpcChannelHandle_ = 0u;
	uint32_t mpcStepIndex_ = 0u;
	double mpcLastEv_ = 0.0;
	double pidLastEv_ = 0.0;
	double pidIntegral_ = 0.0;
	double pidPrevErr_ = 0.0;
	double mpcMaxOvershootEv_ = 0.0;
	double pidMaxOvershootEv_ = 0.0;
	double mpcPeakJerk_ = 0.0;
	StlRes lastStl_{};

	Curve mtfAxisCurve_{};
	Curve mtfEdgeCurve_{};
	Curve psfAxisCurve_{};
	Curve psfEdgeCurve_{};
	Curve targetEvCurve_{};
	Curve mpcEvCurve_{};
	Curve pidEvCurve_{};
	Curve stlCurve_{};
};

} // namespace orra::bench
