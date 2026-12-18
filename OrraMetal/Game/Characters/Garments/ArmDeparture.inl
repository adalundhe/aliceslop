// The last supporting leg has caught the body. The shoulder comes down
// first, the elbow still opens and the glove settles last. A committed
// arm can cross the ownership edge with both excursion and speed. Only
// the ordinary release observer in the rig carries it beyond that edge.
struct ArmDeparture {
	double x{}, room{};
	double sweep{}, open{}, fold{};
	static ArmDeparture from( double time, double window, double sweep, double open, double fold ) {
		if ( !( time > 0. && window > 0. ) )
			return {};
		return { std::min( 1., time / window ), ease( window / .157 ), sweep, open, fold };
	}
	double amount( double peak, double tail ) const {
		if ( x <= peak )
			return room * ease( x / peak );
		const double t = ( x - peak ) / ( 1. - peak );
		// End partway through adduction. The last term sets the slope
		// of the moving target without a second carry or a late kick.
		return room * ( 1. - ( 1. - tail ) * ease( t ) + .46 * t * t * ( 1. - t ) );
	}
	void pose( M4 ( &bone )[18], int side ) const {
		if ( room == 0. )
			return;
		const int k = 3 + 3 * side;
		const double s = side ? 1. : -1.;
		const auto shoulder = FaceDrive::at( bone[k], { -1, s * 15.75, 135.6 } );
		const auto elbow = FaceDrive::at( bone[k + 1], { -3.88, s * 21.915, 107.7 } );
		const auto wrist = FaceDrive::at( bone[k + 2], { 8.015, s * 26.673, 88.668 } );
		const auto trunk = FaceDrive::spinOf( bone[1] );
		const auto q = trunk * FQuat( { 1, 0, 0 }, degree * s * open * amount( .36, .24 ) ) *
					   FQuat( { 0, 1, 0 }, -degree * sweep * amount( .44, .29 ) ) * trunk.Inverse();
		const auto carry = transform( shoulder, shoulder, q );
		// Bend about the current hinge. Reduce the bend smoothly as the
		// upper and lower links become collinear, retaining their lengths.
		const auto n =
			simd_cross( ( elbow - shoulder ).GetSafeNormal().xyz(), ( wrist - elbow ).GetSafeNormal().xyz() );
		const FVector axis( n.x, n.y, n.z );
		const auto bend = axis / std::sqrt( axis.SizeSquared() + .025 );
		const auto hinge = FQuat::MakeFromRotationVector( bend * ( degree * fold * amount( .52, .32 ) ) );
		const auto fore = simd_mul( carry, transform( elbow, elbow, hinge ) );
		const auto follow =
			FQuat::MakeFromRotationVector( bend * ( -degree * .42 * fold * amount( .63, .41 ) ) );
		bone[k] = simd_mul( carry, bone[k] );
		bone[k + 1] = simd_mul( fore, bone[k + 1] );
		bone[k + 2] = simd_mul( fore, simd_mul( transform( wrist, wrist, follow ), bone[k + 2] ) );
	}
};

ArmDeparture departingArm( const Rig& rig, int i ) const {
	const auto s = i ? 1. : -1.;
	if ( escape.active() ) {
		const auto& e = escape;
		// Use the committed support request. The journal already contains
		// the next observation when the renderer asks for a second pose.
		constexpr unsigned palm = 4u;
		if ( e.airborne() || ( e.bearing & palm ) || !( e.bearing & ( 1u << e.lead ) ) )
			return {};
		const double period = double( e.path.state.intervals ) / SimulationHz;
		const double wing = i == e.lead ? 1. : -1.;
		const double start = ( e.roll() ? .755 : .670 ) + ( wing > 0 ? .038 : 0. );
		const auto d = local( { e.path.state.axis.x, e.path.state.axis.y, 0. }, rig.yaw );
		const double pace = std::clamp( e.path.state.length / double( e.path.base->data.strideCm ), 0., 1. );
		const double turn = s * d.Y;
		return ArmDeparture::from( ( e.fraction() - start ) * period, ( 1. - start ) * period,
								   pace * ( 2.8 + wing * ( 3.8 + 5.5 * d.X ) ),
								   pace * ( 9.4 - 2.5 * wing + 3.2 * turn ),
								   pace * ( 7.3 + 2.5 * wing - 1.5 * turn ) );
	}
	const auto& p = traversal.shape();
	if ( p.hand[i].load > 0.f || p.hand[i].weight > 0.f )
		return {};
	const auto [elapsed, window] = traversal.unloadedArm( i );
	if ( !elapsed )
		return {};
	const double side = i == traversal.leadingFoot() ? 1. : -1.;
	const bool leaving = traversal.phase == Traversal::Phase::Leave;
	return ArmDeparture::from( elapsed * SimulationTick, window * SimulationTick,
							   ( leaving ? -3.5 : 3.5 ) + side * 4.7, 10. - side * 3., 8.5 + side * 1.9 );
}

// Consume this result only on the committed pose. It is a record of
// which hands actually moved, never a grant of future ownership.
unsigned departArms( const Rig& rig, M4 ( &bone )[18] ) const {
	if ( !escape.active() && !traversal.engaged() )
		return 0;
	if ( expression.impact > 0.f || expression.pressed || expression.counter.active() ||
		 expression.action.amount > 0.f || expression.parrying() || expression.injury.tension() > .012f )
		return 0;
	const auto hands = gear.freeHands();
	unsigned changed = 0;
	for ( int i = 0; i < 2; ++i ) {
		if ( !( hands & ( 1u << i ) ) )
			continue;
		if ( ( i ? expression.carriage.check.x : expression.carriage.lift.x ) > .001f )
			continue;
		const auto release = departingArm( rig, i );
		if ( release.room == 0. )
			continue;
		release.pose( bone, i );
		changed |= 1u << i;
	}
	return changed;
}

void leaveArms( const Rig& rig, M4 ( &bone )[18], gesture::Handoff* commit, bool cut ) const {
	const auto leaving = departArms( rig, bone );
	for ( int i = 0; i < 2; ++i ) {
		const auto& state = handoff.terminal[i];
		if ( !( leaving & ( 1u << i ) ) && !state.samples && !state.carry.active() )
			continue;
		const auto current = gesture::ArmPass::read( bone, i );
		if ( commit ) {
			const bool free = !cut && ( gear.freeHands() & ( 1u << i ) ) && !escape.active() &&
							  !traversal.engaged() && !jump.active() && !expression.pressed &&
							  expression.impact <= 0.f && !expression.counter.active() &&
							  expression.action.amount <= 0.f && !expression.parrying() &&
							  expression.injury.tension() <= .012f &&
							  ( i ? expression.carriage.check.x : expression.carriage.lift.x ) <= .001f;
			commit->terminal[i].commit( current, !cut && ( leaving & ( 1u << i ) ), free );
		}
		if ( !state.carry.active() )
			continue;
		// Rotate each parent about its current material attachment. Carry
		// its children before locating the next attachment in the chain.
		const double sign = i ? 1. : -1.;
		const FVector pivot[3] = {
			{ -1, 15.75 * sign, 135.6 }, { -3.88, 21.915 * sign, 107.7 }, { 8.015, 26.673 * sign, 88.668 } };
		auto parent = FaceDrive::spinOf( bone[1] );
		const int first = 3 + i * 3;
		for ( int k = 0; k < 3; ++k ) {
			const auto q = state.carry.link[k].at( current.q[k], state.carry.age );
			const auto change = parent * q * current.q[k].Inverse() * parent.Inverse();
			const auto anchor = FaceDrive::at( bone[first + k], pivot[k] );
			const auto m = transform( anchor, anchor, change.GetNormalized() );
			for ( int j = k; j < 3; ++j )
				bone[first + j] = simd_mul( m, bone[first + j] );
			parent = parent * q;
		}
	}
}
