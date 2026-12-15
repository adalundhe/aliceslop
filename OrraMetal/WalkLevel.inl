// Included inside Walk. The same support clock owns stairs and level stone.
// The stepping boot moves from a measured print, even on interrupted input.
// Phase zero denotes loaded midstance on Nell's left. A first
// transfer out of Listening selects the supporting side before weight
// comes onto the moving pose. After that, retain the motion in progress.
float supportPhase( float previous, bool align ) const {
	constexpr double limit = .115;
	const double heel = ( moving - .552 ) * M_PI;
	if ( step == Step::Start ) {
		const double u = elapsed / duration;
		const double target = heel - 1.34 * ( 1. - u * u );
		if ( align )
			return float( target );
		const double delta = std::remainder( target - previous, 2. * M_PI );
		return previous + float( std::clamp( delta, -limit, limit ) );
	}
	// A brake, gather or restart can replace the end of a step.
	// Finish the remaining arc to its heel. Starting a full swing
	// again with the same leg would turn the pelvis backwards.
	const double left = std::max( 0., duration - elapsed );
	double arc = std::remainder( heel - previous, 2. * M_PI );
	if ( arc < -limit )
		arc += 2. * M_PI;
	return previous + float( std::clamp( arc * tick / ( left + tick ), 0., limit ) );
}

bool approachingHeel() const {
	// After the free heel commits, accept its print before changing
	// clocks. Accelerating it a second time at ground level makes it slip.
	return active() && duration - elapsed < .085;
}
// A rear command can arrive with either leg already in the air.
// Bound the next turn using both current prints, in degrees.
static double turnRoom( double yaw, double intent, const Footprint& left, const Footprint& right,
						double budget ) {
	const double sign = std::copysign( 1., intent );
	double extent = std::abs( intent );
	for ( double heading : { left.yaw, right.yaw } ) {
		const double relative = std::remainder( heading - yaw, 2. * M_PI ) / degree;
		extent = std::min( extent, std::max( 0., budget + sign * relative ) );
	}
	return sign * extent;
}
// The receiving heel opens the turn. The trailing foot completes
// the new heading on its next release.
double bearing( double yaw, FVector along, int side ) const {
	const double target = std::remainder( std::atan2( along.Y, along.X ) - yaw, 2. * M_PI );
	const double support = std::remainder( feet[1 - side].yaw - yaw, 2. * M_PI );
	const double reach = std::clamp( target - support, -degree * 124., degree * 124. );
	return yaw + support + reach + degree * ( side ? 4.3 : -4.3 );
}
static double landingLead( double speed ) {
	return std::min( speed * .274, 32.4 );
}
void stride( FVector origin, double yaw, FVector wish, bool first ) {
	facingStep = directed;
	if ( facingStep ) {
		facingStride( origin, yaw, wish, first );
		return;
	}
	if ( onRun && !first && ( ( feet[moving].mark - feet[1 - moving].mark ) | wish ) < -1. )
		moving = 1 - moving;
	const auto along = wish.GetSafeNormal2D();
	const auto body = local( along, yaw );
	const double turn = std::remainder( std::atan2( along.Y, along.X ) - yaw, 2. * M_PI );
	const int side = first ? int( turn > .5 ) : 1 - moving;
	const double sign = side ? 1. : -1.;
	const double speed = wish.Size2D();
	// A short step out of Listening transfers weight before release.
	// The next heel arrives sooner than at settled pace. Analog
	// changes scale the reach, never the time already spent on a foot.
	const double ratio = std::clamp( speed / double( Orra::YardWalkSpeed ), 0., 1. );
	// Recover sooner when pivoting off a print already behind the hip.
	// A full step here would leave the loaded boot out of leg reach.
	const double behind = ( origin - feet[1 - side].mark ) | along;
	const double recover = ease( ( behind - 8. ) / 16. ) * ease( ( std::abs( body.Y ) - .23 ) / .64 );
	const double interval = first ? .50 : ( step == Step::Start ? .525 : .585 ) - .19 * recover;
	const double backward = ease( -( along | forward( yaw ) ) );
	const double forwardTravel =
		first ? ( 47.5 + 12. * backward ) * ratio : speed * interval + landingLead( speed );
	const double width = 7.15 - 1.1 * ratio + 1.6 * std::abs( body.Y );
	const auto lane = FVector( -along.Y, along.X, 0 );
	Footprint landing{ origin + along * forwardTravel + lane * sign * width, bearing( yaw, along, side ), 0,
					   degree * 11.4 * ratio };
	begin( first ? Step::Start : Step::Travel, side, landing, interval, first ? .15 : .075 );
	onRun = plan( origin, wish, first );
}

void placeRest( FVector end, double yaw ) {
	for ( int i = 0; i < 2; i++ )
		rest[i] = Footprint::listening( i, end, yaw );
}

bool brakingInSwing() const {
	return step == Step::Brake && !facingStep && hold == 0 && from.clearance > .055;
}

static double tangentLimit( double reach ) {
	return 2.4 * reach + 3.;
}

void redirectStep( Step next, Footprint destination, double seconds, double shared ) {
	const double distance = ( destination.mark - feet[moving].mark ).Size2D();
	begin( next, moving, destination, seconds, shared );
	tangent = velocity * ( duration - hold );
	if ( !brakingInSwing() )
		tangent = tangent.GetClampedToMaxSize( tangentLimit( distance ) );
}

void stop( FVector end, double yaw ) {
	placeRest( end, yaw );
	const double left = duration - elapsed;
	const auto delta = rest[moving].mark - feet[moving].mark;
	// Finish a committed catch before the other leg gathers. Redirect an
	// early free pass from its actual velocity. The new support starts flat.
	const bool late = ( left < .076 || ( delta | velocity ) < -.1 ) && ( goal.mark - end ).Size2D() < 37.;
	const double pause = std::clamp( hold - elapsed, 0., .07 );
	const double seconds = late ? std::max( left, double( tick ) ) : std::clamp( left, .185, .37 );
	redirectStep( Step::Brake, late ? goal : rest[moving], seconds, pause );
}

void aim( FVector origin, double yaw, FVector desired, FVector actual ) {
	if ( facingStep ) {
		facingAim( origin, yaw, desired, actual );
		return;
	}
	if ( desired.IsNearlyZero() || step != Step::Travel )
		return;
	const double left = duration - elapsed;
	const auto forwardPath = desired.GetSafeNormal2D();
	const auto side = FVector( -forwardPath.Y, forwardPath.X, 0 );
	const double speed = desired.Size2D();
	const double half = 7.15 - 1.1 * std::min( 1., speed / 118. );
	const double sign = moving ? 1. : -1.;
	const auto drift = ( actual - desired ) * std::min( left, .24 );
	const auto destination = origin + actual * tick + desired * left + forwardPath * landingLead( speed ) +
							 side * ( sign * half ) + drift;
	const auto& loaded = feet[1 - moving];
	const double reversing = ease( -( forwardPath | forward( loaded.yaw ) ) / .64 );
	const double follow = 1. - std::exp( -tick * 16. * ease( ( left - .052 ) / .25 ) );
	const auto advance = ( destination - goal.mark ).GetClampedToMaxSize( 16. );
	// Route the incoming heel around the loaded boot. A reversal
	// needs space across the new bearing. A toe pointing into the new
	// lane also requires enough distance to land beyond it.
	const double heading = bearing( yaw, forwardPath, moving );
	const auto clearance = forward( heading + M_PI_2 );
	const double gap = ( goal.mark + advance - loaded.mark ) | clearance;
	const double forwardToe = std::max( 0., sign * ( forward( loaded.yaw ) | clearance ) );
	const double outside = sign * reversing * std::max( 0., 17. + 18. * forwardToe - sign * gap );
	const auto toe = loaded.mark + forward( loaded.yaw ) * 18.;
	const auto separation = goal.mark + advance - toe;
	const double turningIn = ease( ( sign * ( forward( loaded.yaw ) | side ) - .13 ) / .6 );
	const double acrossToe = ease( ( 18. - std::abs( separation | side ) ) / 10. );
	const double beyond = turningIn * acrossToe * std::clamp( 21. - ( separation | forwardPath ), 0., 14. );
	goal.mark += ( advance + clearance * outside + forwardPath * beyond ) * follow;
	const double turn = heading - goal.yaw;
	goal.yaw += std::clamp( std::remainder( turn, 2. * M_PI ), -.94, .94 ) * follow;
}

void flat( FVector origin, double yaw, double u ) {
	if ( facingStep ) {
		facingArc( origin, yaw, u );
		return;
	}
	auto& free = feet[moving];
	auto& stance = feet[1 - moving];
	const auto prior = free.mark;
	const double s = ease( u ), left = 1. - u;
	const double gap = ( goal.mark - from.mark ).Size2D();
	const double longStep = ease( ( gap - 8. ) / 80. );
	// The departing foot rolls off before it sweeps through. Contract
	// speed just before the heel touches. Retain the incoming tangent
	// through a replan instead of restarting its arc from zero.
	const double early = u * u * left * left;
	const double through = s - .88 * longStep * early * ( 1. + .55 * u );
	double carry = u * left * left;
	if ( brakingInSwing() ) {
		// Reparameterize the bounded Hermite term at q = r*u / d,
		// d = 1 + (r-1)*u. The incoming slope remains one even
		// when the free shoe is already close to its final print.
		// q*(1-q)^2/r peaks at 4/(27*r) and settles with zero slope.
		const double ratio = std::max( 1., tangent.Size2D() / tangentLimit( gap ) );
		const double d = 1. + ( ratio - 1. ) * u;
		carry /= d * d * d;
	}
	free.mark = FMath::Lerp( from.mark, goal.mark, through ) + tangent * carry;
	// While the shins pass, allow for the toes facing across one
	// another. Ease the outward opening away at both ends of swing.
	const double sweep = goal.yaw - from.yaw;
	const double swivel = ease( ( u - .07 ) / .85 );
	free.yaw = from.yaw + swivel * sweep;
	// On a full pivot the knee opens into the next heading before
	// the hips finish. Find the remaining arc through the current
	// toe angle so crossing pi cannot flip the path sideways.
	const double wide = ease( std::abs( sweep ) - 1.8 );
	const double arc = std::remainder( free.yaw - yaw, 2. * M_PI ) + goal.yaw - free.yaw;
	const double guide = yaw + .23 * wide * ease( u / .47 ) * arc;
	const auto outside = forward( guide + M_PI_2 ) * ( moving ? 1. : -1. );
	const double steering = ease( ( std::abs( sweep ) - .18 ) / .74 );
	const double passing = ease( u / .31 ) * ease( left / .30 );
	const double width = ( free.mark - origin ) | outside;
	const double fore = std::abs( ( free.mark - stance.mark ) | forward( guide ) );
	const double close = std::exp( -fore * fore / ( 2. * 21. * 21. ) );
	const double lane = ( stance.mark - origin ) | outside;
	const double tip = ( forward( stance.yaw ) | outside );
	const double forefoot = -( forward( free.yaw ) | outside );
	const double crossed = ( forward( stance.yaw ) | forward( goal.yaw + ( moving ? M_PI_2 : -M_PI_2 ) ) );
	const double intoPath = ease( ( std::max( { forefoot, tip, crossed } ) - .05 ) / .80 );
	const double inside = 10. + close * std::max( 0., lane + 3. + 10. * std::max( 0., tip ) ) +
						  14. * std::max( 0., forefoot ) * close - width;
	const double room = .5 * ( inside + std::sqrt( inside * inside + 25. ) );
	free.mark += outside * ( steering * passing * room );
	velocity = ( free.mark - prior ) / tick;
	free.roll = FMath::Lerp( from.roll, goal.roll, swivel );
	const double pickup = std::min( 1., std::sqrt( gap / 48. ) );
	const double height =
		( step == Step::Gather ? 3. : 4.6 + 1.1 * longStep ) * pickup + 7. * intoPath * steering;
	const double arch = 4. * u * left;
	const double opening = std::pow( arch, 1.28 ) * ( 1. + .22 * ( .5 - u ) );
	free.clearance =
		from.clearance * std::pow( 1. - s, .68 ) + std::max( 0., height - .75 * from.clearance ) * opening;
	// The support unrolls from heel through forefoot. Never rotate a
	// grounded sole about its ankle. The tread hull supplies the lever.
	const double shared = hold > 0 ? ease( elapsed / std::max( hold, .080 ) ) : 0.;
	// Keep rolling over the toe while the other leg catches a stop.
	const double stride = step == Step::Travel || step == Step::Gather ? 1. : 0.;
	const double trail = heelPitch( origin, from );
	const double push = std::min( peel, trail * stride );
	const double departure = FMath::Lerp( from.pitch, push, shared );
	const double throughToe = FMath::Lerp( departure, goal.pitch, ease( ( u - .035 ) / .79 ) );
	free.pitch = throughToe - degree * 6.6 * longStep * ease( u / .16 ) * ( 1. - ease( ( u - .17 ) / .43 ) );
	const double loaded = heelPitch( origin, stance );
	const double settle = stopping() ? rest[1 - moving].pitch : 0.;
	stance.pitch = FMath::Lerp( loadPitch, std::min( settle, loaded ), ease( elapsed / .127 ) );
}
