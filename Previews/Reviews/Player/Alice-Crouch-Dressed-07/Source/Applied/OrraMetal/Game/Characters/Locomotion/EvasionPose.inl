static double rollOffer( FVector heading ) {
	const double oblique = heading.X < 0. ? -heading.Y : heading.Y;
	return ease( ( std::abs( heading.X ) - .28 ) / .168 ) * ease( ( oblique + .66 ) / .42 );
}

// First offer the open support side, then turn the shoulder under it.
// A sideways turnover keeps the hand close and takes weight on the trunk.
// A reaching hand only constrains motion once its actual pads meet ground.
void receiveRoll( const Rig& rig, HandKey& key, auto& arm, FVector hips, FVector root, FVector heading,
				  FVector lateral, FQuat trunk ) const {
	const double u = escape.fraction();
	const bool backward = heading.X < 0.;
	const double oblique = backward ? -heading.Y : heading.Y;
	const double centre = escape.palmPhase( rig.yaw );
	const double fromHold = u - centre;
	const double arc = ( backward ? -fromHold : fromHold ) >= 0. ? .264 : .182;
	const double contact = 1. - ease( ( std::abs( fromHold ) - Escape::halfHold ) / arc );
	const double shoulderUse = rollOffer( heading );
	const double need = contact * shoulderUse;
	const double after = backward ? 0.
								  : shoulderUse * ease( ( fromHold - Escape::halfHold ) / .13 ) *
										( 1. - ease( ( u - .679 ) / .195 ) );
	const FVector Z{ 0., 0., 1. };
	const FVector a{ -1., -15.75, 135.6 }, b{ -3.88, -21.915, 107.7 }, c{ 8.015, -26.673, 88.668 };
	const auto origin = hips + arm.base;
	const double floor = double( escape.floorZ ) - rig.position.z;
	const double first = ( b - a ).Size(), second = ( c - b ).Size();
	const auto current = origin + arm.grip - arm.base;
	if ( need <= 0. && after <= 0. && current.Z - floor > 23. )
		return;
	// The heel spans the rotating forearm and wrist. Both bones
	// share the same wrist pivot, so the normalized quaternion blend
	// here is the positional part of the material's dual-quaternion fit.
	const auto& support = resources::NellPalm::HeelLeft.data;
	const FVector heel = FVector( support.bindCm.x, support.bindCm.y, support.bindCm.z ) - c;
	const auto heelOffset = [&] {
		const auto q = FQuat::FastLerp( arm.lower, arm.palm, double( support.wristShare16 ) / 65535. );
		return q.GetNormalized().RotateVector( heel );
	};
	const double seal = avoidance.palmSealCm;
	if ( need > 0. ) {
		const auto& base = OrraGlove::Bones[0];
		const auto front = base[2][1].Head - c;
		const auto edge = base[1][1].Head - base[4][1].Head;
		const double yaw = degree * ( -97. + 63. * oblique );
		const auto task = FaceDrive::alignPalm( front, edge, { std::cos( yaw ), std::sin( yaw ), .015 },
												{ -std::sin( yaw ), std::cos( yaw ), -.131 } );
		const auto& pad = resources::NellPalm::Left.data;
		// A flat open thumb leaves field 5 at zero. Its corrective
		// remains live on departure and in the measured support predicate.
		const auto marker = FVector( pad.bindCm.x, pad.bindCm.y, pad.bindCm.z ) - c;
		const auto height = task.RotateVector( marker );
		const auto station = local( { escape.anchor.x, escape.anchor.y, 0. }, rig.yaw );
		// The left shoulder must pass the heel without exhausting elbow
		// bend. Turn the forward station on Nell's actual shoulder offset.
		// Keep the station fixed for the entire offer, not a per-frame
		// correction that would drag the glove across the floor.
		const double radius = -a.Y;
		// The forward glove needs additional elbow room on an oblique
		// approach. Set this from the forearm at reservation. Changing
		// the mark after the shoulder passes would drag the palm.
		const double extension = radius + .10 * second;
		const double along = backward ? 1.75 - 22. * ( heading.X + 1. ) - 31. * heading.X * heading.Y
									  : 19.32 + extension * heading.Y;
		// A returning shoulder must still be able to pass over its hand
		// from a short walk. Use the bind shoulder span for both directions.
		const double across = -radius * heading.Y + ( backward ? 4.3 : -4. * heading.X );
		auto destination = station + heading * along + lateral * across - root - height;
		const auto openHeel = task.RotateVector( heel );
		destination.Z = floor + seal - openHeel.Z;
		const auto edgePhase = std::clamp( u, centre - Escape::halfHold, centre + Escape::halfHold );
		const double bank = edgePhase == u
								? 0.
								: 2. * M_PI *
									  ( escape.shape.rotate -
										graph::FloorTransfer::evaluate( { float( edgePhase ), true } ).rotate );
		// In the release and the corresponding reverse arrival, the
		// shoulder sweeps past the planted mark. After the heel peels,
		// carry part of that change into the free hand instead of
		// constraining a lifted hand to an invisible world pin.
		const auto beyond = u - edgePhase;
		if ( ( backward ? -beyond : beyond ) > 0. ) {
			const auto carry = arm.base - FQuat( lateral, -bank ).RotateVector( arm.base );
			const auto travel = ( root - station ) * ( beyond / fromHold );
			const double share = ease( ( std::abs( beyond ) - .012 ) / .05 );
			const double arcCm = ( carry + travel ) | heading;
			const double excursion = .66 * second;
			const double shift =
				share * .78 * arcCm / std::sqrt( 1. + arcCm * arcCm / ( excursion * excursion ) );
			destination += heading * shift + Z * ( .18 * std::abs( shift ) );
		}
		const auto released = arm;
		const auto aim = [&]( FVector target ) {
			arm = released;
			const auto ray = ( target - origin ).GetSafeNormal( 1.e-8, -Z );
			const auto oldRay = ( current - origin ).GetSafeNormal( 1.e-8, -Z );
			const auto follow = FQuat::Slerp( FQuat::Identity, FQuat::FindBetweenNormals( oldRay, ray ), need );
			const auto line = follow.RotateVector( oldRay );
			// The arm needs room to unfold under pressure and to pass the
			// torso on departure. Release the reach before it straightens,
			// preserving the elbow plane all the way back to the carried arm.
			const double beyond = std::max( 0., std::abs( fromHold ) - Escape::halfHold );
			const double give = ease( beyond / .052 );
			const double limit = first + second - .6 - 7.4 * give;
			const double want = ( target - origin ).Size();
			const double band = 1.5 + 2.6 * give;
			const double available =
				want < limit - band ? want : limit - band * std::exp( -( want - limit + band ) / band );
			const double span = std::lerp( ( current - origin ).Size(), std::max( 17., available ), need );
			const double reach = ( first * first + span * span - second * second ) / ( 2. * span );
			const double radius = std::sqrt( std::max( 0., first * first - reach * reach ) );
			auto elbow = follow.RotateVector( arm.hinge - arm.base );
			auto pole = ( elbow - line * ( line | elbow ) ).GetSafeNormal( 1.e-8, Z );
			// Set the bend plane while the palm is still approaching.
			// In reverse the elbow must clear the turning trunk before the
			// heel lands. Open over the whole offer, with zero extra rate
			// at the plant, and return the same way after release.
			const double prepare = ( backward ? 20. : 9. ) * need * ( 2. - need );
			const double turn = need * ( 104. - 65. * oblique ) + prepare;
			pole = FQuat( line, degree * turn ).RotateVector( pole );
			const auto upper = line * reach + pole * radius;
			const auto lower = line * span - upper;
			const auto axis = []( FVector x, FVector y ) {
				const auto z = simd_cross( x.xyz(), y.xyz() );
				return FVector( z.x, z.y, z.z );
			};
			const auto pivot = axis( upper, lower ), hinge = axis( b - a, c - b );
			auto fit = [&]( FQuat q, FVector bind, FVector aimed ) {
				const auto pose = FaceDrive::alignPalm( bind, hinge, aimed, pivot );
				const auto adjust = FQuat::FindBetweenVectors( q.RotateVector( bind ), aimed ) * q;
				return FQuat::Slerp( adjust, pose, need );
			};
			auto q0 = fit( arm.upper, b - a, upper );
			auto q1 = fit( arm.lower, c - b, lower );
			auto bend = q0.Inverse() * q1;
			// Preserve the stationary palm over the hold, then carry
			// the departing normal in the roll. The change in signed angle
			// comes from the authored turn, including in reverse travel.
			const auto outside = FQuat( lateral, bank * ease( std::abs( bank ) / ( 41. * degree ) ) ) * task;
			const auto free = arm.lower.Inverse() * arm.palm;
			const auto arrive = q1.Inverse() * outside;
			const double alignment = ease( std::abs( ( free.Inverse() * arrive ).W ) / .24 );
			auto wrist = FQuat::Slerp( free, arrive, need * alignment );
			Orra::DistributeTwist( true, b - a, c - b, bend, wrist, need );
			arm.upper = q0;
			arm.lower = q0 * bend;
			arm.palm = arm.lower * wrist;
			arm.hinge = arm.base + upper;
			arm.grip = arm.hinge + lower;
		};
		aim( destination );
		// Fix the same point in the material, including the narrowing
		// forearm blend as the elbow opens. Only refine near pressure.
		const double lock = ease( ( need - .70 ) / .25 );
		if ( lock > 0. ) {
			for ( int pass = 0; pass < 3; ++pass ) {
				const auto shift = ( openHeel - heelOffset() ) * lock;
				aim( destination + shift );
			}
		}
		// Let the thumb abduct before pressure. Reclose only after
		// separation. The same digit command reaches glove skinning.
		const float f = float( ease( need / .87 ) );
		key.grip *= 1.f - f;
		key.cup *= 1.f - f;
		key.wrap *= 1.f - f;
		key.oppose = std::lerp( key.oppose, -1.f, f );
		key.clear *= 1.f - f;
		constexpr float open[] = { -.60f, -.78f, -.58f, -.385f, -.34f };
		constexpr float release[] = { 0.f, -.36f, -.26f, -.14f, -.12f };
		for ( int d = 0; d < 5; ++d ) {
			key.base[d] = std::lerp( key.base[d], open[d], f );
			key.middle[d] = std::lerp( key.middle[d], release[d], f );
			key.tip[d] = std::lerp( key.tip[d], d ? -.14f : -.09f, f );
			key.spread[d] = std::lerp( key.spread[d], d ? .41f : .02f, f );
			key.roll[d] *= 1.f - f;
		}
	}
	// The loaded heel follows the surface exactly. On separation,
	// bring the palm back into the forearm frame before the last
	// part of the wrist sweep instead of keeping its flat contact.
	if ( need > 0. ) {
		const auto f = ( c - b ).GetSafeNormal();
		const auto front = arm.lower.RotateVector( f );
		const auto hand = arm.palm.RotateVector( f );
		const double bend = std::acos( std::clamp( front | hand, -1., 1. ) );
		const double room = bend - avoidance.palmWristLimitDeg * degree;
		const double clearance = hips.Z + arm.grip.Z + heelOffset().Z - floor;
		if ( room > 0. && clearance > .10 ) {
			const double soft = avoidance.palmWristSoftDeg * degree;
			const double excess = room - soft * ( 1. - std::exp( -room / soft ) );
			const auto recover = FQuat::FindBetweenNormals( hand, front );
			const auto free = ease( ( clearance - .10 ) / .95 );
			arm.palm = FQuat::Slerp( FQuat::Identity, recover, excess * free / bend ) * arm.palm;
		}
	}
	// Clear the near knee along the outside of the gathering leg.
	// Lower the whole chain from the shoulder after support.
	if ( after > 0. ) {
		const auto carry =
			FQuat( Z, -16. * degree * after ) * FQuat( FVector{ 0., 1., 0. }, 19. * degree * after );
		arm.turn( trunk * carry * trunk.Inverse() );
		// The returning elbow must pass outside the folding thigh. Initiate
		// this lateral follow only above the floor, from the actual heel.
		// A turn about the floor normal preserves every digit's height.
		const double heelAbove = hips.Z + arm.grip.Z + heelOffset().Z - floor;
		const double clear = ease( ( heelAbove - .10 ) / .45 );
		const double retreat = ease( ( fromHold - Escape::halfHold ) / .13 );
		const double opening = 4. * retreat * ( 1. - retreat );
		if ( clear > 0. && opening > 0. )
			arm.turn( FQuat( Z, degree * 9. * heading.X * heading.X * shoulderUse * opening * clear ) );
	}
	if ( origin.Z + ( arm.grip.Z - arm.base.Z ) - floor > 23. )
		return;
	// Compute digit offsets from the same command sent to the final
	// hand solver. Keep a released thumb and tucked fingers out of the floor.
	const auto hand = rig.projectDigits( 0, key, matrix_identity_float4x4, matrix_identity_float4x4 );
	auto protect = [&]( FVector site, double thickness, double margin = .15 ) {
		const auto chain = site - arm.base;
		const double clearance = origin.Z + chain.Z - floor - thickness;
		if ( clearance >= margin )
			return;
		const double gap = clearance < 0. ? .5 * margin - clearance
										  : ( margin - clearance ) * ( margin - clearance ) / ( 2. * margin );
		const double high = std::clamp( chain.Z + gap, -chain.Size(), chain.Size() );
		const double reach = std::sqrt( std::max( 0., chain.SizeSquared() - high * high ) );
		const auto radial = FVector( chain.X, chain.Y, 0. ).GetSafeNormal( 1.e-8, -lateral );
		const auto move = FQuat::FindBetweenVectors( chain, radial * reach + Z * high );
		arm.turn( move );
	};
	protect( arm.hinge, avoidance.hingeClearThicknessCm );
	protect( arm.grip, avoidance.gripClearThicknessCm );
	for ( int d = 0; d < 5; ++d ) {
		const int end = d ? 3 : 2;
		for ( int j = 0; j <= end; ++j ) {
			const auto point = digitPoint( hand, 0, d, j );
			const auto offset = FVector( point.x, point.y, point.z ) - c;
			protect( arm.grip + arm.palm.RotateVector( offset ), j == 0 ? 1.12 : d == 0 ? .89 : .78 );
		}
	}
	// The heel can approach before, or remain low after, the interval
	// of support. Let the normal unload while keeping it clear.
	protect( arm.grip + heelOffset(), seal - .003 + .09 * ( 1. - need ), .006 );
}

// Keep the opening side on the same branch as the moving shoulder.
// At a transverse roll the free outside tangent points forward on
// either side. At an axial roll the moving plane sets that tangent.
struct ShoulderArc {
	FVector radial;
	double opening = 0.;
};
static ShoulderArc outsideArc( FVector span, FVector direction, double axial, double run ) {
	const double along = std::abs( direction.X );
	const double across = direction.X < 0. ? -direction.Y : direction.Y;
	const double axisBearing = std::atan2( across, along );
	const double transverse = ( across > 0. ? 1.5 : -.5 ) * M_PI;
	const double bearing = std::lerp( transverse, axisBearing, axial );
	const FVector tangent{ std::cos( bearing ), std::sin( bearing ), 0. };
	const FVector outside{ -tangent.Y, tangent.X, 0. };
	const double acrossCm = span | outside;
	const double square = run * run - acrossCm * acrossCm;
	if ( square <= 1.e-8 )
		return { FVector( span.X, span.Y, 0. ).GetSafeNormal( 1.e-8, outside ) };
	const double halfChord = std::sqrt( square );
	// Blend travelled chord and angular phase. Both are exact at
	// the two unconstrained endpoints, including load reversal.
	const double fraction = std::clamp( ( span | tangent ) / halfChord, -1., 1. );
	// If the required sweep is more than a semicircle, the
	// forearm would rush past the knee in the middle. Let the
	// elbow open before the hand completes that crossing. Both
	// corrections and their derivatives vanish at the arc ends.
	const double inside = 1. - fraction * fraction;
	const double wide = ease( -acrossCm / ( .32 * run ) ) * inside * inside;
	const double phase = .5 * fraction + std::asin( fraction ) / M_PI + wide * ( .04 - .23 * fraction );
	const double angle = std::atan2( halfChord, acrossCm ) * phase;
	return { outside * std::cos( angle ) + tangent * std::sin( angle ), wide * ( 1. + fraction ) };
}

// The full turn is integrated in a travel frame, not as the shortest
// quaternion between two upright poses. Each link follows its own parent.
// A short escape has a different support exchange from a turnover. The
// arriving side makes room for the open knee. Its opposite arm arrests the
// shoulder line. Neither the leg nor the arm owns the player's momentum.
struct StepLine {
	using Flight = gesture::Jete::Channel;
	gesture::Jete jete;
	double drive{}, close{}, check{}, release{}, floatUp{}, side{}, along{}, cross{};
	double hipDepth{}, angle{}, plant{}, scale{}, lateral{}, retreat{}, acrossStance{};
	StepLine( const auto& e, FVector direction, double sign )
		: jete( e.fraction(), e.roll() ? 0. : direction.Y ) {
		if ( e.roll() )
			return;
		const auto& key = e.shape;
		const auto& props = e.path.base->data;
		const double runway = std::clamp( e.path.state.length / double( props.strideCm ), 0., 1. );
		const double speed = simd_length( e.path.state.departure );
		const double pace = std::max( 1., double( e.path.state.paceCmps() ) );
		scale = ( .66 + .34 * runway ) * ( 1. + .12 * speed / ( speed + pace ) );
		drive = key.gather;
		close = key.reach;
		check = key.recover;
		release = key.reopen;
		floatUp = key.lift;
		side = sign;
		along = direction.X;
		cross = direction.Y;
		lateral = cross * cross;
		retreat = ease( -along );
		// In single support the requested side can be under the loaded
		// boot. The other leg has to pass it before the stance can open.
		acrossStance = ease( -side * cross );
		// The trough precedes flight. The second compression follows
		// the lead boot while the other foot is still closing.
		hipDepth = props.receiveCm * scale * ( 1.54 * drive + 1.76 * check + .19 * floatUp );
		angle = props.hinge * scale;
		plant = .65 * close + .45 * drive - .77 * check - .28 * release;
	}
	FVector centre( FVector direction ) const {
		return ( direction * ( 6.1 * drive - 6.9 * check ) +
				 FVector( -4.6 * drive - 4.3 * check, side * ( -3.8 * drive + 4.9 * check ), 0. ) ) *
			   scale;
	}
	FQuat seat() const {
		return FQuat( { 0, 1, 0 }, degree * ( 9. * drive - 6.5 * check ) ) *
			   FQuat( { 0, 0, 1 }, degree * side * ( 14. * drive - 10. * check + 4. * floatUp ) ) *
			   FQuat( { 1, 0, 0 }, degree * side * ( 5. * check - 6. * drive ) );
	}
	// Shift the crests toward the separate opening and receiving legs.
	// These polynomials use the live support curves and have unit peaks.
	struct Exchange {
		double open, collect;
		explicit Exchange( const auto& key )
			: open( 6.75 * key.lead * ( 1. - key.lead ) * ( 1. - key.lead ) ),
			  collect( 6.75 * key.trail * key.trail * ( 1. - key.trail ) ) {}
	};
	FQuat turn( const auto& key ) const {
		const Exchange beats( key );
		const double opening = 4. * key.lead * ( 1. - key.lead );
		const double pass = key.lead * ( 1. - key.trail );
		// Spot through the opening without diving under the reaching shoulder.
		const double incline =
			std::lerp( angle * ( 1.26 * drive + 1.65 * check + .91 * close ) + close * 6.1 * ease( along ) +
						   retreat * ( 6.7 * pass + 4.2 * opening ),
					   jete.at( &Flight::inclineDeg ), lateral );
		const double yaw = std::lerp( side * ( 12. * drive - 14. * check ) +
										  side * retreat * ( 12. * beats.open - 9. * beats.collect ),
									  -jete.bearing * jete.at( &Flight::turnDeg ), lateral );
		const double bank =
			std::lerp( side * ( 5. * plant + retreat * ( -12.5 * beats.open + 11. * beats.collect ) ),
					   -jete.bearing * jete.at( &Flight::bankDeg ), lateral );
		return FQuat( { 0, 1, 0 }, degree * incline ) * FQuat( { 0, 0, 1 }, -degree * yaw ) *
			   FQuat( { 1, 0, 0 }, degree * bank );
	}
	struct Arm {
		FVector hand, pole;
		double influence;
	};
	Arm carryArm( int i, const auto& key, double weight ) const {
		const Exchange beats( key );
		const double s = i ? 1. : -1.;
		const double wing = s * side;
		const double opening = 4. * key.lead * ( 1. - key.lead );
		const double arc = .70 * close + .45 * drive - .72 * check - .45 * release;
		const double reach = -wing * ( .35 + .65 * along - .34 * retreat );
		// On retreat, gather at the front of one hip and throw the free
		// elbow behind. Release that fold as the receiving side opens.
		const double exchange = wing * retreat * ( beats.open - beats.collect + .42 * drive - .31 * check );
		const FVector fore{ 10. + 8. * close + 18. * reach * arc + retreat * ( 6. * check - 3. * close ) +
								12. * exchange,
							s * ( 12. + 7. * close + 6. * release + ( 1. - reach ) * 4. * close -
								  7. * exchange - ease( along ) * 4.6 * opening ),
							-39. + 12. * close + 9. * check + ( 12. * reach - 6. * wing ) * arc +
								15. * exchange + retreat * ( 4.1 * check + 3. * opening ) };
		// The hand going toward the opening travels below the opposite
		// hand. The elbows soften as the hands complete their sweep.
		const FVector reachSide{ jete.armX( i ), jete.armY( i ), jete.armZ( i ) };
		const auto hand = FMath::Lerp( fore, reachSide, lateral );
		const double inside = s * cross;
		const FVector basePole{ -1.14 - .28 * drive, s * ( .76 - .39 * exchange + .18 * inside * opening ),
								-.76 - .27 * opening - .26 * inside * check - .24 * exchange };
		const auto pole = FMath::Lerp(
			basePole, FVector{ -1.02 - .1 * drive, s * ( .8 + .35 * opening ), -.64 - .19 * inside * opening },
			lateral );
		return { hand, pole, weight * ( 1. - release * ( .21 + .13 * wing ) ) };
	}
};

// Resolve the free side once for the wrist and the final digits.
// An occupied hand retains its complete fitted motion.
bool freeStepHand( int i ) const {
	constexpr unsigned palm = 4u;
	if ( !( gear.freeHands() & ( 1u << i ) ) || ( escape.bearing & palm ) || traversal.engaged() ||
		 expression.impact > 0.f || expression.pressed || expression.counter.active() ||
		 expression.action.amount > 0.f || expression.parrying() )
		return false;
	const auto& hurt = expression.injury.side[i];
	return hurt.open.value() + hurt.carry.value() + hurt.sting.value() <= .00001f &&
		   ( i ? expression.carriage.check.x : expression.carriage.lift.x ) <= .001f &&
		   ( i || expression.supportArm.cuff <= 0.f );
}

// The two legs have separate take-off, fold and receiving contacts.
std::array<float, 2> escapePose( Rig& rig, M4 ( &bones )[18], HandKey ( &digitKeys )[2] ) const {
	std::array<float, 2> stepClaim{};
	const auto& e = escape;
	if ( !e.active() )
		return {};
	const auto& p = e.path.base->data;
	const auto& samples = e.shape;
	const bool roll = e.roll();
	const double u = e.fraction();
	if ( u >= 1. )
		return {};
	const double returning = roll ? avoidance.rollHomeStart : avoidance.stepHomeStart;
	const double home = ease( ( u - returning ) / ( 1. - returning ) );
	const double take = ease( u / ( roll ? avoidance.rollTakeDuration : avoidance.stepTakeDuration ) );
	const double weight = take * ( 1. - home );
	const double settle = 1. - ease( u / avoidance.entrySettleDuration );
	// The support moves between the hips only in free flight.
	const double sign = std::lerp( e.lead ? 1. : -1., e.receiver ? 1. : -1., double( e.exchange() ) );
	const auto direction = local( { e.path.state.axis.x, e.path.state.axis.y, 0 }, rig.yaw );
	const auto root = local( { rig.position.x - e.origin.x, rig.position.y - e.origin.y, 0 }, rig.yaw );
	const FVector X{ 1, 0, 0 }, Y{ 0, 1, 0 }, Z{ 0, 0, 1 };
	const FVector axis{ -direction.Y, direction.X, 0 };
	auto relative = [&]( int i, FVector anchor ) {
		return FMath::Lerp( FaceDrive::at( bones[i], anchor ), FaceDrive::at( e.entry[i], anchor ), settle );
	};
	auto spin = [&]( int i ) {
		return FQuat::Slerp( FaceDrive::spinOf( bones[i] ), FaceDrive::spinOf( e.entry[i] ), settle );
	};
	const double angle = samples.rotate * ( 2. * M_PI );
	const double fold = samples.fold, reach = samples.reach, gather = samples.gather,
				 catchLoad = samples.recover;
	// Clear one shoulder and curl to the diagonally opposite side of
	// the back. The torso starts folding before the pelvic turnover.
	const double cross = std::sin( angle * .5 );
	// A transverse roll clears the crown by keeping the torso folded
	// forward in its own frame on either side. Bank around the travel
	// axis as the load moves toward the open hand. This avoids both
	// undoing the bend on one side and a discrete change of shoulder.
	const double forward = std::abs( direction.X );
	const double axial = ease( ( forward - .28 ) / .42 );
	const double side = direction.X < 0. ? -1. : 1.;
	const double turn = .98 * cross * cross;
	const auto across = FQuat( Y, .58 * turn );
	const auto bank = FQuat( direction, -( .58 + .42 * forward ) * side * turn );
	const auto inclination = FQuat::Slerp( across, bank, axial );
	auto shift = direction * ( ( roll ? 7.5 : 4. ) * gather - 4.5 * catchLoad ) -
				 X * ( ( roll ? 5. : 3.9 ) * ( gather + catchLoad ) ) +
				 Y * ( sign * ( -2.5 * gather + 2.3 * catchLoad ) );
	const StepLine line( e, direction, sign );
	if ( !roll )
		shift = line.centre( direction );
	// Reopen over the receiving step, rather than standing vertically
	// while the feet are still ahead. Read the same attainable ankle
	// destinations as the lower body. This is anticipation only. It
	// cannot create support, spend effort or change a plant signal.
	FQuat balance = FQuat::Identity, levelHead = FQuat::Identity;
	if ( roll && samples.lead > .87f && catchLoad > 0. ) {
		auto receiving = [&]( int i ) {
			return FaceDrive::at( bones[11 + 3 * i], { -.8, i ? 8.8 : -8.8, 10. } );
		};
		const auto front = receiving( e.lead );
		const auto trail = receiving( 1 - e.lead );
		const double share = .5 * ease( ( double( samples.trail ) - .91 ) / .09 );
		const auto step =
			local( { e.landing.x, e.landing.y, 0 }, rig.yaw ) - root + FMath::Lerp( front, trail, share );
		const auto centre = FMath::Lerp( relative( 0, hipCentre ), shift, weight );
		const double separation = std::max( 0., ( step - centre ) | direction );
		// Let the leading shoulder gather over a distant foot. A short
		// step, lateral catch or reverse roll needs less forward bend.
		const double open = catchLoad * samples.reopen * ease( ( double( samples.lead ) - .87 ) / .13 );
		const FVector hinge{ -.45 * direction.Y, std::max( 0., direction.X ), 0. };
		const double lean = open * std::atan2( separation, ( skull - hipCentre ).Size() ) * hinge.Size();
		if ( lean > 1.e-7 ) {
			const auto bearing = hinge.GetSafeNormal();
			balance = FQuat( bearing, lean );
			levelHead = FQuat( bearing, -.65 * lean );
		}
	}
	const auto wheel = balance * FQuat( axis, angle ) * inclination;
	const auto seatShape = roll ? FQuat( Y, degree * ( -3. * fold ) ) *
									  FQuat( Z, degree * sign * ( 12. * fold ) ) *
									  FQuat( X, degree * sign * ( 3. * catchLoad - 4. * gather ) )
								: line.seat();
	const auto seat = wheel * FQuat::Slerp( spin( 0 ), seatShape, weight );
	const double between = roll ? 0. : line.plant;
	const auto pivot = FQuat( axis, degree * ( 3. * gather - 6. * catchLoad ) * ( 1. - line.lateral ) );
	const auto accent = roll ? pivot * FQuat( Y, degree * ( 57. * fold + 10. * catchLoad ) ) *
								   FQuat( Z, degree * ( -.83 * p.leadTurn * fold ) ) *
								   FQuat( X, degree * ( -12. * fold ) )
							 : pivot * line.turn( samples );
	const auto trunk = wheel * FQuat::Slerp( spin( 1 ), accent, weight );
	const auto spot = line.jete.bearing * line.jete.at( &StepLine::Flight::spotDeg );
	const auto turnLook =
		std::lerp( ( 9. * direction.Y + 5. * sign ) * samples.look, .61 * spot, line.lateral );
	const auto liftLook = std::lerp( sign * p.leadTurn * samples.look, .39 * spot, line.lateral );
	const auto neck = levelHead * trunk *
					  FQuat::Slerp( spin( 1 ).Inverse() * spin( 15 ),
									FQuat( Y, degree * ( roll ? 19. * fold : -6. * gather - 6. * catchLoad ) ) *
										FQuat( Z, degree * ( roll ? 14. * fold : turnLook ) ),
									weight );
	const auto head = neck * FQuat::Slerp( spin( 15 ).Inverse() * spin( 2 ),
										   FQuat( Y, degree * ( roll ? 20. * fold - 12. * samples.reopen
																	 : -6. * reach - 4. * catchLoad ) ) *
											   FQuat( Z, degree * ( roll ? 19. * fold : liftLook ) ) *
											   FQuat( X, degree * ( roll ? 12. * fold : sign * 3. * between ) ),
										   weight );
	// Preserve the existing axial curve in the moving frame. The seat
	// and the thorax already own the blend to and from the turn.
	auto curve = [&]( int id, double level ) {
		const auto q = FQuat::Slerp( seat, trunk, level );
		if ( weight >= 1. )
			return q;
		const auto old = FQuat::Slerp( spin( 0 ), spin( 1 ), level );
		const auto rest = old.Inverse() * spin( id );
		return q * FQuat::Slerp( rest, FQuat::Identity, weight );
	};
	const auto arc1 = curve( 16, .33 ), arc2 = curve( 17, .69 );
	// Blend a displacement in its own link frame. Interpolating each
	// absolute point towards a pelvis already on its way home would
	// apply the return twice, lengthening the waist during the catch.
	auto segment = [&]( int parent, FVector start, int child, FVector end, int frame, FQuat q ) {
		auto span = end - start;
		if ( weight < 1. ) {
			const auto prior = relative( child, end ) - relative( parent, start );
			const auto local = spin( frame ).Inverse().RotateVector( prior );
			span = FMath::Lerp( local, span, weight );
		}
		return q.RotateVector( span );
	};
	const auto belt = seat.RotateVector( waist - hipCentre );
	const auto lumbar = waist + Orra::FYardSpine::RestAt( 5 ), upper = waist + Orra::FYardSpine::RestAt( 10 );
	const auto l = belt + segment( 0, waist, 16, lumbar, 16, arc1 );
	const auto link = l + segment( 16, lumbar, 17, upper, 17, arc2 );
	const auto chest = link + segment( 17, upper, 1, rib, 1, trunk );
	auto atChest = [&]( FVector bind ) { return chest + trunk.RotateVector( bind - rib ); };
	const auto throat = chest + segment( 1, rib, 15, collar, 1, trunk );
	const auto cranium = throat + segment( 15, collar, 2, skull, 15, neck );
	// Preserve the actual clavicle offsets on the way in and out.
	const FVector shoulderBase[] = { chest + segment( 1, rib, 3, { -1, -15.75, 135.6 }, 1, trunk ),
									 chest + segment( 1, rib, 6, { -1, 15.75, 135.6 }, 1, trunk ) };
	// The carriage cannot drive a rib or a shoulder through the floor.
	// Smooth support changes between the contact regions of the back.
	auto higher = []( double a, double b, double band ) {
		double overlap = std::max( 0., band - std::abs( a - b ) );
		return std::max( a, b ) + .25 * overlap * overlap / band;
	};
	// A knee rising while the other end of the body is descending can
	// exchange the limiting surface in one sample. Transfer the clearance
	// continuously over their relative vertical sweep. This is a pose
	// envelope only. It cannot grant a purchase or alter root momentum.
	struct Envelope {
		double cm, speed;
		void include( double height, double vertical, double margin ) {
			const double closing = vertical - speed;
			const double width = margin + std::min( 17., 2.7 * ( std::sqrt( 4. + closing * closing ) - 2. ) );
			const double difference = height - cm;
			if ( difference <= -width )
				return;
			if ( difference >= width ) {
				cm = height;
				speed = vertical;
				return;
			}
			const double mix = .5 + .5 * difference / width;
			cm += width * mix * mix;
			speed += mix * closing;
		}
	};
	double angleStep = 0.;
	if ( roll ) {
		const float step = 1.f / e.path.state.intervals;
		const auto turnAt = []( float t ) { return graph::FloorTransfer::evaluate( { t, true } ).rotate; };
		angleStep = M_PI * ( turnAt( float( u ) + step ) - turnAt( float( u ) - step ) );
	}
	auto vertical = [&]( FVector fromHip ) { return angleStep * ( direction | fromHip ); };
	Envelope body{ avoidance.bodyBedBaseCm, 0. };
	double& bed = body.cm;
	auto contact = [&]( FVector p, double radius ) { body.include( radius - p.Z, vertical( p ), avoidance.bodyBedMarginCm ); };
	if ( roll ) {
		contact( l, 11.2 );
		contact( link, 11.4 );
		contact( chest, 12.8 );
		contact( atChest( { -4, 0, 130 } ), 11. );
		for ( int i : { -1, 1 } )
			contact( atChest( { -1, 15.75 * i, 135.6 } ), 7.9 );
		contact( cranium, 9.4 + 1.05 );
		contact( cranium + head.RotateVector( { -.25, 0, 9.3 } ), 10.55 + 1.05 );
	}
	// Form the load-bearing arm arcs in rib space. A closed shoulder
	// and the back accept force in sequence. The path never passes
	// through an elbow pole defined by a world-space upward ray.
	struct FoldArm {
		FQuat upper, lower, palm;
		FVector base, hinge, grip;
		void turn( FQuat q ) {
			upper = q * upper;
			lower = q * lower;
			palm = q * palm;
			hinge = base + q.RotateVector( hinge - base );
			grip = base + q.RotateVector( grip - base );
		}
	};
	FoldArm arms[2]{};
	if ( roll ) {
		for ( int i = 0; i < 2; i++ ) {
			const int k = 3 + i * 3;
			const double side = i ? 1. : -1.;
			const FVector a{ -1, side * 15.75, 135.6 }, b{ -3.88, side * 21.915, 107.7 },
				c{ 8.015, side * 26.673, 88.668 };
			const auto upper0 = spin( k ), lower0 = spin( k + 1 ), palm0 = spin( k + 2 );
			auto& arm = arms[i];
			const auto sideCurl =
				ease( ( u - ( i ? .085 : .035 ) ) / .188 ) * ( 1. - ease( ( u - ( i ? .655 : .59 ) ) / .197 ) );
			// Reach for the late mark only as that shoulder takes over.
			const auto early = ease( ( u - .018 ) / .173 ) * ( 1. - ease( ( u - .209 ) / .175 ) );
			const auto late = ease( ( u - .43 ) / .18 ) * ( 1. - ease( ( u - .668 ) / .162 ) );
			const double leadReach = std::lerp( early, late, direction.X < 0. ? axial : 0. );
			const double up = i ? 14. + 21. * sideCurl : 19. + 25. * sideCurl + 29. * leadReach;
			const double foldBack = i ? 51. + 14. * sideCurl : 37. + 47. * sideCurl - 49. * leadReach;
			const double flare = i ? 16. - 10. * sideCurl : 10. - 12. * sideCurl;
			const auto q = FQuat( Z, degree * side * ( 8. + ( i ? 13. : -24. ) * sideCurl ) ) *
						   FQuat( X, degree * side * flare ) * FQuat( Y, -degree * up );
			const auto elbow =
				FQuat( Z, degree * side * ( i ? 11. : -13. ) * sideCurl ) * FQuat( Y, -degree * foldBack );
			const auto wrist = FQuat( X, degree * side * 13. ) * FQuat( Y, degree * ( i ? 23. : 6. ) );
			arm.upper = trunk * FQuat::Slerp( spin( 1 ).Inverse() * upper0, q, weight );
			arm.lower = arm.upper * FQuat::Slerp( upper0.Inverse() * lower0, elbow, weight );
			arm.palm = arm.lower * FQuat::Slerp( lower0.Inverse() * palm0, wrist, weight );
			// Keep the wrist in the elbow frame through the entire turn.
			// When the load is about to ground, raise the chain at the
			// shoulder. Moving only the hand can fold it through its radius.
			arm.base = shoulderBase[i];
			arm.hinge = arm.base + arm.upper.RotateVector( b - a );
			arm.grip = arm.hinge + arm.lower.RotateVector( c - b );
			double clearKnee = 0.;
			if ( i && !( gear.freeHands() & 2 ) ) {
				const auto far = arm.grip + arm.palm.RotateVector( FVector( 88.036, 23.773, 66.412 ) - c );
				const auto span = far - arm.base;
				const double height = higher( span.Z, 2.1 - bed - arm.base.Z, 9. );
				if ( height > span.Z ) {
					const double run = std::sqrt( std::max( 0., span.SizeSquared() - height * height ) );
					// The occupied arm reaches a circle at the allowed height.
					// Carry its sweep around the outside arc, preserving both
					// crossings. Projecting straight down onto the circle would
					// reverse as the horizontal component crosses zero.
					const auto arc = outsideArc( span, direction, axial, run );
					clearKnee = arc.opening;
					const auto tilt = FQuat::Slerp(
						FQuat::Identity, FQuat::FindBetweenVectors( span, arc.radial * run + Z * height ),
						weight );
					arm.turn( tilt );
				}
			}
			// A low, compressed carry can put the right hand in the
			// path of the shin. Rotate the bent chain about the line to
			// the carried tip. Both end points and both arm lengths hold.
			if ( i && !( gear.freeHands() & 2 ) ) {
				const double room = trunk.Inverse().RotateVector( arm.grip - arm.base ).Y;
				// Start opening on the scale of a forearm, before the wrist has
				// crossed the shoulder line. This keeps the inclination independent
				// of a narrow clearance threshold at the end of a fast reach.
				const auto spread = ( c - b ).Size();
				const auto opening =
					( ease( ( a.Y + spread - room ) / spread ) + clearKnee / 3. ) * weight * fold;
				if ( opening > 0. ) {
					const auto end = arm.grip + arm.palm.RotateVector( FVector( 88.036, 23.773, 66.412 ) - c );
					const auto ray = ( end - arm.base ).GetSafeNormal( 1.e-8, X );
					arm.turn( FQuat( ray, degree * 27. * opening ) );
				}
			}
			contact( arm.hinge, avoidance.hingeClearThicknessCm );
			contact( arm.grip, 6.4 );
			contact( arm.grip + arm.palm.RotateVector( { 2.6, side * 2.2, -7.7 } ), 4.2 );
			if ( i && !( gear.freeHands() & 2 ) ) {
				// The lifted arm already follows the floor envelope. Keep its
				// measured height as a bound, but let it inherit the rate of
				// that constraint. Counting the unbent arc here as an opposing
				// motion raises the pelvis a second time at the crossover.
				const auto projected =
					arm.grip + arm.palm.RotateVector( FVector( 88.036, 23.773, 66.412 ) - c );
				body.include( 2.1 - projected.Z, std::lerp( vertical( projected ), body.speed, weight ), avoidance.bodyBedMarginCm );
				for ( auto mark : { FVector{ -.4433, 23.773, 81.594 }, FVector{ 20.8, 23.77, 87.65 },
									FVector{ 18.07, 23.77, 69.14 }, FVector{ 17.79, 20.73, 78.69 },
									FVector{ 17.79, 26.81, 78.69 } } )
					contact( arm.grip + arm.palm.RotateVector( mark - c ), 2.4 );
			}
		}
	}
	struct Leg {
		FVector hip, folded;
		FQuat thigh, shin, sole, plane;
		double tuck = 0;
	} legs[2];
	Envelope lowerBed{ -1.e3, 0. };
	auto tread = [&]( int i, FQuat q ) {
		const double y = i ? 8.8 : -8.8;
		double z = -1.e3;
		for ( const auto& point : boot::tread ) {
			const auto dy = ( i ? point.right : point.left ) - y;
			z = std::max( z, -q.RotateVector( { point.x + .8, dy, point.z - 10 } ).Z );
		}
		return z + .095;
	};
	for ( int i = 0; i < 2; i++ ) {
		bool first = i == e.lead;
		double side = i ? 1. : -1.;
		auto& leg = legs[i];
		const auto inside = first ? 1. : -1.;
		leg.hip = seat.RotateVector( { 0, side * 8.8, 0 } );
		if ( !roll )
			continue;
		const bool planted = ( e.departing & ( 1u << i ) ) != 0;
		const double begin = planted ? ( first ? .095 : .183 ) : 0.;
		const double in = planted ? ( first ? .168 : .147 ) : .232;
		const double out = first ? .108 : .159;
		const double enter = ( u - begin ) / in;
		const double leave = ( u - ( first ? .609 : .641 ) ) / out;
		const double closing = ease( enter ), opening = 1. - ease( leave );
		leg.tuck = closing * opening;
		auto closed = FQuat( Z, degree * side * 13. ) * FQuat( X, degree * side * 7. );
		leg.plane = seat * closed;
		leg.thigh = leg.plane * FQuat( Y, degree * ( -101. - inside * 8. - 9. * cross ) );
		leg.shin = leg.thigh * FQuat( Y, degree * ( 131. + inside * 4. + 6. * cross ) );
		leg.sole = leg.shin * FQuat( Y, degree * ( 9. + 5. * inside ) );
		auto joint = leg.hip + leg.thigh.RotateVector( { 1.2, 0, -36.7 } );
		leg.folded = joint + leg.shin.RotateVector( { -2., 0, -39.3 } );
		if ( leg.tuck > 0. ) {
			auto load = u < .5 ? ease( leg.tuck ) : leg.tuck;
			Envelope legBed{ 6.8 - joint.Z, vertical( joint ) };
			legBed.include( tread( i, leg.sole ) - leg.folded.Z, vertical( leg.folded ), 2. );
			// The envelope includes both the turning limb and the changing
			// share of its clearance. Omitting the latter reports zero speed
			// for a rising knee whenever the turn is level.
			const auto slope = []( double phase ) {
				const auto t = std::clamp( phase, 0., 1. );
				return 6. * t * ( 1. - t );
			};
			const double tuckRate =
				( slope( enter ) * opening / in - closing * slope( leave ) / out ) / e.path.state.intervals;
			const double rate = u < .5 ? tuckRate * slope( leg.tuck ) : tuckRate;
			const double height = legBed.cm + 1.8;
			lowerBed.include( height * load, legBed.speed * load + height * rate, avoidance.legBedMarginCm );
		}
	}
	// Use the same fold clearance as the two legs. Envelope::include
	// already anticipates opposing vertical sweeps. A second width tied
	// to total turn would lift a slow shoulder away from the floor even
	// after its velocity had matched that of the lower body.
	if ( roll )
		body.include( lowerBed.cm, lowerBed.speed, avoidance.legBedMarginCm );
	const auto basal = relative( 0, hipCentre );
	const double target =
		avoidance.hipBindZCm - ( roll ? avoidance.rollGatherDropCm * gather + p.receiveCm * catchLoad
								: line.hipDepth - .45 * samples.lift );
	FVector hips = FMath::Lerp( basal, shift + Z * target, weight );
	const double onBack = roll ? ease( ( u - .153 ) / .192 ) * ( 1. - ease( ( u - .584 ) / .187 ) ) : 0.;
	if ( roll ) {
		// Compare against the floor reached by the body. Preserve any
		// flight that remains above it. The approach has a soft boundary,
		// but full pressure finishes at the measured support envelope.
		const double surface = double( e.floorZ ) - rig.position.z;
		bed += e.supported ? surface : std::max( 0., surface );
		const double free = higher( hips.Z, bed, avoidance.rollFloorSoftBandCm );
		hips.Z = std::lerp( free, bed, onBack );
	}
	// The opening leg and the hip must use the same moving ankle.
	// Once a tread lifts, an old ground mark is no longer a tether.
	const double legSpan = avoidance.legSpanCm;
	const auto destination = local( { e.landing.x, e.landing.y, 0 }, rig.yaw ) - root;
	FVector origin[2], aim[2];
	for ( int i = 0; i < 2; ++i ) {
		const FVector bind{ -.8, i ? 8.8 : -8.8, 10. };
		const int k = 11 + 3 * i;
		origin[i] = FaceDrive::at( e.entry[k], bind ) - root;
		const auto landing = FaceDrive::at( bones[k], bind ) + destination;
		aim[i] = FMath::Lerp( origin[i], landing, e.swing( i ) );
	}
	if ( roll && u < .5 ) {
		// A low hip can pass much farther beyond a loaded foot. Project
		// the available chain into the ground plane, leaving knee flex.
		// Near vertical the foot can sit under its own hip. Hand the
		// remaining extension to the vertical solve without a square
		// root singularity. Both dimensions are in the same rig frame.
		const auto shortfall = [&]( FVector span ) {
			const double bent = legSpan - 2.75;
			constexpr double width = 2. * 8.8;
			const double flat = higher( width * width, bent * bent - span.Z * span.Z, width * width );
			return higher( 0., span.Size2D() - std::sqrt( flat ), 8. );
		};
		FVector bias{};
		for ( int i = 0; i < 2; ++i ) {
			if ( !( e.departing & ( 1u << i ) ) || legs[i].tuck >= 1. )
				continue;
			const auto span = aim[i] - hips - legs[i].hip;
			// Preserve the extension already carried into this movement.
			// The stance arrives with its own ankle, pelvis and bend.
			const auto socket = FaceDrive::at( e.entry[9 + 3 * i], { 0., i ? 8.8 : -8.8, 86. } );
			const double incoming = shortfall( origin[i] + root - socket ) * ( 1. - take );
			const double excess = std::max( 0., shortfall( span ) - incoming );
			bias += span.GetSafeNormal2D() * ( ( 1. - legs[i].tuck ) * excess );
		}
		hips += bias;
	}
	FVector ankle[2];
	FQuat soleQ[2];
	double carriage[2]{};
	using Line = gesture::Jete::Channel;
	const auto& jete = line.jete;
	// The last ankle can already be high on a running toe. Use the
	// residual plantar turn, about the actual rolling arc of this boot.
	auto press = [&]( FQuat q, double angle ) {
		const auto f = q.RotateVector( X );
		const double inclination = std::atan2( f.Z, f.Size2D() );
		const double peel = std::max( 0., inclination + degree * angle );
		const auto along = f.GetSafeNormal2D();
		const double travel = boot::BootRig::travel( inclination - peel ) - boot::BootRig::travel( inclination );
		return std::pair{ q * FQuat( Y, peel ), along * travel };
	};
	const int pushFoot = 1 - e.lead;
	if ( !roll ) {
		const auto& law = e.release;
		const auto steps = e.path.state.intervals;
		const auto push = law.lift - 1;
		const auto caught = law.land;
		const double early = law.phase( push, steps );
		const double late = law.phase( caught, steps );
		// The last interval of leg extension leads into the first vertical
		// displacement. Likewise carry the downward speed into plié.
		// In the intervening interval the root supplies the rise, while
		// relative limb collection lowers the seat a little at the crest.
		constexpr double pressure = 81.7;
		constexpr double bottom = .142, yield = .770;
		const double reach = ( e.launchCmps - .5 * physics::gravityCmS2 * tick ) * tick;
		const double unweight = early - law.phase( push - 1, steps );
		const double rollIn = law.phase( caught + 1, steps ) - late;
		if ( u >= bottom && u <= yield ) {
			const double t = ease( ( u - early ) / ( late - early ) );
			const double bunch = 1.28 * line.floatUp * ( 1. - .32 * t );
			const bool opening = u < early;
			if ( opening || u > late ) {
				const double duration = opening ? early - bottom : yield - late;
				const double x = opening ? ( u - bottom ) / duration : ( yield - u ) / duration;
				const double speed = reach / ( opening ? unweight : rollIn );
				const double paid = p.receiveCm * line.scale;
				const double low = 86. - ( opening ? 1.54 : 1.76 ) * paid;
				hips.Z = std::lerp( low, pressure, ease( x ) ) + speed * duration * x * x * ( x - 1. );
			} else {
				hips.Z = pressure - bunch;
			}
		}
		// Keep the last loaded ankle and the first receiving ankle
		// reachable. Their expected world marks come from the same
		// entry and braking integrals as the live root. The following
		// constraints use measured positions if an obstacle intervenes.
		auto gatherTo = [&]( FVector mark, int side, FQuat toe, double amount ) {
			const auto to = mark - legs[side].hip;
			const double dz = pressure - to.Z - tread( side, toe );
			const double span = legSpan - 1.14;
			const double radius = std::sqrt( std::max( 0., span * span - dz * dz ) );
			const auto pull = higher( 0., to.Size2D() - radius, 2. );
			hips += to.GetSafeNormal2D() * ( pull * amount );
		};
		if ( u < .48 ) {
			const auto projected =
				( law.entering * law.startWeight + law.cruising * ( float( push ) - law.startWeight ) ) *
				float( tick );
			const auto exit = local( { projected.x, projected.y, 0. }, rig.yaw );
			const auto toe = press( FaceDrive::spinOf( e.entry[11 + 3 * pushFoot] ), 24. );
			auto mark = origin[pushFoot] + root + toe.second - exit;
			mark.Z = 0.;
			gatherTo( mark, pushFoot, toe.first,
					  ease( ( u - .066 ) / ( early - .066 ) ) *
						  ( 1. - ease( ( u - early ) / ( .48 - early ) ) ) );
		} else if ( u < .84 ) {
			// Symmetry of the cubic braking profile makes its integral
			// through the first loaded interval exact at the tick rate.
			const double duration = double( law.end ) - law.land;
			const auto coast = law.cruising * float( ( duration * .5 - law.settle( caught ) ) * tick );
			const auto k = 11 + 3 * e.receiver;
			const auto toe = press( FaceDrive::spinOf( bones[k] ), 14. );
			auto mark = FaceDrive::at( bones[k], { -.8, e.receiver ? 8.8 : -8.8, 10. } ) + toe.second +
						local( { coast.x, coast.y, 0. }, rig.yaw );
			mark.Z = 0.;
			gatherTo( mark, e.receiver, toe.first,
					  ease( ( u - .48 ) / ( late - .48 ) ) * ( 1. - ease( ( u - late ) / ( .84 - late ) ) ) );
		}
	}
	for ( int i = 0; i < 2; i++ ) {
		const double side = i ? 1. : -1.;
		const int k = i ? 12 : 9;
		auto& leg = legs[i];
		const FVector bind{ -.8, side * 8.8, 10 };
		const double slide = e.swing( i );
		const auto first = i == e.lead;
		const double phase = slide;
		const auto lift = std::sin( phase * M_PI );
		const auto start = origin[i];
		auto targetCm = aim[i];
		const auto take = FaceDrive::spinOf( e.entry[k + 2] );
		const auto release = FaceDrive::spinOf( bones[k + 2] );
		auto q = FQuat::Slerp( take, release, slide );
		const auto pitch = degree * ( first ? 15. : 21. ) * std::sin( phase * 2. * M_PI ) * lift;
		q = q * FQuat( Y, pitch ) * FQuat( Z, degree * side * ( first ? 16. : 7. ) * lift ) *
			FQuat( X, degree * side * 4. * lift );
		const double lane = roll ? ( first ? 3.2 : 1.6 ) : 0.;
		const bool incoming = !( e.departing & ( 1u << i ) );
		const bool inStep = !roll && !( e.grounded() & ( 1u << i ) );
		if ( !roll && ( ( i == pushFoot && u < .432 ) || ( i == e.receiver && u > .5 ) ) ) {
			const bool departing = u < .5;
			const double profile = departing ? ease( ( u - .145 ) / .12 ) * ( 1. - ease( ( u - .265 ) / .167 ) )
											 : ease( ( u - .5 ) / .154 ) * ( 1. - ease( ( u - .67 ) / .117 ) );
			const auto originQ = departing ? take : release;
			const auto peak = departing ? 24. : 14.;
			const auto axis = originQ.RotateVector( X );
			const auto incline = std::atan2( axis.Z, axis.Size2D() );
			const auto toe = press( originQ, std::lerp( -incline / degree, peak, profile ) );
			targetCm += toe.second;
			q = q * originQ.Inverse() * toe.first;
		}
		const double carry = inStep && incoming ? 1. - ease( slide / .69 ) : 0.;
		if ( carry ) {
			// An unloaded boot already travels with its own hip. Continue
			// that relationship until the flight path has accumulated.
			const auto socket = FaceDrive::at( e.entry[k], { 0., 8.8 * side, 86. } );
			const auto prior = FaceDrive::at( e.entry[k + 2], bind ) - socket;
			targetCm = FMath::Lerp( targetCm, hips + leg.hip + prior, carry );
		}
		targetCm.Y += side * lane * lift;
		if ( inStep ) {
			// The gait foot which leaves first can be either side. Follow
			// only real free travel. A closed pivot is never a posing target.
			const double join = ease( slide / .28 ) * ease( ( 1. - slide ) / .33 );
			const double over = ease( ( u - .422 ) / .223 );
			const double around = std::lerp( -20., 20., over ) * line.scale;
			const double laneCm = 11.6 + 2.6 * line.acrossStance;
			const auto pair = FVector( first ? 4.5 : -6.5, side * laneCm, bind.Z ) + direction * around;
			const double sweep = jete.share;
			const auto running = FMath::Lerp( targetCm, pair, join * ( 1. - carry ) );
			const auto releaseFoot = ease( slide / .245 ) * ease( ( 1. - slide ) / .29 ) * ( 1. - carry );
			const bool longLeg = jete.reaching( i );
			const double to = jete.at( longLeg ? &Line::leadSideCm : &Line::foldSideCm );
			const double front = jete.at( longLeg ? &Line::leadFrontCm : &Line::foldFrontCm );
			const FVector airy{ hips.X + front, hips.Y + jete.bearing * to, bind.Z };
			const auto launched = FMath::Lerp( targetCm, airy, releaseFoot );
			targetCm = FMath::Lerp( running, launched, sweep );
			targetCm.Y += side * 5.8 * line.acrossStance * carry * weight;
			// Place the toe relative to the leg. The foot is still solved
			// against the curved sole and can open again on descent.
			const double attitude = jete.at( longLeg ? &Line::leadPointDeg : &Line::foldPointDeg );
			const double yaw = longLeg ? 17. : -7.;
			const auto flightQ = FQuat( Z, degree * side * yaw ) * FQuat( Y, degree * attitude ) *
								 FQuat( X, degree * side * ( longLeg ? 4. : -5. ) );
			carriage[i] = releaseFoot * sweep;
			q = FQuat::Slerp( q, flightQ, carriage[i] );
		}
		// A foot already airborne at admission follows its own hip into
		// the fold. Only an actual contact can constrain the seat.
		const bool free = roll && incoming && u < .5;
		if ( free ) {
			const auto socket = FaceDrive::at( e.entry[k], { 0., 8.8 * side, 86. } );
			targetCm = hips + leg.hip + FaceDrive::at( e.entry[k + 2], bind ) - socket;
		}
		if ( roll && !free ) {
			// As the knee travels over the ball, peel the heel rather
			// than locking the ankle at the orientation of the floor.
			const double leave = 1. - ease( ( u - .203 ) / .096 );
			const double catchUp = ease( ( u - .608 ) / .116 ) * ( 1. - ease( ( u - .782 ) / .139 ) );
			const auto treadAxis = q.RotateVector( X );
			const double incline = std::atan2( treadAxis.Z, treadAxis.Size2D() );
			const auto travel = FVector( treadAxis.X, treadAxis.Y, 0. ).GetSafeNormal( 1.e-8, X );
			const double over = ( hips + leg.hip - start ) | travel;
			// A hip receding toward the heel must not tip the boot all the
			// way to the ball on a momentary lean. Start the weight transfer
			// between the last flat pad and first curved pad of this sole.
			// Measure from the same ankle bind as the rocker, in centimetres.
			const auto& heel = boot::tread[1];
			const auto& ball = boot::tread[2];
			const double centre = .5 * ( heel.x + ball.x ) - bind.X;
			const double transfer = ease( ( over - centre ) / ( ball.x - heel.x ) );
			const double toeLoad = std::max( std::max( 0., direction.X ), transfer );
			const double available = std::clamp( 35. + incline / degree, 0., first ? 3. : 24. );
			// A flat boot has a long gap from heel to forefoot before the
			// short toe faces. Roll across that span at a lower angular rate
			// while the knee takes the load. Measure the pitch still available
			// on this particular boot, including the incoming turn and bank.
			double press = degree * available * toeLoad;
			if ( press > 0. && u < .185 ) {
				const auto sideAt = [&]( const auto& p ) { return i ? p.right : p.left; };
				const FVector edge{ ball.x - heel.x, sideAt( ball ) - sideAt( heel ), ball.z - heel.z };
				const double crossing = q.RotateVector( edge ).Z;
				// Only a small further compression is needed to accept weight
				// at the ball. The pivot still comes from the entire sole below.
				const double tip = std::clamp( ( crossing + .018 ) / edge.X, 0., press );
				const double offer = tip * ease( ( u - .049 ) / .035 );
				press = std::lerp( offer, press, ease( ( u - .082 ) / .103 ) );
			}
			press *= leave;
			const double settle = ( first ? 21. : 14. ) * catchUp * std::max( 0., -direction.X );
			// The point of support moves from heel to metatarsals to toe.
			// Integrate the same measured sole rocker used by footfalls.
			const double peel = press + degree * settle;
			targetCm += travel * ( boot::BootRig::travel( incline - peel ) - boot::BootRig::travel( incline ) );
			q = q * FQuat( Y, peel );
		}
		// A supported boot has its own skin-to-floor height both when
		// received from a prior gait and when handed back to the next pose.
		// Ease the contact pad between those measured tread heights. The
		// swing arc and rocker still act around the same active contact.
		double height = tread( i, q );
		if ( !free && !inStep ) {
			if ( slide <= 0. ) {
				const auto opening = 1. - ease( u / .09 );
				const auto bias = start.Z - tread( i, take );
				height += opening * std::clamp( bias, -.101, .055 );
			} else if ( slide >= 1. ) {
				const auto releasePad = ease( ( u - .904 ) / .096 );
				const auto bias = FaceDrive::at( bones[k + 2], bind ).Z - tread( i, release );
				height += releasePad * std::clamp( bias, -.101, .055 );
			}
		}
		if ( roll ) {
			targetCm.Z =
				( free ? std::max( targetCm.Z, height ) : height ) + ( first ? 1. : .74 ) * p.clearCm * lift;
		} else {
			// The root supplies all ballistic rise. The small additional
			// clearance is knee flex around the ankle, never a second jump.
			const double previous = std::max( 0., start.Z - tread( i, take ) );
			const double fold = .53 * lift + .47 * line.floatUp * ease( lift * 2. );
			targetCm.Z = height + previous * carry + ( first ? .94 : .86 ) * p.clearCm * line.scale * fold;
			if ( carriage[i] > 0. ) {
				// Match the line of the long leg to this skeleton. Give
				// the rear knee its own flex as the arch passes behind.
				const bool longLeg = jete.reaching( i );
				const auto joint = hips + leg.hip;
				const double span = legSpan - ( longLeg ? .86 : 2.4 );
				const double reach = ( targetCm - joint ).Size2D();
				const double down = std::sqrt( std::max( 0., span * span - reach * reach ) );
				const double clear = longLeg ? .35 : jete.at( &Line::foldUpCm );
				const double high = higher( height + clear, joint.Z - down, 2. );
				targetCm.Z = std::lerp( targetCm.Z, high, carriage[i] );
			}
		}
		ankle[i] = targetCm;
		soleQ[i] = q;
		const bool leaving = roll && u < .5 && slide > 0.;
		if ( free || leaving || leg.tuck >= 1. )
			continue;
		// A boot just off the ground still has a finite leg. Release the
		// extension bound continuously on either side of free flight.
		const double connection = inStep ? 0. : 1.;
		const auto above = hips + leg.hip - targetCm;
		const double span = legSpan;
		const double vertical = std::sqrt( std::max( 0., span * span - above.Size2D() * above.Size2D() ) );
		// As the gait takes ownership retain the actual extension
		// limit, but remove the soft margin with the movement. A fixed
		// band lowers a resting pelvis until the very last sample.
		const double bias = std::max( .0001, 1.4 * weight );
		const double drop = higher( 0., above.Z - vertical, bias );
		hips.Z -= drop * ( 1. - leg.tuck ) * connection;
	}
	if ( roll ) {
		hips.Z = std::max( hips.Z, bed );
	} else {
		// Carry the moving shoe around the loaded tread. The actor may
		// request the opposite of the foot already in swing. Preserve the
		// planted foot while both inner edges and the toe yaw clear.
		double edge[2]{}, share[2]{};
		double front[2]{}, rear[2]{};
		for ( int i = 0; i < 2; ++i ) {
			const double side = i ? 1. : -1.;
			if ( !( e.grounded() & ( 1u << i ) ) ) {
				const double lifted = std::max( 0., std::sin( M_PI * e.swing( i ) ) );
				// The incoming free leg is already off its support even
				// before the action's swing opens. Use the actual contact.
				const double incoming =
					( e.departing & ( 1u << i ) ) ? 0. : take * ( 1. - ease( e.swing( i ) / .69 ) );
				share[i] = lifted + ( 1. - lifted ) * incoming;
			}
			double inside = 0.;
			for ( const auto& p : boot::tread ) {
				const double width = std::abs( ( i ? p.right : p.left ) - side * 8.8 );
				const auto end = soleQ[i].RotateVector( { p.x + .8, -side * width, p.z - 10. } );
				inside = std::max( inside, -side * end.Y );
				// The lateral projection must include the width on both
				// sides of the shoe, including the yawed toe cap.
				const auto out = soleQ[i].RotateVector( { p.x + .8, side * width, p.z - 10. } );
				front[i] = std::max( { front[i], end.X, out.X } );
				rear[i] = std::min( { rear[i], end.X, out.X } );
			}
			edge[i] = ankle[i].Y - side * inside;
		}
		const auto aperture = 5.8 + 5.4 * line.acrossStance * ease( share[0] + share[1] );
		// Two separated soles can overlap in a rear projection. Let
		// the actual fore/aft intervals determine which dimension bears
		// the separation, then release it before either tread is loaded.
		const auto depth = std::max( ankle[0].X + rear[0] - ankle[1].X - front[1],
									 ankle[1].X + rear[1] - ankle[0].X - front[0] );
		const double free = ease( ( depth - .9 ) / 4. ) * ease( std::min( carriage[0], carriage[1] ) / .68 );
		const auto correction = ( 1. - free ) * higher( 0., aperture + edge[0] - edge[1], 3. ) /
								higher( .36, share[0] + share[1], .3 );
		for ( int i = 0; i < 2; ++i ) {
			if ( share[i] <= 0. )
				continue;
			ankle[i].Y += ( i ? 1. : -1. ) * correction * share[i];
			// Free travel is bounded by the ankle reach below. A limb
			// carrying no pressure cannot shorten the other side's stance.
		}
	}
	if ( roll && gear.stowed() ) {
		M4 trial[18]{};
		trial[0] = transform( hipCentre, hips, seat );
		trial[6] = transform( { -1, 15.75, 135.6 }, hips + arms[1].base, arms[1].upper );
		hips.Z += sash.support( trial, sashOrbit( rig ) );
	}
	// Close the fold in a moving frame. A shortest arc from a grounded
	// thigh to a turning one can reverse while both endpoints move.
	// Follow the known signed turn before the midpoint and its residual
	// on the way out. Both expressions coincide in the closed interval.
	if ( roll ) {
		for ( int i = 0; i < 2; ++i ) {
			auto& leg = legs[i];
			if ( leg.tuck <= 0. )
				continue;
			const double t = leg.tuck;
			const auto winding = u < .5 ? angle : angle - 2. * M_PI;
			const auto frame = FQuat::Slerp( FQuat::Identity, balance, t ) * FQuat( axis, winding * t ) *
							   FQuat::Slerp( FQuat::Identity, inclination, t );
			const auto close = wheel.Inverse();
			const auto face = FQuat( Z, ( i ? 11. : -11. ) * degree );
			leg.plane = frame * FQuat::Slerp( face, close * leg.plane, t );
			soleQ[i] = frame * FQuat::Slerp( soleQ[i], close * leg.sole, t );
			const auto hip = hips + leg.hip;
			const auto opened = ankle[i] - hip;
			const auto closed = close.RotateVector( leg.folded - leg.hip );
			// Transport the direction and flex independently. A Cartesian
			// blend lets the ankle cut through the hip as it changes sides.
			auto line = FMath::Lerp( opened, closed, t );
			if ( u < .5 ) {
				const auto a = opened.GetSafeNormal( 1e-8, -Z );
				const auto b = closed.GetSafeNormal( 1e-8, -Z );
				const auto arc = FQuat::FindBetweenNormals( a, b );
				const double radius = std::lerp( std::min( legSpan, opened.Size() ), closed.Size(), t );
				line = FQuat::Slerp( FQuat::Identity, arc, t ).RotateVector( a ) * radius;
			}
			line = frame.RotateVector( line );
			// When the receiving foot crosses in front, the other boot
			// circles the outside of that ankle as the knee opens. The
			// arc is widest at half extension and dies before touchdown.
			const auto occupied = e.grounded() | e.bearing;
			if ( u > .5 && i != e.lead && !( occupied & ( 1u << i ) ) ) {
				const double side = i ? 1. : -1.;
				const double crossing = ease( direction.X ) * ease( side * direction.Y );
				const double track = ( legs[1].hip - legs[0].hip ).Size();
				line.Y += side * track * crossing * ( 4. * t * ( 1. - t ) );
			}
			// The turning ankle follows the hip, but a swinging shoe
			// still needs room above the floor between its contacts.
			const double inAir = std::max( 0., std::sin( M_PI * e.swing( i ) ) );
			const double room = p.clearCm * .14 * ( 1. - std::exp( -3.8 * inAir ) );
			const double minimum = tread( i, soleQ[i] ) + room;
			// Land on the rotated sole. Avoid collapsing the knee through
			// the seat in the last few centimetres above a receiving foot.
			const double clearance = higher( minimum, hip.Z + line.Z, 1.8 * t );
			ankle[i] = { hip.X + line.X, hip.Y + line.Y, clearance };
		}
		// Keep room for a flexed knee at the bottom of the catch. The
		// late lift of the seat leaves both world-space boots undisturbed.
		double receive = hips.Z;
		for ( int i = 0; i < 2; ++i ) {
			const auto& leg = legs[i];
			if ( leg.tuck <= 0. )
				continue;
			const auto delta = ankle[i] - hips - leg.hip;
			const double span = 23.25;
			const double planar = delta.Size2D();
			const double gap = std::sqrt( std::max( 0., span * span - planar * planar ) );
			const double arriving = u < .5 ? ease( ( u - .17 ) / .064 ) * ( 1. - ease( ( u - .277 ) / .059 ) )
										   : ease( ( u - .571 ) / .112 );
			const double above = 1. - ease( ( delta.Z + 3. ) / 12. );
			const double room = higher( 0., gap + delta.Z, 6. );
			receive = std::max( receive, hips.Z + room * arriving * above );
		}
		hips.Z = receive;
	}

	if ( roll )
		receiveRoll( rig, digitKeys[0], arms[0], hips, root, direction, axis, trunk );
	auto put = [&]( int id, FVector a, FVector p, FQuat q ) { bones[id] = transform( a, p, q ); };
	put( 0, hipCentre, hips, seat );
	put( 16, lumbar, hips + l, arc1 );
	put( 17, upper, hips + link, arc2 );
	put( 1, rib, hips + chest, trunk );
	put( 15, collar, hips + throat, neck );
	put( 2, skull, hips + cranium, head );
	// Keep both IK pivots in the contact plane while the boot is
	// grounded. Carry the chain in the seat frame as it folds. This
	// leaves a continuous hip-to-knee bend through a full inversion.
	for ( int i = 0; i < 2; i++ ) {
		const double side = i ? 1. : -1.;
		const int k = 9 + 3 * i;
		const FVector a{ 0, side * 8.8, 86 }, b{ 1.2, side * 8.8, 49.3 }, c{ -.8, side * 8.8, 10 };
		const auto& leg = legs[i];
		const auto hip = hips + leg.hip;
		const auto ref0 = spin( k ), ref1 = spin( k + 1 );
		auto draw = ankle[i] - hip;
		// With no ground reaction the ankle closes towards the hip.
		// Never lower the whole body to fulfil a swinging shoe target.
		if ( !roll && !( e.grounded() & ( 1u << i ) ) ) {
			// Let the long leg unfold through descent. Near a straight
			// knee, small changes of ankle radius produce large angles.
			// Save the last few millimetres of extension for the landing,
			// progressively narrowing the yielding band at first contact.
			const auto& law = e.release;
			double receive = 0.;
			if ( i == e.receiver && e.age > law.lift && e.age < law.land ) {
				const double air = double( e.age - law.lift ) / double( law.land - law.lift );
				receive = ease( ( air - .5 ) / .22 ) * ease( ( 1. - air ) / .28 );
			}
			const double limit = legSpan - .70 * receive;
			const double flat = draw.Size2D();
			const double straight = std::sqrt( std::max( 0., limit * limit - flat * flat ) );
			draw.Z += higher( 0., -draw.Z - straight, std::lerp( .86, 3.5, receive ) );
		}
		const double da = ( b - a ).Size(), db = ( c - b ).Size();
		const double available = da + db - .022;
		if ( roll && leg.tuck > 0. ) {
			// Preserve the height of a receiving boot if a redirected
			// stride puts the free target outside the remaining reach.
			const double height = std::clamp( draw.Z, -available, available );
			const double radius = std::sqrt( std::max( 0., available * available - height * height ) );
			const auto planar = FVector( draw.X, draw.Y, 0 ).GetClampedToMaxSize( radius );
			draw = { planar.X, planar.Y, height };
		}
		const auto run = draw.GetSafeNormal( 1.e-8, -Z );
		const double radius = std::clamp( draw.Size(), std::abs( da - db ) + 1.1, available );
		const double along = ( da * da + radius * radius - db * db ) / ( 2 * radius );
		const auto original = ref0.RotateVector( b - a );
		const auto originalAxis = ( ref1.RotateVector( c - b ) + original ).GetSafeNormal();
		const auto change = FQuat::FindBetweenNormals( originalAxis, run );
		const auto tracked = change.RotateVector( original - originalAxis * ( original | originalAxis ) );
		const auto plane = leg.tuck > 0. ? leg.plane : FQuat( Z, side * degree * 11. );
		const auto normal = plane.RotateVector( Y );
		const auto lateral = simd_cross( run.xyz(), normal.xyz() );
		const auto bent = roll ? FVector( lateral.x, lateral.y, lateral.z ).GetSafeNormal( 1.e-8, X )
							   : FQuat::FindBetweenNormals( -Z, run ).RotateVector( { 1., side * .27, 0 } );
		auto pole = FMath::Lerp( tracked.GetSafeNormal(), bent, weight ).GetSafeNormal();
		if ( carriage[i] > 0. ) {
			// Open at the hip, leaving the knee hinge in its own plane.
			// Keep the thighs apart above the ankle crossing. The long
			// leg has a smaller bend radius and a quieter counter-turn.
			const double outward = jete.at( &Line::foldOpenDeg ) * ( jete.reaching( i ) ? .30 : 1.50 );
			pole = FQuat( run, -side * degree * outward * carriage[i] ).RotateVector( pole );
		}
		if ( roll && !i ) {
			// Collect the knee inside the folded forearm. The reaching arm
			// clears it during the approach. With no offered palm the fold
			// starts at gathering, then releases as the other boot receives.
			// Swivel about the true hip-to-ankle line, never move a planted shoe.
			const double offer = rollOffer( direction );
			const double drawIn = ease( ( u - .247 ) / .132 ) * ( 1. - ease( ( u - .688 ) / .168 ) );
			const double gathered = ease( gather ) * ( 1. - catchLoad );
			const double free = 26. * gather * gathered;
			double aimed = 23. * drawIn;
			if ( direction.X > 0. ) {
				const double axial = direction.X * direction.X;
				const double hinge = std::lerp( 23., 11., axial );
				const double open = 8. * fold * fold * ( 1. - drawIn );
				aimed = aimed * axial + gathered * ( hinge * drawIn - open );
			}
			const double collect = std::lerp( free, aimed, offer );
			if ( collect != 0. )
				pole = FQuat( run, -degree * collect ).RotateVector( pole );
		}
		const double curve = std::sqrt( std::max( 0., da * da - along * along ) );
		if ( roll && leg.tuck > 0. ) {
			// The final knee follows a circle about the hip-to-ankle line.
			// A clear preview of the fully folded leg cannot certify this
			// intermediate arc while the boot is just leaving the ground.
			const double kneeRadius = fittings.kneeRadiusCm;
			const double low = double( e.floorZ ) - rig.position.z + kneeRadius;
			const double height = hip.Z + along * run.Z + curve * pole.Z;
			const double lift = higher( 0., low + .65 - height, kneeRadius );
			if ( lift > 0. ) {
				const auto tangent = simd_cross( run.xyz(), pole.xyz() );
				const double y = curve * tangent.z;
				const double z = curve * pole.Z;
				const double span = std::hypot( y, z );
				if ( span > .01 ) {
					const double to = std::acos( std::clamp( ( z + lift ) / span, -1., 1. ) );
					const double travel = std::atan2( std::abs( y ), z ) - to;
					// Do not turn a knee further than the angle subtended
					// by its contact diameter at the hip. The surface normal
					// loses leverage as the limb becomes tangent.
					const double room = std::atan2( 2. * kneeRadius, da );
					const double safe = std::min( travel, room ) * ease( std::abs( y ) / 4. );
					pole = FQuat( run, std::copysign( safe, y ) ).RotateVector( pole );
				}
			}
		}
		const auto h = run * along + pole * curve;
		const auto l = run * radius - h;
		auto upper = weight >= 1. ? plane : FQuat::Slerp( ref0, plane, weight );
		auto lower = weight >= 1. ? plane : FQuat::Slerp( ref1, plane, weight );
		upper = FQuat::FindBetweenVectors( upper.RotateVector( b - a ), h ) * upper;
		lower = FQuat::FindBetweenVectors( lower.RotateVector( c - b ), l ) * lower;
		auto bend = upper.Inverse() * lower;
		auto tip = lower.Inverse() * soleQ[i];
		Orra::DistributeTwist( false, b - a, c - b, bend, tip, weight );
		lower = upper * bend;
		const auto hinge = hip + upper.RotateVector( b - a );
		const auto foot = hinge + lower.RotateVector( c - b );
		put( k, a, hip, upper );
		put( k + 1, b, hinge, lower );
		put( k + 2, c, foot, lower * tip );
	}
	// The leading hand receives the shoulder. The other folds on the
	// opposite beat. On a step the arms open across the direction of travel.
	const FQuat ribs = FaceDrive::spinOf( bones[1] );
	for ( int i = 0; i < 2; ++i ) {
		const double side = i ? 1. : -1.;
		const int k = 3 + 3 * i;
		const FVector a{ -1, side * 15.75, 135.6 }, b{ -3.88, side * 21.915, 107.7 },
			c{ 8.015, side * 26.673, 88.668 };
		const auto old0 = spin( k ), old1 = spin( k + 1 ), old2 = spin( k + 2 );
		const auto shoulder = hips + shoulderBase[i];

		FVector hand;
		if ( roll ) {
			const auto& arm = arms[i];
			const auto place = shoulder;
			put( k, a, place, arm.upper );
			put( k + 1, b, place + arm.hinge - arm.base, arm.lower );
			put( k + 2, c, place + arm.grip - arm.base, arm.palm );
			continue;
		}
		const auto gesture = line.carryArm( i, samples, weight );
		const auto amount = gesture.influence;
		// The arm releases sooner on one side. Pass its actual claim
		// to the wrist reader, without another clock or global history.
		if ( samples.reach > 0.f && freeStepHand( i ) )
			stepClaim[i] = float( amount ) * samples.reach;
		const auto base = relative( k, a );
		const auto prior = relative( k + 2, c ) - base;
		// Resolve the loaded plane before solving either segment. A
		// clothed or supported hand alone does not imply a carried load.
		const double grip = i && gear.ready() ? gear.sample().grip : 0.;
		const auto aim = ArmReach::carry(
			{ ribs.RotateVector( gesture.hand ), ribs.RotateVector( gesture.pole ) }, direction, side, grip,
			1. - samples.lead - samples.trail, resources::CarriedReach::Nell.data );
		const auto target = aim.hand;
		// Transport the source from its own shoulder. Blend radius
		// separately so the wrist cannot cut across a closing elbow.
		const auto axis0 = prior.GetSafeNormal( 1.e-8, -Z );
		const auto axis1 = target.GetSafeNormal( 1.e-8, -Z );
		const auto ray = FQuat::Slerp( FQuat::Identity, FQuat::FindBetweenNormals( axis0, axis1 ), amount )
							 .RotateVector( axis0 );
		const double da = ( b - a ).Size(), db = ( c - b ).Size();
		const double reachLimit = da + db - .22;
		double extent = target.Size();
		if ( extent > reachLimit - 2.4 )
			extent = reachLimit - 2.4 * std::exp( -( extent - reachLimit + 2.4 ) / 2.4 );
		const double d = std::max( std::lerp( prior.Size(), extent, amount ), std::abs( da - db ) + 2.5 );
		hand = shoulder + ray * d;
		auto flatten = [&]( FVector v ) { return ( v - ray * ( v | ray ) ).GetSafeNormal( 1.e-12, Y * side ); };
		auto oldPole =
			flatten( FQuat::FindBetweenNormals( axis0, ray ).RotateVector( relative( k + 1, b ) - base ) );
		auto pole = flatten( aim.pole );
		pole = flatten( FMath::Lerp( oldPole, pole, amount ) );
		const double along = ( da * da + d * d - db * db ) / ( 2. * d );
		auto elbow = shoulder + ray * along + pole * std::sqrt( std::max( 0., da * da - along * along ) );
		auto q0 = FQuat::Slerp( old0, ribs, amount );
		auto q1 = FQuat::Slerp( old1, ribs, amount );
		q0 = FQuat::FindBetweenVectors( q0.RotateVector( b - a ), elbow - shoulder ) * q0;
		q1 = FQuat::FindBetweenVectors( q1.RotateVector( c - b ), hand - elbow ) * q1;
		auto lower = q0.Inverse() * q1;
		auto wrist = old1.Inverse() * old2;
		if ( i && !( gear.freeHands() & 2 ) )
			wrist = FQuat::Slerp( wrist, FQuat( X, degree * 8. ) * FQuat( Y, degree * 17. ), amount );
		else if ( stepClaim[i] > 0.f ) {
			const double cosine = ( ( elbow - shoulder ) | ( hand - elbow ) ) / ( da * db );
			wrist = digits::flightWrist( i, wrist, stepClaim[i], .5 + .5 * cosine, ray.Z );
		}
		Orra::DistributeTwist( true, b - a, c - b, lower, wrist, amount );
		q1 = q0 * lower;
		put( k, a, shoulder, q0 );
		put( k + 1, b, elbow, q1 );
		put( k + 2, c, hand, q1 * wrist );
	}
	rig.yokeWeight *= 1.f - float( weight );
	return stepClaim;
}
void rollFingers( int side, HandKey& key ) const {
	if ( !escape.active() || !escape.roll() || ( side && !( gear.freeHands() & 2 ) ) )
		return;
	const auto& bend = escape.shape;
	for ( int i = 0; i < 5; i++ ) {
		const float reach = bend.reach * ( side ? .63f : 1.f );
		key.base[i] = std::lerp( key.base[i], ( .044f + .033f * i ) * ( 1.f - .72f * bend.fold ), reach );
		key.tip[i] = std::lerp( key.tip[i], .046f + .012f * i, reach );
		key.middle[i] = std::lerp( key.middle[i], .06f + .022f * i, reach );
	}
}

// A free step has no palm support. Read the final arm, including
// release and twist. A loaded hand keeps its complete current fit.
void stepDigits( const Rig& rig, const M4 ( &bone )[18], HandKey ( &keys )[2],
				 const std::array<float, 2>& share ) const {
	const auto& e = escape;
	if ( !( share[0] > 0.f || share[1] > 0.f ) )
		return;
	const auto direction = local( { e.path.state.axis.x, e.path.state.axis.y, 0. }, rig.yaw );
	for ( int i = 0; i < 2; ++i ) {
		if ( !( share[i] > 0.f ) )
			continue;
		const int k = 3 + 3 * i;
		const auto& bind = skeleton::side( i );
		const auto upper = simd_mul( bone[k], simd_make_float4( bind.elbow - bind.shoulder, 0.f ) ).xyz;
		const auto fore = simd_mul( bone[k + 1], simd_make_float4( bind.wrist - bind.elbow, 0.f ) ).xyz;
		const auto line = simd_normalize( upper + fore );
		const float open = .5f + .5f * simd_dot( simd_normalize( upper ), simd_normalize( fore ) );
		const float ahead = line.x * float( direction.X ) + line.y * float( direction.Y );
		const float bend = digits::extension( i, bone[k + 1], bone[k + 2] );
		// An extending elbow sends the fingertips outward. The travelling
		// arm lengthens first and the other collects as the shoulders trade.
		digits::inFlight( keys[i], i, share[i], bend, open, ahead );
	}
}
