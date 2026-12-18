// Belly, iliac crest and upper back have separate time constants.
// The desired support can move before the wrist. Feedback uses the
// preceding finished skeleton, never a partially written pose.
struct Carriage {
	struct Signal {
		float x = 0;
		Follow v;
		void aim( float target, float frequency ) { v.take( x, target, frequency ); }
		void visit( const auto& add ) const {
			add( x );
			add( v.rate );
		}
	};
	FVector armMoment{};
	Signal fore, across, down, open, list, roll, bow, spiral, round, lift, check, tuck, gather, fold;
	void visit( const auto& add ) const {
		add( armMoment.X );
		add( armMoment.Y );
		for ( auto& s :
			  { fore, across, down, open, list, roll, bow, spiral, round, lift, check, tuck, gather, fold } )
			s.visit( add );
	}
	// Difference of horizontal first moments for two articulated
	// arms. Body fractions refer to 54 kg unladen. Of a separate
	// 5 kg load, allocate 0.82 and 1.08 kg to the left and right
	// fittings. The rest travels with the trunk and boots.
	static FVector balance( const Rig& rig ) {
		const auto& quiet = OrraNightIdle::Frames[0];
		auto momentum = [&]( FVector u, FVector e, FVector w, FVector m, FVector gear, int side ) {
			const auto a = FMath::Lerp( u, e, .5754 ), b = FMath::Lerp( e, w, .4559 ),
					   h = FMath::Lerp( w, m, .7474 );
			return ( a * .0255 + b * .0138 + h * .0056 ) * 54. + gear * ( side ? 1.08 : .82 );
		};
		FVector moment;
		const auto centre = at( rig.bones[0], hipCentre ) - quiet.Pelvis;
		for ( int i = 0; i < 2; ++i ) {
			const auto& src = quiet.Side[i];
			double s = i ? 1. : -1.;
			int k = 3 + 3 * i;
			FVector wrist( 8.015, s * 26.673, 88.668 ), elbow( -3.88, s * 21.915, 107.7 );
			auto u = at( rig.bones[k], { -1, s * 15.75, 135.6 } ), e = at( rig.bones[k + 1], elbow ),
				 w = at( rig.bones[k + 2], wrist );
			auto m = OrraGlove::Bones[i][2][1].Head;
			auto fitting = i ? FVector( 28., 24., 77. ) : FVector( 4.18, -33.76, 97.755 );
			auto a = momentum( u - centre, e - centre, w - centre, at( rig.bones[k + 2], m ) - centre,
							   at( i ? rig.carried : rig.bones[k + 1], fitting ) - centre, i );
			auto b =
				momentum( src.Shoulder, src.Elbow, src.Wrist, src.Wrist + src.Hand.RotateVector( m - wrist ),
						  i ? src.Wrist + src.Hand.RotateVector( fitting - wrist )
							: src.Elbow + src.Forearm.RotateVector( fitting - elbow ),
						  i );
			moment += a - b;
		}
		return FVector( moment.X, moment.Y, 0 ) / 59.;
	}
	void advance( const Repose& cue ) {
		using Action = Repose::Action;
		const auto& beat = Repose::beats[cue.choice];
		const float clock = cue.timer * tick, s = cue.side;
		auto path = [&]( Action kind, float a, float b, float c, float d ) {
			if ( beat.action != kind )
				return 0.f;
			return Counter::arc( clock, a, b, c, d ) * beat.amplitude * Counter::ease( cue.weight, 0, 1 );
		};
		const float listen = path( Action::Sound, .52f, 1.39f, 1.81f, 2.86f );
		const float search = path( Action::Search, .48f, 1.63f, 2.08f, 3.48f );
		const float attend = path( Action::Brush, .41f, 1.39f, 2.65f, 3.86f );
		const float see = path( Action::Inspect, .62f, 1.72f, 2.55f, 4.13f );
		const float secondLook = path( Action::Inspect, 1.76f, 2.25f, 2.35f, 3.05f );
		const float pause = path( Action::Doubt, .48f, 1.35f, 1.71f, 2.87f );
		const float sigh = path( Action::Breath, 1.18f, 2.17f, 2.45f, 4.15f );
		const float shift =
			s * ( .66f * listen + .91f * search - .54f * pause ) + .83f * attend - .96f * see + .41f * s * sigh;
		const float weight = listen + search + attend + see + pause + sigh;
		const auto offset = armMoment;
		// When the cue disappears, keep the spring's acceleration
		// bounded. Do not let the return of the palm outrun the elbow.
		lift.aim( std::max( cue.brush, lift.x - .155f ), 29.f );
		check.aim( cue.inspect, 23.f );
		tuck.aim( std::max( cue.comb, tuck.x - .07f ), 37.f );
		gather.aim( Counter::ease( lift.x, .84f, .999f ), 9.2f );
		fold.aim( Counter::ease( tuck.x, .24f, .95f ), 10.4f );
		// The slope of the pelvis opposes the slope of the shoulders.
		// Load one femur before raising its opposite forearm. The free
		// knee can soften without pulling either ankle over the ground.
		across.aim( 5.72f * shift - float( offset.Y ) * weight, 17.f );
		fore.aim( -.96f * listen + 1.23f * search - 1.85f * attend - 1.58f * see + 1.04f * sigh -
					  float( offset.X ) * weight,
				  17.9f );
		down.aim( 2.4f * listen + 3.18f * search + 4.23f * attend + 3.44f * see + 2.45f * secondLook +
					  1.72f * pause + 2.92f * sigh,
				  17.3f );
		open.aim( -s * ( 4.4f * listen + 7.13f * search ) + 6.54f * attend - 7.49f * see + 3.8f * pause * s,
				  15.8f );
		list.aim( -5.13f * shift, 16.9f );
		roll.aim( s * ( 2.43f * listen + 3.51f * search - 3.34f * pause ) + 5.42f * attend + 4.7f * see -
					  2.6f * secondLook,
				  14.1f );
		bow.aim( -2.13f * listen - 4.05f * search - 4.53f * attend - 6.68f * see - 3.45f * secondLook +
					 2.73f * pause - 6.15f * sigh,
				 15.f );
		spiral.aim( s * ( 10.31f * listen + 14.62f * search - 5.23f * pause ) + 8.8f * attend + 11.34f * see +
						3.f * secondLook - 3.24f * sigh,
					13.f );
		round.aim( 3.21f * search + 5.1f * attend + 7.68f * see + 2.91f * pause + 5.27f * sigh, 13.8f );
	}
	bool active() const {
		return down.x > 0 || lift.x > 0 || check.x > 0 ||
			   std::abs( spiral.x ) + std::abs( bow.x ) + std::abs( roll.x ) > 0;
	}
	FQuat seat() const { return FRotator( -.7f * down.x, open.x, list.x ).Quaternion(); }
} carriage;

// Hand tasks use the delivered hand skeleton in its current finger
// pose. The finger target moves with the head, while the elbow pole
// lives on the rib cage. Both hands stay on their measured hinge circles.
static FQuat alignPalm( FVector forward, FVector edge, FVector aim, FVector across ) {
	aim = aim.GetSafeNormal();
	auto q = FQuat::FindBetweenVectors( forward, aim );
	auto reject = [&]( FVector u ) { return ( u - aim * ( u | aim ) ).GetSafeNormal(); };
	auto a = reject( q.RotateVector( edge ) ), b = reject( across );
	double sine = simd_dot( simd_cross( a.xyz(), b.xyz() ), aim.xyz() );
	return FQuat( aim, atan2( sine, a | b ) ) * q;
}
// A moving goal supplies the reach. Resolve the final finger pad envelope
// in head space, after forearm twist, without translating any joint alone.
static V3 brushOffset( const HandBasis& hand, const M4& local, float engagement ) {
	V3 normal{};
	float gap = 100.f;
	const auto add = [&]( V3 point, float radius ) {
		const auto s = nellScalp( point, {} );
		if ( !s.valid )
			return;
		const float d = s.clearance - radius;
		// Smoothly hand off the active inequality as a neighbouring pad
		// seats. Do not let a free little finger pull the index into skin.
		const float blend = std::clamp( .5f + .5f * ( gap - d ) / .055f, 0.f, 1.f );
		normal += ( s.radial - normal ) * blend;
		gap += ( d - gap ) * blend - .055f * blend * ( 1.f - blend );
	};
	for ( int d = 1; d <= 4; ++d ) {
		const auto pad = fibre::Digit::sample( local, hand, 0, d );
		const V3 joint = simd_mul( local, simd_make_float4( digitPoint( hand, 0, d, 2 ), 1.f ) ).xyz;
		add( pad.nail.xyz, pad.nail.w );
		add( pad.pad.xyz, pad.pad.w );
		add( ( joint + pad.pad.xyz ) * .5f, .5f * ( pad.radii.z + pad.pad.w ) );
		add( joint, pad.radii.z );
	}
	if ( gap > 1.95f || simd_length_squared( normal ) < .0625f )
		return {};
	const float inside = std::max( 0.f, .083f - gap );
	const float press = std::min( 0.f, .083f - gap ) * engagement * Counter::ease( 1.95f - gap, 0.f, 1.f );
	return simd_normalize( normal ) * std::clamp( inside + press, -.52f, .6f );
}
void gesture( M4 ( &bone )[18], int i, const HandKey& key ) const {
	const auto& pose = carriage;
	const double sign = i ? 1. : -1.;
	const double free = 1. - this->action.amount;
	const double raise = free * ( i ? pose.check.x : pose.lift.x );
	const double opposite = free * ( i ? pose.lift.x : pose.check.x );
	const double turn = free * std::clamp( pose.spiral.x / 14., -1., 1. );
	const double action = std::min( 1., raise + .47 * opposite + .19 * std::abs( turn ) );
	if ( action < .00001 )
		return;
	const int k = 3 + 3 * i;
	const FVector shoulder( -1, sign * 15.75, 135.6 ), elbow( -3.88, sign * 21.915, 107.7 ),
		wrist( 8.015, sign * 26.673, 88.668 );
	FVector s = at( bone[k], shoulder ), e = at( bone[k + 1], elbow ), w = at( bone[k + 2], wrist );
	const FQuat thorax = spinOf( bone[1] ), head = spinOf( bone[2] ), humerus = spinOf( bone[k] ),
				radius = spinOf( bone[k + 1] ), base = spinOf( bone[k + 2] );
	auto f = thorax.RotateVector( { 1, 0, 0 } ), l = thorax.RotateVector( { 0, sign, 0 } );
	// The free shoulder comes off the chest before the wrist climbs.
	// The far elbow opens a smaller arc and the loaded hand keeps its
	// own weight. Arm and trunk travel on different curves.
	const double swing = 4. * raise * ( 1. - raise );
	auto root = s +
				f * ( ( i ? 2.17 : .46 - 1.07 * pose.tuck.x ) * raise + 1.48 * swing - 1.58 * opposite -
					  .8 * turn * sign ) +
				l * ( -1.21 * raise + .57 * opposite ) +
				FVector( 0, 0, ( i ? 2.65 : 1.22 ) * raise + 1.07 * swing - .83 * opposite );
	auto counter = w + f * ( -6.17 * opposite + 3.75 * turn * sign ) +
				   l * ( 4.67 * opposite + 2.35 * std::abs( turn ) ) +
				   FVector( 0, 0, 2.42 * opposite + 1.72 * turn * sign );
	FQuat task = base;
	FVector destination = counter;
	const double sweep = pose.tuck.x;
	if ( raise > .00001 && !i ) {
		// The two leading fingers find the loose fringe. Turn the wrist
		// around the temple as the ring finger closes. Let the hand
		// pass the top of the ear before withdrawing below it.
		const auto digits = poseDigits( 0, key, matrix_identity_float4x4, matrix_identity_float4x4 );
		const auto joint = [&]( int d, int j ) {
			const V3 p = digitPoint( digits, 0, d, j );
			return FVector( p.x, p.y, p.z );
		};
		const auto shaft = FMath::Lerp( joint( 1, 3 ), joint( 2, 3 ), .57 ) - wrist;
		const auto transverse = joint( 1, 0 ) - joint( 3, 0 );
		const double seat = pose.gather.x;
		const double gather = Counter::ease( float( sweep ), .025f, .56f );
		const double turnOver = Counter::ease( float( sweep ), .42f, .985f );
		const double peel = Counter::ease( float( pose.fold.x ), .55f, .996f );
		const FVector line( -.41 - .26 * sweep - .11 * turnOver, .32 + .12 * seat - .125 * peel,
							.84 - .11 * gather - .204 * turnOver - .083 * peel );
		const FVector edge( -.78, -.57 + .49 * gather - .183 * turnOver + .21 * peel,
							.18 + .25 * gather - .419 * turnOver );
		task = head * alignPalm( shaft, transverse, line, edge );
		// In head space. Finger closure shortens each digit independently,
		// so steer the current tips and let the elbow absorb the difference.
		const double arc = 4. * sweep * ( 1. - sweep );
		const FVector path( 9.73 - 2.02 * seat - 10.87 * sweep - .83 * peel,
							-7.14 + 1.94 * seat - 3.22 * sweep - .51 * arc - 2.34 * peel,
							152.34 + .98 * seat + 1.29 * arc + 2.95 * sweep - 2.88 * peel );
		destination = at( bone[2], path ) - task.RotateVector( shaft );
	} else if ( raise > .00001 ) {
		// Inspect the carried object in the pool of light below the
		// face. The elbow travels out before folding back in. A slight
		// change of the wrist turns one highlight towards the eye.
		double study = Counter::arc( repose.timer * tick, 1.74f, 2.31f, 2.48f, 3.28f );
		destination = at( bone[1], { 27.5 + 3.15 * study, 20.52 - 5.96 * study, 123.4 + 4.76 * study } );
		task = thorax * FRotator( 21. + 9. * study, -16. - 13. * study, 19. - 30. * study ).Quaternion();
	}
	auto target = FMath::Lerp( counter, destination, raise ) + f * ( ( i ? 6.52 : 13.7 ) * swing ) +
				  l * ( ( i ? 8.7 : 10.64 + 2.63 * sweep ) * swing ) +
				  FVector( 0, 0, ( i ? -.63 : 1.92 ) * swing );
	const double a = ( elbow - shoulder ).Size(), b = ( wrist - elbow ).Size();
	const float engagement = Counter::ease( float( raise ), .85f, .996f ) *
							 Counter::ease( float( pose.gather.x ), .32f, .91f ) *
							 ( 1.f - Counter::ease( float( pose.fold.x ), .53f, .89f ) );
	for ( unsigned pass = 0;; pass++ ) {
		auto axis = ( target - root ).GetSafeNormal( 1.e-10, f );
		const double d = ( target - root ).Size();
		const double reach = std::clamp( d, std::abs( a - b ) + .31, a + b - .27 );
		target = root + axis * reach;
		double mid = ( a * a - b * b + reach * reach ) / ( 2 * reach );
		auto plane = [&]( FVector v ) { return ( v - axis * ( axis | v ) ).GetSafeNormal( 1.e-8, l ); };
		auto start = plane( FQuat::FindBetweenVectors( w - s, axis ).RotateVector( e - s ) );
		const auto hint = l * ( i ? .72 : 1.14 ) + f * ( i ? -.73 : .74 ) + FVector( 0, 0, -1.16 );
		const auto outward = plane( l + FVector( 0, 0, -.41 ) ) * ( .63 * swing + .22 * opposite );
		auto bend = ArmReach::guide( axis, plane( start + outward ), destination - root, hint, raise );
		// The carrying hand has its own inspection task. The free hand
		// asks for its orientation earlier, before arriving at the lock.
		static constexpr ArmReach reachTask{ .28, .85, .44, .18 };
		const auto forearm = ( wrist - elbow ).GetSafeNormal();
		const bool reaching = !i && raise > .00001;
		if ( reaching ) {
			const double ahead = raise * ( 1. + .26 * ( 1. - raise ) );
			bend = reachTask.pole( axis, bend, task.RotateVector( forearm ), ahead );
		}
		auto joint = root + axis * mid + bend * sqrt( std::max( 0., a * a - mid * mid ) );
		auto upper = FQuat::FindBetweenVectors( e - s, joint - root ) * humerus;
		auto from = upper * humerus.Inverse() * radius;
		auto lower = FQuat::FindBetweenVectors( from.RotateVector( wrist - elbow ), target - joint ) * from;
		auto carry = lower * radius.Inverse() * base;
		// Both tasks share a bend budget. Preserve the wider signed turn
		// for the free hand and the carried hand's existing approach.
		const double fraction = raise * ( 1. + .29 * ( 1. - raise ) * ( 1. - 2. * raise ) );
		const auto goal = reaching ? ArmReach::turn( carry, task, FVector( 0, -1, 0 ), fraction )
								   : FQuat::Slerp( carry, task, Counter::ease( float( raise ), .09f, .99f ) );
		auto hand = reachTask.orient( goal, forearm, ( target - joint ).GetSafeNormal(),
									  Counter::ease( float( raise ), .04f, .21f ) );
		auto bendQ = upper.Inverse() * lower, palmQ = lower.Inverse() * hand;
		Orra::DistributeTwist( true, elbow - shoulder, wrist - elbow, bendQ, palmQ, action );
		lower = upper * bendQ;
		auto palm = lower * palmQ;
		if ( i && raise > .00001 ) {
			// Give the light and the eye a real detail to meet. As the
			// lift grows, bring the inner mark through the same field.
			static constexpr auto& detail = resources::Inspection::Nell.data;
			static_assert( detail.lower >= 0 && detail.lower < detail.upper && detail.upper <= 1.f );
			const float near = Counter::ease( float( raise ), detail.lower, detail.upper );
			const auto spot = detail.outerCm + near * ( detail.innerCm - detail.outerCm );
			const auto offset = FVector( spot.x, spot.y, spot.z ) - wrist;
			const auto desired = target + goal.RotateVector( offset );
			const auto output =
				ArmReach::locate( { root, joint, target, upper, lower, palm }, offset, desired );
			joint = output.bend;
			target = output.tip;
			upper = output.upper;
			lower = output.fore;
			palm = output.hand;
		}
		bone[k] = transform( shoulder, root, upper );
		bone[k + 1] = transform( elbow, joint, lower );
		bone[k + 2] = transform( wrist, target, palm );
		if ( pass == 3 || i || raise < .64 )
			break;
		const auto digits = poseDigits( i, key, bone[k + 1], bone[k + 2] );
		const auto change = brushOffset( digits, simd_inverse( bone[2] ), engagement );
		if ( simd_length_squared( change ) < .000009f )
			break;
		target += head.RotateVector( FVector( change.x, change.y, change.z ) );
	}
}
