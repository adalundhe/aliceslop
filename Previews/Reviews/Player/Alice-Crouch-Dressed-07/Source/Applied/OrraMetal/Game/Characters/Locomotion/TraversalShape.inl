// Included in Traversal. Target data is evaluated once per fixed tick.
// Angles are pitch/yaw/roll in degrees. Shift is pelvis translation in
// actor centimetres. Each load is an animation demand, not measured N.
static V3 blend( V3 a, V3 b, float t ) {
	return a + ( b - a ) * t;
}
static Shape mix( const Shape& a, const Shape& b, float t ) {
	Shape r;
	r.shift = blend( a.shift, b.shift, t );
	r.seat = blend( a.seat, b.seat, t );
	r.spine = blend( a.spine, b.spine, t );
	r.chest = blend( a.chest, b.chest, t );
	r.gaze = blend( a.gaze, b.gaze, t );
	r.counter = blend( a.counter, b.counter, t );
	r.weight = std::lerp( a.weight, b.weight, t );
	r.pole = std::lerp( a.pole, b.pole, t );
	r.bank = std::lerp( a.bank, b.bank, t );
	for ( int i = 0; i < 2; ++i ) {
		auto link = [&]( const Limb& p, const Limb& q ) {
			V3 point = p.weight <= 0 ? q.at : q.weight <= 0 ? p.at : blend( p.at, q.at, t );
			return Limb{ point, std::lerp( p.weight, q.weight, t ), std::lerp( p.load, q.load, t ) };
		};
		r.hand[i] = link( a.hand[i], b.hand[i] );
		r.foot[i] = link( a.foot[i], b.foot[i] );
		r.aperture[i] = std::lerp( a.aperture[i], b.aperture[i], t );
		r.roll[i] = std::lerp( a.roll[i], b.roll[i], t );
		r.passage[i] = std::lerp( a.passage[i], b.passage[i], t );
		r.clearance[i] = a.clearance[i] + ( b.clearance[i] - a.clearance[i] ) * t;
		r.toe[i] = std::lerp( a.toe[i], b.toe[i], t );
	}
	return r;
}
// Driven by the actual take-off, obstacle and receiving foot. Data is
// authored in the same TCB basis as the engine's animation workbench.
Shape vaultShape( const Motion& m, const Profile& profile ) const {
	const float phaseTime = vaultPhase();
	const float x = site.along( position ) - site.depth * .5f;
	const float height = site.origin.z - site.baseZ;
	const bool running = anchorValid;
	const float gather = running ? ramp( phaseTime, -.5f, profile.vaultEnterPhase ) : ramp( phaseTime, -1.f, -.56f );
	const float turn = use == 3 ? 0.f : use == 1 ? 1.f : -1.f;
	const float display = ramp( phaseTime, -.15f, .33f ) * ( 1 - ramp( phaseTime, .57f, .93f ) );
	// Lift establishes the first possible press. Distance to the
	// station determines when it is actually available and when it
	// passes behind the loaded arm. This also covers a running start.
	const float entry = -profile.vaultApproachCm;
	const float leave = -profile.vaultClearCm;
	const float flex = profile.vaultBendReserveCm;
	const float push = hold( x, entry, entry + flex, leave - flex, leave ) *
					   ramp( phaseTime, profile.vaultEnterPhase, profile.vaultRampPhase );
	const ::engine::animation::frontier::TcbSpan curve( profile.vaultPhase, phaseTime, profile.vaultCurveTension );
	const V3 bank = curve.sample( profile.vaultRollDeg );
	const V3 angles = curve.sample( profile.vaultFlexionDeg );
	Shape p;
	p.weight = gather;
	p.bank = turn * display;
	p.pole = ramp( phaseTime, -.65f,.17f ) * ( 1-ramp( phaseTime,.69f,.98f ) );
	p.shift = curve.sample( profile.vaultHipCm );
	p.shift.y *= -turn;
	// Stay in the obstacle frame for the entire interval of load.
	// Passing the crown can outlast the pressed hand on a low rail.
	const float seat = hold( x,-114.f,-55.f,-9.f,93.f ) * ramp(phaseTime,-.31f,.025f);
	p.shift.z += seat * ( height - m.vaultReferenceHeightCm ) -
				 m.vaultYieldCm * hold( phaseTime, profile.vaultPhase[2], profile.vaultRampPhase,
										 profile.vaultPhase[4], profile.vaultPhase[6] );
	p.seat = { angles.x, -16.f*p.bank, bank.x*turn };
	p.spine = { angles.y, 8.f*p.bank, bank.y*turn };
	p.chest = { angles.z, 15.f*p.bank, bank.z*turn };
	p.gaze = { -7.f-11.f*display, 6.f*p.bank, -6.f*p.bank };
	// Only a supporting arm has a target in the world. A released
	// arm counterbalances in the rib frame through the same damped
	// shoulder and elbow as the step on either side of the vault.
	p.counter = curve.sample( profile.vaultCounterDeg );
	const float turnOut = ramp( phaseTime, .58f, 1.f );
	for ( int i=0; i<2; ++i ) {
		const float side = sideOf( i );
		if ( use & ( 1u<<i ) ) {
			const float along = running ? site.depth*m.vaultRunningPalmFraction : site.depth*.5f;
			const float offset = side * (use == 3 ? m.vaultPairOffsetCm : m.vaultSoloOffsetCm);
			const float reach = ramp( phaseTime, running ? -.8f : -.62f, profile.vaultEnterPhase ) *
								hold( x, entry - profile.vaultApproachCm, entry, leave,
									  leave + profile.vaultBackstrokeCm );
			const float peel = ramp( x, leave, leave + profile.vaultBackstrokeCm * .7f );
			p.hand[i] = { site.point( along, across + offset, profile.vaultPeelCm * peel ),
						  reach, .93f * push };
		}

		const bool receive = i == leadingFoot();
		const V3 stroke = curve.sample( receive ? profile.vaultLead : profile.vaultTrail );
		const bool stance = (departure & (1u<<i)) && age <= liftoff(i);
		const float lift = (takeoffFoot & (1u<<i)) ? 0.f :
			(departure & (1u<<i)) ? float(swingTick)/releaseTick-1.f : -1.f;
		const float follow = ramp( phaseTime, lift, receive ? .08f : .155f );
		const float draw = (use == 3 ? .65f : .26f) * m.vaultHeelDrawCm * display;
		const float heel = site.along( position ) + stroke.x - draw;
		const float y = side * ( 10.f + 3.f * display ) + turn * stroke.y;
		// The toes lead across the near edge. Keep them behind the
		// rim until the whole boot is raised. The trailing heel has
		// to cross the far edge before the free leg can lengthen.
		const float rise = std::max(0.f, stroke.z);
		const float clear = ramp( rise,.88f,1.f );
		// Commit by the crest. Falling through the same height
		// must never carry a cleared heel back across the rail.
		const float pass = std::max( clear, ramp( phaseTime, .33f, .5f ) );
		const float along = std::lerp( std::min(heel,-27.f), heel, pass );
		const float over = hold( along, -28.f,-13.f,site.depth+10.f,site.depth+29.f );
		const float z = 10.f + (height+profile.vaultSoleMarginCm) * std::max( over, rise );
		p.foot[i] = { base( along, across+y ) + V3{ 0,0,z }, follow, stance ? 1.f : 0.f };
		if ( running && pushes( i ) ) {
			p.foot[i].at = blend( anchor, p.foot[i].at, follow );
			p.foot[i].weight = 1;
		}
		p.toe[i] = -(receive?16.f:25.f) * std::min(1.f,rise) * (1.f-turnOut);
	}
	return p;
}

Shape hanging( float y, const Motion& m ) const {
	Shape p;
	p.weight = p.pole = 1;
	p.shift = { -2, 0, -1.4f };
	p.seat = { 7, 5, 3 };
	p.spine = { -4, -3, -3 };
	p.chest = { -6, -4, -2 };
	p.gaze = { 18, -5, 1 };
	for ( int i = 0; i < 2; ++i ) {
		const float s = sideOf( i );
		p.hand[i] = { site.point( 3, y + m.lipHandOffsetCm * s ), 1, .69f - .07f * s };
		p.foot[i] = { site.point( -site.brace.projection - 13.72f, y + m.lipBootOffsetCm * s,
								  18.f - site.brace.level( i ) ),
					  1, .33f + .09f * s };
		p.toe[i] = -34.f;
	}
	return p;
}

// Integral of a smooth velocity ramp, its steady middle and a
// matching deceleration. No extra clock or change to the load event.
static float approach( float u, float end, float blend ) {
	const float x = sat( u / end );
	const float v = std::min( x, 1.f - x );
	const float t = std::min( 1.f, v / blend );
	const float distance =
		( blend * t * t * t * ( 1.f - .5f * t ) + std::max( 0.f, v - blend ) ) / ( 1.f - blend );
	return x > .5f ? 1.f - distance : distance;
}
Shape capture( float u, const Motion& m ) const {
	Shape p = hanging( across, m );
	const bool falling = depth == 0;
	const float wind = falling ? 0 : hold( u, 0, .2f, .23f, .45f );
	const float brake = hold( u, .5f, .82f, .83f, 1.f );
	p.weight = ramp( u, 0, .27f );
	p.shift += V3{ -6 * wind - 3 * brake, 2 * wind, -14 * wind - 5 * brake };
	p.chest += V3{ -17 * wind + 8 * bell( u ) - 12 * brake, 7 * wind, 4 * brake };
	p.gaze.x += 5 * ramp( u, 0, .2f ) * ( 1 - ramp( u, .48f, 1 ) );
	for ( int i = 0; i < 2; ++i ) {
		const float delay = .035f * i;
		if ( falling ) {
			p.hand[i].weight = ramp( u, 0, .46f + delay );
		} else {
			// The hand starts to rise as the knees gather. Reserve the
			// wider arc for passing the projecting edge above the head.
			const float reach =
				approach( u - m.catchReachStart, m.catchReachEnd + delay - m.catchReachStart, m.catchBlend );
			const float clear = ramp( reach, m.catchClearStart, m.catchClearEnd );
			p.hand[i].weight = reach;
			p.clearance[i] = { std::lerp( m.catchGatherBack, m.catchEdgeBack, clear ),
							   std::lerp( m.catchGatherUp, m.catchEdgeUp, clear ) };
		}
		p.hand[i].load *= ramp( u, .59f + delay, .72f + delay );
		p.foot[i].weight = ramp( u, ( falling ? .06f : .22f ) + delay, .51f + delay );
		p.foot[i].load *= ramp( u, .72f + delay, .88f + delay );
	}
	return p;
}
Shape crossing( float u, const Motion& m ) const {
	Shape p = hanging( across, m );
	const float way = float( stepDir ), push = std::sin( 2.f * float( M_PI ) * u ) * bell( u );
	p.shift.y -= 3.3f * way * push;
	p.seat.y -= 9 * way * push;
	p.chest.y += 14 * way * push;
	p.chest.z -= 8 * way * push;
	p.gaze.y += 21 * way * hold( u, 0, .23f, .65f, 1 );
	for ( int i = 0; i < 2; ++i ) {
		bool near = sideOf( i ) == way;
		float h = near ? ramp( u, .05f, .39f ) : ramp( u, .55f, .92f );
		float f = near ? ramp( u, .29f, .5f ) : ramp( u, .72f, .98f );
		p.hand[i].at += simd_make_float3( site.right() * ( ( sideGoal - across ) * h ), 6.f * bell( h ) );
		p.hand[i].load *=
			1.f - ( near ? hold( u, .01f, .05f, .39f, .46f ) : hold( u, .48f, .55f, .92f, .99f ) );
		p.foot[i].at +=
			simd_make_float3( site.right() * ( ( sideGoal - across ) * f ) - site.forward * ( 7.f * bell( f ) ),
							  3.2f * bell( f ) );
		p.foot[i].load *= 1 - sat( bell( f ) * 11 );
	}
	return p;
}
Shape rungPose( int k, const Motion& m ) const {
	Shape p;
	const int n = lastRung() + 3;
	const float high = k % 2 ? 1 : -1;
	p.weight = p.pole = 1;
	p.shift = { -2.5f, -high * 2.5f, -40 };
	p.seat = { -4, 7 * high, 3 * high };
	p.spine = { -4, -5 * high, 0 };
	p.chest = { -9, -8 * high, -4 * high };
	p.gaze = { 15, -6 * high, -2 * high };
	for ( int i = 0; i < 2; ++i ) {
		const float s = sideOf( i );
		const int arm = std::min( n, k + ( s == high ? 3 : 2 ) );
		const int boot = std::max( 0, k - int( s == high ) );
		p.hand[i] = { base( 0, s * m.ladderHandOffsetCm ) + V3{ 0, 0, arm * site.rung }, 1,
					  .48f + .11f * s * high };
		p.foot[i] = { base( -9.2f, s * m.ladderBootOffsetCm ) +
						  V3{ 0, 0, boot * site.rung + ( boot ? 9.79f : 9.9f ) },
					  1, .62f - .16f * s * high };
	}
	return p;
}
// Withdraw curled fingers only after they clear the near lip.
// A descending hand visits the same clear space in the other order.
// Keeping an already occupied rung quiet matters at the top transfer.
struct RungTransfer {
	V3 point;
	float aperture;
};
RungTransfer rungTransfer( V3 from, V3 to, float u, const Motion& m ) const {
	if ( simd_all( from == to ) )
		return { from, 0 };
	if ( to.z < from.z ) {
		std::swap( from, to );
		u = 1.f - u;
	}
	const float q = sat( u / .931f );
	float travel = ramp( q, 0, 1 );
	if ( phase == Phase::Climb ) {
		// A two-rung exchange travels fastest just as the hand passes
		// beside the shoulder. Broaden that part of the arc. The value,
		// velocity and acceleration at both seated ends are unchanged.
		const float shoulder = bell( q );
		travel -= .14f * ( 2.f * q - 1.f ) * shoulder * shoulder * shoulder;
	}
	const float aperture = hold( u, .094f, .408f, .651f, .945f );
	const float pull = m.rungWithdrawCm * aperture;
	const float lift = m.rungLiftCm * hold( u, 0, .358f, .812f, 1 );
	return { blend( from, to, travel ) + simd_make_float3( -site.forward * pull, lift ), aperture };
}
Shape climbing( float u, const Motion& m ) const {
	const int from = rung, to = from + stepDir;
	auto a = rungPose( from, m ), b = rungPose( to, m );
	Shape p = mix( a, b, ramp( u, .1f, .94f ) );
	p.gaze.x -= ( stepDir < 0 ? 34.f : 4.f ) * hold( u, 0, .25f, .72f, 1.f );
	for ( int i = 0; i < 2; ++i ) {
		// One limb moves at a time. Downward travel inverts the
		// reach and step order, not the upward orientation of the head.
		for ( bool arm : { true, false } ) {
			const auto& x = arm ? a.hand[i] : a.foot[i];
			const auto& y = arm ? b.hand[i] : b.foot[i];
			if ( simd_all( x.at == y.at ) )
				continue;
			auto& limb = arm ? p.hand[i] : p.foot[i];
			const bool early = arm == ( stepDir > 0 );
			const float startAt = early ? m.ladderFirstStart : m.ladderSecondStart;
			const float stopAt = early ? m.ladderFirstEnd : m.ladderSecondEnd;
			const float tick = sat( ( u - startAt ) / ( stopAt - startAt ) );
			limb.load *= 1 - hold( u, startAt - .04f, startAt, stopAt, stopAt + .04f );
			if ( arm ) {
				const auto transfer = rungTransfer( x.at, y.at, tick, m );
				limb.at = transfer.point;
				p.aperture[i] = transfer.aperture;
				// Make space for the moving elbow while the other palm takes
				// the body. Do not pull either loaded wrist off the rung.
				const float side = sideOf( i );
				const float open = bell( ramp( tick, 0, .95f ) );
				const float through = ramp( tick, .12f, .96f );
				const float lead = hold( u, startAt - .05f, startAt + .11f, stopAt - .12f, stopAt + .02f );
				p.shift.x -= site.rung * .135f * open;
				p.shift.y -= side * m.ladderSwayCm * .72f * open;
				p.seat.y -= side * 4.5f * open;
				p.spine.y += side * 6.f * open;
				p.spine.z += side * 4.f * open;
				p.chest.y += side * 9.f * open;
				p.chest.z -= side * 5.f * open;
				p.gaze.y += side * 8.f * lead * ( 1.f - through );
				p.gaze.z -= side * 3.f * open;
			} else {
				// Lift off the iron before withdrawing, clear the front of
				// intervening rungs, then settle onto the new forefoot.
				const float v = ramp( tick, .15f, .85f );
				const float withdraw = hold( tick, 0, .29f, .71f, 1 );
				const float raise = hold( tick, 0, .20f, .80f, 1 );
				limb.at = blend( x.at, y.at, v ) +
						  simd_make_float3( -site.forward * ( 20.f * withdraw ), 4.2f * raise );
				p.toe[i] = 3.f * raise - 9.f * bell( v );
			}
		}
	}
	return p;
}
// Stage the turn on the actual deck. Each swing owns its heading and its
// release. The next foot stays on the deck until the first has landed.
Shape deckPose( float u, const Profile& profile ) const {
    const auto step = deckSample();
    const float shoulder = ( deck.turnRad > 0.f ? 1.f : -1.f );
    const float take = ramp( u, 0.f, .19f );
    const float recover = 1.f - ramp( u, .79f, 1.f );
    const float sight = shoulder * hold( u, 0.f, .25f, .50f, .88f );
    Shape p{};
    p.weight = take * recover;
    p.shift = { 1.1f, profile.deckWeightShiftCm * step.balance,
                -profile.deckKneeYieldCm * ( 1.f - .32f * std::abs( step.balance ) ) };
    p.seat = { -3.f, -3.5f * shoulder, 3.1f * step.balance };
    p.spine = { -2.f, 4.f * sight, -1.6f * step.balance };
    p.chest = { -5.f, 9.f * sight, -3.f * step.balance };
    p.gaze = { -7.f - 5.f * u, profile.deckSpotDeg * sight, -2.f * step.balance };
    for ( int i : {0,1} ) {
        const auto& mark = step.foot[i];
        const float angle = startYaw + mark.headingRad;
        const V2 f = { cosf( angle ), sinf( angle ) }, right = {-f.y,f.x};
        const float s = sideOf(i);
        const V2 centre = f * ( -s * profile.deckStaggerCm ) + right * ( s * profile.deckHalfWidthCm );
        const V2 outside = right * ( s * profile.deckSweepCm * mark.airborne );
        p.foot[i] = {start + simd_make_float3( centre + outside, profile.deckAnkleCm + profile.deckLiftCm * mark.airborne ),
                        1.f, mark.planted ? 1.f : 0.f};
    }
    return p;
}

Shape crest( float t, bool onLadder, const Motion& m, const Profile& profile ) const {
	const bool down = phase == Phase::Lower || phase == Phase::Board;
	const V3 last = down ? start : finish;
	Shape p = onLadder ? rungPose( lastRung(), m ) : hanging( across, m );
	const float push = hold( t, 0, .34f, .41f, .68f );
	const float knee = hold( t, .26f, .6f, .72f, .97f );
	const float turn = push - .74f * knee;
	p.weight = 1 - ramp( t, .8f, 1 );
	p.shift = blend( p.shift, { -6, 4, -24 }, ramp( t, .31f, .67f ) );
	p.shift.z -= 5 * push;
	p.shift.x -= ( onLadder ? 17.f * hold( t, .151f, .30f, .41f, .68f ) : 11.f * push ) + 4.f * knee;
	p.seat += V3{ -7 * push, 14 * turn, -6 * knee };
	p.spine += V3{ -8 * push - 7 * knee, -8 * turn, -4 * turn };
	p.chest += V3{ -30 * push - 31 * knee, -13 * turn, 8 * knee };
	p.gaze = blend( p.gaze, { -14, -7, 3 }, ramp( t, .08f, .53f ) );
	p.gaze.x += 11 * ramp( t, .63f, .94f );
	p.pole = 1 - ramp( t, .58f, .84f );
	for ( int i = 0; i < 2; ++i ) {
		const float s = sideOf( i );
		float side = i ? 1.f : 0;
		auto& pad = p.hand[i];
		float leave = .44f + .098f * side;
		if ( onLadder ) {
			// Clear the final working rung and take the wood in
			// sequence, keeping the previous arm until the new one seats.
			const float fraction = sat( ( t - .01f - .17f * side ) / .15f );
			const auto edge = site.point( 0, s * m.ladderHandOffsetCm );
			const auto transfer = rungTransfer( pad.at, edge, fraction, m );
			pad.at = transfer.point;
			p.aperture[i] = transfer.aperture;
			pad.load *= 1 - hold( t, .17f * side, .01f + .17f * side, .16f + .17f * side, .17f + .17f * side );
			leave = .355f + .136f * side;
		}
		if ( onLadder ) {
			pad.weight = 1 - ramp( t, leave + .14f, leave + .38f );
			// The last arm clears the near post before it follows the
			// advancing trunk. Separate these two peaks in wrist speed.
			const float carry = ramp( t, leave + .018f * side, .625f + .125f * side );
			const float q = sat( ( t - leave ) / .132f );
			const float freeArc = bell( q );
			const float clear =
				i ? ramp( q, 0, 1 ) - .128f * ( 2.f * q - 1.f ) * freeArc * freeArc * freeArc : 0.f;
			// Let pressure travel out to the distal pads. The hand opens
			// around the far edge before the thumb comes forward.
			const float free = t - leave;
			// Collect the elbow before sending the wrist across the posts.
			// Pressure and the support station continue on their own paths.
			p.passage[i] = hold( free, -.14f, .052f, .115f, .335f );
			p.roll[i] = hold( free, -.085f, .048f, .067f, .18f );
			p.aperture[i] += hold( free, 0, .082f, .12f, .24f );
			const float lift = m.rungLiftCm * ramp( free, 0, .076f ) * ( 1 - carry ) * ( 1 - clear );
			pad.at += simd_make_float3( site.forward * ( 56.f * carry ), 32.f * carry + lift );
			pad.at += simd_make_float3( site.forward * ( 33.f * clear ) + site.right() * ( s * 9.f * clear ),
										28.f * clear );
		} else {
			constexpr float release = .20f;
			pad.weight = 1 - ramp( t, leave, leave + release );
			if ( i ) {
				// The final palm has no slack while the shoulder passes.
				// Start and finish at rest. Peak speed one quarter of
				// the way through the same unsupported interval.
				const float u = sat( ( t - leave ) / release );
				const float clear = u * u * ( 10.f + u * ( -20.f + u * ( 15.f - 4.f * u ) ) );
				pad.at += simd_make_float3(
					site.forward * ( 34.f * clear ) + site.right() * ( s * 9.f * clear ), 38.f * clear );
			} else
				pad.at.z += 14.f * ramp( t, leave, leave + .125f );
		}
		pad.load *= 1.f - ramp( t, leave - ( i ? .036f : .085f ), leave );
		// Replant the free boot as the opposite arm finishes pressing.
		// At the ladder the forefoot must clear iron before it is raised.
		// Draw the rear boot onto the deck before collecting the first.
		const bool rear = i == 1;
		const float take = rear ? .77f : ( onLadder ? .476f : .518f );
		const float leaveFoot = onLadder ? ( rear ? .154f : .088f ) : ( rear ? .26f : .125f );
		const float lift = ramp( t, leaveFoot + ( onLadder ? .047f : .022f ), take - ( rear ? .123f : .095f ) );
		const float reach = ramp( t, take - ( rear ? .179f : .131f ), take );
		const float set = ramp( t, take - ( rear ? .123f : .076f ), take );
		const float away =
			hold( t, leaveFoot, leaveFoot + .098f, take - ( rear ? .15f : .112f ), take - .028f );
		const float draw = rear ? 0 : ramp( t, .79f, .948f );
		const float deck = onLadder ? site.depth : 0.f;
		auto& boot = p.foot[i];
		V3 goal = rear ? last + simd_make_float3( site.right() * profile.deckHalfWidthCm - site.forward * profile.deckStaggerCm, profile.deckAnkleCm )
					   : site.point( deck + ( onLadder ? 19.f : 31.f ), across - 17.f, 9.9f );
		boot.at = blend( boot.at, goal, reach );
		boot.at.z = std::lerp( boot.at.z, last.z + 22.f - 12.1f * set, lift );
		boot.at.xy -= site.forward * ( ( onLadder ? 26.f : 18.f ) * away * ( 1 - reach ) );
		boot.at.xy += site.right() * ( s * ( onLadder ? 12.f : 19.f ) * away * ( 1 - reach ) );
		boot.at.z += onLadder ? 3.f * away * ( 1 - lift ) : 0.f;
		if ( !rear ) {
			boot.at = blend( boot.at,
							 last + simd_make_float3( -site.right() * profile.deckHalfWidthCm + site.forward * profile.deckStaggerCm, profile.deckAnkleCm ), draw );
			boot.at.z += 5.6f * bell( draw );
		}
		boot.weight = down ? 1.f : 1 - ramp( t, rear ? .90f : .93f, 1 );
		const float yield = rear ? .89f : .79f;
		boot.load = boot.load * ( 1 - ramp( t, leaveFoot - .04f, leaveFoot ) ) +
					.75f * hold( t, take, take + .018f, yield - .016f, yield );
        if ( down ) {
            // Deck-side foot holds until pressure actually leaves that station.
            // The forward boot travels in two stages, separated by a real step.
            boot.load += ramp( t, rear ? .88f : .948f, rear ? .9f : .975f );
        }
		p.toe[i] = std::lerp( p.toe[i], 0.f, ramp( t, leaveFoot, take - .13f ) ) -
				   ( onLadder ? 7.f : 13.f ) * bell( lift );
	}
	return p;
}
// The clock starts on letting go. A landing changes foot support, never
// the phase of the arms. Use elapsed offsets from the last phase boundary
// so long falls, short drops and partial releases share one trajectory.
void withdraw( Shape& p ) const {
	const float before = previous.releaseSteps * dt;
	p.releaseSteps = previous.releaseSteps + age;
	const float after = p.releaseSteps * dt;
	auto loose = []( float time ) { return ramp( time, 0, .35f ); };
	auto back = [&]( float time ) {
		const float clear = ramp( time, 0, .19f );
		return simd_make_float3( -site.forward * ( 5.f * clear ), 4.f * bell( clear ) );
	};
	const float remaining = 1 - loose( before );
	const float share = remaining > 0.f ? ( 1 - loose( after ) ) / remaining : 0.f;
	const V3 offset = back( after ) - back( before );
	for ( int i = 0; i < 2; ++i )
		p.hand[i] = { previous.hand[i].at + offset, previous.hand[i].weight * share, 0 };
}
Shape project( float u, const Motion& m, const Profile& profile ) const {
	switch ( phase ) {
		case Phase::Vault:
			return vaultShape( m, profile );
        case Phase::DeckTurn:
            return deckPose(u,profile);
		case Phase::Catch:
			return capture( u, m );
		case Phase::Hang:
			return hanging( across, m );
		case Phase::Cross:
			return crossing( u, m );
		case Phase::Pull:
			return crest( u, false, m, profile );
		case Phase::Lower:
			return crest( 1 - u, false, m, profile );
		case Phase::Over:
			return crest( u, true, m, profile );
		case Phase::Board:
			return crest( 1 - u, true, m, profile );
		case Phase::Mount:
		case Phase::Leave: {
			const float t = phase == Phase::Leave ? 1 - u : u;
			auto p = rungPose( 0, m );
			p.weight = ramp( t, 0, .92f );
			p.gaze.x += 6 * bell( t );
			for ( int i = 0; i < 2; ++i ) {
				const float delay = .16f * i;
				p.hand[i].weight = ramp( t, delay, .51f + delay );
				p.hand[i].load *= ramp( t, .55f + delay, .69f + delay );
				// Curve over the iron before curling around it. On departure
				// unseat the distal pads before letting the arm draw away.
				const float open = 1.f - ramp( t - delay, .443f, .566f );
				p.aperture[i] = open;
				p.hand[i].at.z += m.rungLiftCm * open;
				p.foot[i].weight = ramp( t, .32f + delay, .84f + delay );
				p.foot[i].at.z += 7 * bell( p.foot[i].weight );
				p.foot[i].load *= ramp( t, .971f, 1.f );
			}
			p.pole *= p.weight;
			return p;
		}
		case Phase::OnRungs:
			return rungPose( rung, m );
		case Phase::Climb:
			return climbing( u, m );
		case Phase::Fall: {
			Shape receive;
			receive.weight = 1;
			receive.shift = { -3, 0, -5 };
			receive.chest = { -16, 3, 3 };
			receive.gaze = { -13, 2, 0 };
			for ( int i = 0; i < 2; ++i ) {
				float s = sideOf( i );
				receive.foot[i] = {
					finish + simd_make_float3( site.right() * ( 12 * s ) - site.forward * ( 5 * s ), 10.f ), 1,
					0 };
			}
			auto p = mix( previous, receive, ramp( u, 0, .94f ) );
			withdraw( p );
			for ( auto& foot : p.foot )
				foot.load = 0;
			return p;
		}
		case Phase::Receive: {
			if ( site.form == Form::Cap ) {
				// The lead boot stays over the receiving mark while the
				// opposite knee comes through. Hand the ankle targets to
				// Walk in that order. Neither change of owner is a lift.
				auto p = previous;
				const int lead = leadingFoot();
				const int free = 1 - lead;
				const float place = railPlacement( profile );
				const float settle = ramp( u, place, 1.f );
				const float transfer = ramp( u, 0.f, place );
				const float drop = depth * hold( u, 0.f, place * .64f, place * .85f, 1.f );
				const float give = profile.vaultYieldDepthCm * drop;
				p.weight *= 1.f - settle;
				p.shift = previous.shift * ( 1.f - settle ) +
						  V3{ -give * .19f, sideOf( lead ) * give * .14f, -give };
				p.seat.x -= 6.f * drop;
				p.spine.x -= 4.f * drop;
				p.chest.x -= 12.f * drop;
				p.gaze.x += 5.f * transfer;
				p.foot[lead].load = 1.f - .5f * settle;
				p.foot[lead].weight = 1.f - ramp( u, 0.f, place * .5f );
				p.foot[free].load = .5f * settle;
				p.foot[free].weight = 1.f - transfer;
				return p;
			}
			const float give = hold( u, 0, .33f, .38f, 1.f ) * depth;
			Shape p = previous;
			p.weight = 1 - ramp( u, .55f, 1 );
			p.shift += V3{ -6 * give, 1.8f * give, -17 * give };
			p.seat.x -= 7 * give;
			p.chest.x -= 15 * give;
			p.spine.x -= 6 * give;
			p.gaze.x += 7 * ramp( u, .36f, .82f );
			for ( int i = 0; i < 2; ++i ) {
				auto& boot = p.foot[i];
				const bool lead = ( i == 1 ) == ( use != 2 );
				if ( speedIn > 0 && !lead ) {
					const float pass = ramp( u, .06f, .62f );
					boot.at =
						blend( boot.at,
							   finish + simd_make_float3( site.right() * ( 11.f * sideOf( i ) ), 10.f ), pass );
					boot.at.z += 9.f * bell( pass );
				}
				boot.weight *= 1 - ramp( u, .67f, 1 );
				boot.load =
					speedIn > 0 && !lead ? hold( u, .62f, .64f, .66f, .67f ) : hold( u, 0, .14f, .52f, .61f );
				if ( !previous.releaseSteps ) {
					p.hand[i].weight *= 1 - ramp( u, 0, .56f );
					p.hand[i].at += simd_make_float3( -site.forward * ( 14.f * ramp( u, 0, .56f ) ), 0 );
				}
			}
			if ( previous.releaseSteps )
				withdraw( p );
			return p;
		}
		default:
			return {};
	}
}
