// Included in Walk. Keep stance in the actor frame when crouching or
// holding visual focus. The body can travel backwards or on a diagonal
// without sending either toe behind the other ankle. Support still
// belongs to Walk, including actual stair placement and braking.
bool directed = false, facingStep = false;
float lowered = 0;
void facingMode( bool holdHeading, float low ) {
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
	const double along = std::clamp( ( centre - origin ) | axis, -39., 39. );
	auto mark = origin + axis * along + across * ( ( ( post.mark - origin ) | across ) + sign * lane );
	const double toe = sign * ( 5.2 + 2.8 * lowered ) + lateral * ( open ? 12.5 : 4.8 );
	const double rise = ( norm | axis ) * ( 5.9 - 2.9 * lowered );
	return { mark, yaw + degree * toe, 0, degree * rise };
}
void facingStride( FVector origin, double yaw, FVector wish, bool first ) {
	const auto along = wish.GetSafeNormal2D();
	const double side = along | forward( yaw + M_PI_2 );
	const int leading = first ? int( side > .17 ) : 1 - moving;
	const double pace = std::min( 1., wish.Size2D() / Orra::YardWalkSpeed );
	const double duration =
		.433 - .088 * pace - .125 * std::abs( side ) + .008 * lowered + ( first ? .051 : 0. );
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
	if ( wish.IsNearlyZero() )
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
	const double t = ease( u );
	const double arch = 4. * u * ( 1. - u );
	const double pass = u * ( 1. - u ) * ( 1. - u );
	const double close = std::clamp( ( goal.mark - from.mark ).Size2D() / 47., 0., 1. );
	const auto outside = forward( yaw + M_PI_2 ) * ( moving ? 1. : -1. );
	const double rise = ( 3.65 - .93 * lowered ) * std::sqrt( close );
	toe.mark = FMath::Lerp( from.mark, goal.mark, t ) + tangent * pass;
	// Leave the loaded sole in the world, compensate the free one only.
	const double gap = ( toe.mark - loaded.mark ) | outside;
	const double flare = std::max( 0., 14.1 - gap );
	toe.mark += outside * ( flare + .71 * close * arch );
	toe.yaw = from.yaw + std::remainder( goal.yaw - from.yaw, 2. * M_PI ) * t;
	toe.pitch = FMath::Lerp( from.pitch, goal.pitch, t ) - degree * ( 2.5 + 1.8 * close ) * arch * arch;
	toe.roll = FMath::Lerp( from.roll, goal.roll, t ) + degree * ( moving ? 1. : -1. ) * 1.48 * arch;
	toe.clearance = from.clearance * ( 1. - t ) + rise * arch * arch;
	const double peel = std::clamp( heelPitch( origin, loaded ), -7. * degree, 0. );
	const double settle = stopping() ? rest[1 - moving].pitch : 0.;
	loaded.pitch = FMath::Lerp( loadPitch, std::min( peel, settle ), ease( elapsed / .14 ) );
	velocity = ( toe.mark - previous ) / tick;
}
