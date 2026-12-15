// Force enters at the supporting boot, traverses the pelvis and emerges
// through the opposite shoulder. Keep the phase tied to those contacts.
// The existing muscle-driven spinal links integrate the target angles.
struct GroundCarriage {
	FVector Centre;
	FRotator Pelvis, Sternum, Lumbar, Ribs, look;
	FRotator clavicle[2], humerus[2];
	float flexion[2]{}, hand[2]{};
	float Support, Turn, Compression;

	GroundCarriage( Orra::FPerformance& memory, const Footfall& cycle, const Walk& walk, const Run& run,
					double phase, FVector travel, float fore, float across, float turn, float sink,
					float launch, float fatigue ) {
		const double pace = travel.Size2D();
		const double jog = cycle.Jog, fast = cycle.Run;
		// Distribute a handoff through the body. Compensate the steady
		// phase lag of the response without changing the support clock.
		phase = degree * memory.Facing.TurnTo( float( phase / degree + 8.8 + 5.2 * jog ), 63.f, 740.f, tick );
		// Foot progression can continue even as translation crosses
		// zero in a reversal. Measure the stagger in the midline of
		// the two shoes. Either shoulder may lead through the pivot.
		double stagger = 0., split = 0.;
		if ( walk.active() && !walk.onRun ) {
			const auto& left = walk.feet[0];
			const auto& right = walk.feet[1];
			const auto first = forward( left.yaw ), second = forward( right.yaw );
			const auto middle = first + second;
			stagger = ( ( right.mark - left.mark ) | middle ) / std::sqrt( middle.SizeSquared() + .04 );
			split = ease( ( .82 - ( first | second ) ) / 1.28 );
		}
		const double transfer = travel.Y * ( 1. - jog ) * ease( ( std::abs( travel.Y ) - .08 ) / .62 );
		const double opening = std::abs( transfer ) + .77 * split * ( 1. - std::abs( transfer ) );
		const double pivot = split * ( 1. - pace );
		const double twist =
			std::clamp( travel.X * ( 1. - .55 * opening ) + .42 * jog * std::abs( travel.Y ), -1., 1. );
		// A boot length of stagger recruits most of the opposing arm.
		const double span = opening * stagger / std::sqrt( stagger * stagger + 25. * 25. );
		const double bank = turn * ( .38 + .62 * pace );
		const double start =
			!walk.onRun && walk.step == Walk::Step::Start ? 1. - ease( walk.elapsed / walk.duration ) : 0.;
		const double leaving =
			run.fromRest && run.boot[1 - run.side].first ? ease( ( 1. - run.through ) / .71 ) : 0.;
		const double shift = start * ( walk.moving ? -1. : 1. ) + leaving * ( run.side ? 1. : -1. );
		const double tilt = .64 * fore + .36 * launch;
		const double drive = std::max( 0., tilt );
		const double stop = std::max( 0., -tilt );
		// Rise over one leg during a walk. In a run the hip reaches
		// its low point over that leg, then follows the free-flight arc.
		const double lead = .33 + .18 * jog;
		const double weight = std::cos( phase + lead );
		const double pass = std::sin( phase + lead );
		const double ankle = std::sin( phase );
		const double step = .5 - .5 * std::cos( 2. * ( phase + .17 ) );
		const double load = FMath::Lerp( step, 1. - step, jog );
		const double uphill = std::max( 0., std::sin( 2. * phase ) );
		const double swing = 6.85 - 3.72 * jog - 1.2 * fast;
		const double supported = weight * ( pace + .74 * pivot );
		Support = float( supported );
		Turn = float( pass * twist + .48 * weight * travel.Y * jog + .86 * span );
		Compression = float( load * pace );
		const double advance = run.active ? cycle.air( run.through ) : 0.;
		const double beat = run.active ? .5 + .5 * std::cos( 2. * M_PI * run.through ) : .5;
		const double anchor = ( 4.4 + .6 * fast ) * std::pow( beat, 1.3 );
		const double fall = FMath::Lerp( 2.35 + 4.15 * step, 4.5 + anchor, jog );
		const double close = ( 1. - pace ) * ( walk.active() && !walk.onRun );
		const double bend =
			pace * fall + 2.8 * pivot + 1.8 * close + 2.6 * drive + 3.1 * sink + 2.1 * std::abs( bank );
		const double lift = advance * jog;
		const FVector hip(
			1.2 * travel.X + 1.1 * std::sin( 2. * phase + .7 ) * pace + 4.3 * drive - 5.1 * stop - 1.8 * start,
			-swing * supported + 3.4 * across + 2.9 * bank + 6.6 * shift * ( 1. - pace ), -bend + lift );
		Centre = { memory.Translation[0].Step( float( hip.X ), 43.f, tick ),
				   memory.Translation[1].Step( float( hip.Y ), 43.f, tick ),
				   memory.Translation[2].Step( float( hip.Z ), 59.f, tick ) };

		// A dancer can turn through the sternum while the waist still
		// travels on the old diagonal. Carry the line of sight into the
		// turn ahead of the slower chest and the loaded hip.
		const double torsion = twist * std::sin( phase - .10 ) - .35 * jog * travel.Y * weight + span;
		const double lean = 4.8 * pace + 10.2 * jog + 4.3 * fast + 12. * drive + 8.5 * start + 15. * leaving;
		const double yield = 3.8 * ( Compression - .47 * pace ) + 4.5 * sink;
		const double heel = std::sin( 2. * ( phase + .32 ) ) * pace;
		Pelvis = { -1.9 * pace - 4.4 * jog - 3.8 * launch - 3.1 * heel - 4.2 * leaving + 4.7 * stop,
				   -( 15.5 - 3.4 * jog ) * Turn - 11. * bank, ( 9.3 - 3.8 * jog ) * Support - 3.2 * across };
		Lumbar = { -1.55 * yield - 4. * drive + .55 * heel - 2.1 * opening,
				   -2.5 * Turn + 6.2 * bank + 4. * span,
				   ( 3.7 - 1.5 * jog ) * pace * std::cos( phase + .68 ) + 2.1 * across + 2.5 * bank };
		Ribs = { 1.7 * heel - .85 * yield - 1.9 * drive, 3.4 * torsion + 4.5 * bank + 4.2 * span,
				 1.8 * pace * std::cos( phase + .39 ) + 2.2 * bank };
		Sternum = { -lean - yield + .95 * heel + 5.3 * stop, ( 9.5 + 4.9 * jog ) * torsion + 9.5 * bank,
					( 1.5 + 1.8 * jog ) * Support + 5.8 * bank + 3.1 * across + 5.8 * transfer };
		look = { -1.8 * sink - 1.3 * launch - .8 * uphill * pace, 17. * bank + 11. * transfer,
				 -2.7 * bank - 1.2 * across - 2.5 * transfer };

		// Clavicle leads. The forearm closes later, then the hand
		// follows through on the return. Widen the outside arm in a cut.
		for ( int i = 0; i < 2; ++i ) {
			const double side = i ? -1. : 1.;
			const auto arc = [&]( double offset ) {
				const double angle = phase + offset;
				return side * ( std::sin( angle ) * twist + span * ( .89 + .11 * std::cos( angle ) ) );
			};
			const double draw = arc( .38 + .11 * jog );
			const double carry = arc( .04 );
			const double push = std::max( 0., draw );
			const double outer = std::max( 0., side * bank );
			const double counter = arc( .66 );
			const double trail = fore - memory.ArmFore[i].Step( fore, 10.f, tick );
			const double drift = across - memory.ArmSide[i].Step( across, 10.f, tick );
			clavicle[i] = { 2.6 * push + 2.4 * outer + 1.9 * sink, ( 4.1 + 2.1 * jog ) * side * counter,
							-side * ( 2.2 * push + 2.5 * outer ) };
			const double closeElbow = 9. + 30. * jog + 11. * fast;
			const double effort = 8.5 + 7.5 * jog + 5. * fast;
			const double elbow = closeElbow + effort * carry + 7. * drive + 3.7 * sink;
			flexion[i] = float( elbow );
			hand[i] = float( arc( -.34 ) );
			const double cross = side * ( 4.5 + 3.8 * carry + 4.4 * jog * push ) - 6.3 * travel.Y;
			const double move = ( 26.5 + 13. * jog + 5.2 * fast ) * draw;
			const double open = 8. + 1.7 * std::abs( ankle ) * pace + 8.5 * sink + 12. * outer +
								4.2 * std::abs( bank ) + 5. * std::abs( travel.Y ) +
								10. * std::max( 0., -side * transfer ) + 4. * std::abs( span ) + 8. * pivot +
								( 3.5 + 3. * pace ) * fatigue;
			humerus[i] = { -7. + move - ( .48 - .18 * jog ) * elbow + .89 * lean - 16. * trail - 4.5 * stop +
							   side * 8.5 * bank,
						   cross, side * open - 7. * travel.Y + 10. * drift };
		}
	}
};
