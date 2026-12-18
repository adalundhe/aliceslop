#pragma once
#include "Engine/Core/Config.hpp"
#include <array>
#include <algorithm>
#include <functional>
#include <cmath>
#include <limits>
#include <span>

namespace orra::gesture {
// Absolute landmarks for rest, careful travel and fast travel. The
// gesture tracks specify the arrival of each part during entry and rise.
struct LowLine {
    using Pair = std::array<float, 2>;
    using Stations = std::array<float, 3>;
    // Body carriage is indexed by resolved travel in cm/s. The two
    // nonzero knots are independent of stride lengths and the input cap.
    Pair speeds{76.f, 208.f};
    // Equipment carry in the facing plane. Each three-channel key holds
    // the upper arm and forearm angles from down and roll about the forearm.
    // Outward angles are upper, lower for left followed by upper, lower for right.
    float armStrides = 2.0f;
    float armTension = 0.21f;
    std::array<float, 2> armExchange{ 76.0f, 154.0f };
    std::array<float, 5> armKnots{ 0.0f, 0.21f, 0.49f, 0.79f, 1.0f };
    std::array<float, 15> shield{ -18.0f, 111.0f, 1.0f, -11.0f, 121.0f, 2.0f, -5.0f, 126.0f, 3.0f, -14.0f, 118.0f, 1.0f, -18.0f, 111.0f, 1.0f };
    std::array<float, 15> sword{ 14.0f, 53.0f, 0.0f, 6.0f, 48.0f, -1.0f, 0.0f, 43.0f, -2.0f, 7.0f, 49.0f, -1.0f, 14.0f, 53.0f, 0.0f };
    std::array<float, 4> opening{ 8.0f, 6.0f, 14.0f, 21.0f };
    // The forward and crossing carries use the same progress and differ
    // in how far the elbows lead the ribs. Bearings are relative to facing.
    float obliqueFinish = 118.0f;
    std::array<float, 2> oblique{ 15.0f, 52.0f };
    std::array<float, 15> obliqueShield{ -33.0f, 89.0f, 1.0f, -29.0f, 94.0f, 2.0f, -25.0f, 98.0f, 3.0f, -30.0f, 92.0f, 2.0f, -33.0f, 89.0f, 1.0f };
    std::array<float, 15> obliqueSword{ -33.0f, 48.0f, 0.0f, -37.0f, 46.75f, -1.0f, -41.0f, 45.5f, -2.0f, -36.0f, 47.0f, -1.0f, -33.0f, 48.0f, 0.0f };
    std::array<float, 4> obliqueOpening{ 10.0f, 8.0f, 21.0f, 26.0f };
    // Signed ankle stations on the direction of facing, leading foot first.
    // Measured on the ankle joint. Convert to the planted mark through the
    // same articulated boot used for floor contact and roll.
    Pair ankleCm{38.5f, -31.f};
    // Signed careful-walk tread stations, cm in the progression direction.
    // The leading mark takes load. The other is released behind the root.
    // Ankle travel due to rolling belongs to BootRig at the planted mark.
    Pair stepMarksCm{32.f, -24.f};
    float rearRollDeg = 28.f;
    Stations height{58.5f, 68.f, 72.0f};
    Stations belt{56.f, 59.f, 31.0f};
    Stations waist{62.f, 65.f, 30.25f};
    Stations ribs{68.f, 69.f, 34.75f};
    Stations sternum{71.f, 70.f, 53.0f};
    // The neck extends relative to the upper thorax. A separate
    // floor target belongs to gaze. Neither specifies a world head angle.
    Stations extension{36.f, 35.f, 39.0f};
    Stations sightCm{330.f, 410.f, 410.0f};
    // Angular freedom of a *forward* running shoe on the loaded
    // boot. Wider directions require a lateral opening and a close.
    float strideHeadingDeg = 15.f;
    double runAxis() const { return std::cos( strideHeadingDeg * M_PI / 180. ); }
    void read( ::engine::core::ConfigReader& r ) {
        r.requireFloatArray( "low_ankle_cm", std::span<float>(ankleCm), -90.f, 90.f );
        if ( ankleCm[0] <= 0.f || ankleCm[1] >= 0.f || ankleCm[0] - ankleCm[1] <= 7.f )
            r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "low_ankle_cm",
                    "lead and trail must straddle the support origin with room to settle" );
        r.requireFloatArray( "low_step_marks_cm", std::span<float>(stepMarksCm), -90.f, 90.f );
        if ( stepMarksCm[0] <= 0.f || stepMarksCm[1] >= 0.f )
            r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "low_step_marks_cm",
                    "the offered tread must lead and the outgoing tread must trail" );
        rearRollDeg = r.requireFloat( "low_rear_roll_deg", 0.f, 65.f );
        strideHeadingDeg = r.requireFloat( "low_stride_heading_deg", 0.f, 90.f );
        r.requireFloatArray( "low_pose_speeds_cm_s", std::span<float>(speeds), 0.f,
                             std::numeric_limits<float>::max() );
        if ( speeds[0] <= 0.f || speeds[1] <= speeds[0] )
            r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "low_pose_speeds_cm_s",
                    "careful and fast speeds must be positive and strictly increasing" );
        armStrides = r.requireFloat( "low_arm_strides", 1.f, std::numeric_limits<float>::max() );
        armTension = r.requireFloat( "low_arm_tension", 0.f, 1.f );
        r.requireFloatArray( "low_arm_exchange_cm_s", armExchange, 0.f, std::numeric_limits<float>::max() );
        r.requireFloatArray( "low_arm_knots", armKnots, 0.f, 1.f );
        r.requireFloatArray( "low_arm_open_deg", opening, -90.f, 90.f );
        obliqueFinish = r.requireFloat( "low_arm_oblique_finish_cm_s", 0.f, std::numeric_limits<float>::max() );
        if ( obliqueFinish <= armExchange[0] )
            r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "low_arm_oblique_finish_cm_s",
                    "Crossing arms must finish the exchange above the shared onset speed" );
        r.requireFloatArray( "low_arm_oblique_deg", oblique, 0.f, 180.f );
        if ( oblique[0] >= oblique[1] )
            r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "low_arm_oblique_deg",
                    "Oblique travel must reach full weight beyond the forward bearing" );
        r.requireFloatArray( "low_arm_oblique_open_deg", obliqueOpening, -90.f, 90.f );
        if ( armExchange[0] < speeds[0] || armExchange[1] <= armExchange[0] )
            r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "low_arm_exchange_cm_s",
                    "Arm exchange must start no earlier than the careful mark and finish above it" );
        if ( armKnots.front() != 0.f || armKnots.back() != 1.f ||
             std::adjacent_find( armKnots.begin(), armKnots.end(), std::greater_equal<float>{} ) != armKnots.end() )
            r.fail( ::engine::core::ConfigErrorCode::RangeViolation, "low_arm_knots",
                    "Arm cycle must progress strictly from zero to one" );
        auto arc = [&]( const char* key, auto& curve ) {
            r.requireFloatArray( key, curve, -180.f, 180.f );
            if ( !std::equal( curve.begin(), curve.begin() + 3, curve.end() - 3 ) )
                r.fail( ::engine::core::ConfigErrorCode::RangeViolation, key, "Final carry must meet the initial key" );
        };
        arc( "low_arm_shield_deg", shield );
        arc( "low_arm_sword_deg", sword );
        arc( "low_arm_oblique_shield_deg", obliqueShield );
        arc( "low_arm_oblique_sword_deg", obliqueSword );
        r.requireFloatArray( "low_hip_cm", std::span<float>(height), 30.f, 90.f );
        r.requireFloatArray( "low_belt_deg", std::span<float>(belt), 0.f, 88.f );
        r.requireFloatArray( "low_waist_deg", std::span<float>(waist), 0.f, 95.f );
        r.requireFloatArray( "low_ribs_deg", std::span<float>(ribs), 0.f, 100.f );
        r.requireFloatArray( "low_sternum_deg", std::span<float>(sternum), 0.f, 100.f );
        r.requireFloatArray( "low_neck_extension_deg", std::span<float>(extension), -90.f, 90.f );
        r.requireFloatArray( "low_sight_cm", std::span<float>(sightCm), 1.f, 100000.f );
    }
    void visit( const auto& add ) const {
        add( armStrides );
        add( armTension );
        for ( float a : armExchange ) add( a );
        for ( float a : armKnots ) add( a );
        for ( float a : opening ) add( a );
        add( obliqueFinish );
        for ( float a : oblique ) add( a );
        for ( float a : obliqueOpening ) add( a );
        for ( const auto* curve : { &shield, &sword, &obliqueShield, &obliqueSword } )
            for ( float a : *curve ) add( a );
        add( rearRollDeg );
        add( strideHeadingDeg );
        for ( const auto& pair : { ankleCm, stepMarksCm, speeds } )
            for ( float x : pair )
                add(x);
        for ( const auto& stations : { height, belt, waist, ribs, sternum, extension, sightCm } )
            for ( float x : stations )
                add(x);
    }
};
} // namespace orra::gesture
