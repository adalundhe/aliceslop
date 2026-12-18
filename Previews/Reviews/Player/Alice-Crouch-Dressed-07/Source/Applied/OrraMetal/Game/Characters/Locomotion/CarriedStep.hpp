#pragma once
#include "CoreMinimal.h"
#include "Engine/Animation/Frontier/TcbSpline.hpp"
#include "Engine/Animation/Frontier/LocomotionWarping.hpp"
#include "Game/Characters/Locomotion/LowLine.hpp"
#include "Game/Characters/Nell/SkeletonBind.hpp"

namespace orra::gesture {
// Measure travel in the same support phase that placed the shoes. Crossing
// zero is ordinary progression, a stalled support advances neither arm.
// Only the simulation advances the arc, never pose reads or a render pass.
struct CarriedStep {
    double cycle = 0.;
    float lastSupport = 0.f;
    bool tracking = false;
    static double share( const LowLine& p, float pace, float compression, float across = 0.f ) {
        using ::engine::animation::frontier::warp_math::smoothstep01;
        const auto& speed = p.armExchange;
        // Short crossing steps reach their settled carry sooner. Keep
        // the onset and contact clock common through a change of bearing.
        const float finish = std::lerp( speed[1], p.obliqueFinish, across );
        return smoothstep01( ( pace - speed[0] ) / ( finish - speed[0] ) ) * smoothstep01( compression );
    }
    void advance( const LowLine& p, float support, double weight ) {
        if ( !( weight > 0. ) ) {
            *this = {};
            return;
        }
        namespace warp = ::engine::animation::frontier::warp_math;
        if ( tracking ) {
            const double arc = warp::wrapAnglePi( support - lastSupport );
            cycle += arc / ( 2. * M_PI * p.armStrides );
            cycle -= std::floor( cycle );
        }
        lastSupport = support;
        tracking = true;
    }
    void visit( const auto& add ) const {
        add( tracking );
        if ( tracking ) {
            add( cycle );
            add( lastSupport );
        }
    }
    static float obliqueShare( const LowLine& p, const FVector& direction ) {
        // strideDrive follows resolved, facing-relative travel. The same
        // shoulder transport handles either side without changing phase.
        const auto& span = p.oblique;
        const float bearing = float( std::atan2( std::abs( direction.Y ), direction.X ) * ( 180. / M_PI ) );
        return ::engine::animation::frontier::warp_math::smoothstep01( ( bearing - span[0] ) / ( span[1] - span[0] ) );
    }
    // The carrying elbow stays close to the ribs. The other forearm
    // holds its blade forward of the garment. Preserve the link lengths,
    // then pass the grip through normal wrist and fitted-surface checks.
    void target( const LowLine& p, int i, const FQuat& chest, double weight, float cross,
                 FQuat& upper, FQuat& elbow, FQuat& wrist ) const {
        const ::engine::animation::frontier::TcbSpan arc( p.armKnots, float( cycle ), p.armTension );
        auto key = arc.sample( i ? p.sword : p.shield );
        if ( cross > 0.f ) {
            const auto alternate = arc.sample( i ? p.obliqueSword : p.obliqueShield );
            key = cross >= 1.f ? alternate : key + ( alternate - key ) * cross;
        }
        auto opening = [&]( int j ) { return std::lerp( p.opening[j], p.obliqueOpening[j], cross ); };
        const auto& bind = skeleton::side<FVector>( i );
        const auto u = ( bind.elbow - bind.shoulder ).GetSafeNormal();
        const auto v = ( bind.wrist - bind.elbow ).GetSafeNormal();
        constexpr double rad = M_PI / 180.;
        auto aim = [i]( double angle, double out ) {
            const double pitch = angle * rad, open = out * rad;
            return FVector( std::sin( pitch ) * std::cos( open ), ( i ? 1. : -1. ) * std::sin( open ),
                            -std::cos( pitch ) * std::cos( open ) );
        };
        const auto arm = FQuat::FindBetweenNormals( u, aim( key.x, opening( i * 2 ) ) );
        const auto fore = FQuat::FindBetweenNormals( v, aim( key.y, opening( i * 2 + 1 ) ) );
        const auto first = chest.Inverse() * arm;
        const auto second = arm.Inverse() * fore;
        const FQuat grip( v, key.z * rad );
        if ( weight >= 1. ) {
            upper = first;
            elbow = second;
            wrist = grip;
        } else {
            upper = FQuat::Slerp( upper, first, weight );
            elbow = FQuat::Slerp( elbow, second, weight );
            wrist = FQuat::Slerp( wrist, grip, weight );
        }
    }
};
} // namespace orra::gesture
