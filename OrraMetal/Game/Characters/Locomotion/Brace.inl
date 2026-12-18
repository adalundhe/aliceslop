// The trunk is a set of driven, critically damped coordinates. A sudden
// change of opponent, contact or support changes the target, never the
// position or velocity of a joint. Fixed step, seconds, cm and degrees.
struct Follow {
	float rate = 0;
	void take( float& x, float target, float speed ) {
		const float a = x - target, b = rate + speed * a;
		const float decay = expf( -speed * tick );
		x = target + ( a + b * tick ) * decay;
		rate = ( rate - b * speed * tick ) * decay;
		if ( target == 0.f && std::abs( x ) < .00001f && std::abs( rate ) < .0001f )
			x = rate = 0;
	}
};
#include "Game/Characters/Locomotion/Carriage.inl"
#include "Game/Characters/Locomotion/GuardResponse.inl"
Carriage::Signal guardPose[2]{};
combat::Pose action{};
void prepareAction() {
	if ( !counter.active() && !counter.guard && !bridge && !action.amount && !supportArm.cuff &&
		 !supportArm.upper && !supportArm.lower && !guardPose[0].x && !guardPose[0].v.rate && !guardPose[1].x &&
		 !guardPose[1].v.rate )
		return;
	// Held protection ends on release. The two shoulders still have inertia.
	// The initial edge owns the rise. Adding both weights while
	// entering the same gesture would almost double wrist speed.
	const auto sustain = combat::sustained( counter );
	guardPose[0].aim( ( sustain & 1 ) ? 1.f : 0.f, 19.f );
	guardPose[1].aim( ( sustain & 2 ) ? 1.f : 0.f, 19.f );
	auto held = [&]( combat::Pose p ) { return combat::withGuard( p, guardPose[0].x, guardPose[1].x ); };
	if ( !counter.linked() ) {
		bridge.reset();
		supportArm = Counter::endpoint( counter );
		action = held( combat::targetPose( counter ) );
		return;
	}
	const auto out = counter.outgoing(), in = counter.incoming();
	const auto from = combat::targetPose( out );
	const auto to = combat::targetPose( in, combat::Entry::Joined );
	const float u = combat::handoff( counter );
	auto& pair = bridge.emplace( ArmTransition{ { held( from ), Counter::endpoint( out ) },
												{ held( to ), Counter::endpoint( in, combat::Entry::Joined ) },
												u } );
	action = held( combat::between( from, to, u ) );
	// Only pressure reaches the digits during a handoff. Both individual
	// arm goals remain available to the angular solve below.
	supportArm = {};
	supportArm.cuff = std::lerp( pair.from.offer.cuff, pair.to.offer.cuff, u );
	if ( supportArm.cuff > 0.f ) {
		auto height = []( const Counter::Offer& p ) { return p.cuff * p.lift; };
		supportArm.lift = std::lerp( height( pair.from.offer ), height( pair.to.offer ), u ) / supportArm.cuff;
	}
}
Follow seatHeight, seatX, seatY, thoracic, sway, yield, cervical, nod, curl;
float roundBack = 0;
void receive( const Perception& cue, const attention::Notice& notice, bool hit, V3 shock, float yaw,
			  float elevation, float aim, float guard ) {
	if ( hit ) {
		pressed = cue.press > .02f;
		hold = 0;
	}
	if ( pressed && elapsed > .294f && cue.press > .956f )
		hold += tick;
	const float sec = std::max( 0.f, elapsed - hold );
	auto pulse = [&]( float start, float peak, float wait, float end ) {
		return Counter::arc( sec, start, peak, wait, end );
	};
	const auto& t = transfer;
	const auto& c = counter;
	const float width = t.width, braces = std::abs( t.open );
	const float side = c.turnSide();
	const float strength = notice.warning * ( .19f + .81f * cue.breadth );
	lag( protect, strength, .057f, .153f );
	lag( overhead, notice.overhead, .063f, .166f );
	const float shelter = unit( .67f * protect + .57f * overhead );
	const float directed = std::clamp( shock.y, -1.f, 1.f );
	const float reverse = std::max( 0.f, -shock.x );
	const float under = pressed ? pulse( 0, .193f, .354f, .868f ) : 0.f;
	const float depthLoad = pressed ? pulse( 0, .184f, .33f, .894f ) : 0.f;
	const float blow = pressed || localized ? 0.f : impact;
	const float recoil = blow * pulse( 0, .109f, .139f, .379f );
	const float body = blow * pulse( .036f, .179f, .22f, .579f );
	const float step = blow * pulse( .124f, .247f, .307f, .687f );
	const float rise = blow * pulse( .229f, .409f, .448f, .877f );
	float bow = std::abs( t.push );
	float loaded = unit( c.loaded + .57f * c.fold );
	// Keep the placed boot and the bilateral reach limit. Reuse the filtered
	// shoulder response so a brief occlusion cannot straighten a
	// planted knee suddenly.
	float accept = 1.f;
	if ( c.phase == Counter::Phase::Return || ( bridge && c.tail.resultAge ) ) {
		// Use the seat travel in cm. Keep receiving a
		// downward load longer than a lateral deflection. A second
		// gesture inherits the outgoing share of the preceding one.
		const float descentCm = returned.awake ? -returned.centre.value().z : 0.f;
		const float releaseTicks = 21.f + 19.f * ramp( descentCm, .25f, 4.1f );
		auto unload = [&]( int age ) { return 1.f - ramp( age, 1.f, releaseTicks ); };
		if ( c.phase == Counter::Phase::Return )
			accept = unload( c.resultAge );
		if ( bridge && c.tail.resultAge )
			accept = std::lerp( unload( c.tail.resultAge + c.age ), accept, bridge->u );
	}
	float stance = t.lower;
	if ( t.age ) {
		const float urgency = unit( .78f * protect + .60f * overhead );
		const float open = 1.f - c.gather;
		const float engage = ( 1.f - open * open * open ) * accept;
		const float ready = .4f + .6f * urgency;
		stance *= ready + ( 1.f - ready ) * engage;
	}
	// The planted leg extends while the arms continue around. A
	// large return arc alone cannot trigger a second landing.
	float height = stance + 1.86f * braces + 3.16f * shelter * ( 1.f - bow ) + 3.f * c.fold * accept +
				   3.23f * c.sag + 7.52f * body + 7.19f * step + 3.8f * rise;
	float withdrawal = -t.backward - 2.89f * braces - 1.3f * shelter - 3.2f * loaded + 10.4f * c.answer +
					   4.7f * rise + 8.9f * shock.x * body - 4.35f * step;
	float slide = 13.4f * t.seat - 7.1f * t.unload + 2.24f * t.open + 2.16f * side * loaded -
				  6.7f * side * c.answer + 8.8f * directed * body - 3.71f * directed * rise;
	const float free = 1.f - depthLoad;
	const float coil = injury.tuck.value() * free;
	const float absorbed = injury.weight.value() * free;
	const float away = injury.list.value() * free;
	const float kick = injury.recoil.value() * free;
	const float turn = injury.axial.value() * free;
	const float unwind = injury.release.value() * free;
	height += 6.2f * coil + 4.1f * absorbed;
	withdrawal += 6.3f * kick - 3.4f * coil;
	slide += 6.23f * away - 2.7f * unwind;
	// Arrival, injury and support can constrain both voluntary goals.
	const float room = ( 1.f - .77f * body ) * ( 1.f - .45f * shelter );
	height += action.centre.z * room * accept;
	withdrawal += action.centre.x * room;
	slide += action.centre.y * room;
	// A lateral transfer moves the seat across the prints. Only
	// vertical impulse changes its height. Both treads remain owned by
	// the existing support solve including its bilateral reach limit.
	V3 spin{};
	if ( returned.awake ) {
		spin = returned.rotation.value() * free;
		const auto seat = returned.centre.value() * free;
		height = std::max( 0.f, height - seat.z );
		withdrawal += seat.x;
		slide += seat.y;
	}
	seatHeight.take( dip, height * ( 1.f - under ) + 29.8f * under, 49.f );
	seatX.take( sit, withdrawal * ( 1.f - depthLoad ) - 18.7f * depthLoad, 42.f );
	seatY.take( shift, slide * ( 1.f - .55f * depthLoad ) + 2.5f * depthLoad, 41.f );
	// Keep a clear diagonal under the approaching palm. In a direct
	// arrival the chest draws back. A broad near-side sweep banks the
	// shoulders toward the free boot. The upper back rounds before
	// the knees reach full compression and uncurls last.
	const float sweep = unit( ( width - .49f ) * 2.7f );
	// A narrow arrival drives the shoulder forward. A wide arrival
	// turns the upper ribs into the existing lateral transfer.
	const float across = supportArm.cuff * ( 1.f - supportArm.lift );
	const float tiltAway = across * ( 2.f * sweep - 1.f );
	const float track = yaw * aim * ( 1.f - .88f * depthLoad );
	const float turnGoal = 6.f * across - 5.f * tiltAway + .19f * track - ( 11.f + 9.f * sweep ) * t.open +
						   side * ( -13.8f * c.gather + 41.f * c.answer - 6.2f * c.settle ) +
						   directed * ( 44.f * recoil - 16.3f * rise ) + 11.6f * depthLoad;
	const float droop = 4.2f * guard + 6.f * shelter + 8.7f * braces + 6.1f * loaded + 16.4f * body +
						7.2f * step + 10.f * depthLoad;
	const float roll = 6.5f * tiltAway + ( 8.2f + 6.4f * sweep ) * t.open - 4.7f * t.unload +
					   side * ( 6.8f * loaded - 13.45f * c.answer ) +
					   directed * ( 24.4f * body - 12.6f * rise ) + 6.4f * depthLoad;
	const float arch = 3.7f * tiltAway + bow * ( 11.1f - 8.1f * sweep ) - 4.4f * t.support + 3.5f * shelter -
					   6.4f * c.fold - 14.35f * c.answer - 6.7f * c.sag + 22.7f * reverse * recoil -
					   12.9f * step - 13.1f * rise;
	thoracic.take( twist, turnGoal + spin.z + action.ribs.y * room * free + 28.4f * turn - 11.2f * unwind,
				   42.f );
	sway.take( bank,
			   ( roll - spin.x + action.ribs.z * room + 18.6f * away - 6.7f * unwind ) *
				   ( 1.f - .57f * depthLoad ),
			   39.f );
	yield.take( lean,
				( arch - spin.y + action.ribs.x * room - 19.5f * coil - 12.2f * kick + 7.4f * absorbed ) *
						( 1.f - depthLoad ) -
					30.f * depthLoad,
				44.f );
	curl.take( roundBack, droop + action.round * room * free + 23.2f * coil + 6.34f * absorbed, 38.f );
	float scan = .55f * track - .54f * twist - 11.6f * directed * recoil;
	float pitch = .49f * elevation * aim * ( 1.f - .93f * depthLoad ) - 3.3f * guard - 13.6f * braces -
				  4.86f * loaded - 19.f * body - 13.f * depthLoad + 5.7f * c.answer;
	if ( action.sight.influence > 0.f ) {
		// The eyes lead. The neck accepts the slower share as the seat
		// moves, leaving the remaining excursion to the two sockets.
		const float share = action.sight.influence * turnRoom() * free;
		const V3 ray = action.sight.pointCm - V3{ 6.16f + sit, shift, 154.92f - dip };
		const float aimYaw = std::atan2( ray.y, ray.x ) / degree;
		const float aimPitch = std::atan2( ray.z, simd_length( ray.xy ) ) / degree;
		scan += share * ( .55f * aimYaw - .23f * twist );
		pitch += share * ( .49f * aimPitch - .15f * lean );
	}
	cervical.take( pan, std::clamp( scan + 18.9f * injury.neck.value() * free, -44.f, 44.f ), 24.f );
	nod.take(
		tilt,
		std::clamp( pitch + .27f * spin.y - 12.6f * coil + 8.8f * injury.lift.value() * free, -34.f, 22.f ),
		31.f );
	brace = unit( .55f * shelter + .29f * braces + .18f * bow + .91f * under + .84f * body + .31f * rise +
				  .78f * c.gather + .54f * c.extension );
	receipt = unit( .95f * recoil + .73f * step + depthLoad );
	sideLoad = directed * ( body + .34f * rise );
	depth = depthLoad;
}

static FQuat spinOf( M4 m ) {
	auto q = simd_quaternion( m ).vector;
	return FQuat( q.x, q.y, q.z, q.w );
}
static FVector at( const M4& m, FVector p ) {
	auto v = simd_mul( m, V4{ float( p.X ), float( p.Y ), float( p.Z ), 1 } );
	return FVector( v.x, v.y, v.z );
}

// Reach in a broad arc toward the actual moving skull. Solve each
// elbow on its own hinge circle, preserving the measured two lengths.
// The free hand, forearm and sleeve cap have separate trajectories.
std::optional<ArmReach::Pose> reach( const M4 ( &bone )[18], int side, float mobility,
									 const ArmReach::Pivots& bind, const combat::Pose& action,
									 const Counter::Offer& shell ) const {
	const float sign = side ? 1.f : -1.f;
	const int first = 3 + 3 * side;
	const auto& p = physicalArmPaths( side );
	float pull = unit( ( .56f * p[Deltoid].pull + .44f * p[Brachialis].pull ) * mobility );
	float shrug = p[Trapezius].pull * mobility;
	const auto armLoad = response[side].demand();
	const float free = mobility * ( 1.f - depth );
	const float fold = armLoad.x * free;
	const float carryLoad = armLoad.y * free;
	const float fan = armLoad.z * free;
	const auto& [upper, hinge, wrist] = bind;
	const float offer = side ? 0.f : shell.cuff * free * ( 1.f - receipt );
	const float lift = offer > 0.f ? shell.lift : 0.f;
	const float broad = offer > 0.f ? Counter::ease( shell.breadth, .42f, .90f ) : 0.f;
	const float task = action.armWeight( side ) * free * ( 1.f - .73f * receipt ) * ( 1.f - offer );
	const bool quiet = pull + shrug + fold + carryLoad + fan + task + offer < .00001f;
	if ( quiet && !bridge ) {
		return {};
	}
	auto s = at( bone[first], upper ), e = at( bone[first + 1], hinge ), w = at( bone[first + 2], wrist );
	auto chest = spinOf( bone[1] );
	auto originalUpper = spinOf( bone[first] ), originalFore = spinOf( bone[first + 1] ),
		 originalHand = spinOf( bone[first + 2] );

	if ( quiet ) {
		return ArmReach::Pose{ s, e, w, originalUpper, originalFore, originalHand };
	}
	auto along = chest.RotateVector( { 1, 0, 0 } ), across = chest.RotateVector( { 0, sign, 0 } );
	// Shrug travels around the sternum, then the sleeve turns forward
	// while the wrist moves clear of the brooch. One palm stays lower.
	const double forwardLoad = sign * transfer.push * ( 1.f - .75f * depth );
	auto raised =
		s + chest.RotateVector( { ( 2.4 + forwardLoad ) * shrug, ( -1.27 - .61 * forwardLoad ) * sign * shrug,
								  ( 3.17 - .86 * forwardLoad ) * shrug } );
	raised += chest.RotateVector(
		{ 1.4 * fold - 1.9 * fan, sign * ( 1.7 * fan - .92 * fold ), 3.5 * fold + .75 * fan } );
	if ( task > 0.f ) {
		const auto& goal = side ? action.right : action.left;
		raised += chest.RotateVector( FVector( .089 * ( goal.x - 15 ), .05 * ( goal.y - 22 * sign ),
											   .10 * ( goal.z - 117 ) ) ) *
				  task;
	}
	if ( offer > 0.f )
		raised += FVector( 3.1 + 1.3 * ( 1. - lift ), -1.6 + 2.5 * lift, 1.6 ) * offer;
	auto skullPoint = at( bone[2], skull );
	// The upper glove sweeps off the cheek and leaves space for the hair.
	// The occupied arm catches lower against the ribs. A rising elbow
	// must carry its attachment to the open side, never across the face.
	auto ceiling = skullPoint + along * ( 27.8 - 4.55 * depth - 1.4 * sideLoad ) +
				   across * ( 14.15 + 1.4 * depth - 1.56 * sideLoad ) +
				   FVector( 0, 0, 1.52 - 2.55 * depth + 1.93 * overhead + 2.7 * sideLoad );
	// When the chest folds the forearm stays above the gathered skirt.
	// Lift in actor up. A chest-space lift rotates away from the glove.
	auto lower = at( bone[1], FVector( 19.6 + 6.3 * receipt, 25.6 - 5.4 * depth + 4.5 * sideLoad,
									   118.7 + 6.6 * receipt - 7.4 * sideLoad ) ) +
				 FVector( 0, 0, 17.35 * depth );
	shell.gesture( bone[1], ceiling, lower );
	float open = 4.f * pull * ( 1.f - pull );
	const auto cover = FMath::Lerp( w, side ? lower : ceiling, pull ) +
					   along * ( ( side ? 4.7 : 11.6 ) * open ) + across * ( ( side ? 8.9 : 7.7 ) * open );
	auto tip = task > 0.f || offer > 0.f ? w : cover;
	if ( task > 0.f ) {
		const auto goal = side ? action.right : action.left;
		tip = FMath::Lerp( tip, at( bone[1], FVector( goal.x, goal.y, goal.z ) ), task );
		const double arc = task * ( 1. - task );
		tip += ( along * ( side ? 47. : 20. ) + across * ( side ? 16. : 9. ) ) * arc;
	}
	FVector bearing{};
	if ( offer > 0.f ) {
		// The socket follows the torso. As the cuff turns upward the
		// elbow rises independently and the hand travels across it.
		const auto lateral = FMath::Lerp( FVector( 36., -12., 18. ), FVector( 32., -18., 26. ), broad );
		bearing = FMath::Lerp( lateral, FVector( 22., 19., 25. ), lift );
		tip = FMath::Lerp( tip, raised + bearing, offer );
	}
	if ( task > 0.f || offer > 0.f ) {
		// Both targets already have their own rise. Let the wrist travel
		// once, in the space left after the socket and target have moved.
		const auto residual = ( cover - w ) * ( ( 1. - task ) * ( 1. - offer ) );
		const double supported = unit( protect + overhead + receipt + depth );
		tip = w + ArmReach::combine( residual, tip - w, supported );
	}
	// Keep the effect outside the offered cuff target. At a full
	// offer its wrist position supersedes every earlier reach goal.
	if ( returned.awake ) {
		const auto pad = returned.arm[side].value() * free;
		const auto opposite = returned.arm[1 - side].value() * free;
		const FVector displacement( pad.x, pad.y, pad.z );
		raised += displacement * ( .29 + .31 * task );
		tip += displacement - FVector( opposite.x, opposite.y, opposite.z ) * .14;
	}
	// A stung arm folds toward its own ribs. The opposite forearm
	// reaches across the line of the fall without crossing the chest.
	// Both goals precede the analytic elbow and twist distribution.
	const float draw = unit( .83f * fold + .54f * carryLoad );
	const FVector cradlePoint =
		at( bone[1], FVector( side ? 20. : 14., sign * ( side ? 21.3 : 14.4 ), side ? 114.3 : 121. ) ) +
		along * ( 6.2 * fold ) + across * ( 4.1 * fold - 3.7 * carryLoad );
	const FVector counterweight = raised + across * ( side ? 32. : 41.2 ) + along * ( side ? 21.4 : -5.5 ) +
								  FVector( 0, 0, -17.2 + 8.3 * fan );
	tip = FMath::Lerp( FMath::Lerp( tip, cradlePoint, draw ), counterweight, fan );
	double a = ( hinge - upper ).Size(), b = ( wrist - hinge ).Size();
	auto ray = ( tip - raised ).GetSafeNormal( 1.e-6, along );
	// Decelerate through the last few centimetres of reach.
	// A hard stop straightens the elbow in a single tick then snaps
	// it back as soon as the returning hand crosses the limit.
	const double stop = a + b - .24;
	const double zone = 7.8;
	const double r = ( tip - raised ).Size();
	const double out = std::max( 0., r - stop + zone );
	const double inner = std::max( 0., 22.6 - r );
	double distance =
		r - out + out / std::hypot( 1., out / zone ) + inner - inner / std::hypot( 1., inner / 4.8 );
	// Keep the exact incoming wrist until the new constraint owns it.
	if ( task > 0.f ) {
		double mix = unit( ( task + pull + fold + carryLoad + fan ) / .17f );
		distance = std::min( a + b - .001, r + mix * ( distance - r ) );
	}
	tip = raised + ray * distance;
	double projection = ( a * a - b * b + distance * distance ) / ( 2. * distance );
	auto base = ( w - s ).GetSafeNormal();
	FVector departure = FQuat::FindBetweenVectors( base, ray ).RotateVector( e - s );
	auto pole = [&]( FVector v ) { return ( v - ray * ( v | ray ) ).GetSafeNormal( 1.e-8, across ); };
	auto start = pole( departure );
	auto guide = pole( across * ( side ? .58 - .28 * depth : .73 + .26 * depth ) +
					   along * ( side ? -.21 : .41 ) + FVector( 0, 0, side ? -1.2 : -.84 ) );
	auto mid = pole( across + FVector( 0, 0, -.36 ) );
	float spread = unit( ramp( pull, .02f, .78f ) + .85f * draw + .48f * fan );
	const auto counterPole = pole( across * .76 - along * .63 + FVector( 0, 0, -.95 ) );
	guide = pole( FMath::Lerp( guide, counterPole, unit( .71f * draw + fan ) ) );
	auto direction = pole( FMath::Lerp( start, guide, spread ) + mid * ( .95 * open ) );
	if ( offer > 0.f ) {
		const auto lateral = FMath::Lerp( FVector( .83, -.56, -.21 ), FVector( .87, -.64, .02 ), broad );
		const auto support = FMath::Lerp( lateral, FVector( .42, -.80, .44 ), lift );
		direction = ArmReach::guide( ray, direction, bearing, support, offer );
	}
	// The carried pose and the idle gesture use the same elbow
	// preference and swing limit. This grip constrains the attachment
	// in the local wrist frame and leaves axial travel to the radius.
	static constexpr ArmReach grip{ .81, .13, 1.04, .29 };
	const bool occupied = side && task > 0.f;
	FVector attachment, forearm, adjustment;
	if ( occupied ) {
		const auto frame = pole( across * .77 - along * .48 + FVector( 0, 0, -1. ) );
		direction = pole( FMath::Lerp( direction, frame, task * .84f ) );
		const auto v = combat::attachmentAxis(), f = action.focus;
		attachment = { v.x, v.y, v.z };
		forearm = ( wrist - hinge ).GetSafeNormal();
		const auto goal = chest.RotateVector( FVector( f.x, f.y, f.z ) );
		const auto turn = FQuat::FindBetweenVectors( originalHand.RotateVector( attachment ), goal );
		adjustment = turn.ToRotationVector();
		direction = grip.pole( ray, direction, ( turn * originalHand ).RotateVector( forearm ), task );
	}
	auto bend =
		raised + ray * projection + direction * std::sqrt( std::max( 0., a * a - projection * projection ) );
	auto qUpper =
		FQuat::FindBetweenVectors( originalUpper.RotateVector( hinge - upper ), bend - raised ) * originalUpper;
	auto arm = qUpper * originalUpper.Inverse() * originalFore;
	auto qFore = FQuat::FindBetweenVectors( arm.RotateVector( wrist - hinge ), tip - bend ) * arm;
	// The palm line comes from the exported middle metacarpal. Resolve
	// its turn only after the elbow. Keep each forearm's axial roll.
	const auto& knuckle = OrraGlove::Bones[side][2][1].Head;
	auto carried = qFore * originalFore.Inverse() * originalHand;
	auto finger = carried.RotateVector( knuckle - wrist ).GetSafeNormal();
	auto reach = ( tip - bend ).GetSafeNormal();
	auto shade =
		( FVector( 0, 0, 1 ) - across * ( .26 + .26 * depth ) - along * ( .17 + .39 * depth ) ).GetSafeNormal();
	auto cradle = ( along * .65 - FVector( 0, 0, .47 ) + across * .16 ).GetSafeNormal();
	auto aim = ( side ? reach * .48 + cradle * .52 : reach * .56 + shade * .44 ).GetSafeNormal( 1.e-6, reach );
	const auto protectRib = ( reach * .51 - across * .53 + FVector( 0, 0, .58 ) ).GetSafeNormal();
	aim = FMath::Lerp( aim, protectRib, draw ).GetSafeNormal( 1.e-6, aim );
	auto delta = FQuat::FindBetweenVectors( finger, aim );
	auto rotation = delta.ToRotationVector().GetClampedToMaxSize( .87 );
	auto glove =
		FQuat::MakeFromRotationVector( rotation * unit( ramp( pull, .17f, .92f ) + .66f * draw ) ) * carried;
	const float carriedWeight = occupied ? task * ( 1.f - draw ) * ( 1.f - fan ) : 0.f;
	if ( occupied ) {
		const auto goal = FQuat::MakeFromRotationVector( adjustment * carriedWeight ) * originalHand;
		const double residual = 1. - carriedWeight;
		glove = FQuat::Slerp( glove, goal, 1. - residual * residual * residual );
	}
	auto relative = qUpper.Inverse() * qFore;
	auto hand = qFore.Inverse() * glove;
	// Give the radius its share across the whole movement. Limit the
	// slope to 1.5 so a change of shoulder load cannot flood the wrist.
	const float axial = carriedWeight * ( 1.5f - .5f * carriedWeight );
	Orra::DistributeTwist( true, hinge - upper, wrist - hinge, relative, hand,
						   unit( pull + fan + draw + task ) * ( 1.f - axial ) );
	if ( occupied ) {
		ArmReach::align( attachment, forearm, relative, hand, axial, -1.49,
						 counter.performance ? ArmReach::Demand::Travel : ArmReach::Demand::Contact );
		hand = grip.orient( hand, attachment, attachment, Counter::ease( carriedWeight, 0, .34f ) );
	}
	if ( offer > 0.f ) {
		const auto radial = ( wrist - hinge ).GetSafeNormal();
		// Rotation follows elevation. The distal arc trails the elbow
		// during lateral travel and catches it at full extension.
		const double lag = offer * ( 1. - offer ) * ( 1. - lift );
		ArmReach::mounted( radial, relative, std::lerp( 1.43, .49, double( lift ) ), offer - .55 * lag );
		const auto distal = ( knuckle - wrist ).GetSafeNormal();
		const auto flexed =
			FMath::Lerp( FVector( -.52, .35, .56 ), FVector( .16, .81, -.51 ), lift ).GetSafeNormal();
		const auto target = ( qUpper * relative ).Inverse().RotateVector( flexed );
		const auto folded = FQuat::FindBetweenNormals( distal, target );
		static constexpr ArmReach freeWrist{ .81, .13, .77, .24 };
		hand = FQuat::Slerp( hand, freeWrist.orient( folded, distal, radial, 1. ), offer - .75 * lag );
	}
	qFore = qUpper * relative;
	const ArmReach::Pose pose{ raised, bend, tip, qUpper, qFore, qFore * hand };
	if ( !occupied )
		return pose;
	static constexpr auto& fit = resources::CarriedReach::Nell.data;
	static_assert( ArmReach::valid( fit ) );
	const auto g = combat::startCm;
	const auto offset = FVector( g.x, g.y, g.z ) - wrist;
	return ArmReach::around( pose, { attachment, offset, forearm, sign }, fit,
							 Counter::ease( carriedWeight, 0, .34f ) );
}

void gather( M4 ( &bone )[18], int side, float mobility, std::optional<double> supportZ ) const {
	const float sign = side ? 1.f : -1.f;
	const int first = 3 + 3 * side;
	const ArmReach::Pivots bind{
		{ -1, 15.75 * sign, 135.6 }, { -3.88, 21.915 * sign, 107.7 }, { 8.015, 26.673 * sign, 88.668 } };
	auto resolve = [&]( const ArmPlan& p ) {
		return reach( bone, side, mobility, bind, p.task, p.offer ).value();
	};
	auto write = [&]( ArmReach::Pose pose ) {
		if ( returned.awake ) {
			// Nell's fitted head and closed hand in bind centimetres.
			// The sleeve shell measured here ends at the leather cuff.
			const ArmReach::Ovoid head{
				at( bone[2], { .55, 0., 155.5 } ), spinOf( bone[2] ), { 10.2, 8.2, 9.6 } };
			pose = ArmReach::clearBody( pose, head, { 6.38, 3.61, 5.46, 7.2 } );
		}
		if ( side && supportZ ) {
			const auto tip = combat::endCm;
			const auto pad = FVector( tip.x, tip.y, tip.z ) - bind.wrist;
			pose = ArmReach::support( pose, pad, { FVector( 0., 0., 1. ), *supportZ }, combat::tipRadiusCm );
		}
		bone[first] = transform( bind.upper, pose.root, pose.upper );
		bone[first + 1] = transform( bind.hinge, pose.bend, pose.fore );
		bone[first + 2] = transform( bind.wrist, pose.tip, pose.hand );
	};
	if ( bridge )
		write( resolve( bridge->from ).toward( resolve( bridge->to ), bind, bridge->u ) );
	else if ( auto pose = reach( bone, side, mobility, bind, action, supportArm ) )
		write( *pose );
}
// Each finger has its own share of the involuntary grasp. The
// occupied hand keeps its tool. Counterbalance opens the free hand.
void flinch( int side, HandKey& key ) const {
	if ( !side ) {
		const auto fold = supportArm.cuff;
		key.grip += .71f * fold;
		key.cup += .23f * fold;
		key.wrap += .34f * fold * fold;
	}
	const auto& arm = injury.side[side];
	const float curl = ( side ? .29f * action.grip : 0.f ) + arm.sting.value() * ( side ? .51f : 1.f );
	const float hold = arm.carry.value() * ( side ? .42f : 1.f );
	const float open = ( side ? 0.f : .21f * action.grip ) + arm.open.value() * ( side ? .12f : 1.f );
	if ( curl + open + hold < .00001f )
		return;
	key.grip += .39f * curl;
	key.oppose += .27f * hold - .12f * open;
	key.cup += .26f * hold - .19f * open;
	for ( int d = 0; d < 5; d++ ) {
		const float flex = ( .23f + .061f * d ) * curl + ( .11f + .037f * d ) * hold;
		key.base[d] += flex - .28f * open;
		key.middle[d] += 1.23f * flex - .19f * open;
		key.tip[d] += .62f * flex - .08f * open;
		key.spread[d] += ( .42f - .038f * d ) * open - .23f * curl;
	}
}

// The lumbar, middle thoracic and upper thoracic weights sum to one.
// Bend each child about its parent's current, already moved attachment.
void carry( M4 ( &bone )[18], float mobility, std::optional<double> supportZ ) const {
	float response = injury.tension() + orient + attention + anticipation + release + .24f * dip + brace +
					 transfer.support + action.amount;
	// The muscular release outlives a voluntary gesture. Include the
	// actual upper and lower arm state before putting the solve to sleep.
	const float armMobility = mobility;
	for ( const auto& arm : paths )
		response =
			std::max( response, std::max( { arm[Deltoid].pull, arm[Brachialis].pull, arm[Trapezius].pull } ) );
	mobility *= ramp( response, 0, .19f );
	if ( response < .00001f && !carriage.active() &&
		 std::abs( repose.yaw ) + std::abs( repose.pitch ) + std::abs( repose.roll ) < .00001f &&
		 std::abs( pan ) + std::abs( tilt ) + std::abs( lean ) + std::abs( bank ) + std::abs( twist ) < .0001f )
		return;
	auto turnAround = [&]( int joint, FVector p, FRotator angle ) {
		auto pivot = at( bone[joint], p );
		return transform( pivot, pivot, angle.Quaternion() );
	};
	FRotator trunk{ ( .85f * mid[Intercostal].pull - 1.26f * mid[Abdominal].pull + lean ) * mobility +
						carriage.bow.x,
					twist * mobility + carriage.spiral.x, bank * mobility + carriage.roll.x };
	for ( int k = 0; k < 3; ++k ) {
		int parent = k == 0 ? 0 : 15 + k;
		// Lengthen the lower arc against the load and curl the thorax over it.
		// Relative angles sum to the target. The distributed curvature
		// changes the path of the head even in a nearly upright catch.
		const double pitch[3] = { .37, .35, .28 }, yawPart[3] = { .27, .39, .34 },
					 rollPart[3] = { .33, .38, .29 };
		const double contraction[3] = { .39, -.17, -.22 };
		auto arc = turnAround(
			parent, FVector( 0, 0, 96. + 13. * k ),
			FRotator( trunk.Pitch * pitch[k] + ( roundBack * mobility + carriage.round.x ) * contraction[k],
					  trunk.Yaw * yawPart[k], trunk.Roll * rollPart[k] ) );
		for ( int i = 1; i <= 8; ++i )
			bone[i] = simd_mul( arc, bone[i] );
		bone[15] = simd_mul( arc, bone[15] );
		for ( int i = 16 + k; i <= 17; ++i )
			bone[i] = simd_mul( arc, bone[i] );
	}
	FRotator angle{ tilt - .31f * trunk.Pitch + repose.pitch, pan + repose.yaw,
					-.28f * trunk.Roll + repose.roll };
	auto base = turnAround( 15, collar, angle * .37 );
	bone[15] = simd_mul( base, bone[15] );
	bone[2] = simd_mul( base, bone[2] );
	auto nod = turnAround( 2, skull, angle * .63 );
	bone[2] = simd_mul( nod, bone[2] );
	for ( int side = 0; side < 2; ++side )
		gather( bone, side, armMobility, supportZ );
}
