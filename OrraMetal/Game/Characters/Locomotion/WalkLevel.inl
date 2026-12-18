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
double turnOverFeet( double yaw, double request ) const {
	const double lead = turnRoom( yaw, request, feet[0], feet[1], 74. );
	if ( facingStep || stopping() )
		return lead;
	const double sign = std::copysign( 1., lead );
	const auto rail = feet[1].mark - feet[0].mark;
	const double fore = sign * ( rail | forward( yaw ) );
	if ( fore <= 0. )
		return lead;
	const double width = rail | forward( yaw + M_PI_2 );
	const double bank = std::atan2( width, fore ) / degree;
	const double share = ease( ( fore - 10. ) / 22. );
	const double room = std::max( 0., 8. + bank );
	return sign * FMath::Lerp( std::abs( lead ), std::min( std::abs( lead ), room ), share );
}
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
	return std::min( speed * .253, 29.25 );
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
	const double strideTime = ( step == Step::Start ? .502 : .541 ) - .157 * recover;
	// End support earlier if steering has put the previous footprint
	// inside the bend. Plan the exchange before the rear toe runs out.
	const auto delta = origin - feet[1 - side].mark;
	const double sideCm = std::abs( delta | FVector( -along.Y, along.X, 0. ) );
	const double rear = std::sqrt( std::max( 28. * 28., 45. * 45. - sideCm * sideCm ) );
	// Heading drift between the loaded shoe and the motion request
	// spends the outside leg's reach sooner. The swing needs its own
	// release time after the receiving heel arrives.
	const auto axis = forward( feet[1 - side].yaw );
	const double angle = std::acos( std::clamp( along | axis, -1., 1. ) );
	const double bend = ease( ( angle - .09 ) / .34 );
	// Once the request leads the planted foot by a quadrant, allow
	// both boots to share load longer while turning out of the old path.
	const double pivot = ease( ( angle - .79 ) / .81 );
	const double arcLoad = bend * ( 1. - pivot );
	const double remaining = ( rear - 6. * arcLoad - behind ) / std::max( speed, 1. ) - .104 + .044 * pivot;
	// A crosswise release has the same travel as a long stride.
	// Keep time for the trailing toe to uncross before accepting load.
	const double cross = sign * ( axis.X * along.Y - axis.Y * along.X );
	const double opening = ease( ( -cross - .22 ) / .65 ) * ease( ( 9. - behind ) / 24. );
	const double interval = first
								? .485
								: std::max( .33 + .128 * opening,
											std::min( strideTime, std::max( .33 + .015 * pivot, remaining ) ) );
	const double backward = ease( -( along | forward( yaw ) ) );
	const double forwardTravel =
		first ? ( 44.5 + 11. * backward ) * ratio : speed * interval + landingLead( speed );
	const double width = 6.74 - 1.42 * ratio + 2.1 * std::abs( body.Y );
	const auto lane = FVector( -along.Y, along.X, 0 );
	Footprint landing{ origin + along * forwardTravel + lane * sign * width, bearing( yaw, along, side ), 0,
					   degree * 9.5 * ratio };
	begin( first ? Step::Start : Step::Travel, side, landing, interval,
		   first ? .15 : .072 - .032 * arcLoad + .003 * pivot );
	onRun = plan( origin, wish, first );
}

void placeRest( FVector end, double yaw ) {
	for ( int i = 0; i < 2; i++ )
		rest[i] = Footprint::listening( i, end, yaw );
	if ( poised )
		rest[1] = rearPrint( end, yaw );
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
	if ( desired.IsNearlyZero() || ( step != Step::Travel && step != Step::Start ) )
		return;
	const double left = duration - elapsed;
	const auto forwardPath = desired.GetSafeNormal2D();
	const auto side = FVector( -forwardPath.Y, forwardPath.X, 0 );
	const double speed = desired.Size2D();
	const double half = 6.74 - 1.42 * std::min( 1., speed / double( Orra::YardWalkSpeed ) );
	const double sign = moving ? 1. : -1.;
	// Only an uncommitted boot may redirect. On departure the first
	// print initially follows acceleration, not a full-speed prediction.
	// Aim across the upcoming line of support, then leave the ankle
	// alone as the weight arrives.
	const bool start = step == Step::Start;
	const double courseChange =
		std::abs( std::remainder( std::atan2( desired.Y, desired.X ) - goal.yaw, 2. * M_PI ) );
	const double adjust = start ? ease( ( courseChange - .09 ) / .3 ) : 1.;
	const auto drift = ( actual - desired ) * std::min( left, start ? left * .77 : .24 );
	// Turn toward the arc, not the tangent. Use the lag of the
	// loaded motion behind the current wish as a curvature estimate.
	// An instantaneous reversal gives no evidence of a circular route.
	const auto headingNow = actual.GetSafeNormal2D();
	const double bend =
		std::atan2( headingNow.X * forwardPath.Y - headingNow.Y * forwardPath.X, headingNow | forwardPath );
	const double alignment = forward( feet[1 - moving].yaw ) | forwardPath;
	const double predict = ease( ( alignment - .24 ) / .51 ) * std::clamp( bend, -.13, .13 ) * 3.35 *
						   ease( ( actual.Size2D() - 42. ) / 58. ) *
						   ( 1. - ease( ( std::abs( bend ) - .18 ) / .45 ) );
	const auto ahead = forwardPath * std::cos( predict ) + side * std::sin( predict );
	const auto desiredMark = origin + actual * tick + desired * left + ahead * landingLead( speed ) +
							 FVector( -ahead.Y, ahead.X, 0. ) * ( sign * half ) + drift;
	const auto destination = FMath::Lerp( goal.mark, desiredMark, adjust );
	const auto& loaded = feet[1 - moving];
	const double reversing = ease( -( forwardPath | forward( loaded.yaw ) ) / .64 );
	const double follow = 1. - std::exp( -tick * 16. * ease( ( left - .052 ) / .25 ) );
	const auto advance = ( destination - goal.mark ).GetClampedToMaxSize( 16. );
	// Route the incoming heel around the loaded boot. A reversal
	// needs space across the new bearing. A toe pointing into the new
	// lane also requires enough distance to land beyond it.
	const double heading =
		start ? goal.yaw + adjust * std::remainder( bearing( yaw, ahead, moving ) - goal.yaw, 2. * M_PI )
			  : bearing( yaw, ahead, moving );
	// A pivot seldom reaches the requested heading on the first
	// exchange. Separate across the support axis the free heel can
	// actually reach by touchdown, including the loaded toe sweep.
	const double rem = std::remainder( heading - goal.yaw, 2. * M_PI );
	const double headingStep = std::clamp( rem, -.94, .94 ) * follow;
	const auto clearance = forward( goal.yaw + headingStep + M_PI_2 );
	const double gap = ( goal.mark + advance - loaded.mark ) | clearance;
	const double forwardToe = std::max( 0., sign * ( forward( loaded.yaw ) | clearance ) );
	const double outside = sign * reversing * std::max( 0., 17. + 18. * forwardToe - sign * gap );
	const auto toe = loaded.mark + forward( loaded.yaw ) * 18.;
	const auto separation = goal.mark + advance - toe;
	const double turningIn = ease( ( sign * ( forward( loaded.yaw ) | side ) - .13 ) / .6 );
	const double acrossToe = ease( ( 18. - std::abs( separation | side ) ) / 10. );
	const double beyond = turningIn * acrossToe * std::clamp( 21. - ( separation | forwardPath ), 0., 14. );

	const double turn = std::remainder( heading - loaded.yaw, 2. * M_PI );
	const auto pivot = forward( loaded.yaw );
	const auto across = forward( loaded.yaw + M_PI_2 );
	// Pivoting over the outside leg. Make the braking footprint
	// available to the inside leg before the trailing heel recovers.
	const double reverseStep =
		start || leavingStance ? 0. : ease( ( -( forward( from.yaw ) | forwardPath ) - .38 ) / .58 );
	const double insideTurn = ease( ( sign * turn - 1.35 ) / .65 ) * reversing * reverseStep;
	const auto insidePrint = loaded.mark - pivot * 19. + across * ( sign * 3. );
	const auto steer = advance + clearance * outside + forwardPath * beyond;
	const auto guide = FMath::Lerp( steer, insidePrint - goal.mark, insideTurn );
	const double closure = 1. - std::exp( -tick * 21. * ease( ( left - .038 ) / .2 ) );
	// When the other heel must pass a crosswise stance, allow
	// space on the far side of the loaded toe to land clear.
	const double crossing = reverseStep * turningIn * ease( ( 1. - std::abs( alignment ) ) / .60 );
	const double missing = std::max( 0., 15. - sign * ( ( goal.mark + guide - toe ) | side ) );
	const auto freeGuide = guide + side * ( sign * crossing * missing ) - forwardPath * ( crossing * beyond );
	goal.mark += freeGuide * ( follow + insideTurn * ( closure - follow ) );

	goal.yaw += headingStep;
}

// The ankle and shank pass the other instep before the toe
// leaves its lane. Project both tread profiles onto the swing chord.
// Solve for one arch over the whole free phase. Finite ends allow
// the leg to start behind the planted heel or finish beyond its toe.
// The arch has zero position and derivative at both supports.
double corridor( const Footprint& stance, double sweep, double gap, double longStep ) const {
	if ( gap < 1. )
		return 0.;
	const FVector along = ( goal.mark - from.mark ).GetSafeNormal2D();
	const auto across = FVector( -along.Y, along.X, 0. ) * ( moving ? 1. : -1. );
	const auto fixed = forward( stance.yaw );
	double need = 0., rearNeed = 0.;
	for ( int i = 2; i <= 10; ++i ) {
		const double q = i / 12., left = 1. - q;
		const double chord = q * left, roll = 1. - .52 * ease( ( q - .64 ) / .36 );
		const double through =
			1. - ( 1. - ease( q ) + .88 * longStep * chord * chord * ( 1. + .55 * q ) ) * roll;
		const auto point = FMath::Lerp( from.mark, goal.mark, through ) + tangent * ( chord * left * roll );
		const auto free = forward( from.yaw + ease( ( q - .07 ) / .85 ) * sweep );
		const auto foot = point - stance.mark;
		for ( double a : { -6.7, 0., 7., 14., 20.9 } )
			for ( double b : { -6.7, 0., 7., 14., 20.9 } ) {
				const auto delta = foot + free * a - fixed * b;
				const double ahead = delta | along;
				const double side = delta | across;
				// The lower leg needs the most room at the instep.
				const double radius = a == 0. && b == 0. ? 13. : a <= 7. && b <= 7. ? 11.65 : 8.95;
				const double room = radius - side - .5 * ahead * ahead / radius;
				const double arch = 16. * chord * chord;
				need = std::max( need, room / std::max( .63, arch ) );
				const double posterior = radius + side - .5 * ahead * ahead / radius;
				rearNeed = std::max( rearNeed, posterior / std::max( .63, arch ) );
			}
	}
	const double axis = along | forward( stance.yaw );
	const double progress = ease( ( axis + .95 ) / .68 );
	const double weight = ease( ( gap - 8. ) / 28. );
	return ( threadRear ? -rearNeed : need ) * progress * weight;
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
	// Finish translation before the heel settles. Leave the incoming
	// velocity intact on the way off the floor and during replans.
	const double heel = 1. - .52 * ease( ( u - .64 ) / .36 );
	const double through = 1. - ( 1. - s + .88 * longStep * early * ( 1. + .55 * u ) ) * heel;
	double carry = u * left * left * heel;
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
	// Keep both heels fixed in the stone chart. The shin passes on
	// the outside of a finite tread, never a plane through the hips.
	const double sweep = goal.yaw - from.yaw;
	const double swivel = ease( ( u - .07 ) / .85 );
	free.yaw = from.yaw + swivel * sweep;
	const double steering = ease( ( std::abs( sweep ) - .18 ) / .74 );
	const double passage = corridor( stance, sweep, gap, longStep );
	const double arch = 4. * u * left;
	const auto chord = ( goal.mark - from.mark ).GetSafeNormal2D();
	const auto wing = FVector( -chord.Y, chord.X, 0. ) * ( moving ? 1. : -1. );
	free.mark += wing * ( passage * arch * arch );
	velocity = ( free.mark - prior ) / tick;
	free.roll = FMath::Lerp( from.roll, goal.roll, swivel );
	const double pickup = std::min( 1., std::sqrt( gap / 48. ) );
	// A sole turning end for end must clear the planted toe
	// before lowering its heel. At ordinary bearings stay close
	// to the paving, including at full cadence.
	const double under = ease( ( std::abs( sweep ) - 1.56 ) / 1.15 );
	const double height = 3.05 * under * pickup +
						  ( step == Step::Gather ? 3. : 3.26 + .81 * longStep ) * pickup +
						  1.6 * steering * ease( std::abs( passage ) / 20. );
	const double opening = std::pow( arch, 1.09 ) * ( 1. + .22 * ( .5 - u ) );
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
