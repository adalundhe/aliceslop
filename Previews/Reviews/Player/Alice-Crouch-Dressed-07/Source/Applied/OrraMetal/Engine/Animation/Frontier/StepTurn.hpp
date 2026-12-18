#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <limits>

namespace engine::animation::frontier {

// Grounded reorientation. Transfer k opens one foot by one sector past
// its partner. The final transfer collects the other foot. A held sole
// has a constant world heading even while the hips travel through it.
// Samples are pure so presentation interpolation cannot steal a contact.
struct StepTurn {
    struct Foot {
        float headingRad = 0;
        float fromStart = 0;
        float airborne = 0;
        bool planted = true;
    };
    struct Frame {
        std::array<Foot,2> foot{};
        float pelvisRad = 0;
        float balance = 0;
    };

    float turnRad = 0;
    int sectors = 0;
    int opening = 0;

    static StepTurn plan( float radians, float maxSectorRad, unsigned support ) {
        constexpr float pi = 3.14159265358979323846f;
        if ( !std::isfinite( radians ) || !std::isfinite( maxSectorRad ) ||
             !( maxSectorRad > 0 && maxSectorRad < pi * .5f ) || support < 1 || support > 3 )
            throw std::invalid_argument( "Step turn requires a finite heading, a sector below 90 degrees and a planted sole" );
        const float delta = std::remainder( radians, 2.f * pi );
        // Floating yaw may represent the same antipode on either side
        // of the branch cut. A single loaded foot picks the free lead.
        const bool opposite = std::abs( std::abs( delta ) - pi ) < 1.e-5f;
        const int lead = support == 1u ? 1 : support == 2u ? 0 : int( !opposite && delta > 0 );
        const float travel = opposite ? ( lead ? pi : -pi ) : delta;
        const double count = std::ceil( std::abs( double( travel ) ) / maxSectorRad );
        if ( count > double( std::numeric_limits<int>::max() - 2 ) )
            throw std::overflow_error( "Step turn sector count overflow" );
        return { travel, std::max( 1, int( count ) ), lead };
    }
    int steps() const { return sectors + 1; }
    Frame sample( float progress, float doubleSupport ) const {
        if ( !std::isfinite( progress ) || !( doubleSupport >= 0 && doubleSupport < 1 ) || sectors < 1 )
            throw std::invalid_argument( "Invalid turn sample" );
        const auto ease = []( double t ) {
            t = std::clamp( t, 0., 1. );
            return float( t * t * t * ( 10 + t * ( 6 * t - 15 ) ) );
        };
        const double t = double( std::clamp( progress, 0.f, 1.f ) ) * steps();
        const int k = std::min( steps() - 1, int( t ) );
        const float within = float( t - k );
        const int swing = opening ^ ( k & 1 );
        const float local = std::clamp( ( within - .5f * doubleSupport ) / ( 1.f - doubleSupport ), 0.f, 1.f );
        const float transfer = ease( local );
        const float arch = 4.f * local * ( 1.f - local );
        Frame frame{};
        for ( int i : {0,1} ) {
            const bool moving = swing == i;
            // At the start of step k the previous placements are k-1
            // and k. Angles are unwrapped throughout the transfer.
            const int previous = std::max( 0, k - int( moving ) );
            const int next = moving ? std::min( sectors, k+1 ) : previous;
            auto& f = frame.foot[i];
            f.headingRad = ( turnRad / sectors ) * std::lerp( float( previous ), float( next ), transfer );
            f.fromStart = previous > 0 ? 1.f : moving ? transfer : 0.f;
            f.airborne = moving ? arch * arch : 0.f;
            f.planted = !moving || local <= 0.f || local >= 1.f;
        }
        // Integrate constant yaw velocity with a half-step lead-in and
        // lead-out. No yaw stall when one foot lands and the other lifts.
        const double remaining = steps() - t;
        const auto half = []( double x ){ return x*x*x*( 1.-.5*x ); };
        const double travelled = t < 1. ? half(t) : remaining < 1. ? sectors - half(remaining) : t-.5;
        frame.pelvisRad = float( travelled / sectors ) * turnRad;
        frame.balance = ( swing ? -1.f : 1.f ) * float( std::sin( double( within ) * 3.141592653589793 ) );
        return frame;
    }
};
} // namespace engine::animation::frontier
