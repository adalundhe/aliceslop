#pragma once

// Predictive MPC, STL quantitative robustness monitors and Directing-by-Intent semantic macro
// expansion: backed by the engine's PredictiveAutomationSuite.
//   - show.intent   : expands NoirClimax / PastoralDawn / SuperstormDread into live camera/light targets
//   - show.mpc_goal : receding-horizon minimum-jerk MPC pre-adaptation curve & overshoot telemetry
//   - show.stl_spec : online Signal Temporal Logic quantitative robustness rho(t) + fault/event on violation

#include "Engine/Core/Automation/PredictiveControlStlConsoleAndIntentAutomation.hpp"
#include "Show.hpp"
#include "Stage.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace orra::stage {

struct ShowIntentDesc {
	automation::DirectorIntentPreset intentName = automation::DirectorIntentPreset::NoirClimax;
	float blend01 = 1.f;
	float blendDurationSec = 1.25f;
	int32_t priority = 100;
};

struct ShowMpcGoalDesc {
	automation::AutomationParamId targetParam = automation::AutomationParamId::CameraExposureBiasEv;
	float targetValue = 0.f;
	float lookaheadSec = 1.0f;
	float smoothnessWeight = 1.0f;
	float startTimeSec = 0.f;
	float maxVelocity = 6.0f;
	float maxAcceleration = 18.0f;
};

struct ShowStlSpecDesc {
	automation::AutomationParamId signalParam = automation::AutomationParamId::CameraExposureBiasEv;
	float lowerBound = -2.5f;
	float upperBound = 2.5f;
	float dwellSec = 0.0f;
	bool faultOnViolation = true;
};

class PredictiveShow final : public System {
public:
	static void describe( std::vector<Kind>& kinds, const automation::PredictiveAutomationConfig& cfg ) {
		{
			ShowIntentDesc usual{};
			usual.blendDurationSec = cfg.intent.defaultBlendDurationSec;
			Kind intent = Kind::of<ShowIntentDesc>( "show", "intent" );
			intent.rules = describe::rules( usual );
			kinds.push_back( std::move( intent ).looks( "cue", "quiet" ).first( { "intentName", "blend01", "blendDurationSec" } ) );
		}
		{
			ShowMpcGoalDesc usual{};
			usual.lookaheadSec = float( cfg.mpc.defaultHorizonSteps ) * cfg.mpc.defaultStepDtSec;
			usual.maxVelocity = cfg.mpc.maxVelocity;
			usual.maxAcceleration = cfg.mpc.maxAcceleration;
			Kind mpc = Kind::of<ShowMpcGoalDesc>( "show", "mpc_goal" );
			mpc.rules = describe::rules( usual );
			kinds.push_back( std::move( mpc )
								 .looks( "goal", "quiet" )
								 .first( { "targetParam", "targetValue", "lookaheadSec", "smoothnessWeight" } )
								 .drives( "targetParam", "keep" ) );
		}
		{
			ShowStlSpecDesc usual{};
			usual.lowerBound = cfg.autoScout.exposureCorridorMinEv;
			usual.upperBound = cfg.autoScout.exposureCorridorMaxEv;
			Kind stl = Kind::of<ShowStlSpecDesc>( "show", "stl_spec" );
			stl.rules = describe::rules( usual );
			kinds.push_back( std::move( stl ).looks( "check", "quiet" ).first( { "signalParam", "lowerBound", "upperBound", "dwellSec" } ) );
		}
	}

	void build( Setting& setting, Recorder& ) override {
		cfg_ = configured<automation::PredictiveAutomationConfig>(
			setting, "Core/Automation/PredictiveControlStlConsoleAndIntentAutomation" );
		rate_ = std::min( setting.document.rate, 7200. / setting.document.seconds );

		ShowIntentDesc usualIntent{};
		usualIntent.blendDurationSec = cfg_.intent.defaultBlendDurationSec;
		ShowMpcGoalDesc usualMpc{};
		usualMpc.lookaheadSec = float( cfg_.mpc.defaultHorizonSteps ) * cfg_.mpc.defaultStepDtSec;
		usualMpc.maxVelocity = cfg_.mpc.maxVelocity;
		usualMpc.maxAcceleration = cfg_.mpc.maxAcceleration;
		ShowStlSpecDesc usualStl{};
		usualStl.lowerBound = cfg_.autoScout.exposureCorridorMinEv;
		usualStl.upperBound = cfg_.autoScout.exposureCorridorMaxEv;

		for ( const Item& item : setting.document.items ) {
			if ( item.kind == "show.intent" ) {
				const auto desc = made<ShowIntentDesc>( item, setting.faults, {}, {}, usualIntent );
				if ( !desc )
					continue;
				if ( desc->blend01 < 0.f || desc->blend01 > cfg_.intent.maxIntensityScale ) {
					setting.faults.push_back( { item.id, "blend01", "is outside the engine's intent intensity range" } );
					continue;
				}
				intents_.push_back( { item.id, *desc, false } );
			} else if ( item.kind == "show.mpc_goal" ) {
				const auto desc = made<ShowMpcGoalDesc>( item, setting.faults, {}, {}, usualMpc );
				if ( !desc )
					continue;
				if ( desc->lookaheadSec <= 0.02f ) {
					setting.faults.push_back( { item.id, "lookaheadSec", "must exceed 0.02 s" } );
					continue;
				}
				if ( desc->smoothnessWeight <= 0.f ) {
					setting.faults.push_back( { item.id, "smoothnessWeight", "must be positive" } );
					continue;
				}
				mpcs_.push_back( { item.id, *desc, automation::kInvalidAutomationHandle, 0.f, 0.f, false } );
			} else if ( item.kind == "show.stl_spec" ) {
				const auto desc = made<ShowStlSpecDesc>( item, setting.faults, {}, {}, usualStl );
				if ( !desc )
					continue;
				if ( desc->lowerBound > desc->upperBound ) {
					setting.faults.push_back( { item.id, "lowerBound", "must not exceed upperBound" } );
					continue;
				}
				if ( desc->dwellSec < 0.f || desc->dwellSec > cfg_.stl.maxWindowSec ) {
					setting.faults.push_back( { item.id, "dwellSec", "is outside the engine's STL window range" } );
					continue;
				}
				stls_.push_back( { item.id, *desc, 0u, automation::kInvalidStlNodeIndex, automation::kInvalidStlNodeIndex,
								   automation::kInvalidAutomationHandle, 0u, 0u, 1.e9f, false } );
			}
		}

		if ( intents_.empty() && mpcs_.empty() && stls_.empty() )
			return;

		suite_.initialize( cfg_ );

		// Register STL AST nodes & monitors for every show.stl_spec.
		uint32_t slot = 0u;
		for ( StlEntry& stl : stls_ ) {
			if ( slot >= cfg_.capacities.maxStlSignals ) {
				setting.faults.push_back(
					{ stl.id, "", "the engine holds no more STL signal slots for this spec" } );
				continue;
			}
			stl.signalSlot = slot++;

			automation::StlFormulaNode nLow{};
			nLow.op = automation::StlOpKind::AtomGT;
			nLow.signalSlot = stl.signalSlot;
			nLow.threshold = stl.desc.lowerBound;
			const uint32_t lowIdx = suite_.addStlNode( nLow );

			automation::StlFormulaNode nHigh{};
			nHigh.op = automation::StlOpKind::AtomLT;
			nHigh.signalSlot = stl.signalSlot;
			nHigh.threshold = stl.desc.upperBound;
			const uint32_t highIdx = suite_.addStlNode( nHigh );

			automation::StlFormulaNode nBand{};
			nBand.op = automation::StlOpKind::And;
			nBand.childA = lowIdx;
			nBand.childB = highIdx;
			stl.bandNodeIdx = suite_.addStlNode( nBand );

			automation::StlFormulaNode nViol{};
			nViol.op = automation::StlOpKind::Not;
			nViol.childA = stl.bandNodeIdx;
			const uint32_t violIdx = suite_.addStlNode( nViol );

			uint32_t rootIdx = violIdx;
			if ( stl.desc.dwellSec > 1.e-4f ) {
				automation::StlFormulaNode nDwell{};
				nDwell.op = automation::StlOpKind::DwellAtLeast;
				nDwell.childA = violIdx;
				nDwell.windowEndSec = stl.desc.dwellSec;
				rootIdx = suite_.addStlNode( nDwell );
			}
			stl.violNodeIdx = rootIdx;

			automation::StlMonitorDesc mon{};
			mon.monitorId = numberOf( stl.id );
			mon.rootNodeIndex = rootIdx;
			mon.risingThreshold = 0.f;
			mon.fallingHysteresis = -1.e-4f;
			mon.cooldownSec = 0.f;
			stl.monitorHandle = suite_.addStlMonitor( mon );
			if ( stl.monitorHandle == automation::kInvalidAutomationHandle ) {
				setting.faults.push_back( { stl.id, "", "the engine could not register this STL monitor" } );
			}
		}
	}

	void step( Frame& frame, Recorder& record ) override {
		if ( intents_.empty() && mpcs_.empty() && stls_.empty() )
			return;
		stepIntents( frame, record );
		stepMpcGoals( frame, record );
		stepStlSpecs( frame, record );
	}

	void finish( Faults& faults, Recorder& ) override {
		const describe::Choices& paramNames = describe::choices<automation::AutomationParamId>();
		for ( const StlEntry& stl : stls_ ) {
			if ( stl.violationFrames == 0u || !stl.desc.faultOnViolation )
				continue;
			const std::string_view pName = paramNames.name( int64_t( stl.desc.signalParam ) );
			char msg[256];
			std::snprintf( msg, sizeof msg,
						   "STL specification violated for %.*s outside [%.3g, %.3g] (min rho=%.3g, %u frames, first "
						   "at %.2f s)",
						   int( pName.size() ), pName.data(), double( stl.desc.lowerBound ),
						   double( stl.desc.upperBound ), double( stl.minRobustness ), stl.violationFrames,
						   rate_ > 0. ? double( stl.firstViolationFrame ) / rate_ : 0. );
			faults.push_back( { stl.id, "signalParam", msg } );
		}
	}

private:
	struct IntentEntry {
		std::string id;
		ShowIntentDesc desc;
		bool announced = false;
	};
	struct MpcEntry {
		std::string id;
		ShowMpcGoalDesc desc;
		uint32_t handle = automation::kInvalidAutomationHandle;
		float initialValue = 0.f;
		float peakOvershoot = 0.f;
		bool initialized = false;
	};
	struct StlEntry {
		std::string id;
		ShowStlSpecDesc desc;
		uint32_t signalSlot = 0u;
		uint32_t bandNodeIdx = automation::kInvalidStlNodeIndex;
		uint32_t violNodeIdx = automation::kInvalidStlNodeIndex;
		uint32_t monitorHandle = automation::kInvalidAutomationHandle;
		uint32_t violationFrames = 0u;
		uint32_t firstViolationFrame = 0u;
		float minRobustness = 1.e9f;
		bool activeViolation = false;
	};

	void stepIntents( Frame& frame, Recorder& record ) {
		const describe::Choices& presetNames = describe::choices<automation::DirectorIntentPreset>();
		const describe::Choices& paramNames = describe::choices<automation::AutomationParamId>();

		for ( IntentEntry& entry : intents_ ) {
			const float ramp = entry.desc.blendDurationSec > 1.e-4f
								   ? std::clamp( float( frame.seconds ) / entry.desc.blendDurationSec, 0.f, 1.f )
								   : 1.f;
			const float smoothRamp = ramp * ramp * ( 3.f - 2.f * ramp );
			const float effectiveBlend = entry.desc.blend01 * smoothRamp;

			automation::DirectorIntentRequest req{};
			req.preset = entry.desc.intentName;
			req.intensity01 = effectiveBlend;
			req.blendDurationSec = entry.desc.blendDurationSec;
			req.priority = entry.desc.priority;

			const automation::IntentExpansionResult res = suite_.expandDirectorIntentInternal( req );
			const auto bindings = suite_.lastExpandedIntentBindings( res.bindingCount );

			if ( !entry.announced && res.deterministicValid != 0u ) {
				entry.announced = true;
				const std::string_view name = presetNames.name( int64_t( entry.desc.intentName ) );
				record.event( "intent", entry.id, std::string( name ) );
			}

			record.value( entry.id, "effectiveBlend01", effectiveBlend );
			record.value( entry.id, "bindingCount", double( res.bindingCount ) );
			record.value( entry.id, "valid", double( res.deterministicValid ) );

			for ( const automation::ExpandedIntentBinding& b : bindings ) {
				if ( b.isExtendedTarget != 0u )
					continue;
				const std::string_view pName = paramNames.name( int64_t( b.targetParam ) );
				if ( pName.empty() )
					continue;
				const std::string key( pName );
				record.value( entry.id, key, b.resolvedValue );
				frame.shown[key] = b.resolvedValue;
			}
		}
	}

	void stepMpcGoals( Frame& frame, Recorder& record ) {
		const describe::Choices& paramNames = describe::choices<automation::AutomationParamId>();
		const float dt = frame.dt > 0.f ? frame.dt : float( 1. / std::max( rate_, 1. ) );

		for ( MpcEntry& entry : mpcs_ ) {
			const ShowMpcGoalDesc& d = entry.desc;
			const automation::AutomationParamTraits traits = automation::automationParamTraits( d.targetParam );
			const std::string pName( paramNames.name( int64_t( d.targetParam ) ) );
			const float clampedTarget = std::clamp( d.targetValue, traits.minValue, traits.maxValue );

			if ( !entry.initialized ) {
				float startVal = traits.defaultValue;
				if ( const auto it = frame.shown.find( pName ); it != frame.shown.end() )
					startVal = float( it->second );
				entry.initialValue = std::clamp( startVal, traits.minValue, traits.maxValue );
				entry.handle = suite_.addMpcChannel( numberOf( entry.id ), d.targetParam, entry.initialValue );
				entry.initialized = true;
			}
			if ( entry.handle == automation::kInvalidAutomationHandle )
				continue;

			automation::MpcHorizonConfig hcfg = cfg_.makeDefaultMpcHorizonConfig();
			const float stepDt = std::clamp( d.lookaheadSec / float( std::max( hcfg.horizonSteps, 2u ) ), 0.01f, 0.25f );
			hcfg.stepDtSec = stepDt;
			const float smooth = std::max( d.smoothnessWeight, 0.01f );
			hcfg.weightControlR = cfg_.mpc.weightControlR * smooth;
			hcfg.weightJerkJ = cfg_.mpc.weightJerkJ * smooth;
			const float span = std::max( std::abs( clampedTarget - entry.initialValue ), 1.f );
			hcfg.maxVelocity = std::max( d.maxVelocity, span * 2.f );
			hcfg.maxAcceleration = std::max( d.maxAcceleration, span * 8.f );

			// Build receding-horizon preview trajectory relative to current shot time.
			std::array<automation::MpcPreviewPoint, 3> preview{};
			uint32_t pCount = 0u;
			const float timeToStep = d.startTimeSec - float( frame.seconds );
			if ( timeToStep > 1.e-4f ) {
				preview[pCount++] = { 0.f, entry.initialValue, 1.f, 0u };
				preview[pCount++] = { std::max( timeToStep - stepDt, 0.f ), entry.initialValue, 1.f, 0u };
				preview[pCount++] = { timeToStep, clampedTarget, 1.f, 0u };
			} else {
				preview[pCount++] = { 0.f, clampedTarget, 1.f, 0u };
				preview[pCount++] = { d.lookaheadSec, clampedTarget, 1.f, 0u };
			}

			const automation::MpcStepDiagnostics diag =
				suite_.stepMpcChannel( entry.handle, dt, std::span<const automation::MpcPreviewPoint>( preview.data(), pCount ),
									   &hcfg );

			const float deltaDir = clampedTarget - entry.initialValue;
			const float overshoot =
				std::abs( deltaDir ) > 1.e-6f
					? std::max( 0.f, ( diag.appliedValue - clampedTarget ) * ( deltaDir > 0.f ? 1.f : -1.f ) )
					: 0.f;
			entry.peakOvershoot = std::max( entry.peakOvershoot, overshoot );

			record.value( entry.id, "value", diag.appliedValue );
			record.value( entry.id, "targetValue", clampedTarget );
			record.value( entry.id, "velocity", diag.appliedVelocity );
			record.value( entry.id, "acceleration", diag.appliedAcceleration );
			record.value( entry.id, "jerk", diag.appliedJerk );
			record.value( entry.id, "overshoot", overshoot );
			record.value( entry.id, "peakOvershoot", entry.peakOvershoot );
			record.value( entry.id, "trackingError", std::abs( clampedTarget - diag.appliedValue ) );
			record.value( entry.id, "objectiveCost", diag.objectiveCost );
			record.value( entry.id, "predictedTerminalValue", diag.predictedTerminalValue );
			if ( !pName.empty() )
				frame.shown[pName] = diag.appliedValue;
		}
	}

	void stepStlSpecs( const Frame& frame, Recorder& record ) {
		if ( stls_.empty() )
			return;

		const describe::Choices& paramNames = describe::choices<automation::AutomationParamId>();
		std::vector<float> signals( stls_.size(), 0.f );
		for ( const StlEntry& stl : stls_ ) {
			const std::string pName( paramNames.name( int64_t( stl.desc.signalParam ) ) );
			float value = automation::automationParamTraits( stl.desc.signalParam ).defaultValue;
			if ( const auto it = frame.shown.find( pName ); it != frame.shown.end() )
				value = float( it->second );
			if ( stl.signalSlot < signals.size() )
				signals[stl.signalSlot] = value;
		}

		std::vector<automation::StlEvalResult> results( stls_.size() );
		const uint32_t count = suite_.stepStlSample( frame.dt, signals, results );

		for ( size_t i = 0; i < stls_.size(); ++i ) {
			StlEntry& stl = stls_[i];
			if ( stl.bandNodeIdx == automation::kInvalidStlNodeIndex )
				continue;
			const float bandRho = suite_.stlNodeRobustness( stl.bandNodeIdx );
			const bool violatedNow =
				( i < count ) ? ( results[i].satisfied != 0u ) : ( bandRho < 0.f );
			stl.minRobustness = std::min( stl.minRobustness, bandRho );
			if ( violatedNow ) {
				if ( stl.violationFrames == 0u )
					stl.firstViolationFrame = frame.index;
				++stl.violationFrames;
				if ( !stl.activeViolation ) {
					const std::string_view pName = paramNames.name( int64_t( stl.desc.signalParam ) );
					record.event( "stl_violation", stl.id, std::string( pName ) );
				}
			}
			stl.activeViolation = violatedNow;

			record.value( stl.id, "signal", stl.signalSlot < signals.size() ? signals[stl.signalSlot] : 0.f );
			record.value( stl.id, "robustness", bandRho );
			record.value( stl.id, "satisfied", violatedNow ? 0. : 1. );
			record.value( stl.id, "violated", violatedNow ? 1. : 0. );
		}
	}

	automation::PredictiveAutomationConfig cfg_{};
	automation::PredictiveAutomationSuite suite_{};
	std::vector<IntentEntry> intents_;
	std::vector<MpcEntry> mpcs_;
	std::vector<StlEntry> stls_;
	double rate_ = 30.;
};

} // namespace orra::stage
