// Rig::Impl. The gesture reads one completed gear sample. The same
// calibrated placement is used by the right glove and the costume.
struct Sash {
	FVector anchor, centre, endSite, catchPoint;
	double swivelZ, gateZ;
	float floorCm;
	M4 installed;
	static FVector point( ::engine::core::ConfigVec3 v ) { return { v.x, v.y, v.z }; }
	explicit Sash( const CharacterSetup::Fittings& spec )
		: anchor( point( spec.sashAnchorCm ) ), centre( point( spec.sashCentreCm ) ),
		  endSite( point( spec.sashEndSiteCm ) ), catchPoint( point( spec.sashCatchPointCm ) ),
		  swivelZ( spec.sashSwivelClearZCm ), gateZ( spec.sashSupportGateZCm ), floorCm( spec.sashFloorClearanceCm ),
		  installed( transform( anchor, centre,
				FaceDrive::alignPalm( { 1., 0., -.175 }, { 0., 1., 0. }, { -.92, .31, -.33 }, { 0., 0., 1. } ) ) ) {
        if ( spec.carryPassage.empty() || spec.carrySpans.empty() )
            throw std::invalid_argument( "The carried object and hanging garment both need fitted shapes" );
    }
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

	M4 clear( const M4& mounted, const M4 ( &bone )[18], double free,
					 const Orbit& orbit = { FQuat::Identity, {}, 0., 0. } ) const {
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
		if ( end.Z >= swivelZ )
			return carried;
		const auto span = end - pivot;
		const double slack = std::clamp( ( swivelZ - end.Z ) / 12., 0., 1. );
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
	float support( const M4 ( &bone )[18], const Orbit& orbit ) const {
		const auto seat = mount( bone[0] );
		if ( FaceDrive::at( seat, catchPoint ).Z >= gateZ )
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
		return std::max( 0.f, floorCm - low - posed.columns[3].z );
	}

	M4 mount( const M4& hip ) const { return simd_mul( hip, installed ); }
};
Sash sash{ fittings };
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
	const double authority = ( 1. - FMath::SmoothStep( 0.f, fittings.supportSpeedFadeCmps, rig.speed ) ) *
							 ( 1. - FMath::SmoothStep( 0.f, fittings.supportTransferFade, expression.transfer.support ) );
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
	const auto neck = move( 15, collar, head * fittings.neckCollarShare );
	bone[15] = simd_mul( neck, bone[15] );
	bone[2] = simd_mul( neck, bone[2] );
	bone[2] = simd_mul( move( 2, skull, head * fittings.neckSkullShare ), bone[2] );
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
	if ( !( traversal.low > 0.f ) || traversal.engaged() || jump.active() || escape.active() || carry >= fittings.lowCarriageMaxCarry )
		return;
	const auto& e = expression;
	const float engaged = std::max( e.brace, float( e.injury.tension() ) );
	const double free = ( 1. - FMath::SmoothStep( 0., .65, double( engaged ) ) ) *
						( 1. - FMath::SmoothStep( .30, .90, double( e.action.amount ) ) ) *
						( 1. - FMath::SmoothStep( .32f, .96f, e.receipt ) ) *
						( 1. - FMath::SmoothStep( std::min( .09f, .5f * fittings.lowCarriageMaxCarry ), fittings.lowCarriageMaxCarry, carry ) );
	if ( free <= 0. )
		return;
	const double fold = FMath::SmoothStep( 0., double( fittings.lowCarriageFoldEnd ), double( traversal.low ) );
	const auto shoulder = FaceDrive::at( bone[6], Sash::shoulder );
	const auto wrist = FaceDrive::at( bone[8], Sash::wrist );
	const auto span = FaceDrive::spinOf( bone[8] ).RotateVector( sash.endSite - Sash::wrist );
	const auto motion =
		ArmReach::carriage( shoulder, wrist, span, 1., free * fold, resources::CarriedReach::Nell.data );
	const auto reach = transform( shoulder, shoulder, motion );
	for ( int j = 6; j <= 8; ++j )
		bone[j] = simd_mul( reach, bone[j] );
}

// Move the whole arm around the rigid fittings on the body. Never
// redirect a contact hand or use loose cloth to steer an arm. The
// fitted guides are in local bind cm. Apply only as much shoulder
// opening as needed by the current knee, shin or waist.
void fitCarriedArm( M4 ( &bone )[18] ) const {
    if ( !( traversal.low > 0.f || ( walk.facingStep && walk.stopping() ) ) || traversal.engaged() ||
         escape.active() || jump.active() || gear.busy() || gear.stowed() )
        return;
    const auto& e = expression;
    const double available = 1. - FMath::SmoothStep( 0., .55, std::max( {
        double( e.brace ), double( e.action.amount ), double( e.receipt ), double( e.injury.tension() ) } ) );
    if ( available <= 0. )
        return;
    // A carried object excludes the free-hand pass. Use the same
    // anatomical middle knuckle here, with its own loaded attitude.
    // Keep pronation and hinge position. Resolve this before testing
    // the moving fittings so all later sweeps see the actual grip.
    if ( traversal.low > 0.f ) {
        const auto lower = FaceDrive::spinOf( bone[7] );
        const auto hand = FaceDrive::spinOf( bone[8] );
        const double share = available * FMath::SmoothStep(
            0., double( fittings.lowCarriageFoldEnd ), double( traversal.low ) );
        const auto offset = digits::transportWrist( 1, lower.Inverse() * hand, share, fittings.lowGripTiltDeg );
        const auto pivot = FaceDrive::at( bone[8], Sash::wrist );
        bone[8] = transform( Sash::wrist, pivot, ( lower * offset ).GetNormalized() );
    }
    const auto shoulder = FaceDrive::at( bone[6], Sash::shoulder );
    const auto hip = FaceDrive::at( bone[12], { 0., 8.8, 86. } );
    const auto knee = FaceDrive::at( bone[13], { 1.2, 8.8, 49.3 } );
    const auto ankle = FaceDrive::at( bone[14], { -.8, 8.8, 10. } );
    const auto setting = FaceDrive::at( bone[0], { 4.2, 29.51, 83.57 } );
    // The advancing knee passes the elbow before the wrist. Keep
    // the elbow outside the actual thigh without spreading both
    // arms sideways or lifting the loaded hand in front of the face.
    const auto joint = FaceDrive::at( bone[7], Sash::elbow );
    const auto wrist = FaceDrive::at( bone[8], Sash::wrist );
    const auto forearm = wrist - joint;
    const double along = std::clamp( ( ( knee - joint ) | forearm ) / std::max( 1., forearm.SizeSquared() ),
                                     0., .62 );
    const double room = ( knee - joint - forearm * along ).Size();
    const double forwardRoom = FMath::SmoothStep( 0., 12., knee.X - hip.X );
    const double avoid = available * forwardRoom * ( 1. - FMath::SmoothStep( 5.1, 16.6, room ) );
    if ( avoid > 0. ) {
        const auto offset = FVector( 7.35, 6.65, 0. ) * avoid;
        const auto arm = joint - shoulder;
        const auto tilt = FQuat::FindBetweenVectors( arm, arm + offset );
        const auto next = shoulder + tilt.RotateVector( arm );
        const auto swivel = FQuat::FindBetweenVectors( forearm, forearm - ( next - joint ) * .33 );
        bone[6] = simd_mul( transform( shoulder, shoulder, tilt ), bone[6] );
        const auto hinge = transform( joint, next, swivel );
        for ( int i = 7; i <= 8; ++i )
            bone[i] = simd_mul( hinge, bone[i] );
    }
    // While walking, begin to make room before the ornament and taper
    // past it over the same distance. A narrow opening flips the wrist
    // back towards the waist when the gait unwinds.
    const double moving = FMath::SmoothStep( .25, .95, double( traversal.low ) ) *
                          FMath::SmoothStep( 1., 46., double( lowPace.carried.Value ) );
    const double passage = 9.4 + 8.6 * moving;
    double opening = 0.;
    auto limit = [&]( FVector point, FVector other, double radius, double shoulderRoom ) {
        const auto d = point - other;
        const double arm = shoulder.Z - point.Z, shortfall = radius - d.Y;
        if ( arm <= 12. || shortfall <= 0. )
            return;
        const double side = ( d.X * d.X + d.Z * d.Z ) / ( shoulderRoom * shoulderRoom );
        const double share = ( 1. - FMath::SmoothStep( .12, 1., side ) ) * FMath::SmoothStep( 12., 25., arm );
        opening = std::max( opening, share * shortfall * shortfall / ( ( shortfall + .65 ) * arm ) );
    };
    auto check = [&]( int link, FVector bind ) {
        const auto point = FaceDrive::at( bone[link], bind );
        limit( point, knee, 7.4, 18. );
        limit( point, FMath::Lerp( knee, hip, .17 ), 7.2, 18. );
        limit( point, FMath::Lerp( knee, ankle, .18 ), 6.9, 18. );
        limit( point, setting, 4.15, passage );
    };
    check( 7, { 1.16, 27.1, 93.8 } );
    check( 7, { 2.31, 26.97, 91.1 } );
    check( 7, { -1.85, 25.47, 95.6 } );
    check( 8, { 1.68, 21.81, 81.6 } );
    check( 8, { 5.18, 23.55, 82.1 } );
    if ( opening <= 0. )
        return;
    const auto hinge = transform( shoulder, shoulder, FQuat( { 1., 0., 0. }, available * std::min( .31, opening ) ) );
    for ( int i = 6; i <= 8; ++i )
        bone[i] = simd_mul( hinge, bone[i] );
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

// The elbow travels under the shoulder as the ribs fold over a step.
// The carried wrist and the empty fingers have different tasks. Solve
// in their final facing frame so either forearm can pass a high knee.
void gatherLowArm( M4 ( &bone )[18], int i ) const {
    if ( traversal.low <= 0.f || traversal.engaged() || gear.busy() || escape.active() || jump.active() )
        return;
    const auto& e = expression;
    const double free = 1. - FMath::SmoothStep( 0., .55, std::max( {
        double( e.brace ), double( e.action.amount ), double( e.receipt ), double( e.injury.tension() ) } ) );
    const double pace = lowPace.carried.Value;
    // Carry a share of the shield fold through the whole settle. Only
    // releasing the low posture releases this support. The sword follows
    // the unoccupied reach around the passing thigh as before.
    const double moving = FMath::SmoothStep( .5, 31., pace );
    const double carriage = i ? moving : std::lerp( double( fittings.lowShieldHold ), 1., moving );
    const double weight = free * FMath::SmoothStep( .1, .96, double( traversal.low ) ) * carriage;
    if ( weight <= 0. )
        return;
    const int root = 3 + i * 3, leg = 9 + i * 3;
    const double s = i ? 1. : -1.;
    const auto a = FaceDrive::at( bone[root], { -1., 15.75 * s, 135.6 } );
    const auto b = FaceDrive::at( bone[root + 1], { -3.88, 21.915 * s, 107.7 } );
    const auto c = FaceDrive::at( bone[root + 2], { 8.015, 26.673 * s, 88.668 } );
    const auto hip = FaceDrive::at( bone[leg], { 0., 8.8 * s, 86. } );
    const auto knee = FaceDrive::at( bone[leg + 1], { 1.2, 8.8 * s, 49.3 } );
    const auto ankle = FaceDrive::at( bone[leg + 2], { -.8, 8.8 * s, 10. } );
    const FVector sites[] = { knee, FMath::Lerp( knee, hip, .24 ), FMath::Lerp( knee, ankle, .25 ) };
    auto excess = []( double x ) { return x <= 0. ? 0. : x * x / ( x + .6 ); };
    auto remain = [=]( double before, double after, double radius ) {
        const double room = excess( before - radius ), spend = excess( before - after );
        const double x = room * room, y = spend * spend;
        const double limited = room / std::sqrt( std::sqrt( x * x + y * y + .3 ) );
        // A point already near a fitting should only resist closing.
        // Recover the full elbow arc as that point moves away, over
        // the same 6 mm range used for the clearance above.
        return limited + ( 1. - limited ) * FMath::SmoothStep( 0., .6, after - before );
    };
    auto distance = []( FVector p, FVector x, FVector y ) {
        const auto link = y - x;
        const double t = std::clamp( ( ( p - x ) | link ) / std::max( 1., link.SizeSquared() ), 0., 1. );
        return ( p - x - link * t ).Size();
    };
    const auto u = b - a, v = c - b;
    const double upper = u.Size(), lower = v.Size();
    // Retain the folded side until the new upper carriage takes
    // its weight. The occupied hand can start its longer swing first.
    const double loose = 1. - fastCarry();
    const double quiet = loose * ( 1. - FMath::SmoothStep( i ? 80. : 116., i ? 160. : 184., pace ) );
    const double brisk = loose * FMath::SmoothStep( 80., 173., pace );
    const double lead = FMath::SmoothStep( 9., 32., knee.X - hip.X ) * quiet;
    // In retreat a tightly flexed elbow can otherwise come up behind
    // the shoulder. Take the high return down towards the lower ribs.
    const double high = FMath::SmoothStep( .44, .93, -u.X / std::max( 1., upper ) );
    const double bent = 1. - FMath::SmoothStep( .05, .50, ( u | v ) / std::max( 1., upper * lower ) );
    const double give = i ? loose * high * bent * ( 8.2 + 1.8 * quiet ) : 0.;
    const double back = quiet * ( i ? 1.35 + 1.45 * lead : 7.15 ) - give;
    const double tuck = loose * .85 * excess( s * u.Y - 1.65 );
    const auto joint = a + ( u - FVector( back, s * tuck, .64 * give * quiet ) ).GetSafeNormal() * upper;
    // Take the reach out of the occupied wrist only while the thigh
    // comes under it. Keep room outside the shin through the pass.
    const double x = c.X - lead * std::min( i ? 9. : 3., .89 * excess( c.X - knee.X - ( i ? 8. : 9. ) ) );
    const double fore = std::max( 6., std::min( v.X + 2., x - joint.X ) );
    const double beside = lead * ( 1. - FMath::SmoothStep( 7., 21., std::abs( x - knee.X ) ) );
    const double edge = 5.4 + beside * std::max( 0., s * ( knee.Y - a.Y ) + 4.9 );
    const double y = c.Y - s * loose * .93 * excess( s * ( c.Y - a.Y ) - edge );
    // The left elbow gathers underneath the ribs. Fold the
    // shield forearm up while the other hand stays below the knee.
    // The existing side and reverse carriage is already bent. Fade out
    // the additional bend from the relative axes of the actual links.
    const double opening = ( ( joint - a ) | v ) / std::max( 1., upper * lower );
    const double foldRoom = FMath::SmoothStep( -.66913, .52992, opening );
    const double level = v.Z / std::max( 1., lower );
    // Follow the actual arm axes through the pass. A high returning
    // wrist has more reach available than one already beside the knee.
    const double reach = brisk * ( 1. - FMath::SmoothStep( -.37, .37, opening ) ) *
                         ( .39 + .44 * FMath::SmoothStep( -.78, 0., level ) );
    const double draw = loose * .21 * ( 1. - quiet ) * FMath::SmoothStep( -.65, -.29, opening ) *
                        ( 1. - FMath::SmoothStep( -.38, 0., level ) );
    const double curl = i ? -reach : foldRoom * quiet * ( .70 + .34 * lead ) + draw;
    const double cs = std::cos( curl ), sn = std::sin( curl );
    const FVector change( cs * v.X - sn * v.Z - v.X + ( i ? .66 * quiet * ( fore - v.X ) : 0. ),
                          y - joint.Y - v.Y, sn * v.X + cs * v.Z - v.Z );
    const auto goal = joint + ( v + change ).GetSafeNormal() * lower;
    // The off-hand gathers under the ribs. Its shield has an independent
    // folding trajectory. The other arm carries a rigid blade and must pass
    // the thigh without abruptly trading elbow flexion for blade pitch.
    double outside = 0.;
    if ( !i ) {
        for ( const auto& point : sites ) {
            const double room = distance( point, joint, goal );
            outside = std::max( outside, 1.27 * excess( 12.1 - room ) );
        }
    }
    const auto target = a + ( joint + FVector( 0., s * outside, 0. ) - a ).GetSafeNormal() * upper;
    const auto elbow = a + ( FMath::Lerp( b, target, weight ) - a ).GetSafeNormal() * upper;
    const auto arm = ( v + change * weight ).GetSafeNormal() * lower;
    const auto jointTurn = FQuat::FindBetweenVectors( v, arm );
    const auto setting = FaceDrive::at( bone[0], { 4.2, 29.51 * s, 83.57 } );
    double accept = 1.;
    auto check = [&]( int link, FVector where ) {
        const auto p = FaceDrive::at( bone[link], where );
        const auto q = elbow + jointTurn.RotateVector( p - b );
        if ( !i ) {
            for ( const auto& other : sites )
                accept = std::min( accept, remain( ( p - other ).Size(), ( q - other ).Size(), 8.2 ) );
        } else {
            accept = std::min( accept, remain( ( p - setting ).Size(), ( q - setting ).Size(), 4.3 ) );
        }
    };
    if ( i ) {
        check( 7, { 1.16, 27.1, 93.8 } );
        check( 7, { 2.31, 26.97, 91.1 } );
        check( 7, { -1.85, 25.47, 95.6 } );
        check( 8, { 1.68, 21.81, 81.6 } );
        check( 8, { 5.18, 23.55, 82.1 } );
    } else {
        check( 5, { 11.415, -26.673, 78.668 } );
    }
    auto hinge = FQuat::FindBetweenVectors( u, FMath::Lerp( b, elbow, accept ) - a );
    const auto forearm = FQuat::FindBetweenVectors( v, FMath::Lerp( v, arm, accept ) );
    if ( i ) {
        using Clearance = ::engine::rigging::frontier::SideClearance;
        const auto aimed = hinge.RotateVector( u );
        const auto origin = a + aimed;
        auto contact = [&]( simd_float3 bind ) {
            const auto p = FaceDrive::at( bone[root+1], { bind.x, bind.y, bind.z } );
            const auto d = origin + forearm.RotateVector( p - b ) - knee;
            return Clearance::Site{ s * d.Y, d.X, d.Z };
        };
        Clearance lane;
        for ( const auto& part : resources::ArmSurface::all ) {
            using Feature = armvolume::Feature;
            const auto& pad = part.data;
            if ( pad.side != unsigned(i) || (pad.feature != unsigned(Feature::Sleeve) &&
                 pad.feature != unsigned(Feature::Cuff) && pad.feature != unsigned(Feature::Mount)) )
                continue;
            // A single cylinder bounds the fitted taper. The full segment
            // participates, including a contact between the endpoint rings.
            const double radius = std::max( pad.raCm, pad.rbCm ) + double( fittings.kneeRadiusCm )
                                  + fittings.sleeveEaseCm;
            lane.include( contact(pad.aCm), contact(pad.bCm), radius );
        }
        const auto carried = lane.swing( { s * aimed.Y, aimed.X, aimed.Z }, fittings.sleeveLeadCm, weight );
        hinge = FQuat::FindBetweenVectors( u, FVector( carried.x, s * carried.along, carried.y ) );
    }
    const auto swivel = transform( b, a + hinge.RotateVector( u ), forearm );
    bone[root] = simd_mul( transform( a, a, hinge ), bone[root] );
    for ( int j = root + 1; j <= root + 2; ++j )
        bone[j] = simd_mul( swivel, bone[j] );
    if ( !i ) {
        // The stiff cuff can graze the middle of the thigh even when
        // the glove and kneecap are clear. Swing the elbow about the
        // shoulder-to-wrist line. Both endpoints and the fold stay put.
        const auto jointNow = FaceDrive::at( bone[root + 1], { -3.88, -21.915, 107.7 } );
        const auto wristNow = FaceDrive::at( bone[root + 2], { 8.015, -26.673, 88.668 } );
        const auto pivot = ( wristNow - a ).GetSafeNormal();
        const auto cuff = FMath::Lerp( jointNow, wristNow, .10 );
        const auto radius = cuff - a;
        const double lever = pivot.Z * radius.X - pivot.X * radius.Z;
        if ( lever <= 5. )
            return;
        const auto q = cuff - knee, legLine = hip - knee;
        const double sagittal = legLine.X * legLine.X + legLine.Z * legLine.Z;
        const double h = std::clamp( ( q.X * legLine.X + q.Z * legLine.Z ) /
                                     std::max( 1., sagittal ), 0., 1. );
        const auto d = q - legLine * h;
        // Facing cm. The sleeve and thigh widen towards the pelvis.
        // Fade the orbit before the two links approach alignment.
        const double zone = 12.10 + 1.10 * FMath::SmoothStep( .10, .85, h );
        const double need = zone - d.Size();
        if ( need <= -1.25 )
            return;
        const double arc = need >= 1.25 ? need : ( need + 1.25 ) * ( need + 1.25 ) / 5.;
        const double oblique = 1. + .28 * FMath::SmoothStep( .10, .80, 1. - std::abs( d.Y ) / zone );
        const double angle = std::min( .105, arc * oblique / std::max( 9., lever ) ) *
                             FMath::SmoothStep( 5., 12., lever );
        const auto orbit = transform( a, a, FQuat( pivot, -weight * angle ) );
        for ( int j = root; j <= root + 2; ++j )
            bone[j] = simd_mul( orbit, bone[j] );
    }
}


// The sole solver owns the floor. Keep the carried object and glove
// together as the hips sink and the arm comes past the knee. The wrist
// stays on the original hand pivot and no additional time is integrated.
void fitLowGrip( const Rig& rig, M4 ( &bone )[18] ) const {
    if ( traversal.low <= 0.f || traversal.engaged() || jump.active() || escape.active() )
        return;
    const auto& e = expression;
    const double free = 1. - FMath::SmoothStep( 0., .55, std::max( {
        double( e.brace ), double( e.action.amount ), double( e.receipt ), double( e.injury.tension() ) } ) );
    if ( free <= 0. )
        return;
    // The right elbow can stay folded while the glove passes a high
    // thigh. Use the actual hip to knee and knee to ankle paths. A
    // knee-only sphere misses the middle of both segments on the turn.
    // Leave the separately posed resting hold completely unchanged.
    const double travel = FMath::SmoothStep( .05, 2., double( lowPace.carried.Value ) );
    const double load = free * FMath::SmoothStep( 0., .18, double( traversal.low ) );
    // Test the pose after floor clearance. If a knee changes the
    // elbow line, evaluate the existing clearance from that line once.
    const auto level = [&]( M4 hand ) -> M4 {
        const auto wrist = FaceDrive::at( hand, Sash::wrist );
        const auto end = FaceDrive::at( hand, sash.endSite );
        const auto span = end - wrist;
        const double floor = rig.supportZ() - rig.position.z;
        const double deficit = floor + 2. - end.Z;
        if ( deficit <= -5. )
            return hand;
        const double lift = deficit >= 5. ? deficit : .05 * ( deficit + 5. ) * ( deficit + 5. );
        const double radius = span.Size();
        if ( radius < 1. || span.X * span.X + span.Y * span.Y < 1. )
            return hand;
        const double turn = std::asin( std::clamp( ( span.Z + lift ) / radius, -1., 1. ) ) -
                            std::asin( std::clamp( span.Z / radius, -1., 1. ) );
        const auto axis = FVector( span.Y, -span.X, 0. ).GetSafeNormal();
        return simd_mul( transform( wrist, wrist, FQuat( axis, load * turn ) ), hand );
    };
    if ( travel <= 0. ) {
        bone[8] = level( bone[8] );
        return;
    }
    const auto a = FaceDrive::at( bone[6], Sash::shoulder );
    const auto hip = FaceDrive::at( bone[12], { 0., 8.8, 86. } );
    const auto knee = FaceDrive::at( bone[13], { 1.2, 8.8, 49.3 } );
    const auto ankle = FaceDrive::at( bone[14], { -.8, 8.8, 10. } );
    const auto upper = hip - knee, lower = ankle - knee;
    const auto station = []( FVector q, FVector span ) {
        const double length = span.X * span.X + span.Z * span.Z;
        return std::clamp( ( q.X * span.X + q.Z * span.Z ) / std::max( 1., length ), 0., 1. );
    };
    // Lateral room over a broad arc, fading before and after passage.
    // These are kinematic allowances in cm, not collision depths.
    const auto room = []( FVector d, double r, double span = 6., double near = 2., double far = 10. ) {
        const double dd = d.X * d.X + d.Z * d.Z;
        const double gap = r - d.Y - dd / ( span * r );
        if ( gap <= -2.8 )
            return 0.;
        const double depth = gap >= 2.8 ? gap : ( gap + 2.8 ) * ( gap + 2.8 ) / 11.2;
        return depth * ( 1. - FMath::SmoothStep( near, far, dd / ( r * r ) ) );
    };
    {
        const auto front = FaceDrive::at( bone[0], { 11.16, 14.15, 96.83 } );
        const auto back = FaceDrive::at( bone[0], { -6.27, 20.89, 94.93 } );
        // Hull support points from the occupied glove, outer fitting
        // and their lower arc in hand bind space. No textile or moving
        // chain position steers the arm.
        const FVector guides[] = {
            { .2, 23.8, 82.9 }, { 3.9, 22.7, 81.8 }, { 1.28, 21.11, 81.65 },
            { 1.68, 21.81, 81.6 }, { 5.18, 23.55, 82.1 }, { 12.05, 21.91, 79.27 },
            { 14.48, 22.28, 77.92 }, { 16.1, 23.8, 77.6 }, { 18.2, 21., 79.4 },
            sash.catchPoint,
        };
        double opening = 0.;
        for ( const auto& guide : guides ) {
            const auto p = FaceDrive::at( bone[8], guide );
            const double height = a.Z - p.Z;
            if ( height <= 10. )
                continue;
            const auto q = p - knee;
            const double h = station( q, upper ), l = station( q, lower );
            const double space = std::max( {
                room( q - upper * h, 7.5 + 2.95 * std::min( 1., 1.6 * h ) ),
                room( q - lower * l, 7.3 - 2.4 * l * l ),
                room( p - front, 3.4 ), room( p - back, 3.55 ) } );
            opening = std::max( opening, space * FMath::SmoothStep( 10., 21., height ) / height );
        }
        if ( opening > 0. ) {
            const auto turn = FQuat( { 1., 0., 0. }, travel * load * std::min( .39, opening ) );
            const auto sweep = transform( a, a, turn );
            for ( int j = 6; j <= 8; ++j )
                bone[j] = simd_mul( sweep, bone[j] );
        }
    }
    const auto fitted = level( bone[8] );
    const auto b = FaceDrive::at( bone[7], Sash::elbow );
    const auto root = FaceDrive::at( fitted, sash.anchor );
    const auto end = FaceDrive::at( fitted, sash.endSite );
    // A low hand can pass cleanly while the rigid span still goes
    // through the leg. Check a chain of overlapping cross sections
    // from the calibrated hand fitting towards the end. The measured
    // knee envelope tapers down the shin and opens over the quadriceps.
    // Share the excursion between the upper arm and forearm so the
    // elbow stays by the ribs. The hand travels with the forearm.
    constexpr double share = .68;
    double clearance = 0.;
    for ( int j = 1; j <= 12; ++j ) {
        const auto p = FMath::Lerp( root, end, double( j ) / 12. );
        const double lever = share * ( a.Z - b.Z ) + b.Z - p.Z;
        if ( lever <= 10. )
            continue;
        const auto q = p - knee;
        const double h = station( q, upper ), l = station( q, lower );
        const double space = std::max( room( q - upper * h, 7.4 + 2.4 * h, 2.75, 1.3, 4.8 ),
                                       room( q - lower * l, 7.4 - 1.7 * l, 2.75, 1.3, 4.8 ) );
        clearance = std::max( clearance, space * FMath::SmoothStep( 10., 24., lever ) / lever );
    }
    if ( clearance <= 0. ) {
        bone[8] = fitted;
        return;
    }
    const double angle = load * travel * std::min( .29, clearance );
    const auto lead = FQuat( { 1., 0., 0. }, share * angle );
    const auto follow = FQuat( { 1., 0., 0. }, angle );
    const auto swing = transform( b, a + lead.RotateVector( b - a ), follow );
    bone[6] = simd_mul( transform( a, a, lead ), bone[6] );
    bone[7] = simd_mul( swing, bone[7] );
    bone[8] = level( simd_mul( swing, bone[8] ) );
}

// The descending grip meets the front pleat before the long guard
// reaches the side panel. Measure the entire fitted tool against both
// in the facing frame. The final hand and fingers share this shoulder
// rotation. No wrist correction, feedback from a previous draw or
// independent attachment translation is needed.
void passHangingCut( M4 ( &bone )[18], double grip ) const {
    if ( !( grip > 0. ) || traversal.low >= 1.f )
        return;
    const auto& e = expression;
    const auto demand = std::max( { e.brace, e.action.amount, e.receipt, float( e.injury.tension() ) } );
    // Use the same settled stride drive that steers the shoulders. A
    // surface can arrest the root before the arm has finished the step.
    // The low posture independently controls the handover over a knee.
    const double weight = grip * ( 1. - FMath::SmoothStep( 0.f, 1.f, travel ) ) *
        ( 1. - FMath::SmoothStep( 0.f, fittings.supportTransferFade, e.transfer.support ) ) *
        ( 1. - FMath::SmoothStep( 0.f, fittings.carryRelease, demand ) ) *
        ( 1. - FMath::SmoothStep( fittings.lowCarriageFoldEnd, 1.f, traversal.low ) ) *
        ( 1. - jump.weight( flights ) ) * ( 1. - traversal.shape().weight );
    if ( !( weight > 0. ) || !( fittings.carryOpeningDeg > 0.f ) )
        return;
    using Clearance = ::engine::rigging::frontier::SideClearance;
    const auto joint = FaceDrive::at( bone[6], Sash::shoulder );
    const auto waist = FaceDrive::at( bone[0], hipCentre );
    const FVector axis{ 1., 0., 0. };
    const auto project = [&]( double angle ) {
        const FQuat swing( axis, angle );
        const auto moved = [&]( const auto& bind ) {
            return joint - waist + swing.RotateVector( FaceDrive::at( bone[8], Sash::point( bind ) ) - joint );
        };
        Clearance lane;
        for ( const auto& part : fittings.carrySpans ) {
            const auto a = moved( part.a ), b = moved( part.b );
            for ( const auto& panel : fittings.carryPassage ) {
                const auto centre = Sash::point( panel.centre );
                const auto site = [&]( const FVector& p ) {
                    const auto v = p - centre;
                    return Clearance::Site{ v.Y, v.X, v.Z };
                };
                lane.include( site( a ), site( b ), panel.radius + part.radius + fittings.carryEaseCm );
            }
        }
        return lane;
    };
    const double angle = Clearance::opening( fittings.carryApproachCm, fittings.carryOpeningDeg * degree, project );
    if ( angle > 0. ) {
        const auto swing = transform( joint, joint, FQuat( axis, angle * weight ) );
        for ( int i = 6; i <= 8; ++i )
            bone[i] = simd_mul( swing, bone[i] );
    }
}

void gearHand( Rig& rig, M4 ( &bone )[18], int i, HandKey& key ) const {

	if ( !i ) {
		gatherLowArm( bone, i );
		return;
	}
	const auto& part = gear.sample();
	const float intent = key.grip;
	if ( part.dock <= 0.f )
		lowCarriage( bone, part.carry );
	if ( !gear.busy() && !gear.stowed() ) {
		fitCarriedArm( bone );
		gatherLowArm( bone, i );
		fitLowGrip( rig, bone );
		passHangingCut( bone, part.grip );
		// Vary pressure within the existing loaded fit. Releasing,
		// receiving and active hand tasks keep their own authority.
		const auto& e = expression;
		const auto& arm = e.injury.side[1];
		float pressure = intent;
		if ( traversal.low > 0.f && !traversal.engaged() && !escape.active() && !jump.active() &&
			 e.brace <= 0.f && e.action.amount <= 0.f && e.receipt <= 0.f && arm.open.value() <= 0.f &&
			 arm.sting.value() <= 0.f && arm.carry.value() <= 0.f ) {
			const auto low = walk.lowPose( traversal.low, lowPace.carried.Value );
			pressure += float( low.transfer.pad( i ) );
		}
		fingerRoom( key, part.grip, pressure );
		rig.carried = bone[8];
		return;
	}
	auto mounted = sash.mount( bone[0] );
	mounted = sash.clear( mounted, bone, part.dock * ( 1.f - part.carry ) );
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
	if ( gear.stowed() && !gear.busy() )
		gatherLowArm( bone, i );
    // Open the departing carry before interpolating to the fitted
    // socket. The socket remains the only owner at the handover.
	if ( part.dock <= 0.f ) {
		passHangingCut( bone, part.grip );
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
		const double initial = std::max( ( c - a ).Size(), u + l - fittings.reachExtensionMarginCm );
		const double reachLimit = std::lerp( initial, u + l - fittings.reachExtensionMarginCm, w );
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
		const double free = 1. - FMath::SmoothStep( double( fittings.reachFreeBlendStart ), double( fittings.reachFreeBlendEnd ), w );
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
		const auto p = FaceDrive::at( bone[8], sash.catchPoint );
		const auto q = FaceDrive::at( mounted, sash.catchPoint );
		rig.carried =
			transform( sash.catchPoint, FMath::Lerp( p, q, part.dock ),
					   FQuat::Slerp( FaceDrive::spinOf( bone[8] ), FaceDrive::spinOf( mounted ), part.dock ) );
	}
}
