#pragma once
#include "OrraSpine.h"
#include "Game/Characters/Locomotion/LowLine.hpp"
#include "Resources/Generated/NellLowPass.hpp"
#include "Resources/Generated/NellSettle.hpp"
#include <algorithm>
#include <cmath>

namespace orra::gesture {
// These samples are immutable. The foot controller owns distance, direction,
// support and interruption. No secondary animation clock runs here.
template<auto& Sequence> struct LowSample {
    static constexpr unsigned last = Sequence.size() - 1;
    static_assert( last == 120 );
    unsigned key{};
    double between{};
    explicit LowSample( double progress = 0. ) {
        const double x = std::clamp( progress, 0., 1. ) * last;
        key = std::min( unsigned( x ), last - 1 );
        between = x - key;
    }
    template<class Row> double at( float Row::* member ) const {
        return std::lerp( double( Sequence[key].data.*member ), double( Sequence[key + 1].data.*member ),
                          between );
    }
};

struct LowPass : LowSample<resources::NellLowPass::all> {
    using Pose = resources::NellLowPass::Data;
    double share = 0.;
    int free = 0;
    LowPass( double fraction = 0., double amount = 0., int side = 0 )
        : LowSample( fraction ), share( amount ), free( side ) {}
    double operator()( float Pose::* channel ) const { return share * at( channel ); }
    double lift( float Pose::* channel ) const { return ( free ? 1. : -1. ) * ( *this )( channel ); }
    double swivel() const { return ( free ? 1. : -1. ) * ( share - 2. * ( *this )( &Pose::sideChange ) ); }
    double pad( int side ) const { return lift( side ? &Pose::farPad : &Pose::nearPad ); }
};

struct LowPose : LowSample<resources::NellSettle::all> {
    using Hold = resources::NellSettle::Data;
    using Pass = LowPass::Pose;
    LowPass transfer;
    using Settle = LowSample<resources::NellSettle::all>;
    // Foot separation determines the offset over the planted foot.
    // The whole torso follows crouch compression even on a narrow or
    // fast step, when there need not be any split stance.
    LowLine line{};
    Settle postural{};
    unsigned interval = 0;
    double movement = 0.;
    double target( const LowLine::Stations& values ) const {
        return std::lerp( double(values[interval]), double(values[interval + 1]), movement );
    }
    static double span( const Settle& sample, float Hold::* axis ) {
        const auto stop = resources::NellSettle::all.back().data.*axis;
        if ( !(stop > 0.f) )
            throw std::logic_error("Missing low transfer endpoint");
        return std::clamp( sample.at(axis) / stop, 0., 1. );
    }
    double amount = 0., drive = 0., gather = 0., receive = 0.;
    LowPose( double split = 0., LowPass moving = {}, double carried = 0., double receiving = 0. )
        : LowSample( split ), transfer( moving ), amount( split ), drive( carried ),
          gather( ( 1. - split ) * receiving ) {}

    // Sample the same authored arc at the part of the shoulder transfer
    // still occupied. Never feed that residual into either hip or leg.
    // The incoming support may not yet own the long mark. Keep only
    // the unclaimed fraction of the upper arc. The belt, knee and prints
    // are entirely independent of this reach.
    void approach( double moving ) {
        const double free = std::max( 0., 1. - amount - gather );
        receive = free * FMath::SmoothStep( .001, .16, free ) * moving;
    }
    double reachProgress( double share, double arriving ) const {
        return amount + share * gather + arriving * receive;
    }
    Settle shoulderFrame( double share, double arriving = .66 ) const {
        return Settle( reachProgress( share, arriving ) );
    }

    FVector seat( FVector shift, FVector centre, double standing ) const {
        const double settled = FMath::SmoothStep( .15, 1., amount );
        const FVector held( shift.X + at( &Hold::frontCm ) - 2.58 * settled,
                            shift.Y + at( &Hold::sideCm ) + 3.95 * settled, 0. );
        const FVector carried( transfer( &Pass::carryCm ), -1.07 * transfer.lift( &Pass::weightCm ), 0. );
        auto result = FMath::Lerp( held, carried - centre, drive );
        // Preserve the support solver's vertical travel where the passing
        // foot is not weight bearing. A held split has its own floor datum.
        const double station = std::lerp( standing, centre.Z, std::max( drive, settled ) );
        const double passage = ( transfer.free ? .46 : .57 ) * transfer( &Pass::riseCm );
        result.Z = std::lerp( shift.Z, target(line.height) - station + drive * passage,
                              span(postural,&Hold::lowerCm) );
        return result;
    }

    void turn( FRotator& hip, FRotator& chest, Orra::FTrunkPose& trunk,
               double seat, double lower, double thorax, double incline ) const {
        const double pulse = transfer( &Pass::riseRibDeg );
        const double settled = FMath::SmoothStep( .15, 1., amount );
        // Resolve the four absolute tangents once, before distributing
        // them across the anatomical spine. Each owns its Maya timing.
        auto tangent = [&]( double start, const LowLine::Stations& pair, float Hold::* channel ) {
            return std::lerp( start, target(pair), span( postural, channel ) );
        };
        const double rim = tangent( seat, line.belt, &Hold::rimDeg ) + .45 * pulse;
        const double waist = tangent( lower, line.waist, &Hold::waistDeg ) + .62 * pulse;
        const double ribs = tangent( thorax, line.ribs, &Hold::ribsDeg ) + .88 * pulse;
        const double top = tangent( incline, line.sternum, &Hold::wrapDeg ) + transfer( &Pass::bowDeg );
        const double turn = transfer.swivel() - transfer.share;
        const double bank = transfer.lift( &Pass::rollDeg );
        hip.Pitch -= rim;
        if ( amount > 0. ) {
            hip.Yaw += at( &Hold::twistDeg ) - 5.5 * settled + 5.3 * turn;
            hip.Roll += .48 * bank;
        }
        trunk.Guide( rim, waist, ribs, top );
        trunk.Lower.Roll += 4.2 * settled;
        trunk.Ribs.Roll += 4.8 * settled;
        chest.Pitch -= top;
        chest.Roll += at( &Hold::easeBankDeg ) - bank;
        chest.Yaw += 4.2 * settled - 3.8 * turn;
    }

    double glide( double s ) const { return shoulderFrame( .88 ).at( &Hold::roundDeg ) - s * transfer.lift( &Pass::scapulaDeg ); }
    double follow() const { return span( postural, &Hold::neckArc ); }
    double raise() const { return target( line.extension ) + transfer( &Pass::chinDeg ); }
    double sight() const { return span( postural, &Hold::liftDeg ); }

    // Choose a bend plane on the exact intersection of the thigh and
    // shank spheres. Retain the existing axis near full extension.
    void knee( int i, FVector delta, const FVector& thigh, const FVector& shin, FVector& pole ) const {
        const double span = delta.SizeSquared();
        if ( amount <= 0. || span < 1. )
            return;
        const auto axis = delta / std::sqrt( span );
        const auto centre = delta * ( ( span + thigh.SizeSquared() - shin.SizeSquared() ) / ( 2. * span ) );
        const double radius2 = thigh.SizeSquared() - centre.SizeSquared();
        const auto level = FVector( -axis.Z, 0., axis.X ).GetSafeNormal();
        const auto side = ( FVector( 0., 1., 0. ) - axis * axis.Y ).GetSafeNormal();
        if ( radius2 <= 1. || side.Y <= .15 || level.X <= 0. )
            return;
        const double lane = i == transfer.free ?  .49 * transfer( &Pass::kneeArcCm ) : 0.;
        const double target = delta.Y + ( i ? lane - at( &Hold::rearKneeCm ) : at( &Hold::frontKneeCm ) - lane ) -
                              .83 * transfer.lift( &Pass::weightCm );
        const double y = std::clamp( ( target - centre.Y ) / ( std::sqrt( radius2 ) * side.Y ), -.8, .8 );
        const auto arc = level * std::sqrt( 1. - y * y ) + side * y;
        const auto start = ( pole - axis * ( pole | axis ) ).GetSafeNormal( 1.e-8, arc );
        const double room = FMath::SmoothStep( 1., 144., radius2 ) * FMath::SmoothStep( 0., 1., amount );
        pole = FMath::Lerp( start, arc, room );
    }

    void arm( int i, const FQuat& chest, FQuat& upper, FQuat& bend ) const {
        if ( amount <= 0. && receive <= 0. )
            return;
        const double s = i ? 1. : -1.;
        auto direction = [s]( double pitch, double out ) {
            constexpr double radians = 3.141592653589793 / 180.;
            const double a = pitch * radians, b = out * radians;
            return FVector( std::sin( a ) * std::cos( b ), s * std::sin( b ), -std::cos( a ) * std::cos( b ) );
        };
        const double swing = -s * transfer.lift( i ? &Pass::farDriveDeg : &Pass::nearDriveDeg );
        const double elbow = -s * transfer.lift( i ? &Pass::farElbowDeg : &Pass::nearElbowDeg );
        const double room = transfer( i ? &Pass::farOpenDeg : &Pass::nearOpenDeg );
        // The low hand opens around its own leading shin. The opposite
        // elbow continues to flex. Register both in the actual chest frame.
        const double lead = .5 * ( transfer.share - s * transfer.swivel() );
        // The free hand stays under the advancing shoulder. The
        // occupied side gathers higher as it clears the bent knee.
        const auto sleeve = shoulderFrame( i ? .74 : 1., i ? .44 : .53 );
        const auto line = direction( -sleeve.at( i ? &Hold::farBackDeg : &Hold::nearBackDeg ) * ( i ? .88 : 1. ) + .52 * swing,
                                     sleeve.at( i ? &Hold::farOpenDeg : &Hold::nearOpenDeg ) * ( i ? 1.89 : 1. ) + ( i ? 1.25 : 1.89 ) * room );
        const auto reach = direction( sleeve.at( i ? &Hold::farForeDeg : &Hold::nearForeDeg ) * ( i ? .92 : 1. ) + ( i ? .61 : .77 ) * elbow +
                                      ( i ? 0. : 8.8 * drive ),
                                      sleeve.at( i ? &Hold::farGloveDeg : &Hold::nearGloveDeg ) * ( i ? -1.22 : 1. ) +
                                      .52 * room + ( i ? 2.2 : 6.3 ) * lead * lead );
        const auto first = chest * upper, second = first * bend;
        const auto u = first.RotateVector( FVector( -2.88, 6.165 * s, -27.9 ) ).GetSafeNormal();
        const auto v = second.RotateVector( FVector( 11.895, 4.758 * s, -19.032 ) ).GetSafeNormal();
        const auto a = FQuat::FindBetweenNormals( u, line ) * first;
        const auto b = FQuat::FindBetweenNormals( v, reach ) * second;
        // The shoulder is already rising on release. Keep the lower
        // hand with its passing knee for a little longer, leaving the
        // settled gesture and final brisk swing unchanged.
        const double pose = sleeve.at( i ? &Hold::farShare : &Hold::nearShare );
        const double share = pose + ( i ? .69 : .86 ) * pose * ( 1. - pose ) * transfer.share;
        upper = FQuat::Slerp( upper, chest.Inverse() * a, share );
        bend = FQuat::Slerp( bend, a.Inverse() * b, share );
    }
};
} // namespace orra::gesture
