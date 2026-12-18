#pragma once
#include "Engine/Core/Config.hpp"
#include <algorithm>
#include <array>
#include <functional>

namespace game::orra::characters::locomotion {
// Normalized load [-1,0], physical flight [0,1], supported recovery [1,2].
// Arm keys are forward swing, abduction and elbow flexion in degrees.
// Back keys carry pelvis, lumbar and sternum pitch. Ankle keys specify
// travel and rise in cm, then shoe pitch. Installed heel and toe stations
// own both endpoints. The bound has a distinct late trailing leg.
struct JumpPhraseConfig {
	float tension = 0.27f;
	float standingCatchCm = 13.8f;
	float runningCatchCm = 6.8f;
	float boundCatchCm = 13.0f;
	float standingLoadCm = 16.5f;
	float runningLoadCm = 5.5f;
	float boundLoadCm = 10.5f;
	float standingPush = 0.39f;
	float runningPush = 0.58f;
	float boundPush = 0.58f;
	float standingBrake = 0.139f;
	float runningBrake = 0.081f;
	float take = 0.54f;
	float give = 0.24f;
	float lag = 0.017f;
	float armRatePerSecond = 24.0f;
	float widthCm = 10.1f;
    float landingWidthCm = 10.f;
    std::array<float, 2> firstCm{16.f,26.f};
    std::array<float, 2> followCm{7.f,19.f};
    double landingDistance( bool first, double run ) const {
        const auto& leg = first ? firstCm : followCm;
        return std::lerp( double( leg.front() ), double( leg.back() ), run ) * (first ? 1. : -1.);
    }
	float splayDeg = 5.6f;
	float thoraxYaw = 11.0f;
	float lookDown = 6.5f;
	float restFore = 5.3f;
	float moveFore = 3.4f;
	float moveSide = 2.5f;
	float catchDrop = 4.45f;
	float clavicle = 4.2f;
	float lateralSpread = 14.0f;
	std::array<float, 13> phase{ -1.0f, -0.67f, -0.41f, -0.21f, 0.0f, 0.22f, 0.46f, 0.67f, 0.85f, 1.0f, 1.24f, 1.57f, 2.0f };
	std::array<float, 7> flight{ 0.0f, 0.14f, 0.31f, 0.51f, 0.68f, 0.84f, 1.0f };
	std::array<float, 39> releaseArmDeg{ 0.0f, 5.0f, 16.0f, -10.0f, 15.0f, 31.0f, -4.0f, 18.0f, 24.0f, 34.0f, 18.0f, 21.0f, 58.0f, 22.0f, 28.0f, 61.0f, 28.0f, 25.0f, 44.0f, 33.0f, 21.0f, 25.0f, 38.0f, 20.0f, 13.0f, 34.0f, 20.0f, 21.0f, 28.0f, 27.0f, 37.0f, 25.0f, 33.0f, 13.0f, 11.0f, 19.0f, 0.0f, 6.0f, 15.0f };
	std::array<float, 39> balanceArmDeg{ 1.0f, 4.0f, 14.0f, -15.0f, 11.0f, 19.0f, -9.0f, 17.0f, 18.0f, 21.0f, 26.0f, 17.0f, 43.0f, 34.0f, 21.0f, 47.0f, 46.0f, 26.0f, 28.0f, 53.0f, 20.0f, 14.0f, 48.0f, 18.0f, 8.0f, 41.0f, 16.0f, 17.0f, 34.0f, 21.0f, 28.0f, 31.0f, 23.0f, 15.0f, 21.0f, 17.0f, 0.0f, 5.0f, 14.0f };
	std::array<float, 39> driveArmDeg{ 4.0f, 10.0f, 30.0f, 14.0f, 18.0f, 47.0f, 30.0f, 20.0f, 58.0f, 54.0f, 16.0f, 56.0f, 75.0f, 11.0f, 51.0f, 72.0f, 17.0f, 44.0f, 49.0f, 31.0f, 35.0f, 26.0f, 42.0f, 28.0f, 6.0f, 29.0f, 34.0f, -2.0f, 22.0f, 33.0f, 11.0f, 17.0f, 32.0f, 10.0f, 11.0f, 26.0f, 5.0f, 12.0f, 27.0f };
	std::array<float, 39> trailingArmDeg{ 1.0f, 7.0f, 31.0f, -10.0f, 18.0f, 34.0f, -18.0f, 27.0f, 31.0f, -23.0f, 34.0f, 31.0f, -24.0f, 44.0f, 27.0f, -19.0f, 52.0f, 24.0f, -3.0f, 54.0f, 25.0f, 21.0f, 43.0f, 31.0f, 39.0f, 26.0f, 39.0f, 44.0f, 21.0f, 44.0f, 46.0f, 18.0f, 47.0f, 22.0f, 13.0f, 37.0f, 8.0f, 10.0f, 25.0f };
	std::array<float, 39> boundDriveArmDeg{ 2.0f, 9.0f, 36.0f, 11.0f, 14.0f, 54.0f, 18.0f, 17.0f, 61.0f, 45.0f, 16.0f, 57.0f, 67.0f, 12.0f, 55.0f, 75.0f, 17.0f, 46.0f, 63.0f, 29.0f, 33.0f, 40.0f, 38.0f, 23.0f, 24.0f, 41.0f, 20.0f, 18.0f, 34.0f, 25.0f, 26.0f, 28.0f, 30.0f, 12.0f, 18.0f, 24.0f, 3.0f, 9.0f, 21.0f };
	std::array<float, 39> boundTrailingArmDeg{ -5.0f, 9.0f, 28.0f, -16.0f, 18.0f, 39.0f, -24.0f, 29.0f, 29.0f, -23.0f, 37.0f, 21.0f, -22.0f, 41.0f, 22.0f, -12.0f, 48.0f, 28.0f, 19.0f, 51.0f, 30.0f, 41.0f, 42.0f, 26.0f, 39.0f, 37.0f, 20.0f, 29.0f, 32.0f, 22.0f, 21.0f, 26.0f, 24.0f, 12.0f, 15.0f, 19.0f, 3.0f, 9.0f, 21.0f };
	std::array<float, 39> riseBackDeg{ 0.0f, 0.0f, 0.0f, -4.0f, -3.0f, -10.0f, -11.0f, -8.0f, -25.0f, -7.0f, -4.0f, -15.0f, -1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 4.0f, 4.0f, 2.0f, -1.0f, 2.0f, 0.0f, -5.0f, -2.0f, -2.0f, -10.0f, -4.0f, -4.0f, -14.0f, -10.0f, -8.0f, -28.0f, -5.0f, -3.0f, -13.0f, 0.0f, 0.0f, 0.0f };
	std::array<float, 39> travelBackDeg{ -3.0f, -3.0f, -9.0f, -6.0f, -5.0f, -14.0f, -10.0f, -6.0f, -22.0f, -7.0f, -4.0f, -17.0f, -3.0f, -3.0f, -10.0f, 0.0f, -5.0f, -13.0f, 6.0f, -6.0f, -19.0f, 5.0f, -8.0f, -23.0f, 1.0f, -6.0f, -21.0f, -4.0f, -4.0f, -19.0f, -10.0f, -7.0f, -26.0f, -6.0f, -4.0f, -16.0f, -3.0f, -1.0f, -7.0f };
	std::array<float, 39> boundBackDeg{ -6.0f, -2.0f, -9.0f, -9.0f, -6.0f, -16.0f, -12.0f, -9.0f, -24.0f, -6.0f, -5.0f, -15.0f, -2.0f, -4.0f, -8.0f, 15.0f, -7.0f, -19.0f, 29.0f, -12.0f, -27.0f, 26.0f, -15.0f, -32.0f, 9.0f, -12.0f, -34.0f, -6.0f, -8.0f, -28.0f, -13.0f, -10.0f, -35.0f, -6.0f, -5.0f, -18.0f, -2.0f, -1.0f, -6.0f };
	std::array<float, 39> transfer{ 0.0f, 0.0f, 0.0f, 0.02f, 0.36f, 0.0f, 0.14f, 0.17f, 0.03f, 0.65f, -0.66f, 0.08f, 1.0f, -1.0f, 0.22f, 0.96f, -0.85f, 0.65f, 0.73f, -0.3f, 1.0f, 0.44f, 0.29f, 0.81f, 0.27f, 0.58f, 0.39f, 0.16f, 0.63f, 0.12f, 0.04f, 0.23f, 0.0f, 0.01f, 0.09f, 0.0f, 0.0f, 0.0f, 0.0f };
	std::array<float, 15> riseFirst{ 2.0f, 15.0f, -24.0f, -4.0f, 21.0f, -34.0f, -5.0f, 23.0f, -37.0f, -1.0f, 19.0f, -31.0f, 2.0f, 14.0f, -18.0f };
	std::array<float, 15> riseSecond{ 3.0f, 14.0f, -21.0f, -2.0f, 18.0f, -27.0f, -7.0f, 25.0f, -31.0f, -5.0f, 23.0f, -29.0f, 1.0f, 16.0f, -20.0f };
	std::array<float, 15> travelFirst{ 9.0f, 21.0f, -23.0f, 18.0f, 32.0f, -19.0f, 23.0f, 35.0f, -12.0f, 26.0f, 28.0f, -4.0f, 21.0f, 18.0f, -1.0f };
	std::array<float, 15> travelSecond{ -22.0f, 19.0f, -34.0f, -35.0f, 26.0f, -42.0f, -32.0f, 32.0f, -39.0f, -24.0f, 30.0f, -28.0f, -17.0f, 22.0f, -22.0f };
	std::array<float, 15> runFirst{ 17.0f, 26.0f, -21.0f, 27.0f, 34.0f, -13.0f, 33.0f, 38.0f, -8.0f, 35.0f, 27.0f, 0.0f, 27.0f, 18.0f, 2.0f };
	std::array<float, 15> runSecond{ -39.0f, 25.0f, -43.0f, -46.0f, 37.0f, -48.0f, -38.0f, 47.0f, -44.0f, -28.0f, 41.0f, -32.0f, -19.0f, 28.0f, -23.0f };
	std::array<float, 15> boundFirst{ 22.0f, 30.0f, -19.0f, 36.0f, 46.0f, -14.0f, 26.0f, 56.0f, -18.0f, 50.0f, 45.0f, 6.0f, 44.0f, 35.0f, 4.0f };
	std::array<float, 15> boundSecond{ -46.0f, 27.0f, -46.0f, -38.0f, 38.0f, -44.0f, 7.0f, 53.0f, -29.0f, 39.0f, 47.0f, 1.0f, 37.0f, 35.0f, 2.0f };

	template<class F> void visit( F&& add ) const {
		add( tension );
		add( standingCatchCm );
		add( runningCatchCm );
		add( boundCatchCm );
		add( standingLoadCm );
		add( runningLoadCm );
		add( boundLoadCm );
		add( standingPush );
		add( runningPush );
		add( boundPush );
		add( standingBrake );
		add( runningBrake );
		add( take );
		add( give );
		add( lag );
		add( armRatePerSecond );
		add( widthCm );
        add( landingWidthCm );
        for( float v : firstCm ) add( v );
        for( float v : followCm ) add( v );
		add( splayDeg );
		add( thoraxYaw );
		add( lookDown );
		add( restFore );
		add( moveFore );
		add( moveSide );
		add( catchDrop );
		add( clavicle );
		add( lateralSpread );
		for ( float x : phase ) add( x );
		for ( float x : flight ) add( x );
		for ( float x : releaseArmDeg ) add( x );
		for ( float x : balanceArmDeg ) add( x );
		for ( float x : driveArmDeg ) add( x );
		for ( float x : trailingArmDeg ) add( x );
		for ( float x : boundDriveArmDeg ) add( x );
		for ( float x : boundTrailingArmDeg ) add( x );
		for ( float x : riseBackDeg ) add( x );
		for ( float x : travelBackDeg ) add( x );
		for ( float x : boundBackDeg ) add( x );
		for ( float x : transfer ) add( x );
		for ( float x : riseFirst ) add( x );
		for ( float x : riseSecond ) add( x );
		for ( float x : travelFirst ) add( x );
		for ( float x : travelSecond ) add( x );
		for ( float x : runFirst ) add( x );
		for ( float x : runSecond ) add( x );
		for ( float x : boundFirst ) add( x );
		for ( float x : boundSecond ) add( x );
	}
	[[nodiscard]] static constexpr JumpPhraseConfig defaults() noexcept { return {}; }
	[[nodiscard]] static ::engine::core::ConfigResult<JumpPhraseConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		JumpPhraseConfig cfg{};
		cfg.tension = r.requireFloat( "curve_tension", 0.0f, 1.0f );
		cfg.standingCatchCm = r.requireFloat( "vertical_catch_depth_cm", 2.0f, 29.0f );
		cfg.runningCatchCm = r.requireFloat( "running_catch_depth_cm", 2.0f, 29.0f );
		cfg.boundCatchCm = r.requireFloat( "long_catch_depth_cm", 2.0f, 29.0f );
		cfg.standingLoadCm = r.requireFloat( "vertical_load_depth_cm", 2.0f, 29.0f );
		cfg.runningLoadCm = r.requireFloat( "running_load_depth_cm", 2.0f, 29.0f );
		cfg.boundLoadCm = r.requireFloat( "long_load_depth_cm", 2.0f, 29.0f );
		cfg.standingPush = r.requireFloat( "vertical_push_fraction", 0.2f, 0.8f );
		cfg.runningPush = r.requireFloat( "running_push_fraction", 0.2f, 0.8f );
		cfg.boundPush = r.requireFloat( "long_push_fraction", 0.2f, 0.8f );
		cfg.standingBrake = r.requireFloat( "vertical_brake_sec", 0.03f, 0.32f );
		cfg.runningBrake = r.requireFloat( "running_brake_sec", 0.03f, 0.32f );
		cfg.take = r.requireFloat( "stance_transfer_end", 0.25f, 0.95f );
		cfg.give = r.requireFloat( "landing_hold_end", 0.0f, 0.6f );
		cfg.lag = r.requireFloat( "late_trail_sec", 0.0f, 0.08f );
		cfg.armRatePerSecond = r.requireFloat( "arm_rate_per_second", 8.0f, 62.0f );
		cfg.landingWidthCm = r.requireFloat( "catch_half_width_cm", 6.f, 22.f );
        r.requireFloatArray( "catch_first_cm", cfg.firstCm, 0.f, 60.f );
        r.requireFloatArray( "catch_follow_cm", cfg.followCm, 0.f, 60.f );
        cfg.widthCm = r.requireFloat( "heel_width_cm", 6.0f, 22.0f );
		cfg.splayDeg = r.requireFloat( "forefoot_splay_deg", 0.0f, 22.0f );
		cfg.thoraxYaw = r.requireFloat( "turn_through_deg", 0.0f, 24.0f );
		cfg.lookDown = r.requireFloat( "head_sight_deg", 0.0f, 25.0f );
		cfg.restFore = r.requireFloat( "vertical_lean_cm", 0.0f, 14.0f );
		cfg.moveFore = r.requireFloat( "approach_lean_cm", 0.0f, 14.0f );
		cfg.moveSide = r.requireFloat( "lateral_lean_cm", 0.0f, 14.0f );
		cfg.catchDrop = r.requireFloat( "regain_height_cm", 0.0f, 10.0f );
		cfg.clavicle = r.requireFloat( "clavicle_rise_deg", 0.0f, 18.0f );
		cfg.lateralSpread = r.requireFloat( "flight_arm_spread_deg", 0.0f, 30.0f );
		r.requireFloatArray( "phase_knots", cfg.phase, -1.0f, 2.0f );
		r.requireFloatArray( "flight_knots", cfg.flight, 0.0f, 1.0f );
		r.requireFloatArray( "release_arm_deg", cfg.releaseArmDeg, -95.0f, 125.0f );
		r.requireFloatArray( "balance_arm_deg", cfg.balanceArmDeg, -95.0f, 125.0f );
		r.requireFloatArray( "drive_arm_deg", cfg.driveArmDeg, -95.0f, 125.0f );
		r.requireFloatArray( "trailing_arm_deg", cfg.trailingArmDeg, -95.0f, 125.0f );
		r.requireFloatArray( "bound_drive_arm_deg", cfg.boundDriveArmDeg, -95.0f, 125.0f );
		r.requireFloatArray( "bound_trailing_arm_deg", cfg.boundTrailingArmDeg, -95.0f, 125.0f );
		r.requireFloatArray( "rise_back_deg", cfg.riseBackDeg, -95.0f, 125.0f );
		r.requireFloatArray( "travel_back_deg", cfg.travelBackDeg, -95.0f, 125.0f );
		r.requireFloatArray( "bound_back_deg", cfg.boundBackDeg, -95.0f, 125.0f );
		r.requireFloatArray( "transfer", cfg.transfer, -1.25f, 1.25f );
		r.requireFloatArray( "rise_first", cfg.riseFirst, -90.0f, 90.0f );
		r.requireFloatArray( "rise_second", cfg.riseSecond, -90.0f, 90.0f );
		r.requireFloatArray( "travel_first", cfg.travelFirst, -90.0f, 90.0f );
		r.requireFloatArray( "travel_second", cfg.travelSecond, -90.0f, 90.0f );
		r.requireFloatArray( "run_first", cfg.runFirst, -90.0f, 90.0f );
		r.requireFloatArray( "run_second", cfg.runSecond, -90.0f, 90.0f );
		r.requireFloatArray( "bound_first", cfg.boundFirst, -90.0f, 90.0f );
		r.requireFloatArray( "bound_second", cfg.boundSecond, -90.0f, 90.0f );
		const auto ordered = []( const auto& knots ){
			return std::adjacent_find( knots.begin(), knots.end(), std::greater_equal<float>{} ) == knots.end();
		};
		if ( r.ok() && ( !ordered( cfg.phase ) || cfg.phase.front()!=-1.f || cfg.phase.back()!=2.f ||
			!std::binary_search( cfg.phase.begin(),cfg.phase.end(),0.f ) ||
			!std::binary_search( cfg.phase.begin(),cfg.phase.end(),1.f ) ) )
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "phase_knots",
					"Expected increasing times including takeoff and landing" );
		if ( r.ok() && ( !ordered( cfg.flight ) || cfg.flight.front() != 0 || cfg.flight.back() != 1 ) )
			r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "flight_knots",
					"Expected increasing flight times between measured support frames" );
		for ( const auto* leg : { &cfg.riseFirst, &cfg.riseSecond, &cfg.travelFirst, &cfg.travelSecond,
								 &cfg.runFirst, &cfg.runSecond, &cfg.boundFirst, &cfg.boundSecond } )
			for ( size_t n = 1; n < leg->size() && r.ok(); n += 3 )
				if ( ( *leg )[n] <= 0.f )
					r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "flight_knots",
							"An airborne ankle must have positive height" );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<JumpPhraseConfig>( std::move( status ).error() );
		return ::engine::core::configOk<JumpPhraseConfig>( cfg );
	}
};
} // namespace game::orra::characters::locomotion
