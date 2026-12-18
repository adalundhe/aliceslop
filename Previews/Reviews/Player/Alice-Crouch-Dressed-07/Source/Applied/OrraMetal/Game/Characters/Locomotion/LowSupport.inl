// Included by Walk. A step owns its supporting mark, the remaining
// projected travel at admission and the exchange already traversed.
// Never advance a second animation phase while a planted shoe is still.
struct Transfer {
    gesture::LowPace::Speed carriage, surge;
    double remaining{}, weight{}, u{};
    int side{};
    FVector axis{};
} passage;

Footprint lowPrint( FVector end, double yaw, int i ) const {
    const double face = yaw + degree * ( i ? 7. : -4. );
    const double pitch = i ? -degree * placement.rearRollDeg : 0.;
    const auto ankle = end + forward( yaw ) * double( placement.ankleCm[i] ) +
                       forward( yaw + M_PI_2 ) * ( i ? 18.17 : -15.27 );
    return { ankle - forward( face ) * boot::BootRig::travel( pitch ), face, 0., pitch };
}
bool lowRoom( const City& city, V3 point, double yaw ) const {
    if ( onRun )
        return false;
    for ( int i = 0; i < 2; ++i ) {
        const auto boot = lowPrint( {}, yaw, i );
        for ( const auto station : { boot.mark, boot.mark + forward( boot.yaw ) * 20. } ) {
            const auto p = point + V3{ float( station.X ), float( station.Y ), 0.f };
            if ( !( std::abs( city.floor( p ) - point.z ) <= .2f ) )
                return false;
            const auto open = city.travel( point, p, 8.f, 42.f );
            if ( !( simd_length_squared( p.xy - open.xy ) < .001f ) )
                return false;
        }
    }
    return true;
}
void prepareSplit( const City& city, V3 point, double yaw, float lowRate ) {
    if ( !poised && ( active() || lowered < .11f || lowRate <= 0.f ) )
        return;
    const bool open = lowered > .1f && lowRate >= 0.f && ( poised || lowRoom( city, point, yaw ) );
    if ( open == poised )
        return;
    const FVector origin( point.x, point.y, 0. );
    if ( !active() && !poised ) {
        for ( int i = 0; i < 2; ++i )
            feet[i] = Footprint::listening( i, origin, yaw );
    }
    poised = open;
    placeRest( origin, yaw );
    if ( !active() ) {
        facingStep = true;
        begin( Step::Gather, 0, rest[0], open ? .335 : .31, open ? .035 : .018 );
    } else if ( step == Step::Gather || step == Step::Brake ) {
        const double travel = ( rest[moving].mark - feet[moving].mark ).Size2D();
        const double seconds = std::clamp( .145 + .026 * std::sqrt( travel ), .16, .33 );
        redirectStep( Step::Gather, rest[moving], seconds, 0. );
    }
}
double lowSpan( float compression, float pace ) const {
    if ( compression <= 0.f || !placed() || onRun || pace >= 54.f )
        return 0.;
    const auto axis = forward( feet[0].yaw + 4. * degree );
    const double width = ( feet[0].mark - feet[1].mark ) | axis;
    const double full = ( lowPrint( {}, 0., 0 ).mark - lowPrint( {}, 0., 1 ).mark ) | forward( 0. );
    return std::clamp( ( width - 7. ) / ( full - 7. ), 0., 1. ) * FMath::SmoothStep( .18, .96, double( compression ) ) *
           ( 1. - FMath::SmoothStep( 0., 54., double( pace ) ) );
}
gesture::LowPose lowPose( float compression, float pace ) const {
    if ( compression <= 0.f )
        return {};
    const double share = FMath::SmoothStep( .16, .96, double( compression ) ) *
                         std::clamp( double( passage.carriage.Value ), 0., 1. );
    const double stationary = lowSpan( compression, pace );
    const double drive = std::min( share, std::clamp( double( passage.surge.Value ), 0., 1. ) );
    // The narrowing between the boots during a braking pass is not
    // an instruction to stand upright. Let the receding transfer carry
    // the upper reach until the new split can own it. No second clock.
    const double releasing = FMath::SmoothStep( 0., .24, -double( passage.carriage.Rate ) );
    const double receiving = 1. - FMath::SmoothStep( .44 * gesture::LowPace::careful,
                                                   double( gesture::LowPace::careful ), double( pace ) );
    const double catchLow = releasing * receiving * FMath::SmoothStep( .65, .98, double( compression ) );
    return { stationary + ( 1. - stationary ) * share, { passage.u, share, passage.side }, drive, catchLow };
}
void carryOverPrint( FVector velocity ) {
    if ( passage.remaining <= 0. && passage.carriage.Value == 0.f && passage.surge.Value == 0.f )
        return;
    const float speed = float( velocity.Size2D() );
    const float target = passage.remaining > 0. ? float( passage.weight ) *
                            ( 1.f - FMath::SmoothStep( 76.f, 152.f, speed ) ) : 0.f;
    auto follow = []( gesture::LowPace::Speed& channel, float goal, float rate ) {
        channel.advance( goal, rate, tick );
        if ( goal <= 0.f && channel.Value < .0001f && std::abs( channel.Rate ) < .001f )
            channel = {};
    };
    follow( passage.carriage, target, target < passage.carriage.Value ? 9.f : 13.f );
    follow( passage.surge, target * FMath::SmoothStep( 0.f, 58.f, speed ), 10.f );
}
bool lowStride( FVector origin, double yaw, FVector wish, int leading, bool first ) {
    if ( flight.count || lowered <= .72f || wish.Size2D() >= 134. )
        return false;
    const auto axis = forward( yaw );
    const double alignment = wish.GetSafeNormal2D() | axis;
    const double gain = FMath::SmoothStep( .72, .95, double( lowered ) ) * FMath::SmoothStep( .83, .98, alignment ) *
                        ( 1. - FMath::SmoothStep( 76., 134., wish.Size2D() ) );
    if ( gain <= .001 )
        return false;
    // Compress the offered step at small stick travel. The length of
    // the outgoing rocker is determined by the actual sole.
    const double offer = first && poised ? 1. : .54 + .46 * FMath::SmoothStep( 12., 72., wish.Size2D() );
    const auto& post = feet[1 - leading];
    // Plan the exchange while the new shoe is free. Shortening a stride
    // after planting would move a boot that is already taking weight.
    const double front = placement.stepMarksCm[0] * offer;
    const double remaining = ( ( post.mark - origin ) | axis ) - placement.stepMarksCm[1] * offer;
    if ( remaining < 6. || remaining > 92. )
        return false;
    const auto ahead = origin + axis * remaining;
    const double sign = leading ? 1. : -1.;
    const auto outside = forward( yaw + M_PI_2 ) * sign;
    const double lane = std::max( leading ? 18.17 : 15.27, 14.2 - ( ( ahead - post.mark ) | outside ) );
    const double seconds = std::clamp( remaining / std::max( 68., wish.Size2D() ), .36, 1.32 );
    auto landing = facingPrint( origin, yaw, wish, first ? FVector{} : wish, leading, seconds );
    landing.mark = FMath::Lerp( landing.mark, ahead + axis * front + outside * lane, gain );
    landing.yaw = std::lerp( landing.yaw, yaw + 4. * degree * sign, gain );
    landing.pitch *= 1. - gain;
    begin( first ? Step::Start : Step::Travel, leading, landing, seconds, 0. );
    passage.remaining = remaining;
    passage.axis = axis;
    passage.weight = gain;
    passage.side = moving;
    passage.u = 0.;
    if ( first && poised )
        passage.carriage = { 1.f, 0.f };
    return true;
}
double progression( FVector actual, FVector wish ) const {
    if ( passage.remaining <= 0. )
        return tick;
    const double aligned = FMath::SmoothStep( .38, .88, wish.GetSafeNormal2D() | passage.axis );
    const double speed = std::max( 0., actual | passage.axis );
    return tick * std::lerp( 1., speed * duration / passage.remaining, aligned );
}
