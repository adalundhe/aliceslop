#pragma once
#include "Engine/Core/Config.hpp"
#include "Game/Characters/Locomotion/LowLine.hpp"
#include "Engine/Graph/Spring.hpp"
#include "Game/Characters/Locomotion/TravelSurface.hpp"
#include "Resources/Generated/NellTraversal.hpp"
#include "Game/Graphs/Generated/VaultFlight.hpp"
#include "Engine/Animation/Frontier/TcbSpline.hpp"
#include "Engine/Animation/Frontier/StepTurn.hpp"
#include <functional>
#include "Game/Characters/Nell/PlayerIntent.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Physics/Rigid/Gravity.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace game::orra::characters::locomotion {

struct TraversalConfig {
	::orra::gesture::LowLine lowLine{};
	float standingHeightCm = 169.f;
	float crouchDropCm = 31.f;
	float defaultCapsuleRadiusCm = 28.f;
	float lowSettleEps = 0.001f;
	float lowRateSettleEps = 0.019f;
	float minHaulLegCapacity = 0.2f;
	float minHaulHandCapacity = 0.27f;
	float minGripHoldCapacity = 0.11f;
	float minVaultCapacity = 0.31f;
	float normalReachMinCm = 73.f;
	float normalReachMaxCm = 137.f;
	float maxSearchDistanceCm = 300.f;
	float deckSectorDeg = 47.0f;
	float deckTransferSeconds = 0.19f;
	float deckDoubleSupport = 0.22f;
	float deckWeightShiftCm = 4.8f;
	float deckLiftCm = 6.3f;
	float deckSweepCm = 2.4f;
	float deckKneeYieldCm = 5.0f;
	float deckSpotDeg = 19.0f;
	float deckStaggerCm = 5.0f;
	float deckHalfWidthCm = 11.0f;
	float deckAnkleCm = 9.9f;
	float vaultGatherSeconds = 0.31f;
	float vaultTransferSeconds = 0.075f;
	float vaultTakeoffCm = 15.0f;
	float vaultPairRoomCm = 44.0f;
	float vaultCurveTension = 0.27f;
	float vaultFreeFootLift = 0.6f;
	float vaultCatchFraction = 0.42f;
	float vaultAbsorbSeconds = 0.32f;
	float vaultCollectSeconds = 0.255f;
	float vaultYieldDepthCm = 16.0f;
	float vaultBendReserveCm = 4.8f;
	float vaultBraceEntry = 0.26f;
	float vaultPeelCm = 29.0f;
	float vaultEnterPhase = 0.045f;
	float vaultRampPhase = 0.16f;
	float vaultApproachCm = 54.0f;
	float vaultClearCm = 28.0f;
	float vaultBackstrokeCm = 66.0f;
	float vaultSoleMarginCm = 17.0f;
	// Signed phase on either side of release. XYZ rows represent hip travel,
	// pitch, bank and the lead and trailing ankle paths on the two-sided rail.
	std::array<float, 10> vaultPhase{ -1.0f, -0.55f, -0.28f, 0.0f, 0.17f, 0.33f, 0.5f, 0.66f, 0.82f, 1.0f };
	std::array<float, 30> vaultHipCm{ 0.0f, 0.0f, 0.0f, -4.0f, -2.0f, -12.0f, -1.0f, -3.0f, -15.0f, 2.0f, -4.0f, -8.0f, 1.0f, -8.0f, -6.0f, -4.0f, -11.0f, -2.0f, -5.0f, -8.0f, 1.0f, -2.0f, -4.0f, 0.0f, 0.0f, -3.0f, 0.0f, 0.0f, -4.0f, 0.0f };
	std::array<float, 30> vaultFlexionDeg{ 0.0f, 0.0f, 0.0f, -17.0f, -15.0f, -37.0f, -26.0f, -23.0f, -51.0f, -24.0f, -27.0f, -58.0f, -13.0f, -30.0f, -65.0f, -4.0f, -26.0f, -62.0f, 6.0f, -19.0f, -49.0f, 5.0f, -9.0f, -33.0f, 0.0f, -6.0f, -21.0f, 0.0f, -4.0f, -16.0f };
	std::array<float, 30> vaultRollDeg{ 0.0f, 0.0f, 0.0f, -1.0f, -3.0f, 3.0f, -2.0f, -7.0f, 7.0f, -8.0f, -11.0f, 11.0f, -15.0f, -13.0f, 16.0f, -19.0f, -19.0f, 12.0f, -15.0f, -17.0f, 12.0f, -10.0f, -9.0f, 7.0f, -8.0f, -4.0f, 3.0f, -7.0f, 0.0f, 0.0f };
	std::array<float, 30> vaultCounterDeg{ 0.0f, 0.0f, 0.0f, 18.0f, 11.0f, 30.0f, 27.0f, 23.0f, 41.0f, 14.0f, 39.0f, 36.0f, 4.0f, 48.0f, 26.0f, 1.0f, 51.0f, 19.0f, 4.0f, 49.0f, 21.0f, 12.0f, 42.0f, 30.0f, 20.0f, 26.0f, 37.0f, 12.0f, 14.0f, 25.0f };
	std::array<float, 30> vaultLead{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 3.0f, 0.04f, 4.0f, 10.0f, 0.23f, -10.0f, 23.0f, 0.76f, -18.0f, 34.0f, 1.02f, -9.0f, 33.0f, 1.05f, 4.0f, 22.0f, 0.81f, 13.0f, 9.0f, 0.35f, 12.0f, 0.0f, 0.0f };
	std::array<float, 30> vaultTrail{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -7.0f, 1.0f, 0.0f, -23.0f, 7.0f, 0.46f, -31.0f, 18.0f, 0.96f, -24.0f, 25.0f, 1.04f, -18.0f, 21.0f, 1.03f, -20.0f, 9.0f, 0.62f, -18.0f, 0.0f, 0.12f };
	float vaultApexRiseCm = 44.f;
	float runoutSprintThresholdCmps = 270.f;
	float landingSpeedNormCmps = 430.f;

	void visit( const auto& add, float radius ) const {
		lowLine.visit( add );
		add( standingHeightCm );
		add( crouchDropCm );
		add( radius );
		add( lowSettleEps );
		add( lowRateSettleEps );
		add( minHaulLegCapacity );
		add( minHaulHandCapacity );
		add( minGripHoldCapacity );
		add( minVaultCapacity );
		add( normalReachMinCm );
		add( normalReachMaxCm );
		add( maxSearchDistanceCm );
		add( deckSectorDeg );
		add( deckTransferSeconds );
		add( deckDoubleSupport );
		add( deckWeightShiftCm );
		add( deckLiftCm );
		add( deckSweepCm );
		add( deckKneeYieldCm );
		add( deckSpotDeg );
		add( deckStaggerCm );
		add( deckHalfWidthCm );
		add( deckAnkleCm );
		add( vaultGatherSeconds );
		add( vaultTransferSeconds );
		add( vaultTakeoffCm );
		add( vaultPairRoomCm );
		add( vaultCurveTension );
		add( vaultFreeFootLift );
		add( vaultCatchFraction );
		add( vaultAbsorbSeconds );
		add( vaultCollectSeconds );
		add( vaultYieldDepthCm );
		add( vaultBendReserveCm );
		add( vaultBraceEntry );
		add( vaultPeelCm );
		add( vaultEnterPhase );
		add( vaultRampPhase );
		add( vaultApproachCm );
		add( vaultClearCm );
		add( vaultBackstrokeCm );
		add( vaultSoleMarginCm );
		for ( float x : vaultPhase ) add( x );
		for ( float x : vaultHipCm ) add( x );
		for ( float x : vaultFlexionDeg ) add( x );
		for ( float x : vaultRollDeg ) add( x );
		for ( float x : vaultCounterDeg ) add( x );
		for ( float x : vaultLead ) add( x );
		for ( float x : vaultTrail ) add( x );
		add( vaultApexRiseCm );
		add( runoutSprintThresholdCmps );
		add( landingSpeedNormCmps );
	}

	[[nodiscard]] static constexpr TraversalConfig defaults() noexcept { return {}; }

	[[nodiscard]] static ::engine::core::ConfigResult<TraversalConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 3u );
		TraversalConfig cfg{};
		cfg.lowLine.read( r );
		cfg.standingHeightCm = r.requireFloat( "standing_height_cm", 80.f, 260.f );
		cfg.crouchDropCm = r.requireFloat( "crouch_drop_cm", 1.f, 120.f );
		cfg.defaultCapsuleRadiusCm = r.requireFloat( "default_capsule_radius_cm", 5.f, 100.f );
		cfg.lowSettleEps = r.requireFloat( "low_settle_eps", 1.e-6f, 0.1f );
		cfg.lowRateSettleEps = r.requireFloat( "low_rate_settle_eps", 1.e-5f, 1.f );
		cfg.minHaulLegCapacity = r.requireFloat( "min_haul_leg_capacity", 0.f, 1.f );
		cfg.minHaulHandCapacity = r.requireFloat( "min_haul_hand_capacity", 0.f, 1.f );
		cfg.minGripHoldCapacity = r.requireFloat( "min_grip_hold_capacity", 0.f, 1.f );
		cfg.minVaultCapacity = r.requireFloat( "min_vault_capacity", 0.f, 1.f );
		cfg.normalReachMinCm = r.requireFloat( "normal_reach_min_cm", 10.f, 300.f );
		cfg.normalReachMaxCm = r.requireFloat( "normal_reach_max_cm", 10.f, 500.f );
		cfg.maxSearchDistanceCm = r.requireFloat( "max_search_distance_cm", 20.f, 1000.f );
		cfg.deckSectorDeg = r.requireFloat( "deck_sector_deg", 24.0f, 70.0f );
		cfg.deckTransferSeconds = r.requireFloat( "deck_transfer_seconds", 0.12f, 0.5f );
		cfg.deckDoubleSupport = r.requireFloat( "deck_double_support", 0.1f, 0.55f );
		cfg.deckWeightShiftCm = r.requireFloat( "deck_weight_shift_cm", 1.0f, 10.0f );
		cfg.deckLiftCm = r.requireFloat( "deck_lift_cm", 2.0f, 14.0f );
		cfg.deckSweepCm = r.requireFloat( "deck_sweep_cm", 0.0f, 8.0f );
		cfg.deckKneeYieldCm = r.requireFloat( "deck_knee_yield_cm", 1.0f, 12.0f );
		cfg.deckSpotDeg = r.requireFloat( "deck_spot_deg", 0.0f, 42.0f );
		cfg.deckStaggerCm = r.requireFloat( "deck_stagger_cm", 0.0f, 9.0f );
		cfg.deckHalfWidthCm = r.requireFloat( "deck_half_width_cm", 8.0f, 16.0f );
		cfg.deckAnkleCm = r.requireFloat( "deck_ankle_cm", 6.0f, 15.0f );
		cfg.vaultGatherSeconds = r.requireFloat( "vault_gather_seconds", 0.08f, 0.7f );
		cfg.vaultTransferSeconds = r.requireFloat( "vault_transfer_seconds", 0.0f, 0.35f );
		cfg.vaultTakeoffCm = r.requireFloat( "vault_takeoff_cm", 1.0f, 30.0f );
		cfg.vaultPairRoomCm = r.requireFloat( "vault_pair_room_cm", 16.0f, 70.0f );
		cfg.vaultCurveTension = r.requireFloat( "vault_curve_tension", 0.0f, 1.0f );
		cfg.vaultFreeFootLift = r.requireFloat( "vault_free_foot_lift", 0.1f, 0.9f );
		cfg.vaultCatchFraction = r.requireFloat( "vault_catch_fraction", 0.18f, 0.7f );
		cfg.vaultAbsorbSeconds = r.requireFloat( "vault_absorb_seconds", 0.15f, 0.68f );
		cfg.vaultCollectSeconds = r.requireFloat( "vault_collect_seconds", 0.12f, 0.55f );
		cfg.vaultYieldDepthCm = r.requireFloat( "vault_yield_depth_cm", 2.0f, 28.0f );
		cfg.vaultBendReserveCm = r.requireFloat( "vault_bend_reserve_cm", 3.0f, 14.0f );
		cfg.vaultBraceEntry = r.requireFloat( "vault_brace_entry", 0.02f, 0.92f );
		cfg.vaultPeelCm = r.requireFloat( "vault_peel_cm", 8.0f, 36.0f );
		cfg.vaultEnterPhase = r.requireFloat( "vault_enter_phase", 0.01f, 0.18f );
		cfg.vaultRampPhase = r.requireFloat( "vault_ramp_phase", 0.04f, 0.27f );
		cfg.vaultApproachCm = r.requireFloat( "vault_approach_cm", 36.0f, 74.0f );
		cfg.vaultClearCm = r.requireFloat( "vault_clear_cm", 10.0f, 34.0f );
		cfg.vaultBackstrokeCm = r.requireFloat( "vault_backstroke_cm", 30.0f, 104.0f );
		cfg.vaultSoleMarginCm = r.requireFloat( "vault_sole_margin_cm", 8.0f, 34.0f );
		r.requireFloatArray( "vault_phase", cfg.vaultPhase, -1.0f, 1.0f );
		r.requireFloatArray( "vault_hip_cm", cfg.vaultHipCm, -40.0f, 40.0f );
		r.requireFloatArray( "vault_flexion_deg", cfg.vaultFlexionDeg, -85.0f, 85.0f );
		r.requireFloatArray( "vault_roll_deg", cfg.vaultRollDeg, -60.0f, 60.0f );
		r.requireFloatArray( "vault_counter_deg", cfg.vaultCounterDeg, -110.f, 110.f );
		r.requireFloatArray( "vault_lead", cfg.vaultLead, -80.0f, 80.0f );
		r.requireFloatArray( "vault_trail", cfg.vaultTrail, -80.0f, 80.0f );
		if ( r.ok() ) {
			if ( cfg.vaultEnterPhase >= cfg.vaultRampPhase ||
				 cfg.vaultClearCm + 2.f * cfg.vaultBendReserveCm >= cfg.vaultApproachCm )
				r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "vault_enter_phase",
						"Rail acquisition must precede pressure with room for the elbow reserve" );
			const auto& knots = cfg.vaultPhase;
			if ( knots.front() != -1.f || knots.back() != 1.f ||
				 std::adjacent_find( knots.begin(), knots.end(), std::greater_equal<float>{} ) != knots.end() ||
				 std::find( knots.begin(), knots.end(), 0.f ) == knots.end() )
				r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "vault_phase",
						"Expected increasing vault times from -1 to 1 including lift at 0" );
			for ( const auto* curves : { &cfg.vaultLead, &cfg.vaultTrail } )
				for ( size_t i = 2; i < curves->size() && r.ok(); i += 3 )
					if ( (*curves)[i] < 0 || (*curves)[i] > 2 )
						r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "vault_lead",
								"Ankle lift fractions must be within zero and two rail heights" );
		}
		cfg.vaultApexRiseCm = r.requireFloat( "vault_apex_rise_cm", 5.f, 200.f );
		cfg.runoutSprintThresholdCmps = r.requireFloat( "runout_sprint_threshold_cmps", 10.f, 1500.f );
		cfg.landingSpeedNormCmps = r.requireFloat( "landing_speed_norm_cmps", 10.f, 2000.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<TraversalConfig>( std::move( status ).error() );
		if ( cfg.crouchDropCm >= cfg.standingHeightCm )
			return ::engine::core::configErr<TraversalConfig>( {
				::engine::core::ConfigErrorCode::RangeViolation, std::string( filePath ), "crouch_drop_cm",
				0, 0, "A crouched capsule must have positive clearance" } );
		if ( cfg.normalReachMinCm > cfg.normalReachMaxCm )
			return ::engine::core::configErr<TraversalConfig>( {
				::engine::core::ConfigErrorCode::RangeViolation, std::string( filePath ), "normal_reach_min_cm",
				0, 0, "Minimum reach exceeds maximum reach" } );
		if ( cfg.normalReachMaxCm > cfg.maxSearchDistanceCm )
			return ::engine::core::configErr<TraversalConfig>( {
				::engine::core::ConfigErrorCode::RangeViolation, std::string( filePath ), "max_search_distance_cm",
				0, 0, "Search would prune an ordinary reachable ledge" } );
		return ::engine::core::configOk<TraversalConfig>( cfg );
	}
};

struct GroundCarriageConfig {
	float pendulumHeightCm = 92.f;
	float facingTurnOmega = 63.f;
	float facingMaxDegPerSec = 740.f;
	float defaultLaneHalfWidthCm = 5.25f;
	float laneHalfWidthMinCm = 4.6f;
	float laneHalfWidthMaxCm = 7.2f;
	float defaultStepSeconds = 0.54f;
	::engine::core::ConfigVec3 translationOmega{ 41.f, 36.f, 53.f };
	float walkLateralExtraCm = 0.92f;
	float jogLateralBaseCm = 1.48f;
	float fastLateralReductionCm = 0.41f;
	float walkYieldBaseCm = 1.9f;
	float walkYieldLoadCm = 3.2f;
	float raceYieldBaseCm = 4.45f;
	float raceYieldLoadCm = 4.05f;
	float armForeOmegaLeft = 8.7f;
	float armForeOmegaRight = 11.5f;
	float armSideOmegaLeft = 12.1f;
	float armSideOmegaRight = 9.3f;

	void visit( const auto& add ) const {
		add( pendulumHeightCm );
		add( facingTurnOmega );
		add( facingMaxDegPerSec );
		add( defaultLaneHalfWidthCm );
		add( laneHalfWidthMinCm );
		add( laneHalfWidthMaxCm );
		add( defaultStepSeconds );
		add( translationOmega.x );
		add( translationOmega.y );
		add( translationOmega.z );
		add( walkLateralExtraCm );
		add( jogLateralBaseCm );
		add( fastLateralReductionCm );
		add( walkYieldBaseCm );
		add( walkYieldLoadCm );
		add( raceYieldBaseCm );
		add( raceYieldLoadCm );
		add( armForeOmegaLeft );
		add( armForeOmegaRight );
		add( armSideOmegaLeft );
		add( armSideOmegaRight );
	}

	[[nodiscard]] static constexpr GroundCarriageConfig defaults() noexcept { return {}; }

	[[nodiscard]] static ::engine::core::ConfigResult<GroundCarriageConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		GroundCarriageConfig cfg{};
		cfg.pendulumHeightCm = r.requireFloat( "pendulum_height_cm", 30.f, 200.f );
		cfg.facingTurnOmega = r.requireFloat( "facing_turn_omega", 1.f, 500.f );
		cfg.facingMaxDegPerSec = r.requireFloat( "facing_max_deg_per_sec", 30.f, 3600.f );
		cfg.defaultLaneHalfWidthCm = r.requireFloat( "default_lane_half_width_cm", 1.f, 40.f );
		cfg.laneHalfWidthMinCm = r.requireFloat( "lane_half_width_min_cm", 1.f, 40.f );
		cfg.laneHalfWidthMaxCm = r.requireFloat( "lane_half_width_max_cm", 1.f, 60.f );
		cfg.defaultStepSeconds = r.requireFloat( "default_step_seconds", 0.1f, 3.f );
		cfg.translationOmega = r.requireVec3( "translation_omega", 1.f, 500.f );
		cfg.walkLateralExtraCm = r.requireFloat( "walk_lateral_extra_cm", 0.f, 20.f );
		cfg.jogLateralBaseCm = r.requireFloat( "jog_lateral_base_cm", 0.f, 20.f );
		cfg.fastLateralReductionCm = r.requireFloat( "fast_lateral_reduction_cm", 0.f, 20.f );
		cfg.walkYieldBaseCm = r.requireFloat( "walk_yield_base_cm", 0.f, 30.f );
		cfg.walkYieldLoadCm = r.requireFloat( "walk_yield_load_cm", 0.f, 30.f );
		cfg.raceYieldBaseCm = r.requireFloat( "race_yield_base_cm", 0.f, 30.f );
		cfg.raceYieldLoadCm = r.requireFloat( "race_yield_load_cm", 0.f, 30.f );
		cfg.armForeOmegaLeft = r.requireFloat( "arm_fore_omega_left", 0.5f, 200.f );
		cfg.armForeOmegaRight = r.requireFloat( "arm_fore_omega_right", 0.5f, 200.f );
		cfg.armSideOmegaLeft = r.requireFloat( "arm_side_omega_left", 0.5f, 200.f );
		cfg.armSideOmegaRight = r.requireFloat( "arm_side_omega_right", 0.5f, 200.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<GroundCarriageConfig>( std::move( status ).error() );
		if ( cfg.laneHalfWidthMinCm > cfg.laneHalfWidthMaxCm )
			return ::engine::core::configErr<GroundCarriageConfig>( {
				::engine::core::ConfigErrorCode::RangeViolation, std::string( filePath ), "lane_half_width_min_cm",
				0, 0, "Inverted lane width interval" } );
		return ::engine::core::configOk<GroundCarriageConfig>( cfg );
	}
};

struct BraceConfig {
	static constexpr std::string_view module = "Characters/Locomotion/Brace";
	float guardPoseRate = 19.f;
	float guardReleaseRate = 16.f;
	float shoulderLeadRate = 30.f;
	float collectRate = 5.3f;
	float collectReleaseRate = 12.f;
	float handSettleRate = 27.f;
	float carriedWristShare = .72f;
	float carriedFingerShare = 1.f;
	float seatHeightRate = 49.f;
	float seatXRate = 42.f;
	float seatYRate = 41.f;
	float thoracicRate = 42.f;
	float swayRate = 39.f;
	float yieldRate = 44.f;
	float curlRate = 38.f;
	float cervicalRate = 24.f;
	float nodRate = 31.f;
	float cervicalPanLimitDeg = 44.f;
	float nodPitchMinDeg = -34.f;
	float nodPitchMaxDeg = 22.f;
	float reachSoftZoneCm = 7.8f;
	float reachInnerMinCm = 22.6f;
	std::array<float, 3> spinePitchWeights{ 0.37f, 0.35f, 0.28f };
	std::array<float, 3> spineYawWeights{ 0.27f, 0.39f, 0.34f };
	std::array<float, 3> spineRollWeights{ 0.33f, 0.38f, 0.29f };
	float neckCollarShare = 0.37f;
	float neckSkullShare = 0.63f;

	[[nodiscard]] static constexpr BraceConfig defaults() noexcept { return {}; }

	[[nodiscard]] static ::engine::core::ConfigResult<BraceConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		BraceConfig cfg{};
		cfg.guardPoseRate = r.requireFloat( "guard_pose_rate", 0.5f, 500.f );
		cfg.guardReleaseRate = r.requireFloat( "guard_release_rate", 0.5f, 500.f );
		cfg.shoulderLeadRate = r.requireFloat( "shoulder_lead_rate", 0.5f, 500.f );
		cfg.collectRate = r.requireFloat( "collect_rate", 0.5f, 500.f );
		cfg.collectReleaseRate = r.requireFloat( "collect_release_rate", 0.5f, 500.f );
		cfg.handSettleRate = r.requireFloat( "hand_settle_rate", 0.5f, 500.f );
		cfg.carriedWristShare = r.requireFloat( "carried_wrist_share", 0.f, 1.f );
		cfg.carriedFingerShare = r.requireFloat( "carried_finger_share", 0.f, 1.f );
		cfg.seatHeightRate = r.requireFloat( "seat_height_rate", 0.5f, 500.f );
		cfg.seatXRate = r.requireFloat( "seat_x_rate", 0.5f, 500.f );
		cfg.seatYRate = r.requireFloat( "seat_y_rate", 0.5f, 500.f );
		cfg.thoracicRate = r.requireFloat( "thoracic_rate", 0.5f, 500.f );
		cfg.swayRate = r.requireFloat( "sway_rate", 0.5f, 500.f );
		cfg.yieldRate = r.requireFloat( "yield_rate", 0.5f, 500.f );
		cfg.curlRate = r.requireFloat( "curl_rate", 0.5f, 500.f );
		cfg.cervicalRate = r.requireFloat( "cervical_rate", 0.5f, 500.f );
		cfg.nodRate = r.requireFloat( "nod_rate", 0.5f, 500.f );
		cfg.cervicalPanLimitDeg = r.requireFloat( "cervical_pan_limit_deg", 5.f, 90.f );
		cfg.nodPitchMinDeg = r.requireFloat( "nod_pitch_min_deg", -90.f, 0.f );
		cfg.nodPitchMaxDeg = r.requireFloat( "nod_pitch_max_deg", 0.f, 90.f );
		cfg.reachSoftZoneCm = r.requireFloat( "reach_soft_zone_cm", 0.5f, 40.f );
		cfg.reachInnerMinCm = r.requireFloat( "reach_inner_min_cm", 5.f, 60.f );
		r.requireFloatArray( "spine_pitch_weights", std::span<float>( cfg.spinePitchWeights ), 0.f, 1.f );
		r.requireFloatArray( "spine_yaw_weights", std::span<float>( cfg.spineYawWeights ), 0.f, 1.f );
		r.requireFloatArray( "spine_roll_weights", std::span<float>( cfg.spineRollWeights ), 0.f, 1.f );
		cfg.neckCollarShare = r.requireFloat( "neck_collar_share", 0.f, 1.f );
		cfg.neckSkullShare = r.requireFloat( "neck_skull_share", 0.f, 1.f );
		// These are shares of one requested rotation, not three independent gains.
		auto shares = [&]( std::string_view name, float sum ) {
			if ( r.ok() && std::abs( sum - 1.f ) > 1.e-6f )
				r.fail( ::engine::core::ConfigErrorCode::RangeViolation, name, "rotation shares must sum to one" );
		};
		auto spine = [&]( std::string_view name, const auto& w ) { shares( name, w[0] + w[1] + w[2] ); };
		spine( "spine_pitch_weights", cfg.spinePitchWeights );
		spine( "spine_yaw_weights", cfg.spineYawWeights );
		spine( "spine_roll_weights", cfg.spineRollWeights );
		shares( "neck_collar_share", cfg.neckCollarShare + cfg.neckSkullShare );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<BraceConfig>( std::move( status ).error() );
		return ::engine::core::configOk<BraceConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const BraceConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<BraceConfig>( module );
	}

	void visit( const auto& add ) const {
		for ( float x : { guardPoseRate, guardReleaseRate, shoulderLeadRate, collectRate, collectReleaseRate,
						  handSettleRate, carriedWristShare, carriedFingerShare, seatHeightRate, seatXRate,
						  seatYRate, thoracicRate, swayRate, yieldRate,
						  curlRate, cervicalRate, nodRate, cervicalPanLimitDeg, nodPitchMinDeg, nodPitchMaxDeg,
						  reachSoftZoneCm, reachInnerMinCm, neckCollarShare, neckSkullShare } )
			add( x );
		for ( const auto& axis : { spinePitchWeights, spineYawWeights, spineRollWeights } )
			for ( float part : axis )
				add( part );
	}
};

struct EvasionPoseConfig {
	float rollHomeStart = 0.754f;
	float stepHomeStart = 0.756f;
	float rollTakeDuration = 0.214f;
	float stepTakeDuration = 0.145f;
	float entrySettleDuration = 0.29f;
	float palmSealCm = 0.022f;
	float palmWristLimitDeg = 64.f;
	float palmWristSoftDeg = 4.f;
	float hipBindZCm = 86.f;
	float rollGatherDropCm = 36.f;
	float bodyBedBaseCm = 13.4f;
	float bodyBedMarginCm = 1.15f;
	float legBedMarginCm = 3.1f;
	float legSpanCm = 75.91f;
	float rollFloorSoftBandCm = 6.8f;
	float hingeClearThicknessCm = 5.1f;
	float gripClearThicknessCm = 2.36f;


	template<class F> void visit( F&& add ) const {
		add( rollHomeStart );
		add( stepHomeStart );
		add( rollTakeDuration );
		add( stepTakeDuration );
		add( entrySettleDuration );
		add( palmSealCm );
		add( palmWristLimitDeg );
		add( palmWristSoftDeg );
		add( hipBindZCm );
		add( rollGatherDropCm );
		add( bodyBedBaseCm );
		add( bodyBedMarginCm );
		add( legBedMarginCm );
		add( legSpanCm );
		add( rollFloorSoftBandCm );
		add( hingeClearThicknessCm );
		add( gripClearThicknessCm );
	}
	[[nodiscard]] static constexpr EvasionPoseConfig defaults() noexcept { return {}; }

	[[nodiscard]] static ::engine::core::ConfigResult<EvasionPoseConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		EvasionPoseConfig cfg{};
		cfg.rollHomeStart = r.requireFloat( "roll_home_start", 0.1f, 0.99f );
		cfg.stepHomeStart = r.requireFloat( "step_home_start", 0.1f, 0.99f );
		cfg.rollTakeDuration = r.requireFloat( "roll_take_duration", 0.01f, 0.9f );
		cfg.stepTakeDuration = r.requireFloat( "step_take_duration", 0.01f, 0.9f );
		cfg.entrySettleDuration = r.requireFloat( "entry_settle_duration", 0.01f, 1.f );
		cfg.palmSealCm = r.requireFloat( "palm_seal_cm", 0.f, 5.f );
		cfg.palmWristLimitDeg = r.requireFloat( "palm_wrist_limit_deg", 10.f, 120.f );
		cfg.palmWristSoftDeg = r.requireFloat( "palm_wrist_soft_deg", 0.5f, 45.f );
		cfg.hipBindZCm = r.requireFloat( "hip_bind_z_cm", 40.f, 140.f );
		cfg.rollGatherDropCm = r.requireFloat( "roll_gather_drop_cm", 5.f, 80.f );
		cfg.bodyBedBaseCm = r.requireFloat( "body_bed_base_cm", 1.f, 50.f );
		cfg.bodyBedMarginCm = r.requireFloat( "body_bed_margin_cm", 0.05f, 20.f );
		cfg.legBedMarginCm = r.requireFloat( "leg_bed_margin_cm", 0.05f, 20.f );
		cfg.legSpanCm = r.requireFloat( "leg_span_cm", 30.f, 130.f );
		cfg.rollFloorSoftBandCm = r.requireFloat( "roll_floor_soft_band_cm", 0.5f, 30.f );
		cfg.hingeClearThicknessCm = r.requireFloat( "hinge_clear_thickness_cm", 0.5f, 20.f );
		cfg.gripClearThicknessCm = r.requireFloat( "grip_clear_thickness_cm", 0.2f, 20.f );
		if ( r.ok() && ( cfg.rollTakeDuration > cfg.rollHomeStart || cfg.stepTakeDuration > cfg.stepHomeStart ) )
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "roll_home_start",
					"Weight needs to arrive before the return" );
		if ( r.ok() && cfg.palmWristSoftDeg > cfg.palmWristLimitDeg )
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "palm_wrist_soft_deg",
					"Wrist soft interval exceeds the full travel" );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<EvasionPoseConfig>( std::move( status ).error() );
		return ::engine::core::configOk<EvasionPoseConfig>( cfg );
	}
};

struct GearPoseConfig {
    // Facing coordinates for the garment. The object is in its own
    // registered bind frame. Keep the physical fit with the equipment.
    struct Span { ::engine::core::ConfigVec3 a, b; float radius; };
    struct Panel { ::engine::core::ConfigVec3 centre; float radius; };
    std::vector<Span> carrySpans;
    std::vector<Panel> carryPassage;
    float carryApproachCm = 3.f, carryEaseCm = .7f, carryOpeningDeg = 20.f, carryRelease = .55f;

	::engine::core::ConfigVec3 sashAnchorCm{ 18.5f, 23.77f, 78.86f };
	::engine::core::ConfigVec3 sashCentreCm{ -4.996245f, 23.013865f, 103.001011f };
	::engine::core::ConfigVec3 sashEndSiteCm{ 88.04f, 23.77f, 66.41f };
	::engine::core::ConfigVec3 sashCatchPointCm{ 17.93f, 23.59f, 69.18f };
	float sashSwivelClearZCm = 10.f;
	float sashSupportGateZCm = 23.5f;
	float sashFloorClearanceCm = 1.1f;
	float supportSpeedFadeCmps = 122.f;
	float supportTransferFade = 0.68f;
	float lowCarriageMaxCarry = 0.74f;
	float lowCarriageFoldEnd = 0.79f;
	float neckCollarShare = 0.39f;
	float neckSkullShare = 0.61f;
    // Fraction of the shield gather retained while balanced on both
    // treads. The weapon is independent and keeps its full reach.
    float lowShieldHold = .8f;
    // Signed sweep of the loaded wrist around the middle metacarpal.
    float lowGripTiltDeg = 0.f;
	float kneeRadiusCm = 6.8f;
	float sleeveEaseCm = 1.f;
	float sleeveLeadCm = 3.f;
	float reachExtensionMarginCm = 0.55f;
	float reachFreeBlendStart = 0.55f;
	float reachFreeBlendEnd = 0.97f;


	template<class F> void visit( F&& add ) const {
		for ( int i : { 0, 1, 2 } ) add( sashAnchorCm[i] );
		for ( int i : { 0, 1, 2 } ) add( sashCentreCm[i] );
		for ( int i : { 0, 1, 2 } ) add( sashEndSiteCm[i] );
		for ( int i : { 0, 1, 2 } ) add( sashCatchPointCm[i] );
		add( sashSwivelClearZCm );
		add( sashSupportGateZCm );
		add( sashFloorClearanceCm );
		add( supportSpeedFadeCmps );
		add( supportTransferFade );
		add( lowCarriageMaxCarry );
		add( lowCarriageFoldEnd );
		add( neckCollarShare );
		add( neckSkullShare );
        add( carryApproachCm );
        add( carryEaseCm );
        add( carryOpeningDeg );
        add( carryRelease );
        add( uint64_t( carrySpans.size() ) );
        for ( const auto& span : carrySpans ) {
            for ( int i : { 0, 1, 2 } ) add( span.a[i] );
            for ( int i : { 0, 1, 2 } ) add( span.b[i] );
            add( span.radius );
        }
        add( uint64_t( carryPassage.size() ) );
        for ( const auto& panel : carryPassage ) {
            for ( int i : { 0, 1, 2 } ) add( panel.centre[i] );
            add( panel.radius );
        }
		add( lowShieldHold );
		add( lowGripTiltDeg );
		add( kneeRadiusCm );
		add( sleeveEaseCm );
		add( sleeveLeadCm );
		add( reachExtensionMarginCm );
		add( reachFreeBlendStart );
		add( reachFreeBlendEnd );
	}
	[[nodiscard]] static constexpr GearPoseConfig defaults() noexcept { return {}; }

	[[nodiscard]] static ::engine::core::ConfigResult<GearPoseConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		GearPoseConfig cfg{};
        cfg.carryApproachCm = r.requireFloat( "carry_approach_cm", 0.f, 25.f );
        cfg.carryEaseCm = r.requireFloat( "carry_ease_cm", 0.f, 15.f );
        cfg.carryRelease = r.requireFloat( "carry_release", std::numeric_limits<float>::epsilon(), 1.f );
        cfg.carryOpeningDeg = r.requireFloat( "carry_opening_deg", 0.f, 90.f );
        r.requireObjectArray( "carry_spans", 1, cfg.carrySpans.max_size(), [&]( size_t, auto& item ) {
            cfg.carrySpans.push_back( Span{ item.requireVec3( "a_cm", -200.f, 200.f ),
                                            item.requireVec3( "b_cm", -200.f, 200.f ),
                                            item.requireFloat( "radius_cm", .01f, 100.f ) } );
        } );
        r.requireObjectArray( "carry_passage", 1, cfg.carryPassage.max_size(), [&]( size_t, auto& item ) {
            cfg.carryPassage.push_back( Panel{ item.requireVec3( "centre_cm", -200.f, 200.f ),
                                               item.requireFloat( "radius_cm", .01f, 100.f ) } );
        } );
		cfg.sashAnchorCm = r.requireVec3( "sash_anchor_cm", -200.f, 200.f );
		cfg.sashCentreCm = r.requireVec3( "sash_centre_cm", -200.f, 200.f );
		cfg.sashEndSiteCm = r.requireVec3( "sash_end_site_cm", -200.f, 200.f );
		cfg.sashCatchPointCm = r.requireVec3( "sash_catch_point_cm", -200.f, 200.f );
		cfg.sashSwivelClearZCm = r.requireFloat( "sash_swivel_clear_z_cm", 0.f, 60.f );
		cfg.sashSupportGateZCm = r.requireFloat( "sash_support_gate_z_cm", 1.f, 80.f );
		cfg.sashFloorClearanceCm = r.requireFloat( "sash_floor_clearance_cm", 0.f, 20.f );
		cfg.supportSpeedFadeCmps = r.requireFloat( "support_speed_fade_cmps", 1.f, 1000.f );
		cfg.supportTransferFade = r.requireFloat( "support_transfer_fade", 0.05f, 1.f );
		cfg.lowCarriageMaxCarry = r.requireFloat( "low_carriage_max_carry", 0.05f, 1.f );
		cfg.lowCarriageFoldEnd = r.requireFloat( "low_carriage_fold_end", 0.05f, 1.f );
		cfg.neckCollarShare = r.requireFloat( "neck_collar_share", 0.f, 1.f );
		cfg.neckSkullShare = r.requireFloat( "neck_skull_share", 0.f, 1.f );
		cfg.lowGripTiltDeg = r.requireFloat( "low_grip_tilt_deg", -90.f, 90.f );
		cfg.lowShieldHold = r.requireFloat( "low_shield_hold", 0.f, 1.f );
		cfg.kneeRadiusCm = r.requireFloat( "knee_radius_cm", 0.1f, 35.f );
		cfg.sleeveEaseCm = r.requireFloat( "sleeve_ease_cm", 0.f, 15.f );
		cfg.sleeveLeadCm = r.requireFloat( "sleeve_lead_cm", 0.f, 25.f );
		cfg.reachExtensionMarginCm = r.requireFloat( "reach_extension_margin_cm", 0.05f, 10.f );
		cfg.reachFreeBlendStart = r.requireFloat( "reach_free_blend_start", 0.f, 1.f );
		cfg.reachFreeBlendEnd = r.requireFloat( "reach_free_blend_end", 0.f, 1.f );
		if ( r.ok() && std::abs( cfg.neckCollarShare + cfg.neckSkullShare - 1.f ) > 1.e-5f )
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "neck_collar_share",
					"Neck and head fractions must add to one turn" );
		if ( r.ok() && cfg.sashSupportGateZCm < cfg.sashFloorClearanceCm )
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "sash_support_gate_z_cm",
					"Support must be active before floor clearance is exhausted" );
		if ( r.ok() && cfg.reachFreeBlendStart >= cfg.reachFreeBlendEnd ) {
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "reach_free_blend_start",
					"reach_free_blend_start must be strictly less than reach_free_blend_end" );
		}
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<GearPoseConfig>( std::move( status ).error() );
		return ::engine::core::configOk<GearPoseConfig>( cfg );
	}
};

} // namespace game::orra::characters::locomotion

namespace orra {

// Fixed-step, value-owned traversal. Ground locomotion continues to own
// crouched steps. A committed transfer owns the moving root only until it
// yields it back on a verified support. No movie or camera state is read.
struct Traversal {
	using Form = TravelSurface::Form;
	using Motion = resources::NellTraversal::Data;
	using Profile = ::game::orra::characters::locomotion::TraversalConfig;
	// The live radius is the body's. A standalone actor can use its
	// traversal profile in the absence of a fitted body.
	struct Clearance {
		const Profile& profile;
		const float radius;
		explicit Clearance( const Profile& p ) : Clearance( p, p.defaultCapsuleRadiusCm ) {}
		Clearance( const Profile& p, float cm ) : profile( p ), radius( cm ) {}
		Clearance( Profile&&, float ) = delete;
		Clearance( Profile&& ) = delete;
	};
	struct LostSupport : std::logic_error {
		LostSupport() : std::logic_error( "Traversal lost its loaded support" ) {}
	};
	enum class Phase : uint8_t {
		Free,
		Vault,
		Catch,
		Hang,
		Cross,
		Pull,
		Lower,
		Mount,
		OnRungs,
		Climb,
		Over,
		Board,
		Leave,
		Fall,
		Receive,
		DeckTurn
	};
	// The gait owns the clock and the footprint. This is a read-only
	// snapshot of its last completed sample, including in the air.
	struct RunSupport {
		V3 ankle{};
		float through = 0, contactFraction = 0, stepSeconds = 0;
		unsigned side = 0;
		bool planted = false;
		bool active() const { return stepSeconds > 0; }
		bool valid( V3 root ) const {
			if ( planted && ( simd_distance( ankle.xy, root.xy ) > 72.f || ankle.z < root.z + 6.f ||
							  ankle.z > root.z + 32.f ) )
				return false;
			return side < 2 && through >= 0 && through < 1 && std::isfinite( simd_length_squared( ankle ) ) &&
				   ( active() ? stepSeconds <= 1 && contactFraction > 0 && contactFraction <= 1.1f
							  : stepSeconds == 0 && through == 0 && contactFraction == 0 && !planted );
		}
	};
	struct Request {
		V3 old;
		float yaw;
		V3 velocity;
		V2 wish;
		PlayerIntent intent;
		unsigned freeHands;
		bool jump, grounded, airborne, allow, interrupt;
		float legs, hand[2];
		RunSupport run{};
		unsigned stance = 3u;
	};

	Phase phase = Phase::Free;
	TravelSurface site{};
	V3 position{}, velocity{};
	float yaw = 0, low = 0, lowRate = 0;
	bool entered = false, landed = false, launched = false;
	float landingSpeed = 0;
	// One fixed-step change set. A command can emit both limb edges
	// on the same step. The hub may consume this only after step().
	struct Changes {
		const Phase from, to;
		const uint8_t grip, letGo, plant, lift;
		const bool drop, lower, rise;
		bool operator==( const Changes& ) const = default;
		bool any() const { return from != to || grip || letGo || plant || lift || drop || lower || rise; }
	};
	[[nodiscard]] Changes changes() const {
		return { edge.from, edge.to,   edge.grip,  edge.letGo, edge.plant,
				 edge.lift, edge.drop, edge.lower, edge.rise };
	}
	bool needsContact( PlayerIntent intent, bool jump ) const {
		return engaged() || waitingForFoot() || jump || intent.tap( ActionKey::Traverse ) ||
			   ( released && intent.down( ActionKey::Traverse ) );
	}
	bool awake( PlayerIntent intent, bool jump ) const {
		return needsContact( intent, jump ) || intent.down( ActionKey::Crouch ) ||
			   intent.tap( ActionKey::Crouch ) || low > 0 || lowRate != 0 || lockTicks || sinkTicks ||
			   settleTicks || ( !released && !intent.down( ActionKey::Traverse ) ) || changes().any() ||
			   entered || landed || launched;
	}
	// The actual support markers are world-space. Feet refer to the
	// fitted ankle, hands to a point on the lip underneath the pad.
	struct Limb {
		V3 at{};
		float weight = 0, load = 0;
	};
	struct Shape {
		V3 shift{}, seat{}, spine{}, chest{}, gaze{}, counter{};
		float weight = 0, pole = 0, bank = 0;
		int releaseSteps = 0;
		Limb hand[2]{}, foot[2]{};
		float aperture[2]{}, roll[2]{}, passage[2]{}, toe[2]{};
		// Back and up in hand lengths, carried through an interrupted reach.
		V2 clearance[2]{ { 1.28f, 1.42f }, { 1.28f, 1.42f } };
	};
	float fraction() const { return length ? float( age ) / length : 0; }
	bool engaged() const { return phase != Phase::Free; }
	bool waitingForFoot() const { return pendingFoot != 0; }
	float approachSpeed() const { return speedLimit; }
	bool pushes( int i ) const { return vaulting() && ( takeoffFoot & ( 1u << i ) ); }
	float peel() const { return ramp( vaultPhase(), 0.f, .155f ); }
	V3 receivingSupport() const { return phase == Phase::Receive ? start : finish; }
    using StepTurn = ::engine::animation::frontier::StepTurn;
    bool reorienting() const { return phase == Phase::DeckTurn; }
    StepTurn::Frame deckSample() const { return deck.sample( fraction(), doubleSupport ); }
	bool vaulting() const { return phase == Phase::Vault; }
	// The sole that lands first owns the next real step. The upper
	// body can keep yielding for a few ticks after the moving root leaves.
	bool brakingAtRail() const { return phase == Phase::Receive && site.form == Form::Cap; }
	V3 railStop() const { return finish; }
	bool runout() const { return landed && settleTicks > 0; }
	int leadingFoot() const { return use == 2 ? 0 : 1; }
	float outgoingSpeed() const { return vaulting() ? speedOut : 0.f; }
	bool ladder() const { return suspended() && site.form == Form::Ladder; }
	bool mantling() const {
		return phase == Phase::Pull || phase == Phase::Lower || phase == Phase::Over || phase == Phase::Board;
	}
	bool suspended() const {
		return engaged() && !reorienting() && !vaulting() && phase != Phase::Fall && phase != Phase::Receive;
	}
	bool grounded() const {
		return !engaged() || reorienting() || phase == Phase::Receive ||
			   ( vaulting() && age <= releaseTick );
	}
	float supportZ() const { return phase == Phase::Receive || reorienting() ? position.z : site.baseZ; }
	float grip( int i ) const { return pose.hand[i].load; }
	unsigned hands() const { return engaged() ? use : 0; }
	const Shape& shape() const { return pose; }
	// Number of genuinely free samples during the final transfer and the
	// available interval before ground locomotion resumes. Grip weights
	// stay authoritative, including a short descent into Receive.
	struct Unloaded {
		int elapsed, window;
	};
	Unloaded unloadedArm( int i ) const {
		if ( !length || pose.hand[i].weight > 0.f || pose.hand[i].load > 0.f )
			return {};
		int start;
		switch ( phase ) {
			case Phase::Pull:
				start = int( std::ceil( .75f * length ) );
				break;
			case Phase::Over:
				start = int( std::ceil( ( i ? .88f : .75f ) * length ) );
				break;
			case Phase::Leave:
				start = int( std::ceil( ( i ? .84f : 1.f ) * length ) );
				break;
			case Phase::Receive:
				start = int( std::ceil( .58f * length ) );
				if ( previous.releaseSteps )
					start = std::max( start, ticks( .35f ) - previous.releaseSteps );
				break;
			default:
				return {};
		}
		const int through = length - 1;
		return { std::max( 0, age - start ), std::max( 0, through - start ) };
	}

	void reset() { *this = {}; }
	static float height( float low, const Profile& profile ) {
		return profile.standingHeightCm - profile.crouchDropCm * low * low;
	}
	V3 collideWithEvidence( const auto& city, V3 from, V3 to, Clearance fit, auto& trace ) const {
		const auto& [profile, radius] = fit;
		if ( low <= 0.f && !city.hasStreamedGeometry() )
			return city.collide( from, to, radius );
		return city.measuredTravel( from, to, radius, low > 0 ? height( low, profile ) : city.standingTravelCm, trace );
	}
	V3 collide( const auto& city, V3 from, V3 to, Clearance fit ) const {
		const auto& [profile, radius] = fit;
		return low > 0 ? city.travel( from, to, radius, height( low, profile ) ) : city.collide( from, to, radius );
	}
	void visit( const auto& add ) const {
		auto vector = [&]( V3 v ) {
			add( v.x );
			add( v.y );
			add( v.z );
		};
		add( int( phase ) );
		add( int( edge.from ) );
		add( int( edge.to ) );
		add( edge.grip );
		add( edge.letGo );
		add( edge.plant );
		add( edge.lift );
		add( edge.drop );
		add( edge.lower );
		add( edge.rise );
		add( uint32_t( site.id >> 32 ) );
		add( uint32_t( site.id ) );
		add( int( site.form ) );
		vector( site.origin );
		add( site.brace.projection );
		add( site.brace.high );
		add( site.brace.low );
		add( site.forward.x );
		add( site.forward.y );
        if ( reorienting() ) {
            add( deck.turnRad );
            add( deck.sectors );
            add( deck.opening );
            add( doubleSupport );
        }
		for ( auto q : { site.halfWidth, site.depth, site.baseZ, site.rung, yaw, low, lowRate, landingSpeed,
						 startYaw, across, sideGoal, speedIn, speedOut, depth, downSpeed, lengthCm } )
			add( q );
		for ( int q : { age, length, rung, stepDir, lockTicks, sinkTicks, settleTicks } )
			add( q );
		add( use );
		add( sequence );
		add( pendingFoot );
		add( speedLimit );
		add( takeoffFoot );
		add( releaseTick );
		add( swingTick );
		add( anchorValid );
		add( launchTravel );
		add( departure );
		vector( anchor );
		add( entered );
		add( landed );
		add( launched );
		add( released );
		add( forced );
		vector( position );
		vector( velocity );
		vector( start );
		vector( finish );
		auto sample = [&]( const Shape& s ) {
			vector( s.shift );
			vector( s.seat );
			vector( s.spine );
			vector( s.chest );
			vector( s.gaze );
			vector( s.counter );
			add( s.weight );
			add( s.pole );
			add( s.bank );
			if ( s.releaseSteps )
				add( s.releaseSteps );
			for ( int i = 0; i < 2; ++i ) {
				for ( auto& q : { s.hand[i], s.foot[i] } ) {
					vector( q.at );
					add( q.weight );
					add( q.load );
				}
				add( s.aperture[i] );
				add( s.roll[i] );
				add( s.passage[i] );
				add( s.clearance[i].x );
				add( s.clearance[i].y );
				add( s.toe[i] );
			}
		};
		sample( pose );
		sample( previous );
	}

	// Return true exactly on ticks that commit a traversal root. Free
	// crouch keeps normal collision, steering and stance ownership.
	bool step( const auto& city, const auto& cast, const Request& q, const Motion& m, Clearance fit ) {
		const auto& profile = fit.profile;
		if ( !awake( q.intent, q.jump ) )
			return false;
		edge = {};
		edge.from = edge.to = phase;
		const auto oldHands = loaded( pose.hand );
		auto oldFeet = bearingFeet( profile );
		entered = launched = landed = false;
		landingSpeed = 0;
		if ( lockTicks > 0 )
			--lockTicks;
		if ( settleTicks ) {
			--settleTicks;
			if ( settleTicks ) {
				const float t = 1.f - float( settleTicks ) / ticks( m.runoutBlendSeconds );
				const float give = depth * hold( t, 0, .29f, .34f, 1 );
				pose = previous;
				pose.weight = 1 - ramp( t, .12f, 1 );
				pose.shift += V3{ -2 * give, leadingFoot() ? 1.1f * give : -1.1f * give, -8.5f * give };
				pose.seat.x -= 3.5f * give;
				pose.spine.x -= 4.f * give;
				pose.chest.x -= 8.5f * give;
				pose.gaze.x += 6.f * ramp( t, .19f, .88f );
			} else
				pose = previous = {};
		}
		const bool lower = q.intent.down( ActionKey::Crouch ) || q.intent.tap( ActionKey::Crouch );
		const bool reach = q.intent.down( ActionKey::Traverse ) || q.intent.tap( ActionKey::Traverse );
		if ( !reach || q.intent.tap( ActionKey::Traverse ) )
			released = true;
		if ( !engaged() ) {
			// Preserve a brief edge captured between two ticks. Once lowering
			// starts, complete the load even if X is already up. A continuous
			// hold stays low, a release yields back without toggling.
			if ( !q.grounded || !q.allow || q.interrupt )
				sinkTicks = 0;
			else if ( q.intent.tap( ActionKey::Crouch ) && low < .3f )
				sinkTicks = ticks( m.minimumSinkSeconds );
			const auto priorLow = low;
			settleLow( city, q, m, fit, ( lower || sinkTicks > 0 ) && !q.interrupt );
			edge.lower = priorLow == 0 && low > 0;
			edge.rise = priorLow > 0 && low == 0;
			if ( sinkTicks > 0 )
				--sinkTicks;
			const unsigned reserved = pendingFoot;
			pendingFoot = 0;
			speedLimit = 0;
			if ( reserved && ( !q.run.active() || !q.grounded || lower || !present( city ) ) )
				return false;
			if ( lockTicks || q.interrupt || low > .02f || ( !reach && !q.jump && !reserved ) ||
				 !( ( q.grounded && q.allow ) || ( q.airborne && reach ) ) )
				return false;
			if ( !released && !q.jump && !reserved )
				return false;
			// Commit only a route which passed all occupancy tests.
			auto attempt = *this;
			if ( !attempt.select( city, cast, q, reach, m, fit, reserved ) )
				return false;
			if ( attempt.waitingForFoot() ) {
				// The gait still integrates the ordinary goal. Revalidate
				// the same support before transferring any root or effort.
				site = attempt.site;
				siteSlot = attempt.siteSlot;
				pendingFoot = attempt.pendingFoot;
				speedLimit = attempt.speedLimit;
				return false;
			}
			*this = attempt;
			oldFeet = vaulting() ? uint8_t( departure ) : reorienting() ? uint8_t( q.stance ) : 0;
			entered = true;
		} else if ( !present( city ) ) {
			// Relocation clears state explicitly in the rig. Never carry
			// an absent handle across a missing support or generation.
			throw LostSupport{};
		}

		const bool loss = q.interrupt || ( use & q.freeHands ) != use ||
						  ( ( use & 1 ) && q.hand[0] < profile.minGripHoldCapacity ) ||
						  ( ( use & 2 ) && q.hand[1] < profile.minGripHoldCapacity );
		const float forward = simd_dot( q.wish, site.forward );
		const float side = simd_dot( q.wish, site.right() );
		if ( phase == Phase::Hang || phase == Phase::OnRungs || phase == Phase::Cross ||
			 phase == Phase::Climb || phase == Phase::Catch || phase == Phase::Mount ) {
			// A downward release is deliberate. A low capacity grip can
			// maintain a rest before it can initiate another pull.
			if ( loss || q.intent.tap( ActionKey::Crouch ) )
				fall();
		} else if ( loss && ( mantling() || reorienting() ) )
			forced = true;
		if ( phase == Phase::Hang ) {
			if ( ( q.jump || ( reach && forward > .32f ) ) && !forced && canHaul( q, profile ) &&
				 ( q.jump || age >= ticks( m.hangHoldSeconds ) ) && vacant( fit, city, cast, top( across ) ) ) {
				begin( Phase::Pull, m.pullSeconds / vigour( q ), top( across ) );
			} else if ( std::abs( side ) > .18f && ( !reach || forward < .32f ) && canHaul( q, profile ) ) {
				const float bound = site.halfWidth - 48.f;
				float to = std::clamp(
					across + std::copysign( m.shimmyReachCm + m.shimmyExtraCm * std::abs( side ), side ),
					-bound, bound );
				if ( std::abs( to - across ) > 4 && vacant( fit, city, cast, hang( to ), 23 ) &&
					 simd_distance( city.collide( position, cast.collide( position, hang( to ), 23 ), 23 ),
									hang( to ) ) < .125f ) {
					sideGoal = to;
					stepDir = to > across ? 1 : -1;
					begin( Phase::Cross, m.shimmySeconds / vigour( q ), hang( to ) );
				}
			}
		} else if ( phase == Phase::OnRungs ) {
			if ( q.jump )
				fall();
			else if ( reach && std::abs( forward ) > .24f && canHaul( q, profile ) ) {
				stepDir = forward > 0 ? 1 : -1;
				if ( stepDir > 0 && rung >= lastRung() ) {
					if ( vacant( fit, city, cast, top( 0 ) ) )
						begin( Phase::Over, m.ladderOverSeconds / vigour( q ), top( 0 ) );
				} else if ( stepDir < 0 && rung == 0 ) {
					V3 exit = base( -61.f, 0 );
					if ( vacant( fit, city, cast, exit ) )
						begin( Phase::Leave, m.ladderLeaveSeconds, exit );
				} else {
					auto goal = berth( rung + stepDir );
					if ( vacant( fit, city, cast, goal, 19.f ) )
						begin( Phase::Climb,
							   ( m.ladderStepSeconds + m.ladderEaseSeconds * ( 1 - std::abs( forward ) ) ) /
								   vigour( q ),
							   goal );
				}
			}
		}

		if ( !length )
			age = std::min( 1200, age + 1 );
		else
			age = std::min( age + 1, length );
		const auto was = position;
		const float u = fraction();
		updateRoot( u, m, profile );
		velocity = ( position - was ) / dt;
		pose = project( u, m, profile );
		if ( vaulting() )
			launched = age == releaseTick + 1;
		if ( length && age == length )
			complete( q, m, profile );
		edge.to = phase;
		const auto hands = loaded( pose.hand );
		// Passing existing support to the next controller does not
		// take either boot off the ground.
		const bool collected = edge.from == Phase::Receive && phase == Phase::Free && site.form == Form::Cap;
		const auto feet = collected ? oldFeet : bearingFeet( profile );
		edge.grip = hands & ~oldHands;
		edge.letGo = oldHands & ~hands;
		edge.plant = feet & ~oldFeet;
		edge.lift = oldFeet & ~feet;
		if ( runout() )
			edge.plant |= uint8_t( 1u << leadingFoot() );
		return true;
	}

private:
	// Only the solver writes the in-progress edge. A returned Changes
	// owns its values even after the next command is committed.
	struct Pending {
		Phase from = Phase::Free, to = Phase::Free;
		uint8_t grip = 0, letGo = 0, plant = 0, lift = 0;
		bool drop = false, lower = false, rise = false;
	} edge{};
	// Fast path for an unchanged streaming window. The index is only
	// a lookup hint. Identity and replay are determined by the surface.
	size_t siteSlot = 0;
	static uint8_t loaded( const Limb ( &limbs )[2] ) {
		uint8_t mask = 0;
		for ( int i = 0; i < 2; ++i )
			if ( limbs[i].load > .01f && limbs[i].weight >= .999f )
				mask |= uint8_t( 1u << i );
		return mask;
	}
	static int ticks( float seconds ) { return std::max( 1, int( std::round( seconds / SimulationTick ) ) ); }
	static constexpr float dt = SimulationTick;
	static constexpr float gravity = physics::gravityCmS2;
	int age = 0, length = 0, rung = 0, stepDir = 0, lockTicks = 0, sinkTicks = 0, settleTicks = 0;
	unsigned use = 0, sequence = 0;
	unsigned pendingFoot = 0, takeoffFoot = 0;
	float speedLimit = 0;
	bool anchorValid = false;
// The ground and air intervals share the same fixed simulation clock.
// At zero speed the leg opposite the planted hand leaves first. Once
// running, the already planted foot owns this decision instead.
int releaseTick = 0;
unsigned departure = 0;
float launchTravel = 0;

float vaultPhase() const {
	return age <= releaseTick ? float( age - releaseTick ) / float( releaseTick )
							  : float( age - releaseTick ) / float( length - releaseTick );
}
int liftoff( int i ) const {
	if ( ( departure & (1u << i) ) == 0 )
		return 0;
	return ( takeoffFoot & (1u << i) ) ? releaseTick : swingTick;
}
int swingTick = 0;
float railPlacement( const Profile& profile ) const {
	// Quantize once to a simulation sample. Both the shape and its
	// support event consume the same instant, even on a short catch.
	return float( std::max( 1, int( std::round( length * profile.vaultCatchFraction ) ) ) ) / length;
}
uint8_t bearingFeet( const Profile& profile ) const {
	if ( brakingAtRail() )
		return fraction() >= railPlacement( profile ) ? uint8_t( 3 ) : uint8_t( 1u << leadingFoot() );
	if ( !vaulting() )
		return loaded( pose.foot );
	uint8_t result = 0;
	for ( int i : { 0, 1 } )
		if ( ( departure & (1u << i) ) && age <= liftoff( i ) )
			result |= uint8_t( 1u << i );
	return result;
}
void enterRail( const Request& q, const Motion& m, const Profile& profile, float seconds, float timeLeft ) {
	const bool running = q.run.active();
	const int budget = ticks( seconds );
	if ( running ) {
		departure = takeoffFoot;
		releaseTick = std::clamp( ticks( timeLeft * m.vaultLoadingShare ), 1,
								  std::max(1, int( std::round( budget * .082f ) )) );
		launchTravel = speedIn * dt * releaseTick;
		length = std::max( budget, releaseTick + 1 );
	} else {
		// A walk can arrive on a single stance. Do not plant its
		// lifted foot just because a new action has taken the root.
		departure = q.stance;
		takeoffFoot = departure == 3u ? ( use == 2u ? 2u : 1u ) : departure;
		const float pace = sat( speedIn / m.vaultBaseSpeedCmS );
		const float room = std::max( 0.f, -site.along( start ) - m.vaultLaunchClearanceCm );
		releaseTick = ticks( profile.vaultGatherSeconds * (1.f - .65f * pace) );
		if ( speedIn > 0 )
			releaseTick = std::min( releaseTick, std::max( 1, int( room / (dt * speedIn) ) ) );
		launchTravel = std::min( room, std::lerp( profile.vaultTakeoffCm,
											 speedIn * dt * releaseTick, pace ) );
		// The timer from the graph is a ceiling for unsupported travel,
		// not permission to levitate for a full approach from rest.
		const float flight = 2.f * std::sqrt( 2.f * profile.vaultApexRiseCm / gravity );
		length = releaseTick + ticks( std::min( seconds, flight + profile.vaultTransferSeconds ) );
	}
	swingTick = std::min( releaseTick, int( std::round( profile.vaultFreeFootLift * releaseTick ) ) );
	anchorValid = running;
}

void crossRail( const Profile& profile ) {
	const float air = vaultPhase();
	const float dtFloor = float( releaseTick ) * dt;
	const float dtFlight = float( length - releaseTick ) * dt;
	const float mean = launchTravel / dtFloor;
	// Cubic loading, then a continuous velocity at the last stance.
	// Limit tangents by the measured distance at very close starts.
	const float entry = std::min( speedIn, 2.f * mean );
	const float run = lengthCm - launchTravel;
	const float departureSpeed = std::min( 3.f * mean - entry,
		std::max( speedIn, run / dtFlight ) );
	auto distance = []( float u, float total, float a, float b ) {
		return u * (a + u * (3.f*total - 2.f*a - b + u * (a+b-2.f*total)));
	};
	const float x = air <= 0 ? distance( 1.f + air, launchTravel, entry*dtFloor, departureSpeed*dtFloor )
		: launchTravel + distance( air, run, departureSpeed*dtFlight, speedOut*dtFlight );
	position = start + simd_make_float3( site.forward*x, 0.f );
	position.z += profile.vaultApexRiseCm * bell( air );
}
	V3 anchor{};
	bool released = true, forced = false;
	float startYaw = 0, across = 0, sideGoal = 0, speedIn = 0, speedOut = 0, depth = 0, downSpeed = 0,
		  lengthCm = 0;
	V3 start{}, finish{};
    StepTurn deck{};
    float doubleSupport = 0.f;
    Shape pose{}, previous{};
	static float sat( float x ) { return std::clamp( x, 0.f, 1.f ); }
	static float ramp( float x, float a, float b ) {
		float u = sat( ( x - a ) / ( b - a ) );
		return u * u * u * ( 10.f + u * ( -15.f + 6.f * u ) );
	}
	static float hold( float x, float a, float b, float c, float d ) {
		return ramp( x, a, b ) * ( 1.f - ramp( x, c, d ) );
	}
	static float bell( float x ) {
		float q = sat( x );
		return 4.f * q * ( 1.f - q );
	}
	static float sideOf( int i ) { return i ? 1.f : -1.f; }
	static float vigour( const Request& q ) {
		return .63f + .37f * std::min( { q.legs, q.hand[0], q.hand[1] } );
	}
	static bool canHaul( const Request& q, const Profile& profile ) {
		return q.legs >= profile.minHaulLegCapacity && ( q.freeHands & 3u ) == 3u &&
			   std::min( q.hand[0], q.hand[1] ) >= profile.minHaulHandCapacity;
	}
	static bool vacant( Clearance fit, const auto& world, const auto& cast, V3 feet ) {
		return vacant( fit, world, cast, feet, fit.radius );
	}
	static bool vacant( Clearance fit, const auto& world, const auto& cast, V3 feet, float radius ) {
		return world.room( feet, radius, fit.profile.standingHeightCm ) &&
			   simd_distance( cast.collide( feet, feet, radius ), feet ) < .125f;
	}
	V3 base( float along, float lane ) const { return site.point( along, lane, site.baseZ - site.origin.z ); }
	V3 hang( float lane ) const { return site.point( -28.f, lane, -168.f ); }
	V3 top( float lane ) const {
		return site.point( 51.f + ( site.form == Form::Ladder ? site.depth : 0.f ), lane );
	}
	int lastRung() const { return int( std::round( ( site.origin.z - site.baseZ ) / site.rung ) ) - 3; }
	V3 berth( int k ) const { return base( -39.f, 0 ) + V3{ 0, 0, k * site.rung }; }
	bool present( const auto& city ) {
		auto same = [&]( const TravelSurface& s ) {
			return s.id == site.id && s.form == site.form && simd_all( s.origin == site.origin ) &&
				   simd_all( s.forward == site.forward ) && s.halfWidth == site.halfWidth &&
				   s.depth == site.depth && s.baseZ == site.baseZ && s.rung == site.rung &&
				   s.brace.projection == site.brace.projection && s.brace.high == site.brace.high &&
				   s.brace.low == site.brace.low;
		};
		const auto& sites = city.supports();
		if ( siteSlot < sites.size() && same( sites[siteSlot] ) )
			return true;
		for ( size_t i = 0; i < sites.size(); ++i )
			if ( same( sites[i] ) ) {
				siteSlot = i;
				return true;
			}
		return false;
	}
	void settleLow( const auto& city, const Request& q, const Motion& m, Clearance fit, bool desire ) {
		const auto& profile = fit.profile;
		if ( !desire && !low && !lowRate )
			return;
		const float cap = city.ceiling( q.old, fit.radius ) - q.old.z;
		const float must = std::sqrt( sat( ( profile.standingHeightCm - cap ) / profile.crouchDropCm ) );
		const float target = desire && q.allow && q.grounded ? 1.f : must;
		// Analytic damped step. Reversal retains velocity and position.
		const float w = target > low ? m.lowerPerSecond : m.risePerSecond;
		const auto c = ::engine::graph::springMatrixExp( dt, w, 1.f );
		const float x = low - target;
		low = std::max( must, sat( target + x * c.p0 + lowRate * c.p1 ) );
		lowRate = x * c.v0 + lowRate * c.v1;
		if ( std::abs( low - target ) < profile.lowSettleEps && std::abs( lowRate ) < profile.lowRateSettleEps ) {
			low = target;
			lowRate = 0;
		}
	}
	void begin( Phase next, float seconds, V3 destination ) {
		phase = next;
		age = 0;
		start = position;
		startYaw = yaw;
		finish = destination;
		length = seconds <= 0.f ? 0 : ticks( seconds );
	}
	bool select( const auto& city, const auto& cast, const Request& q, bool reach, const Motion& m, Clearance fit,
				 unsigned reserved ) {
		const auto& profile = fit.profile;
		const V2 face = { cosf( q.yaw ), sinf( q.yaw ) };
		const float speed = simd_length( q.velocity.xy );
		const float wish = simd_length( q.wish );
		const V2 dir = wish > .18f ? q.wish / wish : face;
		const TravelSurface* best = nullptr;
		float bestDistance = profile.maxSearchDistanceCm + 1.f;
		bool descending = false;
		const auto& sites = city.supports();
		const float normalReach =
			std::clamp( 64.f + .18f * speed, profile.normalReachMinCm, profile.normalReachMaxCm );
		const float search =
			( reserved || ( reach && !q.jump ) ) && q.run.active()
				? std::min( profile.maxSearchDistanceCm,
							normalReach + speed * ( 1 - q.run.through ) * q.run.stepSeconds + 10.f )
				: normalReach;
		const size_t first = reserved ? siteSlot : 0, end = reserved ? siteSlot + 1 : sites.size();
		for ( size_t index = first; index < end; ++index ) {
			const auto& s = sites[index];
			const auto offset = s.origin - q.old;
			if ( std::abs( offset.x ) > s.halfWidth + std::max( 165.f, search ) ||
				 std::abs( offset.y ) > s.halfWidth + std::max( 165.f, search ) || !s.valid() )
				continue;
			const float x = s.along( q.old ), y = std::abs( s.across( q.old ) );
			const bool down = x > 0 && std::abs( offset.z ) < 1.f && s.form != Form::Cap;
			const float sign = down ? -1.f : 1.f;
			if ( simd_dot( s.forward, dir ) * sign < .53f || simd_dot( s.forward, face ) * sign < .47f ||
				 ( speed > 95 && simd_dot( q.velocity.xy, s.forward ) * sign < .39f * speed ) )
				continue;
			if ( !down && x >= -15 )
				continue;
			if ( s.form == Form::Cap ) {
				if ( !q.grounded || ( q.freeHands & 3u ) == 0 || q.legs < profile.minVaultCapacity ||
					 std::abs( q.old.z - s.baseZ ) > .8f || offset.z < 52 || offset.z > 99 || s.depth > 50 ||
					 y > s.halfWidth - 52 || -x > search )
					continue;
			} else if ( !reach || !canHaul( q, profile ) || std::abs( x ) > ( down ? 85.f : 80.f ) ) {
				continue;
			} else if ( s.form == Form::Ladder ) {
				if ( y > s.halfWidth - 10.f || s.halfWidth < 30.f || !q.grounded ||
					 ( !down && std::abs( s.baseZ - q.old.z ) > 1.f ) || s.depth > 25.f || s.rung < 24.f ||
					 s.rung > 34.f || s.origin.z - s.baseZ < 5.f * s.rung )
					continue;
			} else if ( y > s.halfWidth - 48 || s.depth < 96 || s.origin.z - s.baseZ < 173 ||
						( !down &&
						  ( offset.z < 136 || offset.z > ( q.airborne ? 187 : 193 + 22 * q.legs ) ) ) ||
						( q.airborne && ( down || std::abs( x ) > 45 || q.velocity.z < -235.f ) ) )
				continue;
			float score = std::abs( x ) + ( s.form == Form::Ladder ? y : 0 );
			if ( score < bestDistance ) {
				bestDistance = score;
				best = &s;
				descending = down;
			}
		}
		if ( !best )
			return false;
		siteSlot = size_t( best - sites.data() );
		site = *best;
		across = site.form == Form::Ladder ? 0.f : site.across( q.old );
		forced = false;
		takeoffFoot = 0;
		anchorValid = false;
		departure = 0;
		releaseTick = swingTick = 0;
		launchTravel = 0;
		anchor = {};
		settleTicks = 0;
		use = 3;
		position = q.old;
		yaw = q.yaw;
		start = finish = q.old;
		speedIn = std::max( 0.f, simd_dot( q.velocity.xy, site.forward ) );
		speedOut = downSpeed = depth = lengthCm = 0;
		rung = stepDir = 0;
		pose = previous = {};
		const float x = site.along( q.old );
		if ( site.form == Form::Cap ) {
			const float side = simd_dot( q.wish, site.right() );
			if ( !q.stance || ( q.stance & ~3u ) )
				return false;
			unsigned available = q.freeHands & 3u;
			for ( int i = 0; i < 2; ++i )
				if ( q.hand[i] < profile.minVaultCapacity )
					available &= ~( 1u << i );
			if ( !available )
				return false;
			// Leading hand lies opposite the free side. On a straight,
			// unencumbered approach alternate the support occasionally.
			use = available != 3u										  ? available
				  : std::abs( side ) > .24f								  ? ( side > 0 ? 1u : 2u )
				  : ( !q.run.active() && -x < profile.vaultPairRoomCm ) ||
					  sequence % m.vaultRotationLength == m.vaultPairIndex  ? 3u
				  : sequence % m.vaultRotationLength == m.vaultRightIndex ? 2u
																		  : 1u;
			const float exit = site.depth + m.vaultExitCm + m.vaultExtraExitCm * sat( speedIn / 500.f );
			const auto destination = base( exit, across );
			// The active copper cap can support the palm. A different
			// obstacle between take-off and the exit still vetoes the vault.
			V3 from = q.old, to = destination;
			from.z = to.z = site.origin.z + .25f;
			if ( !vacant( fit, city, cast, destination ) ||
				 std::abs( city.floor( destination ) - site.baseZ ) > .5f ||
				 !vacant( fit, city, cast, site.point( site.depth * .5f, across, 1 ), 26 ) ||
				 simd_distance( cast.collide( q.old, destination, fit.radius ), destination ) > .125f ||
				 simd_distance( city.collide( from, cast.collide( from, to, 26 ), 26 ), to ) > .125f )
				return false;
			float timeLeft = 0;
			if ( q.run.active() ) {
				const auto& run = q.run;
				const unsigned foot = 1u << run.side;
				const float room = -x;
				const float remaining = ( run.contactFraction - run.through ) * run.stepSeconds;
				const bool loaded = run.planted && remaining > dt;
				const bool now = loaded && room <= normalReach && ( !reserved || reserved == foot );
				if ( reserved == foot && !now )
					return false;
				// Reserve one stride at most. Reduce the requested goal only.
				// The regular stance motors own the actual deceleration.
				const float buffer = m.vaultLaunchClearanceCm, lead = m.vaultLaunchLeadSeconds;
				if ( room < buffer + lead * speedIn )
					return false;
				if ( !now ) {
					const float left = ( 1.f - run.through ) * run.stepSeconds;
					const float along = std::max( .53f, simd_dot( dir, site.forward ) );
					// Allow two fixed samples for entry quantization at the
					// current speed. Feedback uses the next measured stride.
					const float desired = ( room - buffer - 2.f * speedIn * dt ) / ( left + lead );
					if ( desired <= 0 )
						return false;
					speedLimit = desired / along;
					pendingFoot = 1u << ( 1 - run.side );
					return true;
				}
				takeoffFoot = foot;
				timeLeft = remaining;
				anchor = run.ankle;
			}
			lengthCm = exit - x;
			const auto flight = graph::VaultFlight::evaluate(
				{ lengthCm, speedIn, q.legs, m.vaultBaseSpeedCmS, m.vaultApproachGain, m.vaultFastSeconds,
				  m.vaultSlowSeconds, m.vaultSpeedCarry, m.vaultMinimumExitCmS } );
			speedOut = flight.exitCmS;
			const auto runout = destination + simd_make_float3( site.forward * ( speedOut * .14f ), 0 );
			if ( !vacant( fit, city, cast, runout ) || std::abs( city.floor( runout ) - site.baseZ ) > .5f ||
				 simd_distance( city.collide( destination, cast.collide( destination, runout, fit.radius ), fit.radius ),
								runout ) > .125f )
				speedOut = 0;
			begin( Phase::Vault, flight.seconds, destination );
			enterRail( q, m, profile, flight.seconds, timeLeft );
			++sequence;
		} else {
			const bool ladder = site.form == Form::Ladder;
			auto lowPoint = ladder ? berth( 0 ) : hang( across );
			auto landing = top( across );
			if ( !vacant( fit, city, cast, landing ) || !vacant( fit, city, cast, lowPoint, ladder ? 20 : 23 ) ||
				 std::abs( city.floor( landing ) - landing.z ) > .25f )
				return false;
			if ( descending ) {
				rung = ladder ? lastRung() : 0;
                if ( q.stance < 1u || q.stance > 3u )
                    return false;
                const float towards = atan2f( site.forward.y, site.forward.x );
                deck = StepTurn::plan( towards - q.yaw, profile.deckSectorDeg * (float(M_PI)/180.f), q.stance );
                doubleSupport = profile.deckDoubleSupport;
                begin( Phase::DeckTurn, float(deck.steps()) * profile.deckTransferSeconds / vigour(q), position );
			} else if ( ladder ) {
				begin( Phase::Mount, m.ladderMountSeconds / vigour( q ), lowPoint );
			} else {
				const float reachHeight = site.origin.z - q.old.z;
				depth = q.airborne ? 0 : 19.f + .44f * std::max( 0.f, reachHeight - 178.f );
				launched = !q.airborne;
				begin( Phase::Catch, ( q.airborne ? m.airCatchSeconds : m.catchSeconds ) / vigour( q ),
					   lowPoint );
			}
		}
		released = false;
		return true;
	}

	void fall() {
		edge.drop = true;
		previous = pose;
		downSpeed = std::min( velocity.z, -12.f );
		const float height = std::max( 0.f, position.z - site.baseZ );
		const float duration =
			( downSpeed + std::sqrt( downSpeed * downSpeed + 2.f * gravity * height ) ) / gravity;
		const float outside = site.along( position ) - std::min( 20.f, duration * 85.f );
		begin( Phase::Fall, duration, base( outside, site.across( position ) ) );
		length = std::max( 1, length );
	}
	void complete( const Request& q, const Motion& m, const Profile& profile ) {
		switch ( phase ) {
            case Phase::DeckTurn: {
                if ( forced || q.interrupt || !canHaul(q,profile) ) {
                    phase = Phase::Free;
                    age = length = 0;
                    break;
                }
                const bool rail = site.form == Form::Ladder;
                begin( rail ? Phase::Board : Phase::Lower,
                    (rail ? m.ladderBoardSeconds : m.lowerFromDeckSeconds) / vigour(q),
                    rail ? berth(rung) : hang(across) );
                break;
            }
			case Phase::Lower:
			case Phase::Catch:
			case Phase::Cross:
				if ( phase == Phase::Cross )
					across = sideGoal;
				begin( Phase::Hang, 0, position );
				if ( forced )
					fall();
				break;
			case Phase::Mount:
			case Phase::Board:
			case Phase::Climb:
				if ( phase == Phase::Climb )
					rung += stepDir;
				begin( Phase::OnRungs, 0, position );
				if ( forced )
					fall();
				break;
			case Phase::Fall:
			case Phase::Vault:
				landed = true;
				landingSpeed = phase == Phase::Fall ? std::abs( downSpeed ) + gravity * length * dt
													: std::sqrt( 2 * gravity * profile.vaultApexRiseCm );
				previous = pose;
				depth = std::clamp( landingSpeed / profile.landingSpeedNormCmps, .24f, 1.4f );
				speedIn = phase == Phase::Vault ? speedOut : 0;
				speedOut = 0;
				// Release the moving root at touchdown. A sprint with no
				// remaining input must still brake through its planted leg.
				if ( speedIn > profile.runoutSprintThresholdCmps ||
					 ( speedIn > 0 && simd_dot( q.wish, site.forward ) > .35f && !q.interrupt ) ) {
					phase = Phase::Free;
					velocity = simd_make_float3( site.forward * speedIn, 0 );
					settleTicks = ticks( m.runoutBlendSeconds );
					lockTicks = ticks( m.landingRecoverySeconds );
					age = length = 0;
					for ( int i = 0; i < 2; i++ )
						pose.foot[i] = {};
					previous = pose;
					break;
				}
				begin( Phase::Receive, site.form == Form::Cap
											  ? profile.vaultAbsorbSeconds * ( .8f + .24f * depth )
											  : .35f + .105f * depth,
					   position + simd_make_float3( site.forward * ( speedIn * .14f ), 0 ) );
				break;
			default:
				if ( phase == Phase::Leave || phase == Phase::Over || phase == Phase::Pull )
					lockTicks = ticks( m.deckRecoverySeconds );
				if ( phase == Phase::Receive )
					lockTicks = ticks( m.landingRecoverySeconds );
				phase = Phase::Free;
				pose = previous = {};
				age = length = 0;
				velocity = {};
				break;
		}
	}
	void updateRoot( float u, const Motion& m, const Profile& profile ) {
		const float normal = atan2f( site.forward.y, site.forward.x );
		float turn = std::remainder( normal - startYaw, 2.f * float( M_PI ) );
		const bool down = phase == Phase::Lower || phase == Phase::Board;
        yaw = reorienting() ? startYaw + deckSample().pelvisRad : startYaw + turn * ramp( u, 0, .42f );
		const auto travel = [&]( float h, float v ) {
			V3 p = start + h * ( finish - start );
			p.z = start.z + v * ( finish.z - start.z );
			return p;
		};
		const float time = length * dt;
		switch ( phase ) {
			case Phase::Vault:
				crossRail( profile );
				break;
			case Phase::Catch:
				position = travel( ramp( u, 0, .78f ), ramp( u, depth > 0 ? .21f : 0.f, .76f ) );
				position.z += depth * hold( u, .21f, .61f, .65f, 1.f );
				break;
			case Phase::Cross:
				position = travel( ramp( u, .08f, .91f ), u );
				position.z += 3.2f * hold( u, 0, .42f, .55f, 1 );
				break;
			case Phase::Pull:
			case Phase::Lower:
			case Phase::Over:
			case Phase::Board: {
				const float t = down ? 1 - u : u;
				const bool ladder = site.form == Form::Ladder;
				const auto high = down ? start : finish, below = down ? finish : start;
				const float progress = ladder ? ramp( t, .245f, .84f ) : ramp( t, .36f, .84f );
				position = below + ( high - below ) * progress;
				position.z = below.z + ( high.z - below.z ) * ramp( t, .04f, .90f );
				break;
			}
			case Phase::Mount:
			case Phase::Leave:
				position = travel( ramp( u, 0, 1 ), 0 );
				break;
			case Phase::Climb:
				position = travel( u, stepDir > 0 ? ramp( u, .48f, .96f ) : ramp( u, .04f, .52f ) );
				position.xy +=
					site.right() * ( stepDir * ( rung % 2 ? -m.ladderSwayCm : m.ladderSwayCm ) * bell( u ) );
				break;
			case Phase::Receive:
				position = travel( 1 - ( 1 - u ) * ( 1 - u ) * ( 1 - u ), 0 );
				break;
			case Phase::Fall:
				position = travel( ramp( u, 0, 1 ), 0 );
				position.z =
					std::max( finish.z, start.z + downSpeed * u * time - .5f * gravity * u * u * time * time );
				break;
			default:
				position = finish;
				break;
		}
		if ( length && age == length )
			position = finish;
	}
#include "Game/Characters/Locomotion/TraversalShape.inl"
};
} // namespace orra
