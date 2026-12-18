// Included in Walk. Keep stance in the actor frame when crouching or
// holding visual focus. The body can travel backwards or on a diagonal
// without sending either toe behind the other ankle. Support still
// belongs to Walk, including actual stair placement and braking.
bool directed = false, facingStep = false;
float lowered = 0;
gesture::LowLine placement{};
// Both resting heels remain real Walk marks throughout a level change.
bool poised = false;
bool placed() const { return active() || poised; }
#include "Game/Characters/Locomotion/LowSupport.inl"

void facingMode( bool holdHeading, float low, const gesture::LowLine& line ) {
    placement = line;
	directed = holdHeading;
	lowered = low;
	if ( !active() )
		facingStep = false;
}
Footprint facingPrint( FVector origin, double yaw, FVector wish, FVector actual, int side, double left ) const {
	const auto axis = forward( yaw ), across = forward( yaw + M_PI_2 );
	const double sign = side ? 1. : -1.;
	const auto norm = wish.GetSafeNormal2D();
	const double lateral = norm | across;
	const auto& post = feet[1 - side];
	// Open on the requested side. The following leg closes into the
	// space vacated by the hip without cutting in front of that post.
	const bool open = sign * lateral > .0;
	const auto lead = wish * ( .137 + .025 * lowered );
	const auto drift = ( actual - wish ) * std::min( .155, left );
	auto centre = origin + wish * left + drift + lead;
	const double width = 8.1 + 1.8 * lowered;
	const double proposal = ( centre - post.mark ) | across;
	const double lane = std::clamp( width + proposal * sign, 14.0, 72. );
	// Limit anatomical *reach* at touchdown. Capping the shoe
    // from the departure mark instead can plant it behind both knees.
    const double transport = ( wish * left + drift ) | axis;
    const double along = transport + std::clamp( lead | axis, -39., 39. );
	auto mark = origin + axis * along + across * ( ( ( post.mark - origin ) | across ) + sign * lane );
	const double toe = sign * ( 5.2 + 2.8 * lowered ) + lateral * ( open ? 12.5 : 4.8 );
	const double rise = ( norm | axis ) * ( 5.9 - 2.9 * lowered );
	return { mark, yaw + degree * toe, 0, degree * rise };
}
void collectForLaunch( FVector origin, double yaw, FVector travel, FVector before, float separation ) {
    if ( !active() || stopping() || facingStep || onRun || travel.IsNearlyZero() )
        return;
    const auto outward = forward( yaw + M_PI_2 ) * (moving ? 1. : -1.);
    const double signedWidth = (goal.mark - feet[1 - moving].mark) | outward;
    const double left = duration - elapsed;
    if ( signedWidth >= separation || left <= tick )
        return;
    const auto print = facingPrint( origin, yaw, travel, before, moving, left );
    const double pause = std::max(0., hold - elapsed);
    facingStep = true;
    redirectStep( step, print, left, pause );
}
void facingStride( FVector origin, double yaw, FVector wish, bool first ) {
	const auto along = wish.GetSafeNormal2D();
	const double side = along | forward( yaw + M_PI_2 );
	// Step through with the free rear shoe for a forward departure.
	const bool through = poised && ( along | forward( yaw ) ) > .6;
	const int leading = first ? int( through || side > .17 ) : 1 - moving;
	if ( lowStride( origin, yaw, wish, leading, first ) )
        return;
    const double pace = std::min( 1., wish.Size2D() / Orra::YardWalkSpeed );
	// A quiet step spends longer on the shared prints. At a quick
	// crouch the free boot passes sooner while the other stays planted.
	const double hurry = FMath::SmoothStep( 12., 144., wish.Size2D() );
	const double lowTime = std::lerp( .52, .322, hurry ) - std::abs( side ) * std::lerp( .136, .112, hurry );
	const double duration =
		std::lerp( .433 - .088 * pace - .125 * std::abs( side ), lowTime, double( lowered ) ) +
		( first ? .051 : 0. );
	const double overlap = first ? .077 : .044;
	auto landing = facingPrint( origin, yaw, wish, first ? FVector{} : wish, leading, duration );
	begin( first ? Step::Start : Step::Travel, leading, landing, duration, overlap );
	peel = std::min( from.pitch, -degree * ( 4.1 + 3.4 * pace ) * std::max( 0., along | forward( yaw ) ) );
	onRun = plan( origin, wish, first );
}
void facingAim( FVector origin, double yaw, FVector wish, FVector actual ) {
	if ( stopping() ) {
		// A body can be well ahead of both prints while braking. Gather
		// into the vacancy first, then move the loaded shoe. Asking the
		// free leg to reach its final mark immediately would cross them.
		const auto out = forward( yaw + M_PI_2 ) * ( moving ? 1. : -1. );
		const double gap = ( goal.mark - feet[1 - moving].mark ) | out;
		if ( gap < 14. )
			goal.mark += out * ( 14. - gap );
		return;
	}
	if ( wish.IsNearlyZero() || passage.remaining > 0. )
		return;
	const double left = duration - elapsed;
	const auto print = facingPrint( origin + actual * tick, yaw, wish, actual, moving, left );
	const double take = 1. - std::exp( -tick * 21. * ease( ( left - .036 ) / .126 ) );
	goal.mark += ( print.mark - goal.mark ).GetClampedToMaxSize( 13. ) * take;
	goal.yaw += std::remainder( print.yaw - goal.yaw, 2. * M_PI ) * take;
	goal.pitch += ( print.pitch - goal.pitch ) * take;
}
void facingArc( FVector origin, double yaw, double u ) {
	auto& toe = feet[moving];
	auto& loaded = feet[1 - moving];
	const auto previous = toe.mark;
	using Pass = gesture::LowPass;
    using Key = Pass::Pose;
    const double weight = passage.remaining > 0. ? passage.weight : 0.;
    // On a longer departure the hips can already be accelerating while
    // the heel is lifting behind them. Start carrying the free shoe
    // through once the *actual* overrun has spent the flat part of the
    // arc. Keep the original pace and the last part of the catch.
    const Pass shape( u, 1., moving ), clear( ( u - .11 ) / .84, 1., moving );
    double sweep = clear( &Key::sweep );
    if ( weight > 0. ) {
        const double speed = ( u - passage.u ) * passage.remaining / tick;
        passage.u = u;
        const double push = FMath::SmoothStep( double( gesture::LowPace::careful ),
                                               double( Orra::YardWalkSpeed ), speed );
        const double free = FMath::SmoothStep( .16, 1., shape( &Key::clearCm ) );
        const double retain = 1. - FMath::SmoothStep( .25, .61, u );
        sweep = std::lerp( sweep, shape( &Key::sweep ), .72 * free * push * retain );
    }
    const double t = std::lerp( ease( u ), sweep, weight );
	const double arch = 4. * u * ( 1. - u );
	const double pass = u * ( 1. - u ) * ( 1. - u );
	const double close = std::clamp( ( goal.mark - from.mark ).Size2D() / 47., 0., 1. );
	const auto outside = forward( yaw + M_PI_2 ) * ( moving ? 1. : -1. );
	const double rise = ( 3.65 - .93 * lowered ) * std::sqrt( close );
	toe.mark = FMath::Lerp( from.mark, goal.mark, t ) + tangent * pass;
	// A new stride can inherit a narrower pair from a run or a turn.
	// Keep the real print through double support. Open the lane once
	// the toe rises and give it back before the requested heel arrives.
	// Replanning an airborne shoe also keeps its current origin and roll.
	const double lift = arch * arch;
	const double flight = std::lerp( rise * lift, shape( &Key::clearCm ), weight );
	const double room = FMath::SmoothStep( .18, 1.45, flight );
	const double shortage = 14.1 - ( ( toe.mark - loaded.mark ) | outside );
	const double edge = std::max( 0., .5 - std::abs( shortage ) );
	const double flare = std::max( 0., shortage ) + .5 * edge * edge;
	toe.mark += outside * ( room * flare + std::lerp( .71 * close * lift, shape( &Key::heelArcCm ), weight ) );
	toe.yaw = from.yaw + std::remainder( goal.yaw - from.yaw, 2. * M_PI ) * t;
	toe.pitch = FMath::Lerp( from.pitch, goal.pitch, t ) - degree * ( 2.5 + 1.8 * close ) * lift;
	toe.pitch = std::lerp( toe.pitch, std::lerp( from.pitch, goal.pitch, clear( &Key::returnLevel ) ), weight );
    toe.roll = FMath::Lerp( from.roll, goal.roll, t ) +
               degree * ( moving ? 1. : -1. ) * 1.48 * lift * ( 1. - weight );
	toe.clearance = from.clearance * ( 1. - t ) + flight;
	const double peel = std::clamp( heelPitch( origin, loaded ), -7. * degree, 0. );
	const double settle = stopping() ? rest[1 - moving].pitch : 0.;
	const double stay = stopping() && ( poised || step == Step::Gather ) ? loadPitch : std::min( peel, settle );
    loaded.pitch = FMath::Lerp( loadPitch, stay, ease( elapsed / .14 ) );
    loaded.pitch = std::lerp( loaded.pitch, std::lerp( loadPitch, -degree * 35.64, shape( &Key::loadedRoll ) ),
                              weight );
	velocity = ( toe.mark - previous ) / tick;
}
