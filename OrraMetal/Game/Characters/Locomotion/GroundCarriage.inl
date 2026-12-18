// Motion carried on level ground or stairs. The support plan supplies the
// time and changing direction of the load. No second stride oscillator.
struct GroundCarriage {
	FVector Centre;
	FRotator Pelvis, Sternum, Lumbar, Ribs, look;
	FRotator clavicle[2], humerus[2];
	float flexion[2]{}, hand[2]{};
	float Support, Passing, Turn, Compression;

	// Approximate displacement at mid-support for a symmetric inverted
	// pendulum passing between two prints. This is a centreline target, not
	// a claim about muscle force. The actual feet still constrain the pelvis.
	static double excursion( double seconds, double halfWidth ) {
		constexpr double heightCm = 92.;
		const double omega = sqrt( physics::gravityCm / heightCm );
		return halfWidth * ( 1. - 1. / std::cosh( .5 * seconds * omega ) );
	}
	GroundCarriage( Orra::FPerformance& memory, const Footfall& cycle, const Walk& walk, const Run& run,
					double phase, FVector travel, float fore, float across, float turn, float sink,
					float launch, float fatigue ) {
		const double pace = std::clamp( travel.Size2D(), 0., 1. );
		const double jog = cycle.Jog, fast = cycle.Run;
		const bool stepping = walk.active() && !walk.onRun;
		// Settle the line of support before the opposite shoulder exchanges.
		// During a pivot, closing speed can be zero while the feet are staggered.
		const double beat =
			degree * memory.Facing.TurnTo( float( phase / degree + 8. + 6. * jog ), 63.f, 740.f, tick );
		double split = 0., stagger = 0., lane = 5.25, seconds = .54;
		if ( stepping ) {
			const auto& l = walk.feet[0];
			const auto& r = walk.feet[1];
			const auto a = forward( l.yaw ), b = forward( r.yaw );
			const auto bisector = ( a + b ) / std::sqrt( ( a + b ).SizeSquared() + .125 );
			const auto between = r.mark - l.mark;
			stagger = between | bisector;
			split = ease( ( .92 - ( a | b ) ) / 1.32 );
			const auto acrossPrint = FVector( -bisector.Y, bisector.X, 0. );
			lane = std::clamp( .5 * std::abs( between | acrossPrint ), 4.6, 7.2 );
			seconds = std::clamp( walk.duration, .36, .59 );
		}
		const double crossStep = travel.Y * ease( ( std::abs( travel.Y ) - .07 ) / .70 ) * ( 1. - jog );
		const double oblique = std::abs( crossStep ) + split * ( 1. - std::abs( crossStep ) );
		const double around = split * ( 1. - pace );
		const double path =
			std::clamp( travel.X * ( 1. - .58 * oblique ) + .4 * jog * std::abs( travel.Y ), -1., 1. );
		const double leadFoot = oblique * stagger / std::hypot( stagger, 24. );
		const double bank = turn * ( .32 + .68 * pace );
		// A poised rear boot can already carry load. Bring the preparatory
		// turn in over the real shared support interval as travel begins.
		const double entering =
			stepping && walk.step == Walk::Step::Start
				? 1. - walk.lowered * ( 1. - ease( walk.elapsed / std::max( .08, walk.hold ) ) )
				: 1.;
		const double depart = stepping && walk.step == Walk::Step::Start
								  ? entering * ( 1. - ease( walk.elapsed / walk.duration ) )
								  : 0.;
		const double pushOff =
			run.fromRest && run.boot[1 - run.side].first ? ease( ( 1. - run.through ) / .7 ) : 0.;
		const double prepare = ( walk.moving ? -depart : depart ) + ( run.side ? pushOff : -pushOff );
		const double intend = .66 * fore + .34 * launch;
		const double push = std::max( 0., intend ), catchStep = std::max( 0., -intend );
		const double under = std::cos( beat + .2 + .12 * jog );
		const double crossing = std::sin( beat + .2 + .12 * jog );
		const double balance = under * ( pace + .57 * around );
		const double staggered =
			std::clamp( crossing * path + .45 * under * travel.Y * jog + .93 * leadFoot, -1.22, 1.22 );
		const double load = std::sin( beat + .18 );
		const double down = FMath::Lerp( load * load, 1. - load * load, jog );
		Support = float( balance );
		Passing = float( crossing * pace );
		Turn = float( staggered );
		Compression = float( down * pace );
		// Carry the head forward through each passing step. The pelvis has to
		// clear the supporting leg. The head has no such obligation.
		const double walkShift = excursion( seconds, lane ) + .92;
		const double lateral = FMath::Lerp( walkShift, 1.48 - .41 * fast, jog );
		const double walkYield = 1.9 + 3.2 * down;
		const double raceYield = 4.45 + 4.05 * down + .72 * fast;
		const double yield = pace * FMath::Lerp( walkYield, raceYield, jog ) + 1.95 * around +
							 ( stepping ? entering * 1.36 * ( 1. - pace ) : 0. ) + 2.25 * push + 2.95 * sink +
							 1.78 * std::abs( bank );
		const double rise = run.active ? cycle.air( run.through ) * jog : 0.;
		const double rocker = 2. * load * std::cos( beat + .18 ) * pace;
		const double along = .84 * travel.X + .55 * rocker + 3.66 * push - 4.31 * catchStep - 1.19 * depart;
		const double shift = -lateral * balance + 2.96 * across + 2.54 * bank + 3.8 * prepare * ( 1. - pace );
		Centre = { memory.Translation[0].Step( float( along ), 41.f, tick ),
				   memory.Translation[1].Step( float( shift ), 36.f, tick ),
				   memory.Translation[2].Step( float( rise - yield ), 53.f, tick ) };
		// Turn over the supporting leg. The free hip is still arriving
		// when the leading shoulder opens into the next direction.
		// The sign of the weight transfer selects the balancing arm.
		const double transfer = ( 1. - jog ) * ( pace + ( 1. - pace ) * split );
		const double sweep = transfer * std::sin( beat - .47 );
		const double gather = transfer * std::cos( beat - .31 );
		const double carry = ( 1. - jog ) * ( .65 * bank + .35 * across );
		const double brake = sink + catchStep;
		const double pitch = 2.72 * pace + 9.6 * jog + 4.6 * fast + 10.4 * push + 5.1 * depart + 11.7 * pushOff;
		const double press = 3.2 * ( Compression - .5 * pace ) + 3.8 * sink;
		const double carriage = path * std::sin( beat - .11 ) - .31 * jog * travel.Y * under + leadFoot;
		const double redirect = 5.45 * bank + 2.34 * across + 3.25 * crossStep + 2.2 * carry;
		Pelvis = { -1.44 * pace - 3.55 * jog - 3.4 * launch - 1.23 * rocker - 3.91 * pushOff + 3.65 * catchStep,
				   -( 8.55 + 1.45 * jog ) * staggered - 8.6 * bank - 1.4 * carry,
				   ( 5.9 - 2.37 * jog ) * balance - 2.34 * across };
		Lumbar = { -.83 * press - 3.53 * push + .49 * rocker - 1.26 * oblique,
				   -.89 * staggered + 4.66 * bank + 3. * leadFoot,
				   -.74 * balance + 1.5 * across + 1.74 * bank - .95 * gather };
		Ribs = { .96 * rocker - .61 * press - 1.3 * push,
				 2.52 * carriage + 3.49 * bank + 2.31 * leadFoot + 1.7 * sweep,
				 -.68 * balance + 1.68 * bank - .9 * gather };
		Sternum = { -pitch - .85 * press + .94 * rocker + 4.22 * catchStep,
					( 9.22 + 3.44 * jog ) * carriage + 8.45 * bank + 2.8 * carry,
					redirect + ( .94 + .31 * jog ) * balance };
		look = { -1.41 * brake - 1.06 * launch, 16. * bank + 9.2 * crossStep + 4.5 * carry,
				 -2.33 * bank - .85 * across - 1.47 * crossStep };
		// Use the shoulder to counter the open leg. The elbow softens on
		// receipt, then the wrist trails. A separately loaded arm does not
		// describe the same arc as its partner.
		for ( int i = 0; i < 2; ++i ) {
			const double side = i ? -1. : 1.;
			const auto oppose = [&]( double lag ) {
				return side * ( std::sin( beat + lag ) * path + leadFoot );
			};
			const double shoulder = oppose( .32 + .11 * jog ), elbow = oppose( .05 );
			const double reach = std::max( 0., shoulder ), outside = std::max( 0., side * bank );
			// Carry the bend through receipt. As the pelvis changes course,
			// the outside elbow opens while its opposite forearm gathers.
			// Use the rotation of the incoming shoulder, independent of aim.
			const double opening = std::max( 0., side * carry );
			const double reachAcross = std::max( 0., -side * carry );
			const double bend = transfer * side * std::sin( beat - .39 );
			const double check = fore - memory.ArmFore[i].Step( fore, i ? 11.5f : 8.7f, tick );
			const double drift = across - memory.ArmSide[i].Step( across, i ? 9.3f : 12.1f, tick );
			const double elbowBend = 8.3 + 29. * jog + 10.8 * fast + ( 6.2 + 8.5 * jog + 4.6 * fast ) * elbow +
									 6.7 * push + 3.3 * sink + 4.1 * transfer + 6.2 * bend + 10. * reachAcross;
			clavicle[i] = { 1.14 * reach + 1.77 * outside + 1.35 * sink + 2.2 * opening + 1.48 * bend,
							( 3.85 + .55 * jog ) * side * oppose( .53 ),
							-side * ( 1.32 * reach + 1.79 * outside + 1.56 * opening ) };
			flexion[i] = float( elbowBend );
			hand[i] = float( .74 * oppose( -.31 ) + .52 * side * sweep );
			const double separation = side * ( 3.36 + 2.6 * elbow + 3.7 * jog * reach ) - 5.32 * travel.Y;
			const double swing = ( 21.6 + 13.3 * jog + 5.3 * fast ) * ( i ? .94 : 1. ) * shoulder;
			const double open = 6.3 + 1.2 * jog + 7.1 * sink + 10.5 * outside + 3.82 * std::abs( bank ) +
								4.53 * std::abs( travel.Y ) + 8.76 * std::max( 0., -side * crossStep ) +
								3.49 * std::abs( leadFoot ) + 6.6 * around + ( 2.64 + 2.4 * pace ) * fatigue +
								9.6 * opening + 5.4 * std::max( 0., side * gather );
			humerus[i] = { -6.81 + swing - ( .46 - .17 * jog ) * elbowBend + .82 * pitch - 12.6 * check -
							   3.6 * catchStep + side * 7.3 * bank + 6.8 * reachAcross + 4.4 * bend,
						   separation, side * open - 6.5 * travel.Y + 8.3 * drift };
		}
	}
};
