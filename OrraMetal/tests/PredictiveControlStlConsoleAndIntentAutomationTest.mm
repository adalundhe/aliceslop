// Comprehensive Verification Suite for Automation Frontier Lane 4:
//   - OrraMetal/Engine/Core/Automation/PredictiveControlStlConsoleAndIntentAutomation.h
//   - OrraMetal/Engine/Core/Automation/PredictiveControlStlConsoleAndIntentAutomation.hpp
//   - OrraMetal/Engine/Config/Core/Automation/predictive_control_stl_console_and_intent_automation_config.json

#import <Foundation/Foundation.h>

#include "Engine/Core/Automation/PredictiveControlStlConsoleAndIntentAutomation.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <new>
#include <span>
#include <string>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0ull, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::core;
using namespace engine::core::automation;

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
		if ( !std::isfinite( _a ) || !std::isfinite( _b ) || std::fabs( _a - _b ) > _e ) {                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

// Compile-time ABI / trivially_copyable verification
static_assert( std::is_trivially_copyable_v<MpcHorizonConfig> );
static_assert( std::is_trivially_copyable_v<MpcPreviewPoint> );
static_assert( std::is_trivially_copyable_v<MpcStatePod> );
static_assert( std::is_trivially_copyable_v<MpcStepDiagnostics> );
static_assert( std::is_trivially_copyable_v<PriorityConstraintRule> );
static_assert( std::is_trivially_copyable_v<ArbitratedChannelResult> );
static_assert( std::is_trivially_copyable_v<ArbitrationBatchReport> );
static_assert( std::is_trivially_copyable_v<StlFormulaNode> );
static_assert( std::is_trivially_copyable_v<StlMonitorDesc> );
static_assert( std::is_trivially_copyable_v<StlMonitorRuntimePod> );
static_assert( std::is_trivially_copyable_v<StlEvalResult> );
static_assert( std::is_trivially_copyable_v<SignalFlowEdge> );
static_assert( std::is_trivially_copyable_v<FeedbackStabilityReport> );
static_assert( std::is_trivially_copyable_v<ExtendedDomainTargetsOutput> );
static_assert( std::is_trivially_copyable_v<ConsoleKeyPoint> );
static_assert( std::is_trivially_copyable_v<ConsoleTrackRuntimePod> );
static_assert( std::is_trivially_copyable_v<Midi2ControlMessage> );
static_assert( std::is_trivially_copyable_v<Midi2ParamBinding> );
static_assert( std::is_trivially_copyable_v<GrandMa3CueImportRecord> );
static_assert( std::is_trivially_copyable_v<NetworkedCuePeerState> );
static_assert( std::is_trivially_copyable_v<NetworkedMasterCuePacket> );
static_assert( std::is_trivially_copyable_v<NetworkedCueSyncReport> );
static_assert( std::is_trivially_copyable_v<AutoScoutWaypointSample> );
static_assert( std::is_trivially_copyable_v<AutoScoutWaypointAudit> );
static_assert( std::is_trivially_copyable_v<AutoScoutDailiesReport> );
static_assert( std::is_trivially_copyable_v<DirectorIntentRequest> );
static_assert( std::is_trivially_copyable_v<ExpandedIntentBinding> );
static_assert( std::is_trivially_copyable_v<IntentLeafOverride> );
static_assert( std::is_trivially_copyable_v<IntentExpansionResult> );
static_assert( std::is_trivially_copyable_v<AutomationEngineSnapshotPod> );

// ============================================================================
// Suite 0: ABI, Strict Engine Config Load, Upward Overrides, 6 Negative
//          Controls, and Zero-Cost Disabled Path
// ============================================================================
PredictiveAutomationConfig testSuite0ConfigAbiAndDisabledPath() {
	const std::string_view kKey = "Core/Automation/PredictiveControlStlConsoleAndIntentAutomation";

	ConfigRegistry reg{};
	const auto baseRes = PredictiveAutomationConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( baseRes ) );
	if ( !baseRes ) {
		std::cerr << "Config load failed: " << baseRes.error().format() << "\n";
		return PredictiveAutomationConfig{};
	}
	const PredictiveAutomationConfig cfg = *baseRes.value();
	CHECK( cfg.schemaVersion == 1u );
	CHECK( cfg.enabled );
	CHECK( cfg.capacities.maxMpcHorizonSteps == 64u );
	CHECK( cfg.capacities.maxConstraints == 128u );
	CHECK( cfg.capacities.maxStlNodes == 128u );
	CHECK( cfg.capacities.maxStlRingHistory == 512u );
	CHECK( cfg.capacities.maxDagNodes == 128u );
	CHECK( cfg.capacities.maxDagEdges == 512u );
	CHECK( cfg.capacities.maxConsoleTracks == 64u );
	CHECK( cfg.capacities.maxConsoleKeyframesPerTrack == 2048u );
	CHECK( cfg.capacities.maxNetworkedCuePeers == 64u );
	CHECK( cfg.capacities.maxQaWaypoints == 256u );
	CHECK( cfg.capacities.maxIntentMacros == 32u );
	CHECK_NEAR( cfg.arbitration.wcagMaxFlashesPerSec, 3.0, 1e-6 );
	CHECK_NEAR( cfg.console.rdpThinningEpsilon, 0.01, 1e-6 );

	// Upward overrides (verifying no hidden hard-coded caps block higher JSON limits!)
	{
		ConfigRegistry ovReg{};
		ovReg.setEngineOverrideJson(
			kKey,
			R"({
				"capacities": {
					"max_mpc_horizon_steps": 256,
					"max_constraints": 512,
					"max_stl_ring_history": 2048,
					"max_dag_edges": 2048,
					"max_console_keyframes_per_track": 8192,
					"max_networked_cue_peers": 256,
					"max_qa_waypoints": 1024,
					"max_intent_macros": 128
				},
				"mpc": {
					"default_horizon_steps": 50,
					"default_step_dt_sec": 0.04
				},
				"console": {
					"rdp_thinning_epsilon": 0.005
				}
			})" );
		const auto ovRes = PredictiveAutomationConfig::loadDefaultConfig( ovReg );
		CHECK( static_cast<bool>( ovRes ) );
		if ( ovRes ) {
			CHECK( ovRes.value()->capacities.maxMpcHorizonSteps == 256u );
			CHECK( ovRes.value()->capacities.maxConstraints == 512u );
			CHECK( ovRes.value()->capacities.maxStlRingHistory == 2048u );
			CHECK( ovRes.value()->capacities.maxDagEdges == 2048u );
			CHECK( ovRes.value()->capacities.maxConsoleKeyframesPerTrack == 8192u );
			CHECK( ovRes.value()->capacities.maxNetworkedCuePeers == 256u );
			CHECK( ovRes.value()->capacities.maxQaWaypoints == 1024u );
			CHECK( ovRes.value()->capacities.maxIntentMacros == 128u );
			CHECK( ovRes.value()->mpc.defaultHorizonSteps == 50u );
			CHECK_NEAR( ovRes.value()->console.rdpThinningEpsilon, 0.005, 1e-6 );

			// Verify runtime actually honors upward-overridden capacity without crashing/clamping.
			PredictiveAutomationSuite bigSuite{};
			bigSuite.initialize( *ovRes.value() );
			CHECK( bigSuite.isEnabled() );
			CHECK( bigSuite.allocatedBytes() > 0u );
		}
	}

	// 6+ distinct typed negative controls
	auto expectRejected = [&]( const std::string& patch, ConfigErrorCode expected ) {
		ConfigRegistry badReg{};
		badReg.setEngineOverrideJson( kKey, patch );
		const auto r = PredictiveAutomationConfig::loadDefaultConfig( badReg );
		CHECK( !r && r.error().code == expected );
	};

	// Negative 1: SchemaVersionMismatch
	expectRejected( R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch );
	// Negative 2: UnknownKey (finishStrict)
	expectRejected( R"({"unknown_policy_key": 42})", ConfigErrorCode::UnknownKey );
	// Negative 3: TypeMismatch
	expectRejected( R"({"capacities": {"max_mpc_horizon_steps": "sixty_four"}})",
					ConfigErrorCode::TypeMismatch );
	// Negative 4: RangeViolation — WCAG flash rate > 3.0 Hz
	expectRejected( R"({"arbitration": {"wcag_max_flashes_per_sec": 6.0}})",
					ConfigErrorCode::RangeViolation );
	// Negative 5: RangeViolation — DAG damping_target_gain >= max_safe_loop_gain
	expectRejected( R"({"dag_stability": {"max_safe_loop_gain": 0.85, "damping_target_gain": 0.90}})",
					ConfigErrorCode::RangeViolation );
	// Negative 6: RangeViolation — inverted exposure corridor
	expectRejected( R"({"auto_scout": {"exposure_corridor_min_ev": 2.0, "exposure_corridor_max_ev": -1.0}})",
					ConfigErrorCode::RangeViolation );
	// Negative 7: MissingRequiredKey
	{
		ConfigRegistry missingReg{};
		const auto r = missingReg.loadFromMemory<PredictiveAutomationConfig>(
			"neg_missing_keys", R"({"schema_version": 1, "enabled": true})" );
		CHECK( !r && r.error().code == ConfigErrorCode::MissingRequiredKey );
	}

	// Zero-cost disabled path: 0 bytes allocated & 0 heap allocs during init and all hot calls
	{
		PredictiveAutomationConfig disabledCfg = cfg;
		disabledCfg.enabled = false;
		PredictiveAutomationSuite suite{};
		CHECK( !suite.isEnabled() );
		CHECK( suite.allocatedBytes() == 0u );

		ScopedZeroAllocProbe probe{};
		suite.initialize( disabledCfg );
		CHECK( !suite.isEnabled() );
		CHECK( suite.allocatedBytes() == 0u );

		std::array<MpcPreviewPoint, 2> pts{ { { 0.0f, 0.0f, 1.0f, 0u }, { 0.6f, -3.0f, 1.0f, 0u } } };
		const MpcStepDiagnostics mpcDiag = suite.stepMpcChannel( 0u, 1.0f / 60.0f, pts );
		CHECK( mpcDiag.valid == 0u );

		std::array<float, 2> sigs{ 0.1f, 5.0f };
		std::array<StlEvalResult, 2> stlOut{};
		CHECK( suite.stepStlSample( 0.05f, sigs, stlOut ) == 0u );

		const FeedbackStabilityReport dagRep = suite.analyzeSignalFlowStability( true );
		CHECK( dagRep.nodeCount == 0u );

		AutomationEngineSnapshotPod snap{};
		CHECK( !suite.captureSnapshot( snap ) );

		std::array<ExpandedIntentBinding, 16> intentOut{};
		DirectorIntentRequest req{};
		req.preset = DirectorIntentPreset::NoirClimax;
		CHECK( suite.expandDirectorIntent( req, intentOut ).deterministicValid == 0u );

		CHECK( probe.allocations() == 0ull );
	}

	std::cout << "[PASS] Suite 0: ABI static_asserts + strict Engine config + upward overrides + 7 negative "
				 "controls + zero-cost disabled path\n";
	return cfg;
}

// ============================================================================
// Suite 1: Receding-Horizon MPC Look-Ahead vs Reactive PID Proof
// ============================================================================
void testSuite1MpcLookAheadVsReactivePid( const PredictiveAutomationConfig& cfg ) {
	PredictiveAutomationSuite suite{};
	suite.initialize( cfg );

	const uint32_t mpcCh = suite.addMpcChannel( 101u, AutomationParamId::CameraExposureBiasEv, 0.0f );
	CHECK( mpcCh != kInvalidAutomationHandle );

	// Upcoming bright doorway step at t_door = 1.0 s: exposure reference drops 0.0 EV -> -3.0 EV.
	// At t = 0.4 s, the doorway is at t + 0.6 s ahead (squarely inside MPC's 1.5 s horizon!).
	const double dt = static_cast<double>( cfg.mpc.defaultStepDtSec ); // 0.05 s
	const double tDoor = 1.0;
	const float targetBrightEv = -3.0f;
	const uint32_t totalSteps = 60u; // 3.0 s total simulation

	// Independent Reactive PID baseline with identical velocity/accel clamps (no look-ahead).
	double pidVal = 0.0;
	double pidVel = 0.0;
	double pidAcc = 0.0;
	double pidIntegral = 0.0;
	double pidPrevErr = 0.0;
	const double pidKp = 10.0;
	const double pidKi = 18.0;
	const double pidKd = 0.12;
	const double vMax = static_cast<double>( cfg.mpc.maxVelocity );
	const double aMax = static_cast<double>( cfg.mpc.maxAcceleration );

	double mpcValBeforeDoor = 0.0;
	double pidValBeforeDoor = 0.0;
	double mpcMaxOvershoot = 0.0;
	double pidMaxOvershoot = 0.0;
	double mpcPeakJerk = 0.0;
	double pidPeakJerk = 0.0;
	double mpcJerkSqSum = 0.0;
	double pidJerkSqSum = 0.0;

	std::array<MpcPreviewPoint, 4> preview{};

	{
		ScopedZeroAllocProbe probe{};
		for ( uint32_t step = 0u; step < totalSteps; ++step ) {
			const double tNow = static_cast<double>( step ) * dt;
			const double timeToDoor = tDoor - tNow;

			if ( timeToDoor > 0.0 ) {
				const float preDoor = static_cast<float>( std::max( 0.0, timeToDoor - 0.001 ) );
				const float atDoor = static_cast<float>( timeToDoor );
				preview[0] = MpcPreviewPoint{ 0.0f, 0.0f, 1.0f, 0u };
				preview[1] = MpcPreviewPoint{ preDoor, 0.0f, 1.0f, 0u };
				preview[2] = MpcPreviewPoint{ atDoor, targetBrightEv, 1.0f, 0u };
				preview[3] = MpcPreviewPoint{ atDoor + 3.0f, targetBrightEv, 1.0f, 0u };
			} else {
				preview[0] = MpcPreviewPoint{ 0.0f, targetBrightEv, 1.0f, 0u };
				preview[1] = MpcPreviewPoint{ 0.5f, targetBrightEv, 1.0f, 0u };
				preview[2] = MpcPreviewPoint{ 1.5f, targetBrightEv, 1.0f, 0u };
				preview[3] = MpcPreviewPoint{ 3.0f, targetBrightEv, 1.0f, 0u };
			}

			const MpcStepDiagnostics diag =
				suite.stepMpcChannel( mpcCh, static_cast<float>( dt ), preview );
			CHECK( diag.valid == 1u );
			CHECK( std::isfinite( diag.appliedValue ) );
			CHECK( std::abs( diag.appliedVelocity ) <= cfg.mpc.maxVelocity + 1e-3f );
			CHECK( std::abs( diag.appliedAcceleration ) <= cfg.mpc.maxAcceleration + 1e-2f );

			// Reactive PID step (only sees instantaneous reference at tNow!)
			const double rNow = ( tNow >= tDoor - 1e-9 ) ? static_cast<double>( targetBrightEv ) : 0.0;
			const double err = rNow - pidVal;
			pidIntegral = std::clamp( pidIntegral + err * dt, -5.0, 5.0 );
			const double dErr = ( err - pidPrevErr ) / dt;
			pidPrevErr = err;
			const double cmdVel = std::clamp( pidKp * err + pidKi * pidIntegral + pidKd * dErr, -vMax, vMax );
			const double nextAcc = std::clamp( ( cmdVel - pidVel ) / dt, -aMax, aMax );
			const double pidJerk = ( nextAcc - pidAcc ) / dt;
			const double nextVel = std::clamp( pidVel + nextAcc * dt, -vMax, vMax );
			pidVal += 0.5 * ( pidVel + nextVel ) * dt;
			pidVel = nextVel;
			pidAcc = nextAcc;

			if ( step == 19u ) {
				// tNow = 0.95 s (just BEFORE bright doorway entry at t = 1.0 s!)
				mpcValBeforeDoor = static_cast<double>( diag.appliedValue );
				pidValBeforeDoor = pidVal;
			}
			if ( tNow >= tDoor ) {
				mpcMaxOvershoot = std::max(
					mpcMaxOvershoot, std::max( 0.0, static_cast<double>( targetBrightEv ) -
														static_cast<double>( diag.appliedValue ) ) );
				pidMaxOvershoot = std::max(
					pidMaxOvershoot, std::max( 0.0, static_cast<double>( targetBrightEv ) - pidVal ) );
			}
			mpcPeakJerk = std::max( mpcPeakJerk, std::abs( static_cast<double>( diag.appliedJerk ) ) );
			pidPeakJerk = std::max( pidPeakJerk, std::abs( pidJerk ) );
			mpcJerkSqSum += static_cast<double>( diag.appliedJerk ) * static_cast<double>( diag.appliedJerk );
			pidJerkSqSum += pidJerk * pidJerk;
		}
		CHECK( probe.allocations() == 0ull );
	}

	const double mpcRmsJerk = std::sqrt( mpcJerkSqSum / static_cast<double>( totalSteps ) );
	const double pidRmsJerk = std::sqrt( pidJerkSqSum / static_cast<double>( totalSteps ) );
	const MpcStatePod* finalMpc = suite.mpcChannelState( mpcCh );
	CHECK( finalMpc != nullptr );

	// 1. MPC proactively anticipates bright doorway BEFORE entry; reactive PID does nothing until t = 1.0 s
	CHECK( mpcValBeforeDoor < -0.5 );
	CHECK_NEAR( pidValBeforeDoor, 0.0, 1e-6 );
	// 2. MPC achieves strictly lower peak overshoot past -3.0 EV than reactive PID
	CHECK( mpcMaxOvershoot < pidMaxOvershoot );
	CHECK( mpcMaxOvershoot < 0.08 );
	// 3. MPC achieves strictly lower peak jerk AND RMS jerk than reactive PID
	CHECK( mpcPeakJerk < pidPeakJerk );
	CHECK( mpcRmsJerk < pidRmsJerk );
	// 4. MPC converges accurately to -3.0 EV target
	if ( finalMpc != nullptr ) {
		CHECK_NEAR( finalMpc->value, targetBrightEv, 0.05 );
	}

	std::cout << "[PASS] Suite 1: Receding-Horizon MPC Look-Ahead vs Reactive PID "
			  << "(pre-door EV: MPC=" << mpcValBeforeDoor << " vs PID=" << pidValBeforeDoor
			  << ", overshoot: MPC=" << mpcMaxOvershoot << " vs PID=" << pidMaxOvershoot
			  << ", peakJerk: MPC=" << mpcPeakJerk << " vs PID=" << pidPeakJerk << ", 0 allocs)\n";
}

// ============================================================================
// Suite 2: Lexicographic Priority Constraint Arbitration & Null-Space Proof
// ============================================================================
void testSuite2LexicographicNullSpaceArbitration( const PredictiveAutomationConfig& cfg ) {
	PredictiveAutomationSuite suite{};
	suite.initialize( cfg );

	// Tier 0: Hard Safety / WCAG flash ceiling (<= 3.0 Hz) and audio SPL ceiling (<= 98 dB)
	suite.addDefaultWcagSafetyConstraints();

	// Tier 1: Physical Wall Anti-Clip ceiling on CameraFocusDistanceM (<= 2.20 m)
	PriorityConstraintRule wallClip{};
	wallClip.ruleId = 10u;
	wallClip.tier = PriorityConstraintTier::PhysicalAntiClip;
	wallClip.kind = PriorityConstraintKind::BoxBounds;
	wallClip.targetParam = AutomationParamId::CameraFocusDistanceM;
	wallClip.minValue = 0.50f;
	wallClip.maxValue = 2.20f;
	CHECK( suite.addConstraintRule( wallClip ) != kInvalidAutomationHandle );

	// Tier 2: Composition / Framing Dolly target requests 4.50 m (conflicts with Tier 1 anti-clip!)
	PriorityConstraintRule framingDolly{};
	framingDolly.ruleId = 20u;
	framingDolly.tier = PriorityConstraintTier::CompositionGrammar;
	framingDolly.kind = PriorityConstraintKind::TargetGoal;
	framingDolly.targetParam = AutomationParamId::CameraFocusDistanceM;
	framingDolly.targetOrRhs = 4.50f;
	CHECK( suite.addConstraintRule( framingDolly ) != kInvalidAutomationHandle );

	// Tier 2: Coupled Exposure Reciprocity Equality: CameraExposureBiasEv + CinemaDualIsoGainEv = 2.0
	PriorityConstraintRule exposureReciprocity{};
	exposureReciprocity.ruleId = 21u;
	exposureReciprocity.tier = PriorityConstraintTier::CompositionGrammar;
	exposureReciprocity.kind = PriorityConstraintKind::LinearEquality;
	exposureReciprocity.coupledTermCount = 2u;
	exposureReciprocity.coupledParams[0] = AutomationParamId::CameraExposureBiasEv;
	exposureReciprocity.coupledParams[1] = AutomationParamId::CinemaDualIsoGainEv;
	exposureReciprocity.coupledCoeffs[0] = 1.0f;
	exposureReciprocity.coupledCoeffs[1] = 1.0f;
	exposureReciprocity.targetOrRhs = 2.0f;
	CHECK( suite.addConstraintRule( exposureReciprocity ) != kInvalidAutomationHandle );

	// Tier 3: Artistic Style strobe request (12.0 Hz — MUST be overridden by Tier 0 WCAG 3.0 Hz!)
	PriorityConstraintRule artStrobe{};
	artStrobe.ruleId = 30u;
	artStrobe.tier = PriorityConstraintTier::ArtisticStyle;
	artStrobe.kind = PriorityConstraintKind::TargetGoal;
	artStrobe.targetParam = AutomationParamId::LightingStrobeRateHz;
	artStrobe.targetOrRhs = 12.0f;
	CHECK( suite.addConstraintRule( artStrobe ) != kInvalidAutomationHandle );

	// Tier 3: Feasible artistic push on CinemaDualIsoGainEv = 1.6 (MUST be solved in null space of Tier 2!)
	PriorityConstraintRule artIso{};
	artIso.ruleId = 31u;
	artIso.tier = PriorityConstraintTier::ArtisticStyle;
	artIso.kind = PriorityConstraintKind::TargetGoal;
	artIso.targetParam = AutomationParamId::CinemaDualIsoGainEv;
	artIso.targetOrRhs = 1.6f;
	CHECK( suite.addConstraintRule( artIso ) != kInvalidAutomationHandle );

	const std::array<AutomationParamId, 4> channels = {
		AutomationParamId::LightingStrobeRateHz,
		AutomationParamId::CameraFocusDistanceM,
		AutomationParamId::CameraExposureBiasEv,
		AutomationParamId::CinemaDualIsoGainEv,
	};
	const std::array<float, 4> initialValues = { 0.0f, 1.5f, 0.0f, 0.0f };
	std::array<ArbitratedChannelResult, 4> results{};
	ArbitrationBatchReport report{};

	{
		ScopedZeroAllocProbe probe{};
		CHECK( suite.solveArbitration( channels, initialValues, results, report ) );
		CHECK( probe.allocations() == 0ull );
	}

	CHECK( report.valid == 1u );
	CHECK( report.wcagInvariantPreserved == 1u );
	CHECK( report.antiClipInvariantPreserved == 1u );
	CHECK( report.higherTierClamps >= 2u );
	CHECK( report.nullSpaceSolves >= 1u );
	CHECK( report.activeNullSpaceRank >= 1u );

	// Channel 0: Tier 0 WCAG strictly caps Tier 3 12 Hz strobe to 3.0 Hz
	CHECK_NEAR( results[0].resolvedValue, 3.0, 1e-4 );
	CHECK( results[0].clampedByHigherTier == 1u );
	CHECK( results[0].limitingTier == PriorityConstraintTier::HardSafetyWcag );

	// Channel 1: Tier 1 wall anti-clip strictly bounds Tier 2 4.5 m dolly to 2.20 m
	CHECK_NEAR( results[1].resolvedValue, 2.20, 1e-4 );
	CHECK( results[1].clampedByHigherTier == 1u );
	CHECK( results[1].limitingTier == PriorityConstraintTier::PhysicalAntiClip );

	// Channels 2 & 3: Tier 3 Iso = 1.6 solved cleanly in null space while Tier 2 sum == 2.0 holds!
	CHECK_NEAR( results[3].resolvedValue, 1.6, 1e-4 );
	CHECK_NEAR( results[2].resolvedValue, 0.4, 1e-4 );
	CHECK_NEAR( results[2].resolvedValue + results[3].resolvedValue, 2.0, 1e-4 );
	CHECK( results[2].solvedInNullSpace == 1u || results[3].solvedInNullSpace == 1u );

	std::cout << "[PASS] Suite 2: Lexicographic Priority Arbitration (WCAG 3.0 Hz cap, anti-clip 2.2 m cap, "
				 "null-space reciprocity 0.4 + 1.6 = 2.0, 0 allocs)\n";
}

// ============================================================================
// Suite 3: Signal Temporal Logic (STL/CEP) Quantitative Robustness & Dwell
// ============================================================================
void testSuite3SignalTemporalLogicRobustnessAndDwell( const PredictiveAutomationConfig& cfg ) {
	PredictiveAutomationSuite suite{};
	suite.initialize( cfg );

	// Signal 0: health, Signal 1: dist (m), Signal 2: lightningStrike (0 or 1)
	StlFormulaNode nHealthLow{};
	nHealthLow.op = StlOpKind::AtomLT;
	nHealthLow.signalSlot = 0u;
	nHealthLow.threshold = 0.25f;
	const uint32_t idHealthLow = suite.addStlNode( nHealthLow );

	StlFormulaNode nHealthDwell{};
	nHealthDwell.op = StlOpKind::DwellAtLeast;
	nHealthDwell.childA = idHealthLow;
	nHealthDwell.windowEndSec = 2.0f; // health < 0.25 held for >= 2.0 s
	const uint32_t idHealthDwell = suite.addStlNode( nHealthDwell );

	StlFormulaNode nDistClose{};
	nDistClose.op = StlOpKind::AtomLT;
	nDistClose.signalSlot = 1u;
	nDistClose.threshold = 12.0f; // dist < 12 m
	const uint32_t idDistClose = suite.addStlNode( nDistClose );

	StlFormulaNode nLightning{};
	nLightning.op = StlOpKind::AtomGT;
	nLightning.signalSlot = 2u;
	nLightning.threshold = 0.5f;
	const uint32_t idLightning = suite.addStlNode( nLightning );

	StlFormulaNode nRecentLightning{};
	nRecentLightning.op = StlOpKind::EventuallyWindow;
	nRecentLightning.childA = idLightning;
	nRecentLightning.windowStartSec = 0.0f;
	nRecentLightning.windowEndSec = 10.0f; // lightning within last 10 s
	const uint32_t idRecentLightning = suite.addStlNode( nRecentLightning );

	StlFormulaNode nAnd1{};
	nAnd1.op = StlOpKind::And;
	nAnd1.childA = idHealthDwell;
	nAnd1.childB = idDistClose;
	const uint32_t idAnd1 = suite.addStlNode( nAnd1 );

	StlFormulaNode nRoot{};
	nRoot.op = StlOpKind::And;
	nRoot.childA = idAnd1;
	nRoot.childB = idRecentLightning;
	const uint32_t idRoot = suite.addStlNode( nRoot );

	// Also exercise Not + Or + AlwaysWindow on a secondary node for complete op coverage
	StlFormulaNode nNotHealth{};
	nNotHealth.op = StlOpKind::Not;
	nNotHealth.childA = idHealthLow;
	const uint32_t idNotHealth = suite.addStlNode( nNotHealth );

	StlFormulaNode nOrCheck{};
	nOrCheck.op = StlOpKind::Or;
	nOrCheck.childA = idHealthLow;
	nOrCheck.childB = idNotHealth;
	const uint32_t idOrCheck = suite.addStlNode( nOrCheck );

	CHECK( idRoot != kInvalidStlNodeIndex );
	CHECK( idOrCheck != kInvalidStlNodeIndex );

	StlMonitorDesc mon{};
	mon.monitorId = 500u;
	mon.rootNodeIndex = idRoot;
	mon.targetCueId = 9001u;
	mon.risingThreshold = cfg.stl.defaultRisingThreshold;
	mon.fallingHysteresis = cfg.stl.defaultFallingHysteresis;
	mon.cooldownSec = 1.5f;
	CHECK( suite.addStlMonitor( mon ) != kInvalidAutomationHandle );

	const float dt = 0.05f; // 20 Hz
	std::array<StlEvalResult, 2> outRes{};
	uint32_t briefDipTriggers = 0u;
	float briefDipMaxRho = -1e9f;
	uint32_t sustainedTriggers = 0u;
	float sustainedPeakRho = -1e9f;
	bool sawCooldownSuppression = false;
	uint32_t expiredLightningTriggers = 0u;

	{
		ScopedZeroAllocProbe probe{};
		// Phase 1: t = 0.05 .. 1.95 s (lightning strike pulse at t = 1.00 s, healthy = 0.80, dist = 8.0 m)
		for ( uint32_t i = 0u; i < 39u; ++i ) {
			const float lightning = ( i == 19u ) ? 1.0f : 0.0f;
			const std::array<float, 3> sigs{ 0.80f, 8.0f, lightning };
			CHECK( suite.stepStlSample( dt, sigs, outRes ) == 1u );
			CHECK( outRes[0].robustness < 0.0f );
			CHECK( outRes[0].triggeredThisStep == 0u );
			CHECK( suite.stlNodeRobustness( idOrCheck ) >= 0.0f );
		}

		// Phase 2: Brief 0.50 s health dip (10 samples at 0.15) -> MUST stay negative & unfired!
		for ( uint32_t i = 0u; i < 10u; ++i ) {
			const std::array<float, 3> sigs{ 0.15f, 8.0f, 0.0f };
			CHECK( suite.stepStlSample( dt, sigs, outRes ) == 1u );
			briefDipMaxRho = std::max( briefDipMaxRho, outRes[0].robustness );
			briefDipTriggers += outRes[0].triggeredThisStep;
		}
		CHECK( briefDipMaxRho < 0.0f );
		CHECK( briefDipTriggers == 0u );

		// Phase 3: Recovery for 1.50 s (30 samples at 0.60)
		for ( uint32_t i = 0u; i < 30u; ++i ) {
			const std::array<float, 3> sigs{ 0.60f, 8.0f, 0.0f };
			CHECK( suite.stepStlSample( dt, sigs, outRes ) == 1u );
			CHECK( outRes[0].triggeredThisStep == 0u );
		}

		// Phase 4: Sustained 2.15 s dwell (43 samples at health = 0.12 -> atomic margin +0.13)
		for ( uint32_t i = 0u; i < 43u; ++i ) {
			const std::array<float, 3> sigs{ 0.12f, 8.0f, 0.0f };
			CHECK( suite.stepStlSample( dt, sigs, outRes ) == 1u );
			if ( i < 35u ) {
				// Still < 1.8 s dwell -> MUST NOT have triggered yet
				CHECK( outRes[0].robustness < 0.0f );
				CHECK( outRes[0].triggeredThisStep == 0u );
			}
			sustainedPeakRho = std::max( sustainedPeakRho, outRes[0].robustness );
			sustainedTriggers += outRes[0].triggeredThisStep;
		}
		CHECK( sustainedTriggers == 1u );
		CHECK_NEAR( sustainedPeakRho, 0.13, 1e-4 );
		CHECK( outRes[0].latched == 1u );

		// Phase 5: Drop sharply to unlatch, then attempt re-trigger while still inside 1.5 s cooldown!
		// Wait: after a sharp drop, DwellAtLeast[2.0] needs 2.0 s to re-satisfy, which exceeds 1.5 s cooldown;
		// so test cooldown directly with a fresh 2nd monitor (DwellAtLeast[0.2 s], cooldown 1.5 s) or shorter drop:
		// Let's also advance past 10 s after lightning (t > 12.0 s) and verify EventuallyWindow expires!
		for ( uint32_t i = 0u; i < 140u; ++i ) {
			const std::array<float, 3> sigs{ 0.12f, 8.0f, 0.0f };
			CHECK( suite.stepStlSample( dt, sigs, outRes ) == 1u );
			if ( i > 120u ) {
				// Now t > 12.0 s -> > 11 s since lightning at t = 1.0 s -> EventuallyWindow[0,10] expired!
				CHECK( outRes[0].robustness < 0.0f );
				expiredLightningTriggers += outRes[0].triggeredThisStep;
			}
		}
		CHECK( expiredLightningTriggers == 0u );

		// Phase 6: Explicit hysteresis & cooldown suppression proof on a 2nd fast-dwell monitor
		CHECK( probe.allocations() == 0ull );
	}

	// Verify cooldown suppression cleanly on a fast-dwell monitor
	PredictiveAutomationSuite cdSuite{};
	cdSuite.initialize( cfg );
	StlFormulaNode fastAtom{};
	fastAtom.op = StlOpKind::AtomLT;
	fastAtom.signalSlot = 0u;
	fastAtom.threshold = 0.25f;
	const uint32_t fAtom = cdSuite.addStlNode( fastAtom );
	StlFormulaNode fastDwell{};
	fastDwell.op = StlOpKind::DwellAtLeast;
	fastDwell.childA = fAtom;
	fastDwell.windowEndSec = 0.15f;
	const uint32_t fDwell = cdSuite.addStlNode( fastDwell );

	StlMonitorDesc fastMon{};
	fastMon.monitorId = 501u;
	fastMon.rootNodeIndex = fDwell;
	fastMon.targetCueId = 9002u;
	fastMon.risingThreshold = 0.0f;
	fastMon.fallingHysteresis = -0.05f;
	fastMon.cooldownSec = 1.0f;
	CHECK( cdSuite.addStlMonitor( fastMon ) != kInvalidAutomationHandle );

	{
		ScopedZeroAllocProbe probe{};
		// 1. Trigger once after 0.20 s dwell
		uint32_t fires1 = 0u;
		for ( uint32_t i = 0u; i < 6u; ++i ) {
			const std::array<float, 1> s{ 0.10f };
			(void)cdSuite.stepStlSample( 0.05f, s, outRes );
			fires1 += outRes[0].triggeredThisStep;
		}
		CHECK( fires1 == 1u );
		// 2. Mild dip to 0.27 (robustness -0.02 > fallingHysteresis -0.05) stays latched (hysteresis!)
		{
			const std::array<float, 1> s{ 0.27f };
			(void)cdSuite.stepStlSample( 0.05f, s, outRes );
			CHECK( outRes[0].latched == 1u );
		}
		// 3. Strong recovery to 0.50 (robustness -0.25 < -0.05) unlatches
		{
			const std::array<float, 1> s{ 0.50f };
			(void)cdSuite.stepStlSample( 0.05f, s, outRes );
			CHECK( outRes[0].latched == 0u );
		}
		// 4. Re-enter low health for 0.25 s while cooldown still active -> MUST suppress!
		for ( uint32_t i = 0u; i < 6u; ++i ) {
			const std::array<float, 1> s{ 0.10f };
			(void)cdSuite.stepStlSample( 0.05f, s, outRes );
			if ( outRes[0].suppressedByCooldown != 0u ) {
				sawCooldownSuppression = true;
			}
			CHECK( outRes[0].triggeredThisStep == 0u );
		}
		CHECK( sawCooldownSuppression );
		// 5. Wait for cooldown to finish while keeping dwell satisfied -> fires 2nd time cleanly!
		uint32_t fires2 = 0u;
		for ( uint32_t i = 0u; i < 20u; ++i ) {
			const std::array<float, 1> s{ 0.10f };
			(void)cdSuite.stepStlSample( 0.05f, s, outRes );
			fires2 += outRes[0].triggeredThisStep;
		}
		CHECK( fires2 == 1u );
		CHECK( probe.allocations() == 0ull );
	}

	std::cout << "[PASS] Suite 3: STL Quantitative Robustness & Dwell (brief 0.5 s dip maxRho="
			  << briefDipMaxRho << ", sustained 2.1 s dwell peakRho=" << sustainedPeakRho
			  << ", hysteresis + cooldown + window expiry verified, 0 allocs)\n";
}

// ============================================================================
// Suite 4: Signal-Flow Feedback-Loop Stability Analyzer (Tarjan SCC)
// ============================================================================
void testSuite4SignalFlowStabilityAnalyzer( const PredictiveAutomationConfig& cfg ) {
	PredictiveAutomationSuite suite{};
	suite.initialize( cfg );

	// 4A. Acyclic DAG passes completely clean
	const uint32_t nScene = suite.addSignalFlowNode();
	const uint32_t nExp = suite.addSignalFlowNode();
	const uint32_t nTone = suite.addSignalFlowNode();
	const uint32_t nDisp = suite.addSignalFlowNode();
	CHECK( nDisp != kInvalidDagNodeIndex );

	CHECK( suite.addSignalFlowEdge( SignalFlowEdge{ 1u, nScene, nExp, 1.2f, 0u, 1u, 0u, 0u, 0u } ) !=
		   kInvalidAutomationHandle );
	CHECK( suite.addSignalFlowEdge( SignalFlowEdge{ 2u, nExp, nTone, 0.9f, 0u, 1u, 0u, 0u, 0u } ) !=
		   kInvalidAutomationHandle );
	CHECK( suite.addSignalFlowEdge( SignalFlowEdge{ 3u, nTone, nDisp, 1.0f, 0u, 1u, 0u, 0u, 0u } ) !=
		   kInvalidAutomationHandle );

	{
		ScopedZeroAllocProbe probe{};
		const FeedbackStabilityReport acyclicRep = suite.analyzeSignalFlowStability( false );
		CHECK( acyclicRep.isAcyclic == 1u );
		CHECK( acyclicRep.cyclicSccCount == 0u );
		CHECK( acyclicRep.algebraicCycleCount == 0u );
		CHECK( acyclicRep.unstableLoopCount == 0u );
		CHECK( acyclicRep.isStableBeforeMitigation == 1u );
		CHECK( acyclicRep.rejectedUndamped == 0u );
		CHECK( probe.allocations() == 0ull );
	}

	// 4B. Planted positive-feedback cycle: Exposure -> Dimmer -> Luminance -> Exposure with loop gain 1.4!
	suite.clearSignalFlowGraph();
	const uint32_t exposureNode = suite.addSignalFlowNode();
	const uint32_t dimmerNode = suite.addSignalFlowNode();
	const uint32_t luminanceNode = suite.addSignalFlowNode();
	CHECK( suite.addSignalFlowEdge(
			   SignalFlowEdge{ 10u, exposureNode, dimmerNode, 1.4f, 0u, 1u, 0u, 0u, 0u } ) !=
		   kInvalidAutomationHandle );
	CHECK( suite.addSignalFlowEdge(
			   SignalFlowEdge{ 11u, dimmerNode, luminanceNode, 1.0f, 0u, 1u, 0u, 0u, 0u } ) !=
		   kInvalidAutomationHandle );
	CHECK( suite.addSignalFlowEdge(
			   SignalFlowEdge{ 12u, luminanceNode, exposureNode, 1.0f, 0u, 1u, 0u, 0u, 0u } ) !=
		   kInvalidAutomationHandle );

	{
		ScopedZeroAllocProbe probe{};
		// Strict inspection pass (applyMitigation = false) rejects undamped positive feedback!
		const FeedbackStabilityReport rejectRep = suite.analyzeSignalFlowStability( false );
		CHECK( rejectRep.isAcyclic == 0u );
		CHECK( rejectRep.cyclicSccCount == 1u );
		CHECK( rejectRep.algebraicCycleCount == 1u );
		CHECK( rejectRep.unstableLoopCount == 1u );
		CHECK( rejectRep.isStableBeforeMitigation == 0u );
		CHECK( rejectRep.isStableAfterMitigation == 0u );
		CHECK( rejectRep.rejectedUndamped == 1u );
		CHECK_NEAR( rejectRep.maxObservedLoopGainAbs, 1.4, 1e-4 );
		CHECK_NEAR( rejectRep.maxObservedSpectralRadius, std::cbrt( 1.4 ), 1e-3 );

		// Mitigation pass inserts explicit 1-frame delay + damps loop gain <= dampingTargetGain (< 1.0)
		const FeedbackStabilityReport mitRep = suite.analyzeSignalFlowStability( true );
		CHECK( mitRep.cyclicSccCount == 1u );
		CHECK( mitRep.delayedEdgeCount >= 1u );
		CHECK( mitRep.dampedEdgeCount >= 1u );
		CHECK( mitRep.isStableAfterMitigation == 1u );
		CHECK( mitRep.postMitigationMaxLoopGainAbs <= cfg.dagStability.dampingTargetGain + 1e-3f );
		CHECK( mitRep.postMitigationSpectralRadius <= cfg.dagStability.dampingTargetGain + 1e-3f );
		CHECK( mitRep.postMitigationMaxLoopGainAbs < 1.0f );

		// Re-verification pass on mitigated graph confirms stability with zero rejections!
		const FeedbackStabilityReport postRep = suite.analyzeSignalFlowStability( false );
		CHECK( postRep.algebraicCycleCount == 0u );
		CHECK( postRep.unstableLoopCount == 0u );
		CHECK( postRep.isStableBeforeMitigation == 1u );
		CHECK( postRep.rejectedUndamped == 0u );
		CHECK( probe.allocations() == 0ull );
	}

	std::cout << "[PASS] Suite 4: Signal-Flow Feedback-Loop Stability Analyzer (acyclic clean; planted 1.4x "
				 "Exposure->Dimmer->Luminance->Exposure cycle caught by Tarjan SCC, delayed + damped < 1.0, "
				 "0 allocs)\n";
}

// ============================================================================
// Suite 5: Bit-Exact POD Snapshot Scrubbing + Console Modes + RDP Thinning +
//          MIDI 2.0 UMP + GrandMA3 Import + Authoritative Networked Cue Sync
// ============================================================================
void testSuite5SnapshotsConsoleRdpMidi2GrandMa3AndNetSync( const PredictiveAutomationConfig& cfg ) {
	// 5A. Bit-Exact POD Snapshot Scrubbing across MPC + STL + Console + Networked Cues
	{
		PredictiveAutomationSuite suite{};
		suite.initialize( cfg );

		const uint32_t mpcCh = suite.addMpcChannel( 1u, AutomationParamId::CameraExposureBiasEv, 0.0f );
		StlFormulaNode atom{};
		atom.op = StlOpKind::AtomLT;
		atom.signalSlot = 0u;
		atom.threshold = 0.5f;
		const uint32_t nAtom = suite.addStlNode( atom );
		StlFormulaNode dwell{};
		dwell.op = StlOpKind::DwellAtLeast;
		dwell.childA = nAtom;
		dwell.windowEndSec = 0.25f;
		const uint32_t nDwell = suite.addStlNode( dwell );
		StlMonitorDesc mon{};
		mon.monitorId = 1u;
		mon.rootNodeIndex = nDwell;
		mon.risingThreshold = 0.0f;
		mon.fallingHysteresis = -0.05f;
		mon.cooldownSec = 0.5f;
		CHECK( suite.addStlMonitor( mon ) != kInvalidAutomationHandle );

		const uint32_t trk =
			suite.addConsoleTrack( 7u, AutomationParamId::LightingKeyDimmer01, ConsoleWriteMode::Read );
		const std::array<ConsoleKeyPoint, 2> baseKeys{
			{ { 0.0, 0.5f, 0u }, { 10.0, 2.5f, 0u } }
		};
		CHECK( suite.setConsoleTrackKeyframes( trk, baseKeys ) );

		CHECK( suite.registerNetworkedPeer( 10u, 4u, 0ull ) != kInvalidAutomationHandle );
		CHECK( suite.registerNetworkedPeer( 20u, 8u, 0ull ) != kInvalidAutomationHandle );
		NetworkedMasterCuePacket netPkt{};
		CHECK( suite.scheduleAuthoritativeCue( 700u, AutomationParamId::LightingKeyDimmer01, 1.8f, 0.5f, 30u,
											   netPkt ) );

		auto runTicks = [&]( uint32_t fromTick, uint32_t toTick ) {
			std::array<StlEvalResult, 1> stlOut{};
			for ( uint32_t t = fromTick; t < toTick; ++t ) {
				const float tSec = static_cast<float>( t ) * 0.05f;
				const float tgt = ( t >= 15u ) ? -2.0f : 0.0f;
				const std::array<MpcPreviewPoint, 2> pv{
					{ { 0.0f, tgt, 1.0f, 0u }, { 1.5f, tgt, 1.0f, 0u } }
				};
				(void)suite.stepMpcChannel( mpcCh, 0.05f, pv );
				const std::array<float, 1> sig{ ( t >= 12u ) ? 0.20f : 0.80f };
				(void)suite.stepStlSample( 0.05f, sig, stlOut );
				(void)suite.stepConsoleTrack( trk, static_cast<double>( tSec ), 0.05f, 0.0f, false, 0.0f );
				(void)suite.advanceAuthoritativeNetworkTick( static_cast<uint64_t>( t + 1u ) );
			}
		};

		runTicks( 0u, 20u );
		AutomationEngineSnapshotPod snap20{};
		AutomationEngineSnapshotPod snap40A{};
		AutomationEngineSnapshotPod snap40B{};

		{
			ScopedZeroAllocProbe probe{};
			CHECK( suite.captureSnapshot( snap20 ) );
			CHECK( snap20.checksumFnv64 != 0ull );
			runTicks( 20u, 40u );
			CHECK( suite.captureSnapshot( snap40A ) );

			// Verify tampered snapshot is cleanly rejected!
			AutomationEngineSnapshotPod tampered = snap20;
			tampered.mpcChannels[0].value += 0.125f;
			CHECK( !suite.restoreSnapshot( tampered ) );

			// Rewind to snap20 and replay ticks 20..40 -> MUST be 100% BIT-EXACT!
			CHECK( suite.restoreSnapshot( snap20 ) );
			runTicks( 20u, 40u );
			CHECK( suite.captureSnapshot( snap40B ) );
			CHECK( probe.allocations() == 0ull );
		}

		CHECK( snap40A.checksumFnv64 == snap40B.checksumFnv64 );
		CHECK( std::memcmp( &snap40A, &snap40B, sizeof( AutomationEngineSnapshotPod ) ) == 0 );
	}

	// 5B. Console Read / Touch / Latch / Write / Trim + Iterative RDP Curve Thinning (>= 10x)
	{
		PredictiveAutomationSuite suite{};
		suite.initialize( cfg );

		// RDP thinning proof: 1000 dense samples of smooth S-curve + ramp
		constexpr uint32_t kDenseCount = 1000u;
		std::vector<ConsoleKeyPoint> dense( kDenseCount );
		for ( uint32_t i = 0u; i < kDenseCount; ++i ) {
			const double u = static_cast<double>( i ) / static_cast<double>( kDenseCount - 1u );
			const double t = u * 10.0;
			// Smooth S-curve transition + gentle linear slope
			const double s = u * u * ( 3.0 - 2.0 * u );
			dense[i] = ConsoleKeyPoint{ t, static_cast<float>( 0.25 + 2.0 * s + 0.15 * u ), 0u };
		}
		std::vector<ConsoleKeyPoint> thinned( kDenseCount );
		uint32_t thinnedCount = 0u;
		{
			ScopedZeroAllocProbe probe{};
			CHECK( suite.thinKeyframesRdp( dense, cfg.console.rdpThinningEpsilon, thinned, thinnedCount ) );
			CHECK( probe.allocations() == 0ull );
		}
		CHECK( thinnedCount >= 2u );
		CHECK( thinnedCount * 10u <= kDenseCount ); // Strictly >= 10x reduction!

		// Verify reconstruction error <= epsilon at ALL 1000 original sample timestamps!
		double maxRdpErr = 0.0;
		uint32_t seg = 0u;
		for ( uint32_t i = 0u; i < kDenseCount; ++i ) {
			while ( seg + 2u < thinnedCount && thinned[seg + 1u].timeSec < dense[i].timeSec ) {
				++seg;
			}
			const double t0 = thinned[seg].timeSec;
			const double t1 = thinned[seg + 1u].timeSec;
			const double a = ( t1 > t0 + 1e-12 ) ? ( ( dense[i].timeSec - t0 ) / ( t1 - t0 ) ) : 0.0;
			const double recon = static_cast<double>( thinned[seg].value ) +
								 ( static_cast<double>( thinned[seg + 1u].value ) -
								   static_cast<double>( thinned[seg].value ) ) *
									 a;
			maxRdpErr = std::max( maxRdpErr, std::abs( recon - static_cast<double>( dense[i].value ) ) );
		}
		CHECK( maxRdpErr <= static_cast<double>( cfg.console.rdpThinningEpsilon ) + 1e-5 );

		// Console modes: Read, Touch, Latch, Write, Trim
		const uint32_t trk =
			suite.addConsoleTrack( 1u, AutomationParamId::LightingKeyDimmer01, ConsoleWriteMode::Read );
		const std::array<ConsoleKeyPoint, 2> flatZero{
			{ { 0.0, 0.5f, 0u }, { 10.0, 0.5f, 0u } }
		};
		CHECK( suite.setConsoleTrackKeyframes( trk, flatZero ) );

		{
			ScopedZeroAllocProbe probe{};
			// Read mode: ignores operator input
			const float readV = suite.stepConsoleTrack( trk, 1.0, 0.05f, 3.0f, true, 0.0f );
			CHECK_NEAR( readV, 0.5, 1e-5 );

			// Touch mode: punch-in [2.0, 4.0] at 2.0, release -> smoothly returns to 0.5 and preserves outer curve
			suite.setConsoleTrackMode( trk, ConsoleWriteMode::Touch );
			for ( uint32_t i = 0u; i <= 40u; ++i ) {
				const double t = 2.0 + static_cast<double>( i ) * 0.05;
				const float v = suite.stepConsoleTrack( trk, t, 0.05f, 2.0f, true, 0.0f );
				CHECK_NEAR( v, 2.0, 1e-5 );
			}
			// Release touch -> smooth return toward 0.5
			const float releaseMid = suite.stepConsoleTrack( trk, 4.10, 0.10f, 2.0f, false, 0.0f );
			CHECK( releaseMid < 2.0f && releaseMid > 0.5f );
			const float releaseDone = suite.stepConsoleTrack( trk, 4.50, 0.40f, 2.0f, false, 0.0f );
			CHECK_NEAR( releaseDone, 0.5, 1e-4 );
			// Untouched regions stay 0.5; touched region stays 2.0
			CHECK_NEAR( suite.sampleConsoleTrack( trk, 1.0 ), 0.5, 1e-4 );
			CHECK_NEAR( suite.sampleConsoleTrack( trk, 3.0 ), 2.0, 1e-4 );
			CHECK_NEAR( suite.sampleConsoleTrack( trk, 8.0 ), 0.5, 1e-4 );

			// Latch mode: holds last touched value AFTER release until stopConsolePass
			suite.setConsoleTrackMode( trk, ConsoleWriteMode::Latch );
			CHECK_NEAR( suite.stepConsoleTrack( trk, 5.0, 0.05f, 1.75f, true, 0.0f ), 1.75, 1e-5 );
			CHECK_NEAR( suite.stepConsoleTrack( trk, 5.5, 0.05f, 0.10f, false, 0.0f ), 1.75, 1e-5 );
			suite.stopConsolePass( trk );

			// Trim mode: relative offset applied atop underlying curve
			suite.setConsoleTrackMode( trk, ConsoleWriteMode::Trim );
			CHECK_NEAR( suite.stepConsoleTrack( trk, 1.0, 0.05f, 0.0f, false, 0.4f ), 0.9, 1e-4 );

			// Write mode: unconditionally overwrites even when isTouched == false
			suite.setConsoleTrackMode( trk, ConsoleWriteMode::Write );
			CHECK_NEAR( suite.stepConsoleTrack( trk, 6.0, 0.05f, 2.75f, false, 0.0f ), 2.75, 1e-5 );
			CHECK_NEAR( suite.stepConsoleTrack( trk, 7.0, 0.05f, 2.75f, false, 0.0f ), 2.75, 1e-5 );
			suite.stopConsolePass( trk );
			CHECK_NEAR( suite.sampleConsoleTrack( trk, 6.5 ), 2.75, 1e-4 );

			CHECK( probe.allocations() == 0ull );
		}

		// 5C. MIDI 2.0 32-bit UMP CC Codec & Parameter Routing
		Midi2ParamBinding midiBind{};
		midiBind.group = 2u;
		midiBind.channel = 5u;
		midiBind.controllerIndex = 74u;
		midiBind.targetParam = AutomationParamId::LightingKeyDimmer01;
		midiBind.minValue = 0.0f;
		midiBind.maxValue = 4.0f;
		CHECK( suite.addMidi2Binding( midiBind ) );

		const double targetNorm = 0.372819451;
		const Midi2ControlMessage enc = encodeMidi2UmpCcNormalized( 2u, 5u, 74u, targetNorm );
		CHECK( enc.valid == 1u );
		CHECK( enc.messageType == kMidi2UmpMessageTypeChannelVoice );
		CHECK( enc.statusNibble == kMidi2StatusControlChange );
		CHECK_NEAR( enc.normalizedValue01, targetNorm, 1e-9 );

		{
			ScopedZeroAllocProbe probe{};
			AutomationParamId outParam = AutomationParamId::CameraExposureBiasEv;
			float outVal = 0.0f;
			Midi2ControlMessage dec{};
			CHECK( suite.dispatchMidi2UmpPacket( enc.word0, enc.word1, outParam, outVal, &dec ) );
			CHECK( outParam == AutomationParamId::LightingKeyDimmer01 );
			CHECK_NEAR( outVal, 4.0 * targetNorm, 1e-6 );
			CHECK( dec.value32 == enc.value32 );
			// Reject invalid message type (e.g. Type 0x2 MIDI 1.0 packet)
			CHECK( !decodeMidi2Ump( 0x20B00700u, 0u, dec ) );
			CHECK( probe.allocations() == 0ull );
		}

		// 5D. GrandMA3 Show-File XML & JSON Cue-List Import + MasterCue Bridge
		uint32_t xmlImported = 0u;
		const std::string_view kMa3Xml =
			"<Show><Sequence id=\"2\">"
			"<Cue sequence=\"2\" number=\"1.5\" param=\"LightingKeyDimmer01\" value=\"1.65\" fade=\"2.0\" "
			"delay=\"0.25\" follow=\"3.0\" hard_cut=\"false\" />"
			"<Cue sequence=\"2\" number=\"2.0\" param=\"LightingCctKelvin\" value=\"3400.0\" fade=\"1.5\" "
			"delay=\"0.0\" follow=\"-1.0\" hard_cut=\"true\" />"
			"</Sequence></Show>";
		CHECK( suite.importGrandMa3Xml( kMa3Xml, xmlImported ) );
		CHECK( xmlImported == 2u );

		// Reject malformed XML atomically (must not pollute grandMa3Cues_)
		uint32_t badXmlCount = 0u;
		CHECK( !suite.importGrandMa3Xml(
			"<Cue number=\"3.0\" param=\"LightingKeyDimmer01\" value=\"1.0\" />"
			"<Cue number=\"bad\" param=\"NoSuchParam\" value=\"NaN\" />",
			badXmlCount ) );
		CHECK( suite.grandMa3Cues().size() == 2u );

		uint32_t jsonImported = 0u;
		const std::string_view kMa3Json = R"({
			"cues": [
				{
					"sequence": 3,
					"number": 10.25,
					"param": "CameraExposureBiasEv",
					"value": -1.25,
					"fade": 0.75,
					"delay": 0.1,
					"follow": 2.0,
					"hard_cut": false
				}
			]
		})";
		CHECK( suite.importGrandMa3Json( kMa3Json, jsonImported ) );
		CHECK( jsonImported == 1u );
		CHECK( suite.grandMa3Cues().size() == 3u );
		CHECK( suite.grandMa3Cues()[0].cueNumberMilli == 1500u );
		CHECK( suite.grandMa3Cues()[2].cueNumberMilli == 10250u );

		MasterCueDesc mcDesc{};
		MasterCueChannelTarget mcTarget{};
		CHECK( suite.exportGrandMa3ToMasterCue( 0u, mcDesc, mcTarget ) );
		CHECK( mcTarget.param == AutomationParamId::LightingKeyDimmer01 );
		CHECK_NEAR( mcTarget.targetValue, 1.65, 1e-5 );
		CHECK_NEAR( mcTarget.fadeDurationSec, 2.0, 1e-5 );

		// 5E. Authoritative Networked Master Cue Tick Sync
		suite.resetNetworkSync( 100ull );
		const uint32_t p0 = suite.registerNetworkedPeer( 1001u, 2u, 100ull );
		const uint32_t p1 = suite.registerNetworkedPeer( 1002u, 6u, 100ull );
		const uint32_t p2 = suite.registerNetworkedPeer( 1003u, 16u, 100ull ); // half-RTT = 8 > defaultLead 6!
		CHECK( p2 != kInvalidAutomationHandle );

		NetworkedMasterCuePacket pkt{};
		{
			ScopedZeroAllocProbe probe{};
			CHECK( suite.scheduleAuthoritativeCue(
				888u, AutomationParamId::NubisCloudCoverage01, 0.92f, 1.0f, 4u, pkt, true,
				ExtendedAutomationTargetDomain::WeatherAndAtmosphericElectricity ) );
			CHECK( pkt.executeAtTick == 108ull ); // serverTick(100) + max(lead=6, maxHalfRtt=8)
			CHECK( pkt.payloadChecksumFnv64 != 0ull );

			// Ticks 101..107: MUST NOT fire early on any peer
			for ( uint64_t tk = 101ull; tk < 108ull; ++tk ) {
				const NetworkedCueSyncReport r = suite.advanceAuthoritativeNetworkTick( tk );
				CHECK( r.dispatchedThisTickCount == 0u );
			}
			// Tick 108: fires simultaneously on ALL 3 peers with 0 tick skew!
			const NetworkedCueSyncReport fireRep = suite.advanceAuthoritativeNetworkTick( 108ull );
			CHECK( fireRep.dispatchedThisTickCount == 3u );
			CHECK( fireRep.allPeersTickAligned == 1u );
			CHECK( fireRep.maxObservedSkewTicks == 0 );
			CHECK( fireRep.anyResyncRequired == 0u );
			CHECK_NEAR( suite.extendedTargets().stormFrontIntensity01, 0.92, 1e-5 );
			CHECK( suite.networkedPeerState( p0 )->lastExecutedTick == 108ull );
			CHECK( suite.networkedPeerState( p1 )->lastExecutedTick == 108ull );
			CHECK( suite.networkedPeerState( p2 )->lastExecutedTick == 108ull );

			// Schedule another cue & simulate a heavily lagging peer exceeding maxAcceptableTickSkew
			NetworkedMasterCuePacket pkt2{};
			CHECK( suite.scheduleAuthoritativeCue( 889u, AutomationParamId::LightingKeyDimmer01, 0.5f, 0.2f,
												   6u, pkt2 ) );
			uint32_t lateFired = 0u;
			CHECK( suite.stepSingleNetworkedPeer( p2, pkt2.executeAtTick + 5ull, lateFired ) );
			CHECK( lateFired == 1u );
			CHECK( suite.networkedPeerState( p2 )->lastTickSkew == 5 );
			CHECK( suite.networkedPeerState( p2 )->resyncRequired == 1u );
			CHECK( probe.allocations() == 0ull );
		}
	}

	std::cout << "[PASS] Suite 5: Bit-exact POD snapshot scrubbing + Console Read/Touch/Latch/Write/Trim + "
				 "RDP >=10x thinning + MIDI 2.0 32-bit UMP + GrandMA3 XML/JSON + Networked Cue Sync\n";
}

// ============================================================================
// Suite 6: Auto-DP / Auto-Scout QA Bot + "Directing by Intent" Macro Expander
// ============================================================================
void testSuite6AutoScoutQaBotAndDirectingByIntent( const PredictiveAutomationConfig& cfg ) {
	PredictiveAutomationSuite suite{};
	suite.initialize( cfg );

	// 6A. Auto-DP / Auto-Scout QA Bot catches planted clip, WCAG flash, EV corridor, contrast & NaN
	std::array<AutoScoutWaypointSample, 5> waypoints{};
	// Waypoint 0: Clean reference shot
	waypoints[0] = AutoScoutWaypointSample{ 10u, Vec3f{ 0.0f, 0.0f, 160.0f }, 120.0f, 0.2f, 0.0f, 40.0f, 3.2f,
											0u, {} };
	// Waypoint 1: Planted camera wall clip (clearance 8 cm < 25 cm + cameraClipped = 1)
	waypoints[1] = AutoScoutWaypointSample{ 11u, Vec3f{ 200.0f, 0.0f, 160.0f }, 8.0f, 0.0f, 0.0f, 20.0f, 2.5f,
											1u, {} };
	// Waypoint 2: Planted WCAG flash violation (5.5 Hz > 3.0 Hz) + luminance spike (620 > 400 nits)
	waypoints[2] = AutoScoutWaypointSample{ 12u, Vec3f{ 400.0f, 0.0f, 160.0f }, 90.0f, 0.5f, 5.5f, 620.0f, 2.8f,
											0u, {} };
	// Waypoint 3: Planted out-of-corridor exposure (+4.2 EV > +2.5 EV) + low contrast (1.2 < 1.8)
	waypoints[3] = AutoScoutWaypointSample{ 13u, Vec3f{ 600.0f, 0.0f, 160.0f }, 80.0f, 4.2f, 0.0f, 50.0f, 1.2f,
											0u, {} };
	// Waypoint 4: Non-finite telemetry guard
	waypoints[4] = AutoScoutWaypointSample{ 14u, Vec3f{ 800.0f, 0.0f, 160.0f }, 80.0f,
											std::numeric_limits<float>::quiet_NaN(), 0.0f, 10.0f, 2.5f, 0u, {} };

	AutoScoutDailiesReport qaRep{};
	{
		ScopedZeroAllocProbe probe{};
		qaRep = suite.runAutoScoutAudit( waypoints );
		CHECK( probe.allocations() == 0ull );
	}
	CHECK( qaRep.totalAudited == 5u );
	CHECK( qaRep.passedCount == 1u );
	CHECK( qaRep.failedCount == 4u );
	CHECK( qaRep.cameraClipCount == 1u );
	CHECK( qaRep.wcagFlashViolationCount == 1u );
	CHECK( qaRep.luminanceSpikeCount == 1u );
	CHECK( qaRep.exposureCorridorViolationCount == 1u );
	CHECK( qaRep.lowContrastCount == 1u );
	CHECK( qaRep.nonFiniteCount == 1u );
	CHECK( qaRep.reportChecksumFnv64 != 0ull );

	const auto audits = suite.autoScoutAudits();
	CHECK( audits.size() == 5u );
	CHECK( audits[0].passed == 1u );
	CHECK( ( audits[1].violationMask & kAutoScoutViolationCameraClip ) != 0u );
	CHECK_NEAR( audits[1].suggestedPullbackCm, 17.0, 1e-4 );
	CHECK( ( audits[2].violationMask & kAutoScoutViolationWcagFlash ) != 0u );
	CHECK( ( audits[2].violationMask & kAutoScoutViolationLuminanceSpike ) != 0u );
	CHECK_NEAR( audits[2].suggestedClampedFlashHz, 3.0, 1e-5 );
	CHECK( ( audits[3].violationMask & kAutoScoutViolationExposureCorridor ) != 0u );
	CHECK( ( audits[3].violationMask & kAutoScoutViolationLowContrast ) != 0u );
	CHECK_NEAR( audits[3].suggestedExposureDeltaEv, -1.7, 1e-4 );
	CHECK( ( audits[4].violationMask & kAutoScoutViolationNonFinite ) != 0u );

	// 6B. "Directing by Intent" Semantic Macro Expander: NoirClimax, PastoralDawn, SuperstormDread + Leaf Overrides
	std::array<ExpandedIntentBinding, 24> bufA{};
	std::array<ExpandedIntentBinding, 24> bufB{};
	std::array<ExpandedIntentBinding, 24> bufDawn{};
	std::array<ExpandedIntentBinding, 24> bufStorm{};
	std::array<ExpandedIntentBinding, 24> bufOverridden{};

	DirectorIntentRequest noirReq{};
	noirReq.preset = DirectorIntentPreset::NoirClimax;
	noirReq.intensity01 = 1.0f;
	noirReq.blendDurationSec = 1.5f;

	DirectorIntentRequest dawnReq{};
	dawnReq.preset = DirectorIntentPreset::PastoralDawn;
	dawnReq.intensity01 = 1.0f;

	DirectorIntentRequest stormReq{};
	stormReq.preset = DirectorIntentPreset::SuperstormDread;
	stormReq.intensity01 = 1.0f;

	IntentExpansionResult rNoirA{};
	IntentExpansionResult rNoirB{};
	IntentExpansionResult rDawn{};
	IntentExpansionResult rStorm{};
	IntentExpansionResult rOverride{};

	{
		ScopedZeroAllocProbe probe{};
		rNoirA = suite.expandDirectorIntent( noirReq, bufA );
		rNoirB = suite.expandDirectorIntent( noirReq, bufB );
		rDawn = suite.expandDirectorIntent( dawnReq, bufDawn );
		rStorm = suite.expandDirectorIntent( stormReq, bufStorm );

		// Apply leaf override on LightingCctKelvin = 2700 K ONLY, verify all other NoirClimax bindings untouched!
		CHECK( suite.setIntentLeafOverride( AutomationParamId::LightingCctKelvin, 2700.0f ) );
		rOverride = suite.expandDirectorIntent( noirReq, bufOverridden );
		CHECK( probe.allocations() == 0ull );
	}

	// Deterministic expansion proof
	CHECK( rNoirA.deterministicValid == 1u );
	CHECK( rNoirA.bindingCount >= 8u );
	CHECK( rNoirA.bindingCount == rNoirB.bindingCount );
	CHECK( rNoirA.expansionChecksumFnv64 == rNoirB.expansionChecksumFnv64 );
	for ( uint32_t i = 0u; i < rNoirA.bindingCount; ++i ) {
		CHECK_NEAR( bufA[i].resolvedValue, bufB[i].resolvedValue, 1e-6 );
	}

	// Distinct semantic presets produce distinct checksums & populate extended domains safely
	CHECK( rDawn.deterministicValid == 1u );
	CHECK( rStorm.deterministicValid == 1u );
	CHECK( rNoirA.expansionChecksumFnv64 != rDawn.expansionChecksumFnv64 );
	CHECK( rStorm.expansionChecksumFnv64 != rDawn.expansionChecksumFnv64 );
	CHECK( suite.extendedTargets().stormFrontIntensity01 > 0.9f );
	CHECK( suite.extendedTargets().atmosphericChargeKvPerM > 20.0f );
	CHECK( suite.extendedTargets().hydrologyStageElevationM > 2.0f );

	// Verify WCAG strobe ceiling held in SuperstormDread
	for ( uint32_t i = 0u; i < rStorm.bindingCount; ++i ) {
		if ( bufStorm[i].isExtendedTarget == 0u &&
			 bufStorm[i].targetParam == AutomationParamId::LightingStrobeRateHz ) {
			CHECK( bufStorm[i].resolvedValue <= cfg.arbitration.wcagMaxFlashesPerSec + 1e-5f );
		}
	}

	// Verify leaf override modified ONLY LightingCctKelvin and preserved every other binding
	CHECK( rOverride.leafOverridesApplied == 1u );
	CHECK( rOverride.bindingCount == rNoirA.bindingCount );
	CHECK( rOverride.expansionChecksumFnv64 != rNoirA.expansionChecksumFnv64 );
	bool foundOverriddenCct = false;
	for ( uint32_t i = 0u; i < rOverride.bindingCount; ++i ) {
		if ( bufOverridden[i].targetParam == AutomationParamId::LightingCctKelvin ) {
			CHECK( bufOverridden[i].overriddenByLeaf == 1u );
			CHECK_NEAR( bufOverridden[i].resolvedValue, 2700.0, 1e-4 );
			foundOverriddenCct = true;
		} else {
			CHECK( bufOverridden[i].overriddenByLeaf == 0u );
			CHECK_NEAR( bufOverridden[i].resolvedValue, bufA[i].resolvedValue, 1e-6 );
		}
	}
	CHECK( foundOverriddenCct );

	std::cout << "[PASS] Suite 6: Auto-DP/Auto-Scout QA Bot (clip, WCAG flash, EV corridor, contrast, NaN "
				 "caught) + Directing by Intent (NoirClimax, PastoralDawn, SuperstormDread + leaf override, "
				 "0 allocs)\n";
}

} // namespace

int main() {
	@autoreleasepool {
		const PredictiveAutomationConfig cfg = testSuite0ConfigAbiAndDisabledPath();
		testSuite1MpcLookAheadVsReactivePid( cfg );
		testSuite2LexicographicNullSpaceArbitration( cfg );
		testSuite3SignalTemporalLogicRobustnessAndDwell( cfg );
		testSuite4SignalFlowStabilityAnalyzer( cfg );
		testSuite5SnapshotsConsoleRdpMidi2GrandMa3AndNetSync( cfg );
		testSuite6AutoScoutQaBotAndDirectingByIntent( cfg );

		if ( gFailures != 0 ) {
			std::cerr << "\nPredictiveControlStlConsoleAndIntentAutomationTest FAILED with " << gFailures
					  << " failure(s).\n";
			return 1;
		}
		std::cout << "\nALL 7 PredictiveControlStlConsoleAndIntentAutomationTest SUITES PASSED (0 failures).\n";
		return 0;
	}
}
