// Rig::Impl. The gesture reads one completed gear sample. The same
// calibrated placement is used by the right glove and the costume.
struct Sash {
	static constexpr FVector anchor{ 18.5, 23.77, 78.86 };
	// NS01's raised flower has relief above the nominal touch plane.
	// This registered centre includes 0.144 mm along its seated normal.
	static constexpr FVector centre{ -4.996245, 23.013865, 103.001011 };
	static constexpr FVector endSite{ 88.04, 23.77, 66.41 };
	static constexpr FVector catchPoint{ 17.93, 23.59, 69.18 };
	static constexpr FVector shoulder{ -1, 15.75, 135.6 }, elbow{ -3.88, 21.915, 107.7 },
		wrist{ 8.015, 26.673, 88.668 };
	// The roll frame comes from the same angular sample as the pelvis.
	// Keep one side on transverse entries. The heading returns to the
	// entering bearing without switching quaternion branches at inversion.
	struct Orbit {
		FQuat reverse;
		FVector radius;
		double flare;
		double load;
	};
	static Orbit swing( FVector axis, double phase ) {
		const double angle = phase * ( 2. * M_PI );
		const double half = std::sin( angle * .5 );
		const double shoulder = ( axis.Y < -.025 ? -1. : 1. );
		const double heading = 2. * atan2( axis.X * shoulder, axis.Y * shoulder ) * half * half;
		const double loading = FMath::SmoothStep( 0., .205, std::min( phase, 1. - phase ) );
		return { FQuat( axis, .18 * std::sin( angle ) - angle ),
				 { std::sin( heading ), std::cos( heading ), 0. },
				 .14 + 1.09 * half * half,
				 loading };
	}

	static M4 clear( const M4& mounted, const M4 ( &bone )[18], double free,
					 const Orbit& orbit = { FQuat::Identity, {}, 0., 0. } ) {
		if ( free <= 0. )
			return mounted;
		const auto q = FaceDrive::spinOf( bone[0] );
		const auto s =
			q.Inverse().RotateVector( FaceDrive::at( bone[6], shoulder ) - FaceDrive::at( bone[0], {} ) );
		const double bend = FMath::SmoothStep( -8., 13., s.X ) * free;
		const auto pivot = FaceDrive::at( mounted, catchPoint );
		const auto swivel = q * FRotator( -11. * bend, -9. * bend, 0. ).Quaternion() * q.Inverse();
		auto carried = simd_mul( transform( pivot, pivot, swivel ), mounted );
		if ( orbit.load > 0. ) {
			const auto raw = orbit.reverse * FaceDrive::spinOf( carried );
			const auto out = q.RotateVector( { 0., 1., 0. } );
			// Keep more than half the bearing on the moving radius. A falling
			// hip can lose its horizontal projection. Unfold the hinge as the
			// seat leaves the floor and the pleated side reopens.
			const auto n = out * .24 + orbit.radius * .76;
			const double turn = .15 + ( orbit.flare - .15 ) * std::max( FMath::SmoothStep( -.93, -.24, out.Z ),
																		FMath::SmoothStep( 5., 22., pivot.Z ) );
			const auto tangent = FVector( -n.Y + turn * n.X, n.X + turn * n.Y, 0. ).GetSafeNormal();
			const auto radial = FVector( tangent.Y, -tangent.X, 0. );
			// Avoid the closest raised trim. Retain a small hanging tilt
			// through the low passage, then allow the full extent to settle.
			const auto slope = std::max( -.84, std::min( .76, ( 6. - pivot.Z ) / 21. ) );
			const auto bank = std::max( slope, std::clamp( .82 * out.Z, -.84, .88 ) );
			const auto aim = radial * std::sqrt( 1. - bank * bank ) + FVector( 0., 0., bank );
			const auto tilt = -.091 * FMath::SmoothStep( 7., 18., pivot.Z ) *
								  ( 1. - FMath::SmoothStep( 25., 44., pivot.Z ) ) -
							  .306 * FMath::SmoothStep( 35., 64., pivot.Z );
			const auto dir = tangent * std::sqrt( 1. - tilt * tilt ) + FVector( 0., 0., tilt );
			const auto level = FaceDrive::alignPalm( { 1., 0., -.04 }, { 0., 0., 1. }, dir, aim );
			const auto state = FQuat::Slerp( raw, level, orbit.load );
			carried = transform( catchPoint, pivot, state );
		}

		// The swivel is free about the costume's contact. Sweep the
		// measured distal span above the local support plane. The root
		// side fits inside 22.52 cm of the sash, including its fittings.
		const auto end = FaceDrive::at( carried, endSite );
		if ( end.Z >= 10. )
			return carried;
		const auto span = end - pivot;
		const double slack = std::clamp( ( 10. - end.Z ) / 12., 0., 1. );
		const double rise = end.Z > -2. ? 6. * slack * slack : 4. - end.Z;
		const double height = std::clamp( span.Z + rise, -span.Size(), span.Size() );
		const double run = std::sqrt( std::max( 0., span.SizeSquared() - height * height ) );
		const auto out = q.RotateVector( { .41, .92, 0. } );
		const double lead = .79 * FMath::SmoothStep( 0., 1., slack ) * span.Size() *
							FMath::SmoothStep( 0., .9, -span.Z / span.Size() );
		const auto flat = FVector( span.X + out.X * lead, span.Y + out.Y * lead, 0. )
							  .GetSafeNormal( 1.e-8, FVector( 0., 1., 0. ) );
		const auto tilt = FQuat::FindBetweenVectors( span, flat * run + FVector( 0., 0., height ) );
		return simd_mul( transform( pivot, pivot, tilt ), carried );
	}

	// Return the additional upward support in centimetres before
	// projecting the completed pose. Applies only to stowed transport.
	static float support( const M4 ( &bone )[18], const Orbit& orbit ) {
		const auto seat = mount( bone[0] );
		if ( FaceDrive::at( seat, catchPoint ).Z >= 23.5 )
			return 0;
		const auto posed = clear( seat, bone, 1., orbit );
		constexpr V3 surface[] = {
			{ -0.443f, 23.773f, 81.594f }, { 4.471f, 22.601f, 81.416f },  { 1.272f, 21.148f, 81.594f },
			{ 1.272f, 26.398f, 81.594f },  { 2.229f, 23.868f, 79.633f },  { 1.457f, 23.773f, 83.494f },
			{ 15.604f, 24.048f, 72.713f }, { 19.557f, 24.157f, 74.824f }, { 17.921f, 23.101f, 69.721f },
			{ 18.965f, 24.826f, 74.980f }, { 18.074f, 23.773f, 69.142f }, { 17.784f, 23.488f, 85.124f },
			{ 21.774f, 23.773f, 86.858f }, { 18.464f, 22.950f, 85.030f }, { 20.931f, 24.445f, 86.858f },
			{ 21.084f, 23.773f, 87.680f }, { 16.007f, 23.046f, 78.118f }, { 23.912f, 24.291f, 78.241f },
			{ 17.790f, 20.734f, 78.688f }, { 17.790f, 26.812f, 78.688f }, { 23.295f, 23.280f, 77.016f },
			{ 16.246f, 22.929f, 79.997f }, { 30.076f, 23.118f, 76.617f }, { 88.036f, 23.773f, 66.412f },
			{ 30.088f, 24.478f, 76.571f },
		};
		float low = 1.e5f;
		for ( auto p : surface )
			low =
				std::min( low, p.x * posed.columns[0].z + p.y * posed.columns[1].z + p.z * posed.columns[2].z );
		return std::max( 0.f, 1.1f - low - posed.columns[3].z );
	}

	static M4 mount( const M4& hip ) {
		static const auto seat = transform(
			anchor, centre,
			FaceDrive::alignPalm( { 1., 0., -.175 }, { 0., 1., 0. }, { -.92, .31, -.33 }, { 0., 0., 1. } ) );
		auto dock = simd_mul( hip, seat );
		return dock;
	}
};
Sash::Orbit sashOrbit( const Rig& rig ) const {
	if ( !escape.active() || !escape.roll() )
		return { FQuat::Identity, {}, 0., 0. };
	const auto heading = local( { escape.path.state.axis.x, escape.path.state.axis.y, 0 }, rig.yaw );
	return Sash::swing( { -heading.Y, heading.X, 0. }, escape.shape.rotate );
}
// Shift over the forward boot while the right arm passes outside
// the hip. Return the pressure under the torso before the hand settles.
// The normal leg projection retains both sole frames and toe contacts.
struct GearSupport {
	FVector shift{};
	FRotator tilt{};
};
GearSupport gearSupport( const Rig& rig, const FVector ( &ankle )[2], FVector pelvis ) const {
	if ( !gear.busy() )
		return {};
	const auto& part = gear.sample();
	// Preserve the current support through a moving start and let a
	// committed receipt or recovery take priority over this lean.
	const double authority = ( 1. - FMath::SmoothStep( 0.f, 122.f, rig.speed ) ) *
							 ( 1. - FMath::SmoothStep( 0.f, .68f, expression.transfer.support ) );
	const auto load = part.load * authority;
	const auto through = part.balance * authority;
	const auto towards = ankle[0] - pelvis;
	const auto settle = part.settle * authority;
	const double across = std::clamp( towards.Y * .55, -5.4, 0. );
	const double fore = std::clamp( towards.X * .34, -1., 1.9 );
	return { { fore * load - .85 * through, across * load + .88 * through, 1.45 * load + .66 * through },
			 { -1.9 * settle, 4.6 * load - 1.9 * through, -3.0 * load + 1.4 * through } };
}

VisualIntent gearFocus( const Rig& rig ) const {
	const auto& pose = gear.sample();
	if ( !gear.busy() || pose.aim <= 0 )
		return {};
	// The rear clasp is outside direct vision. Pick the open line
	// ahead of the sash. Move nearer for the brief alignment, then
	// release attention before the hand completes its return.
	const auto seam = simd_mul( rig.bones[0], V4{ -9.f, 14.f, 102.f, 1.f } ).xyz;
	const V3 approach = seam + V3{ 73.f - 23.f * pose.find, 23.f - 7.f * pose.find - 3.f * pose.attend,
								   15.f - 13.f * pose.attend };
	// The eyes leave for the street before the cervical chain rises.
	const auto eyes = eyeCentre( rig );
	const auto onward = simd_normalize( V3{ 164.f, 5.f, 139.f } - eyes );
	const auto ray = simd_normalize( approach - eyes );
	// Interpolate the directions at equal distance. A distant street
	// point would otherwise pull the eyes across in the first few ticks.
	const auto cue = simd_normalize( ray + pose.leave * ( onward - ray ) );
	return { eyes + simd_length( approach - eyes ) * cue, pose.aim };
}
void gearBody( Rig&, M4 ( &bone )[18] ) const {
	if ( !gear.busy() )
		return;
	const auto& part = gear.sample();
	const double spiral = part.turn, fold = part.settle;
	const double attend = expression.turnRoom();
	const double look = part.neck * attend, pressure = part.align, release = part.trail;
	const auto move = [&]( int index, FVector at, FRotator by ) {
		const auto pivot = FaceDrive::at( bone[index], at );
		return transform( pivot, pivot, by.Quaternion() );
	};
	// Oppose the loaded hip through the ribs. The upper chest
	// continues to close after the hips begin to return.
	const FRotator bend[] = { { 1.3 * fold, -2.6 * spiral, 3.15 * spiral },
							  { -3.9 * fold, -5.6 * spiral + 1.7 * pressure, 2.6 * fold },
							  { -5.2 * fold - 2.4 * pressure + 1.3 * release, -3.4 * spiral + 2.1 * release,
								1.8 * fold - 2.1 * release } };
	for ( int k = 0; k < 3; ++k ) {
		const auto arc = move( k ? 15 + k : 0, { 0, 0, 96. + 13. * k }, bend[k] );
		for ( int i = 1; i <= 8; ++i )
			bone[i] = simd_mul( arc, bone[i] );
		bone[15] = simd_mul( arc, bone[15] );
		for ( int i = 16 + k; i < 18; ++i )
			bone[i] = simd_mul( arc, bone[i] );
	}
	const auto head = FRotator( -13.1 * look - 2.4 * pressure * attend, 25.8 * look + 5.2 * spiral * attend,
								-5.6 * look - 1.4 * pressure * attend );
	const auto neck = move( 15, collar, head * .39 );
	bone[15] = simd_mul( neck, bone[15] );
	bone[2] = simd_mul( neck, bone[2] );
	bone[2] = simd_mul( move( 2, skull, head * .61 ), bone[2] );
	// The free arm opens to counterbalance. Its elbow folds near
	// transfer and the hand lingers as the shoulders settle back.
	const auto away =
		move( 3, { -1, -15.75, 135.6 },
			  { 6.2 * spiral, 5.2 * fold - 3.2 * release, 8.6 * spiral - 4.2 * pressure + 2.3 * release } );
	for ( int i = 3; i < 6; ++i )
		bone[i] = simd_mul( away, bone[i] );
	const auto give = move(
		4, { -3.88, -21.915, 107.7 },
		{ -9.5 * fold + 4.3 * release + 3.5 * pressure, -4.6 * part.carry, 5.4 * spiral - 2.6 * pressure } );
	bone[4] = simd_mul( give, bone[4] );
	bone[5] = simd_mul( give, bone[5] );
	const auto trail =
		move( 5, { 8.015, -26.673, 88.668 }, { 4.5 * pressure - 4.7 * release, 4.2 * fold, -5.4 * release } );
	bone[5] = simd_mul( trail, bone[5] );
}

// Let the loaded forearm follow the compressed stance from the shoulder.
// The elbow and wrist keep their measured separation. Pressure on the
// skirt belongs to the moving cloth after the arm has its final pose.
void lowCarriage( M4 ( &bone )[18], float carry ) const {
	if ( !( traversal.low > 0.f ) || traversal.engaged() || jump.active() || escape.active() || carry >= .74f )
		return;
	const auto& e = expression;
	const float engaged = std::max( e.brace, float( e.injury.tension() ) );
	const double free = ( 1. - FMath::SmoothStep( 0., .65, double( engaged ) ) ) *
						( 1. - FMath::SmoothStep( .30, .90, double( e.action.amount ) ) ) *
						( 1. - FMath::SmoothStep( .32f, .96f, e.receipt ) ) *
						( 1. - FMath::SmoothStep( .09f, .74f, carry ) );
	if ( free <= 0. )
		return;
	const double fold = FMath::SmoothStep( 0., .79, double( traversal.low ) );
	const auto shoulder = FaceDrive::at( bone[6], Sash::shoulder );
	const auto wrist = FaceDrive::at( bone[8], Sash::wrist );
	const auto span = FaceDrive::spinOf( bone[8] ).RotateVector( Sash::endSite - Sash::wrist );
	const auto motion =
		ArmReach::carriage( shoulder, wrist, span, 1., free * fold, resources::CarriedReach::Nell.data );
	const auto reach = transform( shoulder, shoulder, motion );
	for ( int j = 6; j <= 8; ++j )
		bone[j] = simd_mul( reach, bone[j] );
}

// The loaded hand has two independent tasks, keeping the object
// and varying the pressure. Opening on injury unloads the pads
// without giving up the object until ownership actually changes.
void fingerRoom( HandKey& key, float ownership, float intent ) const {
	if ( !( ownership > 0.f ) )
		return;
	const auto& arm = expression.injury.side[1];
	const float demand = std::max( { intent, expression.action.grip, expression.receipt, arm.sting.value(),
									 arm.carry.value() } ) -
						 arm.open.value();
	digits::offer( key, resources::DigitPose::Carry.data, resources::DigitPose::Load.data, ownership, demand );
}

void gearHand( Rig& rig, M4 ( &bone )[18], int i, HandKey& key ) const {

	if ( !i )
		return;
	const auto& part = gear.sample();
	const float intent = key.grip;
	if ( part.dock <= 0.f )
		lowCarriage( bone, part.carry );
	if ( !gear.busy() && !gear.stowed() ) {
		fingerRoom( key, part.grip, intent );
		rig.carried = bone[8];
		return;
	}
	auto mounted = Sash::mount( bone[0] );
	mounted = Sash::clear( mounted, bone, part.dock * ( 1.f - part.carry ) );
	// Arrive before the ownership overlap and leave after the
	// fingertips peel. Reserve a short stationary interval at the sash.
	const double w = part.carry;
	const float occupied = traversal.engaged() ? traversal.shape().hand[1].weight : 0.f;
	// The dock frees the resting arm from the Listening carry.
	// A moving shoulder already has its own line through the wrist.
	const float loose = part.dock * ( 1.f - part.carry ) * ( 1.f - occupied ) * rig.yokeWeight;
	if ( loose > 0 ) {
		const auto joint = FaceDrive::at( bone[6], Sash::shoulder );
		const auto free = transform( joint, joint, FRotator( 28. * loose, 0., -15. * loose ).Quaternion() );
		for ( int j = 6; j <= 8; ++j )
			bone[j] = simd_mul( free, bone[j] );
	}
	if ( w > 0 ) {
		const auto shoulder = Sash::shoulder, elbow = Sash::elbow, wrist = Sash::wrist;
		const auto a = FaceDrive::at( bone[6], shoulder ), b = FaceDrive::at( bone[7], elbow ),
				   c = FaceDrive::at( bone[8], wrist );
		const auto up = FaceDrive::spinOf( bone[6] ), low = FaceDrive::spinOf( bone[7] ),
				   before = FaceDrive::spinOf( bone[8] );
		const auto grip = FaceDrive::at( mounted, wrist );
		const auto targetQ = FaceDrive::spinOf( mounted );
		auto palm = FQuat::Slerp( before, targetQ, w );
		const auto arc = 4. * w * ( 1. - w );
		// The free hand can trace the waist closely. The loaded side
		// clears the skirt first, then folds to the same fixed socket.
		const auto clearance =
			FMath::Lerp( FVector( 3., 5.55, 1.4 ), FVector( 6.8, 6.1, 1.9 ), double( part.grip ) );
		// Depart along the palm before the forearm turns away. A direct
		// interpolation sweeps the opening fingers back through the sash.
		const double peel = part.dock * ( 1. - part.grip ) * w * w * arc;
		const auto lift = targetQ.RotateVector( { -12., 11.7, 10.6 } );
		const auto next = FMath::Lerp( c, grip, w ) + clearance * arc + lift * peel;
		const auto axis = ( next - a ).GetSafeNormal();
		const double u = ( elbow - shoulder ).Size(), l = ( wrist - elbow ).Size();
		const double initial = std::max( ( c - a ).Size(), u + l - .55 );
		const double reachLimit = std::lerp( initial, u + l - .55, w );
		const double d = std::clamp( ( next - a ).Size(), std::abs( u - l ) + .5, reachLimit );
		const auto target = a + axis * d;
		const auto project = [&]( FVector v ) {
			return ( v - axis * ( v | axis ) ).GetSafeNormal( 1.e-8, FVector( 0., 1., 0. ) );
		};
		const auto from = project( FQuat::FindBetweenVectors( c - a, axis ).RotateVector( b - a ) );
		const auto to = project( { 1.45, .78, -.42 } );
		// Resolve the entire elbow plane around one outboard direction.
		// Linear interpolation can pass through zero during the return.
		const auto outside = project( { 0., 1., 0. } );
		const auto signedArc = [&]( FVector p ) {
			return std::atan2( simd_dot( axis.xyz(), simd_cross( outside.xyz(), p.xyz() ) ), outside | p );
		};
		const double spin = std::lerp( signedArc( from ), signedArc( to ), w ) + .34 * arc;
		const auto out = FQuat( axis, spin ).RotateVector( outside );
		const auto neutral = palm.RotateVector( ( wrist - elbow ).GetSafeNormal() );
		const auto originalAxis = before.RotateVector( ( wrist - elbow ).GetSafeNormal() );
		const double initialBend = std::acos( std::clamp( originalAxis | ( c - b ).GetSafeNormal(), -1., 1. ) );
		const ArmReach reach{ .69, .91, std::max( initialBend, 35. * degree ), degree * 8. };
		const auto pole = reach.pole( axis, out, neutral, w );
		const double along = ( u * u - l * l + d * d ) / ( 2. * d );
		const auto hinge = a + axis * along + pole * std::sqrt( std::max( 0., u * u - along * along ) );
		const auto upper = FQuat::FindBetweenVectors( b - a, hinge - a ) * up;
		const double free = 1. - FMath::SmoothStep( .55, .97, w );
		palm =
			reach.orient( palm, ( wrist - elbow ).GetSafeNormal(), ( target - hinge ).GetSafeNormal(), free );
		// Keep the pivot on the forearm. Transport the original
		// axial offset, then project the glove back onto the line
		// from elbow to wrist. No branch cut at the changing grip.
		const auto longAxis = ( wrist - elbow ).GetSafeNormal();
		const auto original = low.Inverse() * before;
		const double signedPart =
			( longAxis | FVector( original.X, original.Y, original.Z ) ) * ( original.W < 0. ? -1. : 1. );
		const double twist = 2. * std::atan2( signedPart, std::abs( original.W ) );
		const auto lower = FQuat::FindBetweenVectors( palm.RotateVector( longAxis ), target - hinge ) * palm *
						   FQuat( longAxis, -twist * ( 1. - w ) );
		bone[6] = transform( shoulder, a, upper );
		bone[7] = transform( elbow, hinge, lower );
		bone[8] = transform( wrist, target, palm );
	}

	if ( part.grip < 1.f )
		digits::passing( key, part.carry, occupied );
	fingerRoom( key, part.grip, intent );
	// Only one owner at a time. Both wrist and garment targets coincide
	// throughout the interval where the grip changes support.
	if ( part.dock >= 1 )
		rig.carried = mounted;
	else if ( part.dock <= 0 )
		rig.carried = bone[8];
	else {
		const auto p = FaceDrive::at( bone[8], Sash::catchPoint );
		const auto q = FaceDrive::at( mounted, Sash::catchPoint );
		rig.carried =
			transform( Sash::catchPoint, FMath::Lerp( p, q, part.dock ),
					   FQuat::Slerp( FaceDrive::spinOf( bone[8] ), FaceDrive::spinOf( mounted ), part.dock ) );
	}
}
