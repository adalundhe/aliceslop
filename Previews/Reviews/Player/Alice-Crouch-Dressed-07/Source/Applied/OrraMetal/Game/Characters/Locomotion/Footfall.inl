// The clock counts successive landings, in steps. Neither steering speed nor
// a new speed category can turn the clock back. The loaded boot belongs to a
// world point, even when the incoming trajectory turns around it.
struct Footfall {
	double stepSeconds;
	double contactFraction;
	double reach;
	double speed;
	float Jog, Run;
	explicit Footfall( FVector velocity, double low = 0. ) : speed( velocity.Size2D() ) {
		Jog = float( ease( ( speed - 136. ) / 170. ) );
		Run = float( ease( ( speed - 303. ) / 229. ) );
		const double sprint = ease( ( speed - 524. ) / 191. );
		stepSeconds = .528 - .108 * Jog - .066 * Run - .038 * sprint;
		reach = 18.5 + 1.5 * Jog - 3. * Run - 1.6 * sprint;
		// The heel can pass the ankle as the shoe unrolls under the ball.
		// Limit stance length instead of squeezing all the swing into the
		// few ticks left after changing a speed denominator.
		// Lower carriage shortens the reach and recruits a quicker
		// support exchange. The same advancing clock owns both legs.
		const double gather = ease( ( speed - 76. ) / 132. );
		const double compress = ease( low );
		stepSeconds = std::lerp( stepSeconds, .417 - .106 * gather, compress );
		reach = std::lerp( reach, 15. + 2.5 * gather, compress );
		const double behind = std::lerp( 33. + 5. * Jog + 4. * Run, 25.5 + 4. * gather, compress );
		contactFraction = std::min( 1.08, ( reach + behind ) / ( stepSeconds * std::max( speed, 1. ) ) );
	}
	double loadAngle() const { return .5 * M_PI * contactFraction; }
	double air( double through ) const {
		if ( contactFraction >= 1. )
			return 0.;
		const double up = std::clamp( through - contactFraction, 0., 1. - contactFraction );
		return .5 * physics::gravityCm * stepSeconds * stepSeconds * up * ( 1. - contactFraction - up );
	}
	double arrival() const { return degree * ( 8. - 6.5 * Jog - 5. * Run ); }
	double width() const { return 6.6 + .8 * Jog - .5 * Run; }
	// Each authored triple gives the walk, jog and run value in that
	// order. Use the two existing speed weights through their overlap.
	double swing( V3 key ) const {
		return key.x + Jog * ( double( key.y ) - key.x ) + Run * ( double( key.z ) - key.y );
	}
};

// Swing follows the turning hip plane. The trailing shin folds
// before the knee advances. The second, lower crest keeps the toe clear
// while the knee opens. Endpoints are footprints, not ankle pivots.
struct RunFoot {
	static constexpr auto& style = resources::NellStride::Dancer.data;
	static_assert( style.pivotFadeStartPercent < style.pivotFadeEndPercent &&
					   style.pivotFadeEndPercent <= 100 && style.pivotLiftCm >= 0,
				   "Invalid free foot pivot fade" );
	static_assert(
		[] {
			for ( int i = 0; i < 3; ++i ) {
				if ( style.trailCm[i] <= 0 || style.foldBackCm[i] < 0 || style.gatherBehindCm[i] < 0 ||
					 style.gatherBehindCm[i] >= style.trailCm[i] || style.openingLeadCm[i] < 0 ||
					 style.heelLiftCm[i] <= 0 || style.foldExtraCm[i] < 0 || style.openingMm[i] <= 0 ||
					 style.passingPercent[i] <= 0 || style.passingPercent[i] > 100 )
					return false;
			}
			return true;
		}(),
		"Invalid free foot swing" );

	Footprint pose;
	FVector velocity;
	double yawRate = 0;
	// A change of gait has its own load origin. An already planted
	// foot can be well into its stance when the motor changes cadence.
	double carriedStance = 0.;
	Footprint release, landing;
	double remaining = 0;
	bool planted = false, first = false;
	FVector finish;
	Footprint last;
	double endProgress = 0;

	static double curve( double u, double a, double b, double c, double d, double e ) {
		// Cubic Hermite, with tangents only between adjacent intervals
		// of the same sign. No negative clearance after a local crest.
		const double value[] = { a, b, c, d, e };
		const double t = std::clamp( 4. * u, 0., 4. );
		const int i = std::min( 3, int( t ) );
		const auto slope = [&]( int k ) {
			if ( k == 0 || k == 4 )
				return 0.;
			const double up = value[k] - value[k - 1], down = value[k + 1] - value[k];
			return up * down > 0 ? 2. * up * down / ( up + down ) : 0.;
		};
		const double v = t - i;
		return FMath::Lerp( value[i], value[i + 1], ease( v ) ) +
			   v * ( 1. - v ) * ( slope( i ) * ( 1. - v ) - slope( i + 1 ) * v );
	}
	static Footprint sample( const Footfall& cycle, int side, double u, FVector origin, double yaw,
							 FVector along ) {
		const double sign = side ? 1. : -1.;
		const double jog = cycle.Jog, run = cycle.Run;
		const double lift = cycle.swing( style.heelLiftCm );
		const double trail = cycle.swing( style.trailCm );
		const double ahead = cycle.reach;
		// Lift the heel behind the hip, then let it descend before
		// the knee passes the supporting leg. Carrying the early crest
		// into the reach folds the thigh into the fixed waist.
		const double gather = -cycle.swing( style.gatherBehindCm );
		const double extend = ahead + cycle.swing( style.openingLeadCm );
		const double reach =
			curve( u, -trail, -trail - cycle.swing( style.foldBackCm ), gather, extend, ahead );
		const double folded = lift + cycle.swing( style.foldExtraCm );
		const double passing = lift * cycle.swing( style.passingPercent ) / 100.;
		const double opening = cycle.swing( style.openingMm ) / 10.;
		const double clearance = curve( u, 0., folded, passing, opening, 0. );
		const double pitch =
			curve( u, -27., -28. - 13. * jog - 9. * run, -7. - 13. * run, 7., cycle.arrival() / degree );
		const double lane = cycle.width() + ( 2.1 + 1.3 * jog ) * std::pow( std::sin( M_PI * u ), 2. );
		return { origin + along * reach + forward( yaw + M_PI_2 ) * ( sign * lane ),
				 yaw + sign * degree * ( 4. + 5. * std::sin( M_PI * u ) ), 0, degree * pitch, clearance };
	}
	void take( Footprint seen, FVector motion = {} ) {
		*this = {};
		planted = seen.clearance < .05;
		pose = release = seen;
		velocity = planted ? FVector{} : motion;
	}
	void contact( const Footfall& cycle, double age, FVector origin ) {
		velocity = {};
		pose.clearance = 0.;
		const double u = std::max( 0., age - carriedStance ) / cycle.contactFraction;
		const double heel = ( origin - pose.mark ) | forward( pose.yaw );
		const double pitch = -degree * 34. * ease( heel / 42. );
		pose.pitch = FMath::Lerp( release.pitch, pitch, ease( u / .39 ) );
		pose.roll = release.roll * ( 1. - ease( u / .32 ) );
	}
	void advance( const Footfall& cycle, int side, double age, bool catchNow, FVector origin, double yaw,
				  FVector along, FVector speed, double slowing, double turn, double obstacleYaw ) {
		const double left = std::max( 0., 2. - age );
		if ( planted ) {
			const auto path = origin - pose.mark;
			const auto hip = path + forward( yaw + M_PI_2 ) * ( side ? 8.8 : -8.8 );
			const double roll = std::max( 0., hip | forward( pose.yaw ) );
			const double reach = 20. + 23. * roll * roll / std::max( 1., hip.SizeSquared() );
			const bool unloading = ( hip | along ) > 0. && hip.Size2D() >= reach;
			if ( age < cycle.contactFraction && !unloading && !catchNow ) {
				contact( cycle, age, origin );
				return;
			}
			planted = false;
			release = pose;
		}
		if ( !remaining )
			remaining = std::max( .033, left + tick / cycle.stepSeconds );
		const double u = 1. - std::clamp( left / remaining, 0., 1. );
		const double seconds = cycle.stepSeconds * left;
		const auto old = pose;
		if ( !endProgress && seconds > .124 && !catchNow ) {
			// Only a free shoe may turn. Brake its world velocity on a
			// reversal. In particular don't rotate a 40 cm lever in a tick.
			// Lock the release event. A growing stance fraction under a
			// brake cannot put a shoe back on the ground half-way through
			// the swing before the actual landing has happened.
			const double target = first ? .47 + .53 * u : u;
			auto next = sample( cycle, side, target, origin, yaw, forward( yaw ) );
			// An airborne shoe can arrive from the previous gait high on
			// its toe. Unroll the existing heel over the pass. A planted
			// departure, a flat shoe or the next step uses the ordinary arc.
			const double heel = first ? ease( ( -release.pitch / degree - 18. ) / 14. ) *
											ease( release.clearance / .8 ) : 0.;
			const double carry = ease( u / ( .16 + .54 * heel ) );
			const double scale = std::clamp( remaining / 1.22, .33, 1. );
			if ( !first ) {
				const double toe = 1. - ease( target / .26 );
				next.clearance += toe * target * 78. * cycle.Jog;
			}
			// Open the free knee around either toe crossing its lane.
			// Lift over the other boot while carrying forward momentum.
			const auto outside = forward( yaw + M_PI_2 ) * ( side ? 1. : -1. );
			const double across = forward( obstacleYaw ) | outside;
			const double pass = std::pow( std::sin( M_PI * target ), 2. );
			// In a fast turn clear the opposing toe before reaching
			// forward. Keep the high pass across a slow loaded pivot.
			constexpr double start = style.pivotFadeStartPercent / 100.;
			constexpr double span = ( style.pivotFadeEndPercent - style.pivotFadeStartPercent ) / 100.;
			const double crossing = 1. - cycle.Jog * ease( ( target - start ) / span );
			next.clearance += style.pivotLiftCm * ease( ( across - .15 ) / .72 ) * pass * crossing;
			next.clearance *= scale;
			if ( first )
				next.clearance = next.clearance * carry + heel * 12. * u * ( 1. - u );
			const double lead = .039 / ( cycle.stepSeconds * std::max( .4, remaining ) );
			const double facing = yaw + turn * .039;
			auto future =
				sample( cycle, side, std::min( 1., target + lead ), origin, facing, forward( facing ) );
			const double inward = -( forward( pose.yaw ) | outside );
			const double sweep = ease( ( std::max( inward, across ) - .10 ) / .72 );
			future.mark += outside * ( 15. * pass * sweep );
			auto desired = speed + ( future.mark - pose.mark ) * 20.;
			if ( heel > 0. ) {
				// A long raised release is behind the normal passing
				// position. Carry the actual velocity toward a forecast
				// landing, instead of chasing a point already ahead of
				// the knee. Replan until the ordinary catch takes over.
				const double dt = seconds + tick;
				const double step = tick / dt;
				const double coast = slowing > 0. ? std::min( seconds, cycle.speed / slowing ) : seconds;
				const auto centre = origin + along * ( coast * ( cycle.speed - .5 * slowing * coast ) );
				const double facingAtHeel = yaw + turn * ( 1. - std::exp( -5. * seconds ) ) / 5.;
				const double stride = ease( ( cycle.speed - slowing * coast ) / Orra::YardWalkSpeed );
				auto end = sample( cycle, side, 1., centre, facingAtHeel, along * stride ).mark;
				end += outside * ( 15. * pass * sweep );
				const auto guide = velocity * ( ( 1. - step ) * ( 1. - step ) ) +
								   ( end - pose.mark ) * ( step * ( 3. - 2. * step ) / dt );
				desired = FMath::Lerp( desired, guide, heel );
			}
			if ( next.clearance > .055 || release.clearance > .055 )
				velocity += ( desired - velocity ).GetClampedToMaxSize( first ? 56. : 103. );
			else
				velocity = {};
			pose.mark += velocity * tick;
			const double spin = std::remainder( next.yaw + turn * .055 - pose.yaw, 2. * M_PI );
			const double behind = ease( ( std::abs( spin ) - .94 ) / .55 );
			const double limit = 8. + 3. * behind;
			const double change = .54 + .6 * behind;
			const double spinRate = std::clamp( spin * 17., -limit, limit );
			yawRate += std::clamp( spinRate - yawRate, -change, change ) * ease( u / ( .16 - .1 * behind ) );
			pose.yaw += yawRate * tick;
			pose.pitch = FMath::Lerp( release.pitch, next.pitch, carry );
			pose.roll = release.roll * ( 1. - carry );
			pose.clearance = ( 1. - carry ) * release.clearance + next.clearance;
		} else {
			// A braking foot catches a shorter step under the body. Project
			// the loss in forward speed only until the body reaches rest.
			const double speedNow = speed.Size2D();
			const double travel = slowing > 0 ? std::min( seconds, speedNow / slowing ) : seconds;
			const double loss = slowing * travel;
			const auto predicted = origin + along * ( travel * ( speedNow - .5 * loss ) );
			// A wall may have clipped the incoming stride. Keep a bent
			// knee in reserve and replan only while the boot is clear.
			const auto socket = predicted + forward( yaw + M_PI_2 ) * ( side ? 8.8 : -8.8 );
			const bool clipped = pose.clearance > .055 && ( landing.mark - socket ).Size2D() > 30.;
			if ( !endProgress || clipped ) {
				last = pose;
				finish = velocity * ( seconds + tick );
				if ( endProgress ) {
					// The shin is unfolding already. Take only the excess
					// reach out of the catch, retaining its direction.
					auto offset = landing.mark - socket;
					landing.mark = socket + offset.GetClampedToMaxSize( cycle.reach + cycle.width() );
				} else {
					const double lead = ease( ( speedNow - loss ) / Orra::YardWalkSpeed );
					// Forecast heading separately from drift. If the catch
					// would dive across the opposite shin, redirect only the
					// inward component of the remaining reach.
					const double facing = yaw + turn * ( 1. - std::exp( -5. * seconds ) ) / 5.;
					const auto axis = forward( facing );
					const auto out = forward( facing + M_PI_2 ) * ( side ? 1. : -1. );
					const double corner = .35 * ease( -( along | out ) / .5 ) * ease( std::abs( turn ) / 4. );
					const auto line = FMath::Lerp( along, axis * std::max( 0., along | axis ), corner );
					landing = sample( cycle, side, 1., predicted, facing, line * lead );
				}
				endProgress = std::max( .001, left );
				// If the final reach arrives while the command is turning,
				// plant in the current lane. Grip never drags a boot sideways.
				landing.mark = last.mark + ( landing.mark - last.mark ).GetClampedToMaxSize( 116. );
				landing.yaw =
					last.yaw + std::clamp( std::remainder( landing.yaw - last.yaw, 2. * M_PI ), -.94, .94 );
			}
			const double f = 1. - left / ( endProgress + tick / cycle.stepSeconds );
			const double h = ease( f ), a = f * ( 1. - f ) * ( 1. - f );
			pose.mark = FMath::Lerp( last.mark, landing.mark, h ) + finish * a;
			pose.yaw = FMath::Lerp( last.yaw, landing.yaw, h );
			pose.roll = last.roll * ( 1. - h );
			pose.pitch = FMath::Lerp( last.pitch, landing.pitch, h );
			pose.clearance = last.clearance * std::pow( 1. - h, .67 );
			velocity = ( pose.mark - old.mark ) / tick;
		}
		if ( catchNow ) {
			pose = release = landing;
			first = false;
			velocity = finish = {};
			endProgress = remaining = yawRate = carriedStance = 0.;
			planted = true;
		}
	}
};

struct Run {
	RunFoot boot[2];
	int side = 0;
	double through = 0, load = 0, releaseClock = 0;
	bool active = false, fromRest = false;

	float phase() const { return float( M_PI * ( side + through ) - load ); }

	void begin( const Walk& walk, FVector origin, double yaw, FVector wish, const Footfall& cycle,
				float phaseAtStart ) {
		*this = {};
		active = true;
		fromRest = !walk.active();
		const auto direction = local( wish, yaw );
		const double turn = std::remainder( std::atan2( wish.Y, wish.X ) - yaw, 2. * M_PI );
		side = walk.active() ? 1 - walk.moving : int( direction.X < 0. ? turn < 0. : direction.Y < .41 );
		through = walk.active() ? std::clamp( walk.elapsed / walk.duration, 0., .83 ) : .24;
		// Both gaits describe the same departing support. Its clock and
		// observed footprint can differ during an interrupted transfer.
		// Preserve the clock at the join, then let the existing load rate
		// converge to the runner's contact fraction over the next steps.
		load = cycle.loadAngle();
		if ( !fromRest )
			load += std::remainder( M_PI * ( side + through ) - load - phaseAtStart, 2. * M_PI );
		for ( int i = 0; i < 2; i++ ) {
			auto seen = walk.active() ? walk.feet[i] : Footprint::listening( i, origin, yaw );
			boot[i].take( seen, walk.velocity );
			if ( walk.active() && boot[i].planted )
				boot[i].carriedStance = through + double( i != side );
			boot[i].first = i != side;
		}
	}
	void land( const Footfall& cycle, FVector origin, double yaw, FVector along, int lead ) {
		*this = {};
		active = true;
		side = lead;
		load = cycle.loadAngle();
		for ( int i = 0; i < 2; ++i ) {
			const double u = i == lead ? 1. : ( 1. - cycle.contactFraction ) / ( 2. - cycle.contactFraction );
			boot[i].take( RunFoot::sample( cycle, i, u, origin, yaw, along ), along * cycle.speed );
			// The recovering shoe is already part-way through its arc.
			// Carry its release clock through the airborne handoff.
			if ( i != lead )
				boot[i].remaining = 2. - cycle.contactFraction;
		}
	}
	void advance( Footfall cycle, FVector origin, double yaw, FVector velocity, FVector previous,
				  double turn ) {
		const auto along = velocity.GetSafeNormal2D();
		const double slowing = std::max( 0., ( ( previous - velocity ) | along ) / tick );
		// Once both boots have left the ground a deceleration command
		// cannot lengthen the airborne arc already in progress.
		if ( boot[side].planted || !releaseClock )
			releaseClock = cycle.stepSeconds;
		else
			cycle.stepSeconds = std::min( releaseClock, cycle.stepSeconds );
		through += tick / cycle.stepSeconds;

		const double rate = .48 * M_PI * tick / cycle.stepSeconds;
		load += std::clamp( cycle.loadAngle() - load, -rate, rate );
		const bool land = through >= 1.;
		// Both shoes read the same instant, independent of update order.
		const double facing[] = { boot[0].pose.yaw, boot[1].pose.yaw };
		for ( int i = 0; i < 2; ++i ) {
			const bool next = i != side;
			boot[i].advance( cycle, i, through + int( next ), next && land, origin, yaw, along, velocity,
							 slowing, turn, facing[1 - i] );
		}
		if ( land ) {
			side = 1 - side;
			through -= 1.;
		}
	}
};
