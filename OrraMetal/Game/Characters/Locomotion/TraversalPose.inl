// Rig::Impl. This layer transports the fixed-clock contact plan through
// the evaluated body, including the measured gloves and the boot chains.
// Queries from fractional poses cannot acquire or release a hold.
Traversal traversal;
Traversal::RunSupport runSupport( FVector before, float z ) const {
	if ( !stride.active )
		return {};
	const Footfall cycle( before );
	const auto& foot = stride.boot[stride.side];
	const double period = foot.planted || !stride.releaseClock
							  ? cycle.stepSeconds
							  : std::min( stride.releaseClock, cycle.stepSeconds );
	FVector ankle;
	FQuat sole;
	foot.pose.target( {}, 0, ankle, sole );
	return { { float( ankle.X ), float( ankle.Y ), z + float( ankle.Z ) },
			 std::min( float( stride.through ), std::nextafter( 1.f, 0.f ) ),
			 float( cycle.contactFraction ),
			 float( period ),
			 unsigned( stride.side ),
			 foot.planted };
}
struct Approach {
	FVector ankle[2], pole[2];
	FQuat sole[2];
	V3 origin{};
	float yaw = 0;
	Traversal::Phase phase = Traversal::Phase::Free;
	void visit( const auto& add ) const {
		add( int( phase ) );
		if ( phase == Traversal::Phase::Free )
			return;
		for ( float f : { origin.x, origin.y, origin.z, yaw } )
			add( f );
		for ( int i = 0; i < 2; ++i ) {
			for ( auto v : { ankle[i], pole[i] } ) {
				add( v.X );
				add( v.Y );
				add( v.Z );
			}
			add( sole[i].X );
			add( sole[i].Y );
			add( sole[i].Z );
			add( sole[i].W );
		}
	}
} approach;
void beginTraversal( Rig& rig, bool cut ) {
	approach = {};
	if ( cut || !( walk.active() || stride.active || jump.active() ) )
		return;
	// Resample the fixed-clock departure. The publicly visible palette
	// may be a fractional pose left by the renderer.
	const auto pending = traversal;
	traversal = {};
	project( rig, listening / 120.f );
	traversal = pending;
	approach.phase = traversal.phase;
	approach.origin = rig.position;
	approach.yaw = rig.yaw;
	for ( int i = 0; i < 2; ++i ) {
		const int k = 9 + 3 * i;
		const double y = i ? 8.8 : -8.8;
		auto hip = FaceDrive::at( rig.bones[k], { 0, y, 86 } );
		auto knee = FaceDrive::at( rig.bones[k + 1], { 1.2, y, 49.3 } );
		auto foot = FaceDrive::at( rig.bones[k + 2], { -.8, y, 10 } );
		auto axis = ( foot - hip ).GetSafeNormal();
		approach.ankle[i] = foot;
		approach.sole[i] = FaceDrive::spinOf( rig.bones[k + 2] );
		approach.pole[i] =
			( knee - hip - axis * ( ( knee - hip ) | axis ) ).GetSafeNormal( 1.e-8, FVector( 1, 0, 0 ) );
	}
}
bool departing() const {
	return traversal.engaged() && traversal.phase == approach.phase;
}
float lowDrive() const {
	const float ceiling =
		std::lerp( float( Orra::YardWalkSpeed ), gesture::LowPace::fullTransfer, traversal.low );
	return FMath::SmoothStep( 0.f, 116.f, ceiling );
}
float traversalWeight() const {
	return std::max( traversal.low, traversal.shape().weight );
}
static FRotator attitude( V3 v ) {
	return { v.x, v.y, v.z };
}
static FVector contactLocal( const Rig& rig, V3 p ) {
	p -= rig.position;
	return local( { p.x, p.y, p.z }, rig.yaw );
}
void traversalLook( FRotator& gaze, const gesture::LowCarriage& stance ) const {
	const auto& p = traversal.shape();
	gaze += FRotator( stance.value( &gesture::LowCarriage::Curve::chinDeg ) -
						  stance.gait( &gesture::TravellingPose::Shape::chinDownDeg ) - 2.9 * stance.rate,
					  5.5 * stance.weight * stance.lateral, -1.6 * stance.exchange * stance.weight );
	gaze = gaze * ( 1. - p.weight );
	gaze += attitude( p.gaze ) * p.weight;
}
void traversalSpine( FRotator& pelvis, FRotator& chest, Orra::FTrunkPose& pose,
					 const gesture::LowCarriage& stance ) {
	const auto& p = traversal.shape();
	const float low = traversal.low, t = p.weight;
	if ( low > 0.f )
		stance.turn( pelvis, chest, pose );
	if ( t > 0 ) {
		centre = FMath::Lerp( centre, hipCentre + FVector( p.shift.x, p.shift.y, p.shift.z ), t );
		auto turn = [&]( FRotator& x, V3 goal ) {
			x = x * ( 1. - t );
			x += attitude( goal ) * t;
		};
		turn( pelvis, p.seat );
		turn( chest, p.chest );
		turn( pose.Lower, p.spine );
		turn( pose.Ribs, p.spine * .63f + p.chest * .12f );
	}
	const float pull = p.hand[0].load + p.hand[1].load;
	pose.Brace = std::min( .96f, pose.Brace + .15f * low + t * ( .17f + .30f * pull ) );
	for ( int i = 0; i < 2; ++i ) {
		const float s = i ? 1.f : -1.f;
		const float grip = p.hand[i].load, sole = p.foot[i].load;
		const float lift = p.hand[i].weight * ( traversal.vaulting() ? -1.f : 1.f );
		const float twist = s * ( p.bank + .3f * std::sin( contactPhase ) * low * travel );
		pose.Clavicle[i] += FRotator( 4.3 * lift + 2.2 * grip,
									  -s * ( 5.8 * std::abs( lift ) + stance.clavicle( s ) ), -s * 1.8 * grip );
		pose.WallDrive[0][i] += .21f * grip + .13f * sole + .06f * low;
		pose.WallDrive[1][i] += .14f * pull + .12f * sole;
		pose.WallDrive[2][i] += .19f * grip + .08f * low;
		pose.Effort[2 + i] += .31f * grip + .14f * sole;
		pose.Effort[4 + i] += .22f * low + .27f * sole + .09f * twist;
		pose.Effort[6 + i] += .17f * low + .32f * grip - .09f * twist;
		pose.Effort[10 + i] += .11f * low + .13f * pull;
	}
}
void traversalArm( int i, FRotator& arm, float& elbow, const gesture::LowCarriage& stance ) const {
	const float s = i ? 1.f : -1.f;
	if ( traversal.low > 0 )
		stance.reach( i, arm, elbow );
	const auto& p = traversal.shape();
	arm += FRotator( 11. * p.weight, -6. * s * p.weight, -10. * s * p.weight );
	elbow += p.weight * 14.f;
}
void resumeAfterVault( Rig& rig, FVector motion ) {
	if ( !traversal.runout() )
		return;
	const int lead = traversal.leadingFoot();
	const FVector origin{ rig.position.x, rig.position.y, 0 };
	const auto heading = motion.GetSafeNormal2D();
	strideVelocity = motion;
	const Footfall cycle( motion );
	if ( cycle.speed > 270. ) {
		strolling = false;
		stride.land( cycle, origin, rig.yaw, heading, lead );
		contactPhase = stride.phase();
	} else {
		strolling = true;
		walk = {};
		for ( int i = 0; i < 2; ++i ) {
			const double sign = i ? 1. : -1.;
			const double ahead = i == lead ? 17. : -17.;
			walk.feet[i] = { origin + heading * ahead + forward( rig.yaw + M_PI_2 ) * ( sign * 10. ),
							 rig.yaw + degree * sign * 5. };
		}
		walk.moving = lead;
		walk.stride( origin, rig.yaw, heading * std::min( double( Orra::YardWalkSpeed ), cycle.speed ), false );
		walk.hold = 0;
		contactPhase = walk.supportPhase( contactPhase, false );
	}
	rig.phase = contactPhase;
}
void traversalAnkle( const Rig& rig, int i, FVector& ankle, FQuat& sole, bool& free ) const {
	const auto& p = traversal.shape();
	const auto& toe = p.foot[i];
	if ( departing() && toe.weight < 1.f ) {
		const FQuat turn( { 0, 0, 1 }, approach.yaw - rig.yaw );
		const auto prior = approach.ankle[i];
		const auto swing = FMath::SmoothStep( 10.4, 21.5, prior.Z );
		auto drift = approach.origin - rig.position;
		ankle = turn.RotateVector( prior ) +
				local( { drift.x * ( 1. - swing ), drift.y * ( 1. - swing ), drift.z }, rig.yaw );
		sole = turn * approach.sole[i];
		free = true;
	}
	if ( toe.weight <= 0 )
		return;
	const double angle =
		std::remainder( atan2( traversal.site.forward.y, traversal.site.forward.x ) - rig.yaw, 2. * M_PI );
	ankle = FMath::Lerp( ankle, contactLocal( rig, toe.at ), toe.weight );
	auto attitude = FRotator( p.toe[i], angle / degree + ( i ? 5. : -5. ), 0. ).Quaternion();
	if ( departing() && traversal.pushes( i ) ) {
		const FQuat turn( { 0, 0, 1 }, approach.yaw - rig.yaw );
		sole = FQuat::Slerp( turn * approach.sole[i], attitude, traversal.peel() );
	} else
		sole = FQuat::Slerp( sole, attitude, toe.weight );
	const float outbound = traversal.outgoingSpeed();
	if ( outbound > 270.f && traversal.fraction() > .625f ) {
		const auto face = forward( rig.yaw );
		const Footfall cycle( face * outbound );
		const double u =
			i == traversal.leadingFoot() ? 1. : ( 1. - cycle.contactFraction ) / ( 2. - cycle.contactFraction );
		const auto next = RunFoot::sample( cycle, i, u, {}, rig.yaw, face );
		FVector incoming;
		FQuat basis;
		next.target( {}, rig.yaw, incoming, basis );
		const double take = ease( ( traversal.fraction() - .625 ) / .375 );
		ankle = FMath::Lerp( ankle, incoming, take );
		sole = FQuat::Slerp( sole, basis, take );
	}
	free = true;
}
void traversalKnee( const Rig& rig, int i, FVector delta, FVector& pole ) const {
	const auto& p = traversal.shape();
	const double s = i ? 1. : -1.;
	if ( traversal.low > 0.f ) {
		const gesture::LowCarriage stance( traversal.low, traversal.lowRate, strideDrive, 0., 0., 0.,
										   lowDrive() );
		const double open = stance.value( &gesture::LowCarriage::Curve::kneeDeg );
		const double line = 1. - .37 * stance.pace + .14 * s * ( 1. - stance.pace );
		pole.Y += s * std::tan( degree * open * line );
	}
	if ( departing() && p.foot[i].weight < 1.f ) {
		auto from = FQuat( { 0, 0, 1 }, approach.yaw - rig.yaw ).RotateVector( approach.pole[i] );
		pole = FMath::Lerp( from, pole, p.foot[i].weight );
	}
	const double turn = p.pole * p.weight;
	if ( turn <= 0. )
		return;
	// Parallel transport the bend plane from extension. A pole
	// projected directly onto a rising shin can flip by half a turn
	// as the sole swings past the hip.
	const auto lift = FQuat::FindBetweenVectors( FVector( 0., 0., -1. ), delta );
	auto carry = FVector( .17, s * .96, 0. );
	if ( traversal.vaulting() ) {
		const double freeSide = traversal.hands() == 3 ? 0. : traversal.hands() == 1 ? 1. : -1.;
		carry = FVector( 1., s * .12 + freeSide * ( 1.03 - .10 * std::abs( p.bank ) ), 0. );
	}
	const auto fold = traversal.vaulting() && traversal.hands() == 3 ? FVector( 1., s * .81, .83 )
																	 : lift.RotateVector( carry );
	pole = FMath::Lerp( pole, fold, turn );
}
void traversalHand( const Rig& rig, M4 ( &bone )[18], int i, HandKey& key ) const {
	const auto& p = traversal.shape();
	const float w = p.hand[i].weight;
	if ( w <= 0 )
		return;
	const bool palm = ( traversal.hands() & ( 1u << i ) ) != 0;
	const double sign = i ? 1. : -1.;
	const int k = 3 + 3 * i;
	const FVector shoulder( -1, 15.75 * sign, 135.6 ), elbow( -3.88, 21.915 * sign, 107.7 ),
		wrist( 8.015, 26.673 * sign, 88.668 );
	const auto a = FaceDrive::at( bone[k], shoulder ), b = FaceDrive::at( bone[k + 1], elbow ),
			   c = FaceDrive::at( bone[k + 2], wrist );
	const auto upper0 = FaceDrive::spinOf( bone[k] ), lower0 = FaceDrive::spinOf( bone[k + 1] ),
			   hand0 = FaceDrive::spinOf( bone[k + 2] );
	auto aim = contactLocal( rig, p.hand[i].at );
	auto task = hand0;
	const bool rail = traversal.site.form == TravelSurface::Form::Ladder;
	const bool cap = traversal.site.form == TravelSurface::Form::Cap;
	const float yaw = atan2f( traversal.site.forward.y, traversal.site.forward.x ) - rig.yaw;
	const FVector front( std::cos( yaw ), std::sin( yaw ), 0. ), across( -front.Y, front.X, 0. ),
		up( 0., 0., 1. );
	const auto& station = rail ? digits::rung( i ) : digits::seat( i, !cap );
	double plantedHeight = station.wristCm.z;
	if ( palm ) {
		const auto& bones = OrraGlove::Bones[i];
		const auto pad = bones[2][1].Head - wrist;
		const auto radial = bones[1][1].Head - bones[4][1].Head;
		const auto& v = station;
		// The fixed station includes both wrist offset and grasp axes.
		// Loading moves the fingers independently of the elbow orbit.
		digits::offer( key, v, FMath::SmoothStep( 0.f, .88f, w ), p.hand[i].load );
		digits::withdraw( key, i, p.aperture[i] * w );
		task = FaceDrive::alignPalm( pad, radial, front + across * v.turn + up * v.slope,
									 ( across + up * v.bank ) * ( -sign ) );
		auto seat = front * v.wristCm.x + across * v.wristCm.y + up * v.wristCm.z;
		if ( rail && p.roll[i] > 0.f ) {
			// Carry the wrist and palm together about the same fixed axis.
			// This rise is part of the support, not free arm travel.
			const auto& r = digits::roll( i );
			const auto pivot = front * r.pivotCm;
			const FQuat roll( across, p.roll[i] * r.turnRad );
			seat = pivot + roll.RotateVector( seat - pivot );
			plantedHeight = seat.Z;
			task = roll * task;
			digits::unhook( key, i, p.roll[i] * w );
		}
		aim += seat;
	}

	// Bend from the received pose. Rotate the whole hinge about its
	// real two-link circle, then pass axial twist into the forearm.
	const double swing = 4. * w * ( 1. - w );
	const double u = ( elbow - shoulder ).Size(), l = ( wrist - elbow ).Size();
	// Steer toward a reachable palm before blending the moving arm.
	// Otherwise a distant target can lock the elbow on the first swing.
	const double limit = u + l - .18;
	if ( palm && traversal.vaulting() ) {
		const auto ray = aim - a;
		// Reserve flexion when the pad is still out of reach. Soften
		// the distance clamp before load and make it exact on contact.
		const float x = traversal.site.along( rig.position ) - .5f * traversal.site.depth;
		const double incoming = 1. - FMath::SmoothStep( -50., -42., double( x ) );
		const double cap = limit - 4. * incoming;
		const double depth = ray.Size();
		const double width = 16. * incoming;
		const double arc = width > 0. ? std::max( 0., 1. - std::abs( depth - cap ) / width ) : 0.;
		const double reach = std::min( depth, cap ) - .25 * width * arc * arc;
		if ( depth > reach )
			aim = a + ray.GetSafeNormal() * reach;
	}
	const bool clearing = traversal.ladder() && traversal.mantling();
	auto target = FMath::Lerp( c, aim, w ) +
				  FVector( 4.6, sign * ( clearing ? -8.1 : 5.7 ), clearing ? 10.5 : 3.9 ) * swing;
	if ( palm && traversal.vaulting() ) {
		const auto rise = traversal.site.origin.z - traversal.site.baseZ;
		const double high = FMath::SmoothStep( 73., 99., double( rise ) );
		const double incoming = 1. - FMath::SmoothStep( .22, .35, double( traversal.fraction() ) );
		target += FVector( -6.6, 0., 9.7 ) * ( swing * high * incoming );
	}
	// Lead the palm over the projecting edge. A straight segment
	// between hanging and reaching positions cuts across the solid.
	if ( palm && !rail && !cap ) {
		const auto& bones = OrraGlove::Bones[i];
		const double reach = ( bones[2][3].Tail - wrist ).Size();
		const double below = FMath::SmoothStep( 0., reach, aim.Z - c.Z );
		const double outside = FMath::SmoothStep( -reach * .4, 0., ( aim - c ) | front );
		const auto clearance = p.clearance[i];
		target += ( up * clearance.y - front * clearance.x ) * ( reach * below * outside * swing );
	}
	// Once the pads clear, leave room in front of the shoulder. A straight
	// line from overhead to rest folds the hand through the elbow plane.
	// The old surface bounds the arc, even on a short drop.
	if ( p.releaseSteps && palm ) {
		const double room = ( aim - target ) | front;
		const double arc = .52 * l * FMath::SmoothStep( 0., l, room );
		target += front * ( swing * arc );
	}
	const auto axis = ( target - a ).GetSafeNormal( 1.e-9, FVector( 1, 0, 0 ) );
	const double length = ( target - a ).Size();
	double d = std::clamp( length, std::abs( u - l ) + .44, limit );
	// The soft limit has unit slope on entry and reaches zero slope
	// near extension. A free arm can retain a larger flexion reserve.
	const double cushion = palm ? 2.75 : 8.6;
	if ( traversal.vaulting() && d > limit - cushion ) {
		const double width = 1.08 * cushion;
		const double t = std::clamp( ( length - limit + cushion ) / width, 0., 1. );
		d = limit - cushion + width * t * ( 1. - t * t + .5 * t * t * t );
	}
	// Reserve flexion while a released arm traverses its reach limit.
	// The ramp vanishes at both sockets of the handoff. A loaded hand
	// stays exactly on its original station.
	const bool mount = traversal.phase == Traversal::Phase::Mount || traversal.phase == Traversal::Phase::Leave;
	const bool released =
		traversal.phase == Traversal::Phase::Fall || traversal.phase == Traversal::Phase::Receive;
	if ( palm && ( mount || released ) ) {
		const double edge =
			mount ? 2.75
				  : 8.6 * FMath::SmoothStep( 0., .12, 1. - w ) * FMath::SmoothStep( 0., .12, double( w ) );
		if ( edge > 0. && length > limit - edge ) {
			const double depth = std::max( 0., limit + edge - length );
			d = limit - depth * depth / ( 4. * edge );
		}
	}
	target = a + axis * d;
	auto plane = [&]( FVector v ) {
		return ( v - axis * ( v | axis ) ).GetSafeNormal( 1.e-9, FVector( 0, sign, 0 ) );
	};
	auto from = plane( FQuat::FindBetweenVectors( c - a, axis ).RotateVector( b - a ) );
	const auto transport = FQuat::FindBetweenVectors( FVector( 1., 0., 0. ), axis );
	// Parallel transport the elbow preference as the hand passes
	// shoulder height. A projected downward pole changes sides here.
	const auto out = rail ? transport.RotateVector( { 0, sign, i ? -.14 : -.21 } )
						  : plane( FVector( cap ? -1.35 : -1.21, sign * 1.05, cap ? -.35 : -.63 ) );
	// Preserve the strength of the tangent. Normalizing the lateral hint
	// separately flips the elbow when the reach passes through that ray.
	const auto lateral = FVector( 0, sign, -.28 ).GetSafeNormal();
	auto pole = plane( FMath::Lerp( from, out, w ) + lateral * ( .47 * swing ) );
	if ( palm && traversal.mantling() ) {
		// As the chest clears the edge the elbow passes outside it.
		// Keep the shoulder, wrist and both segment lengths fixed.
		const auto level = FaceDrive::spinOf( bone[0] );
		const FVector near = level.Inverse().RotateVector( target - a );
		const double below = FMath::SmoothStep( 5., 33., -near.Z );
		const auto away = plane( level.RotateVector( { .36, sign, 0. } ) );
		const auto preference = plane( FMath::Lerp( pole, away, .90 * below * w ) );
		const auto neutral = task.RotateVector( ( wrist - elbow ).GetSafeNormal() );
		const double bend = std::clamp( ( 1. - ( neutral | axis ) ) * .93, .0, 1. );
		static constexpr ArmReach shoulderPath{ .3, 1.32, .95, .15 };
		// For a deep support the elbow can orbit farther around a
		// low wrist. A shallow hook needs room for the sleeve.
		const double follow = std::lerp( 1., double( station.lowOrbit ), below );
		pole = shoulderPath.pole( axis, preference, neutral, bend * w * follow );
		if ( rail && p.passage[i] > 0.f ) {
			const auto origin = contactLocal( rig, traversal.site.origin );
			const double room = traversal.site.halfWidth - std::abs( ( target - origin ) | across );
			// Move on the actual hinge circle. Both sockets and the authored
			// wrist remain fixed, even as the elbow threads past a post.
			const double turn = digits::passage( i, room, u, l, p.passage[i] );
			pole = FQuat( axis, turn ).RotateVector( pole );
		}
	}

	const double along = ( u * u - l * l + d * d ) / ( 2 * d );
	const auto hinge = a + axis * along + pole * std::sqrt( std::max( 0., u * u - along * along ) );
	auto upper = FQuat::FindBetweenVectors( b - a, hinge - a ) * upper0;
	auto carried = upper * upper0.Inverse() * lower0;
	auto lower = FQuat::FindBetweenVectors( carried.RotateVector( wrist - elbow ), target - hinge ) * carried;
	auto palmQ = lower * lower0.Inverse() * hand0;
	if ( palm )
		palmQ = FQuat::Slerp( palmQ, task, w * w * ( 3. - 2. * w ) );
	if ( palm && traversal.mantling() ) {
		const auto& bones = OrraGlove::Bones[i];
		const double radius = ( bones[2][3].Tail - wrist ).Size() + resources::HandSupport::Nell.data.skinCm;
		const double rise = rig.position.z + target.Z - ( traversal.site.origin.z + plantedHeight );
		static constexpr ArmReach roll{ .76, .84, .96, .17 };
		const auto free =
			roll.orient( palmQ, ( wrist - elbow ).GetSafeNormal(), ( target - hinge ).GetSafeNormal(), w );
		// A hand between rungs can be below the top of the ladder.
		// Include its withdrawal from the front plane before releasing
		// the wrist to the moving forearm.
		const double peel = rail ? -double( traversal.site.along( p.hand[i].at ) ) : 0.;
		palmQ = ArmReach::released( palmQ, free, std::max( rise, peel ), radius );
	}
	const double lift = traversal.vaulting() ? double( p.hand[i].at.z - traversal.site.origin.z ) : 0.;
	if ( palm && traversal.vaulting() ) {
		// Pressure has left the cap. As the glove peels up, let the
		// forearm carry its orientation instead of folding a free wrist
		// against the surface normal. Keep both measured sockets fixed.

		const double free = FMath::SmoothStep( 0., 8.5, lift ) * FMath::SmoothStep( 0., .36, double( w ) );
		static constexpr ArmReach peel{ .76, .84, .96, .17 };
		palmQ =
			peel.orient( palmQ, ( wrist - elbow ).GetSafeNormal(), ( target - hinge ).GetSafeNormal(), free );
	}
	auto bend = upper.Inverse() * lower;
	auto pronation = lower.Inverse() * palmQ;
	Orra::DistributeTwist( true, elbow - shoulder, wrist - elbow, bend, pronation, w );
	lower = upper * bend;
	// A wide rigid forearm fitting can meet the rail before the palm.
	// Roll at the radioulnar pivot while keeping the wrist and palm fixed.
	if ( i == 0 && palm ) {
		const FVector shaft = ( target - hinge ).GetSafeNormal();
		const FVector axle = lower.RotateVector( { -.14647, -.98921, 0. } );
		const double heading = atan2( traversal.site.forward.y, traversal.site.forward.x ) - rig.yaw;
		auto normal = cap ? FVector( 0, 0, 1 ) : FVector( -cos( heading ), -sin( heading ), rail ? .05 : .36 );
		const double sine = simd_dot( simd_cross( axle.xyz(), normal.xyz() ), shaft.xyz() );
		// While the palm takes pressure the trim has to roll away
		// from the rail. Release that axial demand with the lifted pad,
		// before the shaft swings through the direction of its normal.
		const double bearing = cap ? 1. - FMath::SmoothStep( 6., 18., lift ) : 1.;
		const double roll = ( cap ? .92 : .48 ) * std::tanh( 1.9 * sine ) * ( w * bearing );
		auto forearmTurn = FQuat( ( wrist - elbow ).GetSafeNormal(), roll );
		lower = lower * forearmTurn;
		pronation = forearmTurn.Inverse() * pronation;
	}
	bone[k] = transform( shoulder, a, upper );
	bone[k + 1] = transform( elbow, hinge, lower );
	bone[k + 2] = transform( wrist, target, lower * pronation );
}
