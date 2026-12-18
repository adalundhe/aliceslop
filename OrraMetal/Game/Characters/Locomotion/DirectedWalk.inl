// Included in Walk. Keep stance in the actor frame when crouching or
// holding visual focus. The body can travel backwards or on a diagonal
// without sending either toe behind the other ankle. Support still
// belongs to Walk, including actual stair placement and braking.
bool directed = false, facingStep = false;
float lowered = 0;
// A settled low stance has its own rear contact. Keep the footprint
// until the next exchange so stepping out always departs from real toes.
bool poised = false;
bool placed() const {
	return active() || poised;
}

static Footprint rearPrint( FVector end, double yaw ) {
	return { end - forward( yaw ) * 36. + forward( yaw + M_PI_2 ) * 14.5, yaw + degree * 12., 0.,
			 -degree * 21. };
}

// Check the rear step on level ground. The approach and the actual
// contact must be available. Stairs retain their surveyed tread solver.
bool roomBehind( const City& city, V3 point, double yaw ) const {
	if ( onRun )
		return false;
	const auto destination = rearPrint( {}, yaw );
	const auto p = point + V3{ float( destination.mark.X ), float( destination.mark.Y ), 0.f };
	if ( std::abs( city.floor( p ) - point.z ) > .2f )
		return false;
	const auto open = city.travel( point, p, 11.f, 42.f );
	return simd_length_squared( p.xy - open.xy ) < .001f;
}

void prepareRear( const City& city, V3 point, double yaw, float lowRate ) {
	// On a rise let the old toe come through while both knees still bend.
	if ( !poised && ( lowered < .19f || lowRate < 0.f ) )
		return;
	const bool open = lowered > .18f && lowRate >= 0.f && roomBehind( city, point, yaw );
	if ( open == poised )
		return;
	const FVector origin( point.x, point.y, 0. );
	if ( !active() && !poised ) {
		for ( int i = 0; i < 2; i++ )
			feet[i] = Footprint::listening( i, origin, yaw );
	}
	poised = open;
	placeRest( origin, yaw );
	if ( !active() ) {
		facingStep = true;
		begin( Step::Gather, 1, rest[1], open ? .305 : .245, open ? .047 : .008 );
	} else if ( step == Step::Gather && moving == 1 ) {
		redirectStep( Step::Gather, rest[1], open ? .305 : .245, 0. );
	}
}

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
	// Step through with the free rear shoe for a forward departure.
	const bool through = poised && ( along | forward( yaw ) ) > .6;
	const int leading = first ? int( through || side > .17 ) : 1 - moving;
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
	// A new stride can inherit a narrower pair from a run or a turn.
	// Keep the real print through double support. Open the lane once
	// the toe rises and give it back before the requested heel arrives.
	// Replanning an airborne shoe also keeps its current origin and roll.
	const double lift = arch * arch;
	const double flight = rise * lift;
	const double room = FMath::SmoothStep( .18, 1.45, flight );
	const double shortage = 14.1 - ( ( toe.mark - loaded.mark ) | outside );
	const double edge = std::max( 0., .5 - std::abs( shortage ) );
	const double flare = std::max( 0., shortage ) + .5 * edge * edge;
	toe.mark += outside * ( room * flare + .71 * close * lift );
	toe.yaw = from.yaw + std::remainder( goal.yaw - from.yaw, 2. * M_PI ) * t;
	toe.pitch = FMath::Lerp( from.pitch, goal.pitch, t ) - degree * ( 2.5 + 1.8 * close ) * lift;
	toe.roll = FMath::Lerp( from.roll, goal.roll, t ) + degree * ( moving ? 1. : -1. ) * 1.48 * lift;
	toe.clearance = from.clearance * ( 1. - t ) + flight;
	const double peel = std::clamp( heelPitch( origin, loaded ), -7. * degree, 0. );
	const double settle = stopping() ? rest[1 - moving].pitch : 0.;
	loaded.pitch = FMath::Lerp( loadPitch, std::min( peel, settle ), ease( elapsed / .14 ) );
	velocity = ( toe.mark - previous ) / tick;
}
