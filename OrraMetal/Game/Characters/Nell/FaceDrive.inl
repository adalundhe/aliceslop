// All response state belongs to a single fixed-tick rig. Drive values
// below are dimensionless authored action units. They are neither force
// estimates nor a second effort budget.
struct FaceDrive {
	static const FaceDrive& initial() {
		static const FaceDrive prototype{};
		return prototype;
	}
	graph::Playback<graph::EffortExpression::State> expressionGraph{ &graph::EffortExpression::resource };
	anatomy::HitMotion injury{};
	gesture::ArmResponse response[2]{};
	attention::Response recognition{ resources::VisualResponse::Nell };
	bool localized = false;
	static float unit( float t ) { return std::clamp( t, 0.f, 1.f ); }
	static float ramp( float t, float a, float b ) {
		float u = unit( ( t - a ) / ( b - a ) );
		return u * u * ( 3.f - 2.f * u );
	}
	static float rateOf( float tau ) { return 1.f - std::exp( -tick / tau ); }
	static float lagRate( float& v, float goal, float upRate, float downRate ) {
		if ( goal == v ) {
			if ( goal == 0.f )
				v = 0.f;
			return v;
		}
		v += ( goal - v ) * ( goal > v ? upRate : downRate );
		if ( std::abs( v ) < .00001f && goal == 0.f )
			v = 0.f;
		return v;
	}
	static float lag( float& v, float goal, float up, float down ) {
		if ( goal == v ) {
			if ( goal == 0.f )
				v = 0.f;
			return v;
		}
		float rate = rateOf( goal > v ? up : down );
		v += ( goal - v ) * rate;
		if ( std::abs( v ) < .00001f && goal == 0.f )
			v = 0.f;
		return v;
	}

#include "Game/Characters/Nell/Repose.inl"
#include "Game/Characters/Nell/Fixation.inl"
#include "Game/Characters/Nell/AttentiveBlink.inl"
#include "Game/Characters/Locomotion/Counter.inl"
#include "Game/Characters/Nell/ListeningFace.inl"
#include "Game/Characters/Locomotion/Transfer.inl"
	struct PathRates {
		float driveUp, driveDown, pullUp, pullDown;
		static PathRates make( float rise, float release, float compliance = .011f ) {
			return { rateOf( rise ), rateOf( release ), rateOf( compliance ), rateOf( compliance * 1.32f ) };
		}
	};
	struct Path {
		float drive = 0, pull = 0;
		float step( float request, float rise, float release, float compliance = .011f ) {
			lag( drive, unit( request ), rise, release );
			return lag( pull, drive, compliance, compliance * 1.32f );
		}
		float step( float request, const PathRates& r ) {
			lagRate( drive, unit( request ), r.driveUp, r.driveDown );
			return lagRate( pull, drive, r.pullUp, r.pullDown );
		}
		float step( float request, float rise, float release, float pullUp, float pullDown ) {
			lag( drive, unit( request ), rise, release );
			return lagRate( pull, drive, pullUp, pullDown );
		}
	};
	enum Region {
		MedialFrontalis,
		LateralFrontalis,
		Corrugator,
		LevatorPalpebrae,
		Orbital,
		Palpebral,
		Zygomaticus,
		LevatorLabii,
		Risorius,
		DepressorAnguli,
		Nasalis,
		Masseter,
		Sternomastoid,
		Trapezius,
		Deltoid,
		Brachialis,
		Regions
	};
	enum Centre { Procerus, Mentalis, LabialSphincter, Digastric, Platysma, Intercostal, Abdominal, Centres };
	Path paths[2][Regions]{}, mid[Centres]{};
	// Physical arms and muscle paths are left first. Expression sides
	// follow the face chart, with the free left glove on its second side.
	const auto& physicalArmPaths( int side ) const { return paths[1 - side]; }
	V3 mark{};
	V2 impulse{};
	uint32_t attended = 0, lastBody = 0;
	uint8_t lastSerial = 0;
	bool pressed = false;
	float protect = 0, overhead = 0, hold = 0, sit = 0, shift = 0;
	float brace = 0, receipt = 0, sideLoad = 0, depth = 0;
	float unseen = 2, elapsed = 2, impact = 0;
	float attention = 0, orient = 0, anticipation = 0, accommodation = 0, alarm = 0;
	float pan = 0, tilt = 0, twist = 0, lean = 0, bank = 0, compression = 0, dip = 0;
	float breathing = 0, vent = 0, release = 0, catchBreath = 0, lastLoom = 0;
	V2 look[2]{};
	Orra::FTearFilm tears[2]{};
	uint64_t eyeTick = 0;
	unsigned liveFilm = 0;

	void visit( const auto& add ) const {
		counter.visit( add );
		returned.visit( add );
		for ( auto& v : guardPose )
			if ( v.x || v.v.rate )
				v.visit( add );
		carriage.visit( add );
		transfer.visit( add );
		recognition.visit( add );
		injury.visit( add );
		for ( const auto& arm : response )
			arm.visit( add );
		add( localized );
		for ( float v : { seatHeight.rate, seatX.rate, seatY.rate, thoracic.rate, sway.rate, yield.rate,
						  cervical.rate, nod.rate, curl.rate, roundBack } )
			add( v );
		repose.visit( add );
		fixation.visit( add );
		attentive.visit( add );
		for ( const auto& side : paths )
			for ( auto p : side ) {
				add( p.drive );
				add( p.pull );
			}
		for ( auto p : mid ) {
			add( p.drive );
			add( p.pull );
		}
		for ( int i = 0; i < 3; ++i )
			add( mark[i] );
		for ( int i = 0; i < 2; ++i ) {
			add( impulse[i] );
			add( look[i].x );
			add( look[i].y );
		}
		add( attended );
		add( lastBody );
		add( lastSerial );
		add( pressed );
		for ( auto x : { protect, overhead, hold, sit, shift, brace, receipt, sideLoad, depth } )
			add( x );
		for ( auto v : { unseen, elapsed,	impact, attention, orient,		anticipation, accommodation,
						 alarm,	 pan,		tilt,	twist,	   lean,		bank,		  compression,
						 dip,	 breathing, vent,	release,   catchBreath, lastLoom } )
			add( v );
		add( expressionGraph.state.levels.transitions() );
		expressionGraph.state.levels.visit( [&]( float value ) { add( value ); } );
		add( eyeTick );
		add( liveFilm );
		for ( auto t : tears ) {
			add( t.Fresh );
			add( t.RiseMm );
			add( t.LastTime );
			add( t.Released );
			add( t.Sealed );
		}
	}

	void advance( const Rig& rig, const Perception& cue, const attention::Notice& notice,
				  const Orra::FExertion& effort, float bodyCapacity, const EyeStudy* study, unsigned sample ) {
		static const struct {
			float compUp = rateOf( .038f ), compDown = rateOf( .17f );
			float attnUp = rateOf( .081f ), attnDownNear = rateOf( .92f ), attnDownFar = rateOf( .375f );
			float anticUp = rateOf( .036f ), anticDown = rateOf( .184f );
			float accommUp = rateOf( .28f ), accommDown = rateOf( .21f );
			float alarmUp = rateOf( .029f ), alarmDown = rateOf( .154f );
			float orientUp = rateOf( .036f ), orientDownNear = rateOf( .95f ), orientDownFar = rateOf( .227f );
			float catchUp = rateOf( .052f ), catchDown = rateOf( .179f );
			float releaseUp = rateOf( .086f ), releaseDown = rateOf( .193f );
			PathRates midRates[Centres] = {
				PathRates::make( .052f, .24f ),			PathRates::make( .075f, .152f ),
				PathRates::make( .035f, .104f, .008f ), PathRates::make( .073f, .173f, .015f ),
				PathRates::make( .046f, .207f ),		PathRates::make( .083f, .147f, .017f ),
				PathRates::make( .061f, .174f, .019f ),
			};
			PathRates sideRates[Deltoid] = {
				PathRates::make( .052f, .219f ), PathRates::make( .066f, .201f ),
				PathRates::make( .063f, .192f ), PathRates::make( .033f, .09f, .006f ),
				PathRates::make( .046f, .157f ), PathRates::make( .007f, .027f, .004f ),
				PathRates::make( .07f, .188f ),	 PathRates::make( .059f, .15f ),
				PathRates::make( .052f, .154f ), PathRates::make( .074f, .247f ),
				PathRates::make( .072f, .137f ), PathRates::make( .054f, .16f ),
				PathRates::make( .083f, .2f ),	 PathRates::make( .047f, .182f ),
			};
			float deltoidDownFree = rateOf( .122f ), deltoidDownHeld = rateOf( .102f );
			float deltoidPullUp = rateOf( .015f ), deltoidPullDown = rateOf( .015f * 1.32f );
			float brachPullUp = rateOf( .012f ), brachPullDown = rateOf( .012f * 1.32f );
		} rates;
		const float cosYaw = cosf( rig.yaw ), sinYaw = sinf( rig.yaw );
		const auto localRay = [&]( V3 v ) {
			return V3{ cosYaw * v.x + sinYaw * v.y, cosYaw * v.y - sinYaw * v.x, v.z };
		};
		const bool still = !counter.active() && !action.amount && rig.speed < .5f && !rig.dashing() &&
						   !rig.airborne() && notice.interest == 0 && notice.warning == 0 && cue.contact == 0 &&
						   attention < .018f && impact == 0.f && vent < .22f && injury.tension() < .012f;
		// Low stances and pending transfers still need both hands.
		repose.advance( still && !parrying() && rig.freeStanding(), rig.gearReady() );
		carriage.advance( repose );
		bool entry = notice.interest > 0 && ( notice.subject != attended || unseen > .36f );
		if ( notice.interest > 0 ) {
			attended = notice.subject;
			unseen = 0;
			if ( entry )
				mark = cue.markCm;
			else
				mark += ( cue.markCm - mark ) * ( 1.f - expf( -tick / ( .036f - .019f * notice.loom ) ) );
		} else
			unseen = std::min( 2.f, unseen + tick );

		for ( int side = 0; side < 2; side++ ) {
			const auto& s = injury.side[side];
			response[side].advance( V3{ s.retract.value(), s.carry.value(), s.open.value() },
									side && rig.gearReady() ? 1.f : 0.f );
		}
		bool hit =
			cue.contact > 0 && ( cue.damage.count || cue.target != lastBody || cue.serial != lastSerial );
		if ( hit ) {
			// A paid impulse already moves the trunk about the measured hip.
			// The same caller may also unweight a foot. That is not a second blow.
			localized = cue.damage.count && cue.press <= .02f;
			lastBody = cue.target;
			lastSerial = cue.serial;
			elapsed = 0;
			impact = cue.contact;
			impulse = cue.impulse;
		}
		if ( !cue.contact && !cue.serial )
			lastBody = 0;
		elapsed = std::min( 2.f, elapsed + tick );
		if ( elapsed >= 2.f )
			impact = 0;
		attentive.step( study, sample, repose, still && !parrying(), impact > 0.f || cue.press > 0.f );
		auto vector = localRay( simd_make_float3( impulse, 0.f ) );
		// Breath catches on arrival, the near cheek yields first, and
		// the support recovers before the delayed exhale and refocus.
		float blow = impact * ramp( elapsed, 0, .053f ) * ( 1.f - ramp( elapsed, .062f, .38f ) );
		float shelter = impact * ramp( elapsed, 0, .032f ) * ( 1.f - ramp( elapsed, .103f, .285f ) );
		float restart = impact * ramp( elapsed, .143f, .317f ) * ( 1.f - ramp( elapsed, .384f, 1.21f ) );
		lagRate( compression, cue.press, rates.compUp, rates.compDown );
		lagRate( attention, notice.interest, rates.attnUp,
				 unseen < .19f ? rates.attnDownNear : rates.attnDownFar );
		lagRate( anticipation, notice.loom, rates.anticUp, rates.anticDown );
		lagRate( accommodation, notice.loom, rates.accommUp, rates.accommDown );
		float surprise =
			std::max( { entry ? .74f * notice.interest : 0.f, .96f * ( notice.loom - accommodation ),
						.82f * std::max( 0.f, notice.loom - lastLoom ) } );
		if ( entry )
			alarm = std::max( alarm, surprise );
		lagRate( alarm, surprise, rates.alarmUp, rates.alarmDown );
		lastLoom = notice.loom;
		lagRate( orient, ramp( notice.interest, .02f, .48f ), rates.orientUp,
				 unseen < .12f ? rates.orientDownNear : rates.orientDownFar );
		float effortCue = unit( .66f * effort.Breath + .21f * effort.Oxygen + .13f * effort.Imbalance() );
		vent = ramp( effortCue, .018f, .67f );
		lagRate( catchBreath,
				 unit( .54f * anticipation + .92f * blow + .76f * compression + injury.breathe.value() ),
				 rates.catchUp, rates.catchDown );
		lagRate( release, restart, rates.releaseUp, rates.releaseDown );
		if ( vent > .0001f || attention > .001f || release > .001f ) {
			breathing += ( .244f + .44f * vent + .097f * attention ) * ( 1.f - .83f * catchBreath ) * tick;
			breathing -= floorf( breathing );
		}
		float inspiration = .5f + .5f * sinf( 6.2831853f * breathing );
		float inhale = unit( .65f * repose.breath + vent * ( .32f + .68f * inspiration ) + .38f * alarm );
		float exhale = unit( vent * ( .26f + .74f * ( 1.f - inspiration ) ) * ( 1.f - .9f * catchBreath ) +
							 .73f * release + .78f * repose.sigh );
		float guard = unit( .54f * anticipation + .17f * attention + blow + .78f * compression );
		float line = unit( .64f * attention + .37f * anticipation + .24f * release );
		float resolve =
			unit( .58f * repose.scrutiny + line * ( 1.f - .74f * alarm ) + .56f * compression + .17f * vent );
		float force = unit( .73f * bodyCapacity + .27f * effort.CentralDrive() );
		const ListeningFace listening( repose,
									   .5f * ( look[0] + look[1] ) * fixation.influence * ( 1.f - orient ) );
		float seal = unit( listening.close + .19f * resolve + .97f * shelter + .73f * compression );
		float worry = unit( .68f * repose.unsettled + .51f * alarm + .24f * attention + .32f * restart );

		auto ray = localRay( mark - rig.position ) - V3{ 6.16f, 0, 154.92f };
		float yaw = std::clamp( atan2f( ray.y, ray.x ) / float( degree ), -68.f, 68.f );
		float elevation = std::clamp(
			atan2f( ray.z, std::max( 24.f, simd_length( ray.xy ) ) ) / float( degree ), -32.f, 31.f );
		float reach = orient * ( 1.f - .69f * shelter );
		float side = std::clamp( yaw / 45.f, -1.f, 1.f ) * reach;
		receive( cue, notice, hit, vector, yaw, elevation, reach, guard );
		// Both layers may own weight through a handoff. The graph compiles to
		// straight-line pose arithmetic. Its clocks sleep between state changes.
		using Event = graph::EffortExpression::Event;
		expressionGraph.state.set( Event::resist, parrying() ? 1.f : 0.f );
		expressionGraph.state.set( Event::carry, ( action.amount > 0.f || counter.sag > 0.f ) ? 1.f : 0.f );
		if ( expressionGraph.state.moving() )
			expressionGraph.state.advance( tick );
		const auto pose = graph::EffortExpression::evaluate( { resolve, seal, worry, exhale, counter.gather,
															   counter.answer, counter.fold, counter.sag,
															   counter.settle, action.grip, action.amount },
															 expressionGraph.state );
		resolve = pose.resolve;
		seal = pose.seal;
		worry = pose.worry;
		exhale = pose.exhale;
		mid[Procerus].step( .56f * resolve + .68f * shelter, rates.midRates[Procerus] );
		mid[Mentalis].step( .74f * seal + .18f * worry, rates.midRates[Mentalis] );
		mid[LabialSphincter].step( seal, rates.midRates[LabialSphincter] );
		mid[Digastric].step( ( listening.part + .57f * alarm + .38f * exhale + .21f * release ) *
								 ( 1.f - seal ),
							 rates.midRates[Digastric] );
		mid[Platysma].step( .39f * guard + .36f * exhale + .41f * blow, rates.midRates[Platysma] );
		mid[Intercostal].step( inhale + .13f * attention, rates.midRates[Intercostal] );
		mid[Abdominal].step( .41f * exhale + .72f * guard, rates.midRates[Abdominal] );
		for ( int i = 0; i < 2; ++i ) {
			auto& p = paths[i];
			float sign = i ? -1.f : 1.f;
			float lead = sign * side;
			float close = unit( -sign * vector.y * impact );
			float bearing = 1.f + .19f * lead;
			const float sided = sign * repose.side;
			const auto& acting = listening.side[i];
			const float checking = repose.scrutiny * ( 1.f + .24f * sided );
			const float wince = injury.side[1 - i].wince.value();
			float clamp = unit( ( 1.12f + close * .19f ) * shelter + .82f * compression + .68f * wince );
			float blink = ramp( elapsed, .002f + ( i ? .004f : 0.f ), .032f + ( i ? .005f : 0.f ) ) *
						  ( 1.f - ramp( elapsed, .093f + .034f * close, .204f + .05f * close ) );
			float closure = std::max( { impact > 0 ? blink : 0.f, .74f * compression, attentive.drive( i ) } );
			p[MedialFrontalis].step( ( .37f - .13f * sided ) * repose.unsettled +
										 ( .89f * alarm + .29f * worry + .31f * restart ) * bearing,
									 rates.sideRates[MedialFrontalis] );
			p[LateralFrontalis].step( ( .58f + .23f * sided ) * repose.flinch +
										  ( .83f * alarm + .12f * attention + .17f * inhale ) * bearing,
									  rates.sideRates[LateralFrontalis] );
			p[Corrugator].step( .21f * checking + .19f * repose.unsettled +
									.77f * resolve * ( 1.f - .13f * lead ) + .54f * clamp,
								rates.sideRates[Corrugator] );
			p[LevatorPalpebrae].step( ( .53f * repose.flinch + .83f * alarm + .4f * worry + .15f * restart ) *
										  ( 1.f - closure ),
									  rates.sideRates[LevatorPalpebrae] );
			p[Orbital].step( acting.narrow + .24f * checking + .28f * resolve + .32f * guard + .72f * clamp,
							 rates.sideRates[Orbital] );
			p[Palpebral].step( closure, rates.sideRates[Palpebral] );
			p[Zygomaticus].step( acting.cheek + .28f * checking + .17f * resolve + .66f * clamp,
								 rates.sideRates[Zygomaticus] );
			p[LevatorLabii].step(
				( acting.lift + .13f * checking + .33f * alarm + .51f * blow + .28f * vent + .43f * wince ) *
					bearing,
				rates.sideRates[LevatorLabii] );
			p[Risorius].step( acting.stretch + .32f * alarm + .41f * guard + .23f * close * shelter +
								  .38f * wince,
							  rates.sideRates[Risorius] );
			p[DepressorAnguli].step( acting.lower + .23f * worry + .26f * resolve + .62f * clamp,
									 rates.sideRates[DepressorAnguli] );
			p[Nasalis].step( .71f * inhale + .26f * guard + .18f * exhale + .31f * wince,
							 rates.sideRates[Nasalis] );
			p[Masseter].step( .85f * seal + .19f * resolve + .14f * guard + .39f * wince,
							  rates.sideRates[Masseter] );
			p[Sternomastoid].step( ( std::max( 0.f, -sign * repose.yaw / 62.f ) +
									 .36f * std::max( -lead, 0.f ) + .64f * guard + .23f * inhale ) *
									   force,
								   rates.sideRates[Sternomastoid] );
			float uneven = unit( .51f - .32f * sideLoad * sign + .23f * lead );
			// The counter supplies its own rise. Keep the passive and deliberate
			// drives separate until each has been scaled in its own frame.
			const float passive =
				unit( .085f * protect + .75f * brace + .55f * receipt + .35f * depth + .48f * compression );
			const float deliberate = unit( counter.gather + .37f * counter.extension + .17f * counter.sag );
			const bool free = i != 0;
			// A wrist already being placed by the geometric task should not
			// receive the same demand twice. Preserve the reacting shoulder.
			const float assigned = std::max( action.armWeight( 1 - i ), free ? supportArm.cuff : 0.f );
			const auto stance = graph::ArmReadiness::evaluate(
				{ attention, protect, overhead, lead, deliberate, std::max( receipt, clamp ),
				  std::max( depth, compression ), passive, assigned } );
			p[Trapezius].step(
				( .19f * alarm + .63f * stance.shoulder + .54f * clamp + .21f * uneven * brace ) * force,
				rates.sideRates[Trapezius] );
			// The free glove arrives first. The opposite shoulder decelerates
			// under the cuff and lets go before the upper hand comes down.
			const float cover = stance.arm;
			float gather = free ? 1.23f * cover + .23f * brace * uneven * stance.amplitude
								: .61f * cover + .28f * receipt + .11f * brace * uneven * stance.amplitude;
			float hinge = free ? 1.27f * cover + .30f * clamp : .60f * cover + .16f * receipt + .24f * clamp;
			const float deltoidReq = unit( ( .041f * attention + gather ) * force );
			if ( deltoidReq > p[Deltoid].drive )
				lag( p[Deltoid].drive, deltoidReq, ( free ? .064f : .094f ) - .023f * uneven, 1.f );
			else
				lagRate( p[Deltoid].drive, deltoidReq, 0.f,
						 free ? rates.deltoidDownFree : rates.deltoidDownHeld );
			lagRate( p[Deltoid].pull, p[Deltoid].drive, rates.deltoidPullUp, rates.deltoidPullDown );
			p[Brachialis].step( ( .052f * line + hinge ) * force, ( free ? .050f : .079f ) - .016f * uneven,
								( free ? .121f : .094f ) + .047f * uneven, rates.brachPullUp,
								rates.brachPullDown );
		}
	}
#include "Game/Characters/Locomotion/Brace.inl"

	static float gap( const V4 ( &line )[41], float y ) {
		int k = 1;
		while ( k < 40 && line[k].y < y )
			++k;
		auto a = line[k - 1], b = line[k];
		return a.z + ( b.z - a.z ) * unit( ( y - a.y ) / ( b.y - a.y ) );
	}

	void prime( const EyeStudy& study, unsigned key ) {
		// Cover the preceding 1.05 s film transient across the loop.
		for ( int i = 0; i < 132; ++i ) {
			const auto& frame = study.baseline[( key + ListeningTicks - 131 + i ) % ListeningTicks];
			for ( int s = 0; s < 2; ++s )
				tears[s].Step( i / 120., frame.film[s].z, i == 0 );
		}
		eyeTick = 132;
	}

	float turnRoom() const {
		// Alarm can be assigned immediately on acquisition. Reserve
		// that quick correction for the eyes. Let the neck trail them.
		const float divert = attention * ( .48f + .52f * attention );
		return 1.f - ramp( std::max( divert, accommodation ), .02f, .96f );
	}
	float focusRoom() const {
		return 1.f - ramp( std::max( { orient, anticipation, brace, alarm } ), .02f, .82f );
	}
	void sights( Rig& rig, const EyeStudy* study, unsigned sample, const City& city, const Cast& cast,
				 const Registry& world, VisualIntent goal = {} ) {
		auto& pose = rig.face;
		pose = {};
		auto& eye = rig.eyes;
		if ( study )
			eye = study->baseline[sample];
		float weight = 0;
		auto set = [&]( int k, float v ) {
			pose.channel[k / 4][k % 4] = v;
			weight = std::max( weight, std::abs( v ) );
		};
		float close = mid[LabialSphincter].pull;
		float jaw = mid[Digastric].pull * ( 1.f - .79f * close );
		float jawLock = .5f * ( paths[0][Masseter].pull + paths[1][Masseter].pull );
		float round = .22f * repose.sigh + .23f * release + .083f * vent;
		float seam = unit( .78f * close + .18f * jawLock );
		float breath = mid[Intercostal].pull;
		// No speech generator. Separate inhalation, dry compression
		// and the first puff of the exhale, retaining quiet lip detail.
		set( 1, ( .34f * jaw + .12f * breath ) * ( 1.f - seam ) );
		set( 2, seam );
		set( 14, .69f * close + .22f * jawLock );
		set( 23, round * ( 1.f - close ) );
		set( 24, .31f * jaw * ( 1.f - seam ) );
		set( 25, .085f * jawLock * ( 1.f - seam ) );
		set( 26, .098f * vent * ( 1.f - seam ) );
		set( 33, sinf( jaw * .095f ) / .095f );
		set( 34, ( cosf( jaw * .095f ) - 1.f ) / .0045f );
		set( 35, .93f * close );
		set( 50, mid[Mentalis].pull );
		set( 55, mid[Platysma].pull );
		auto head = rig.bones[2];
		const M4 headT = simd_transpose( head );
		const V3 headPos = head.columns[3].xyz;
		auto d = mark - rig.position;
		float c = cosf( rig.yaw ), s = sinf( rig.yaw );
		V3 target = { c * d.x + s * d.y, c * d.y - s * d.x, d.z };
		float pursuit = 0;
		const auto idle = fixation.step( rig, repose, city, cast, pursuit );
		auto inverse = [&]( V3 p ) { return simd_mul( headT, simd_make_float4( p - headPos, 0.f ) ).xyz; };
		V3 centre = { 6.15764f, 0, 154.921f };
		auto viewPoint = [&]( V3 p ) {
			V3 ray = inverse( p ) - centre;
			return centre + ray * std::max( 1.f, 48.f / std::max( 1.f, simd_length( ray ) ) );
		};
		const V3 point = viewPoint( target ), quietPoint = viewPoint( idle );
		const float task = unit( goal.influence ) * focusRoom();
		const float quietWeight = fixation.influence * ( 1.f - task );
		const float voluntary = quietWeight + task;
		V3 guide = quietPoint;
		if ( task > 0 ) {
			// A low or passing object may be past the orbital field.
			// Glance toward its side without aiming behind the head.
			auto local = inverse( goal.pointCm ) - centre;
			local.x = std::max( 38.f, float( local.x ) );
			const auto d = Fixation::field( local, 0.f );
			guide = centre + d * std::max( 1.f, 48.f / simd_length( d ) );
			pursuit *= 1.f - task;
		}
		float gather = 0;
		for ( int i = 0; i < 2; ++i ) {
			const auto& p = paths[i];
			float side = i ? -1.f : 1.f;
			float pressure = p[Orbital].pull;
			float seal = p[Palpebral].pull;
			V3 pupil = centre + V3{ 0, side * 3.04519f, -side * .015f };
			const auto [follow, quiet, tracking] =
				graph::GazeBlend::evaluate( { seal, orient, voluntary, pursuit } );
			auto angles = []( V3 direction ) {
				return V2{ atan2f( direction.y, direction.x ),
						   atan2f( direction.z, std::max( 1.f, simd_length( direction.xy ) ) ) };
			};
			V2 rest = angles( quietPoint - pupil );
			if ( task > 0 )
				rest += ( angles( guide - pupil ) - rest ) * ( task / voluntary );
			V2 aim = angles( point - pupil ) * follow + rest * quiet;
			float aimH = std::clamp( float( aim.x ), -Fixation::across, Fixation::across );
			float aimV = std::clamp( float( aim.y ), -Fixation::below, Fixation::above );
			float h = look[i].x, v = look[i].y;
			float time = .022f + .0017f * ( i == 1 );
			// Smooth pursuit of a detail on her own rising hand is
			// coupled more closely than a fresh search or eye dart.
			const float yawTime = time * tracking, pitchTime = ( time + .008f ) * tracking;
			lag( h, aimH, yawTime, yawTime );
			lag( v, aimV, pitchTime, pitchTime );
			// A sudden switch from a near visual task to a lateral
			// mark must not teleport the pupil. Keep the small pursuit
			// response and bound the total angular step in both axes.
			const V2 delta = V2{ h, v } - look[i];
			constexpr float limit = 9.2f * tick;
			// Quiet tracking must pass unaltered. Above the knee, the
			// new increment joins with unit slope and tends to the
			// same bounded saccade speed in every direction.
			constexpr float knee = .72f * limit;
			const float length2 = simd_length_squared( delta );
			if ( length2 > knee * knee ) {
				const float distance = std::sqrt( length2 );
				const float width = limit - knee;
				const float rate = knee + width * ( distance - knee ) / ( distance - knee + width );
				const auto directed = look[i] + delta * ( rate / distance );
				h = directed.x;
				v = directed.y;
			}
			look[i] = { h, v };
			float source = study ? ramp( eye.film[i].z, 1.45f, 8.3f ) : 1.f;
			float widen = source * ( 1.f - seal ) * p[LevatorPalpebrae].pull;
			float aperture = unit( seal + .165f * pressure * ( 1.f - seal ) );
			// Vertical pursuit and closure have separate drivers. A low
			// fixation relaxes the levator and draws the lower margin
			// down. Keep the asymmetric mass of the independent blink.
			// Measured central strokes from nell_blink.ellipse in mm.
			constexpr float upperMm = 5.58f + 2.14f, lowerMm = 4.64f - 2.14f;
			const float open = source * ( 1.f - seal );
			const float down = std::max( 0.f, -sinf( v ) );
			const float rise = std::max( 0.f, sinf( v ) );
			const float top = aperture + open * ( ( 14.1f * down - 6.f * rise ) / upperMm - .132f * widen );
			const float bottom = unit( seal + .45f * pressure * ( 1.f - seal ) ) -
								 open * ( 5.4f * down - 1.6f * rise ) / lowerMm;
			const float arc = unit( top );
			const float bend = 4.f * arc * ( 1.f - arc );
			float arch = p[LateralFrontalis].pull;
			float knit = unit( p[Corrugator].pull + .19f * mid[Procerus].pull );
			gather += .5f * knit;
			int k = i ? 3 : 8;
			set( k, .18f * p[DepressorAnguli].pull + .22f * p[Risorius].pull );
			set( k + 1, .82f * knit );
			set( k + 2, .71f * arch + .27f * p[MedialFrontalis].pull );
			set( k + 3, .76f * pressure + .17f * seal );
			set( k + 4, .48f * p[Zygomaticus].pull + .38f * p[DepressorAnguli].pull + .11f * close );
			k = i ? 15 : 19;
			set( k, top );
			set( k + 1, bottom );
			set( k + 2, bend );
			// The tarsus slides down with the descending globe. A
			// protective blink rolls the shafts much further forward.
			const float roll = top - open * ( 1.70f * down - .42f * rise );
			const float sweep = unit( roll );
			set( k + 3, 4.f * sweep * ( 1.f - sweep ) );
			set( 56 + 2 * i, roll - top );
			set( 57 + 2 * i, open * ( 1.22f * down - .48f * rise ) );
			set( i ? 27 : 28, .56f * p[Risorius].pull );
			set( i ? 29 : 30, .42f * p[LevatorLabii].pull * ( 1.f - seam ) );
			set( i ? 31 : 32, -std::clamp( h / .225f, -1.f, 1.f ) * ( 1.f - aperture ) * source );
			set( 36 + i, .96f * arch - .16f * pressure );
			set( 38 + i, .86f * knit );
			set( 40 + i, .78f * p[Zygomaticus].pull + .17f * seal );
			set( 42 + i, .18f * p[Zygomaticus].pull );
			set( 44 + i, p[Nasalis].pull );
			set( 46 + i, .88f * p[MedialFrontalis].pull );
			set( 48 + i, .87f * p[DepressorAnguli].pull );
			set( 51 + i, p[Sternomastoid].pull );
			set( 53 + i, .56f * p[LevatorLabii].pull );
			pose.gate[i + 1] = aperture;
			pose.stress[2 - i] = unit( .86f * pressure + .38f * seal );
			if ( study && ( follow > 0 || h != 0 || v != 0 || seal > 0 ) ) {
				auto axis = eye.axis[i].xyz;
				float mix = unit( follow + quiet );
				float across = h + atan2f( axis.y, axis.x ) * ( 1.f - mix );
				float up = v + asinf( std::clamp( float( axis.z ), -1.f, 1.f ) ) * ( 1.f - mix ) - .035f * seal;
				V3 desired = { cosf( up ) * cosf( across ), cosf( up ) * sinf( across ), sinf( up ) };
				auto q = simd_quaternion( axis, desired );
				pose.globe[i] = q.vector;
				eye.axis[i] = simd_make_float4( desired, 0.f );
				for ( auto& column : eye.rotation[i] )
					column = simd_make_float4( simd_act( q, column.xyz ), 0.f );
			} else
				pose.globe[i] = { 0, 0, 0, 1 };
		}
		if ( study )
			pose = resolveFacialContact( world, world.resolve( impact::nell ), study->lips, pose, sample );
		pose.stress.x = gather;
		pose.stress.w = unit( .65f * close + .33f * jawLock + .44f * jaw + .25f * release );
		pose.gate.w = orient;
		pose.gate.x = std::max( weight, orient ) > .00003f ? 1.f : 0.f;
		if ( !pose.gate.x )
			pose = {};
		if ( !study )
			return;
		if ( pose.gate.x ) {
			liveFilm = 132;
			const float key = listeningKey( sample );
			for ( int rim = 0; rim < 4; ++rim )
				for ( int group = 0; group < 41; ++group ) {
					V3 midPoint{};
					float upper = 0;
					for ( int j = 0; j < 6; ++j ) {
						auto& r = study->rim[( rim * 41 + group ) * 6 + j];
						auto quiet = quietDelta( key, [&]( int t ) { return r.take[t]; } );
						V3 ignored{};
						auto pos =
							flexSite( pose, r.range, study->controls.data(), r.bind, quiet, false, ignored );
						midPoint += pos;
						upper = std::max( upper, float( pos.z ) );
					}
					midPoint /= 6.f;
					auto& line = eye.line[rim];
					midPoint.y = std::max( std::abs( midPoint.y ), group ? line[group - 1].y + .0001f : 0.f );
					line[group] = simd_make_float4( midPoint, upper - midPoint.z );
				}
		}
		for ( int i = 0; i < 2; ++i ) {
			auto& f = eye.film[i];
			if ( pose.gate.x ) {
				float y = std::abs( ( i ? -3.04519f : 3.04519f ) + 1.62f * eye.axis[i].y );
				f.z = 10.f * ( gap( eye.line[2 * i + 1], y ) - gap( eye.line[2 * i], y ) );
			}
			auto& film = tears[i];
			film.Step( eyeTick / 120., f.z, false );
			if ( liveFilm ) {
				f.x = float( film.Fresh );
				f.y = float( film.RiseMm );
			}
		}
		if ( liveFilm )
			--liveFilm;
		++eyeTick;
	}
};
