
// Local clock and ownership for one accepted transfer. Timed support edges
// drive the sound and loading journal. A render sample never advances it.
#include "Game/Characters/Locomotion/RollSurface.inl"
#include "Game/Characters/Locomotion/RollPressure.inl"
struct Escape {
	RollSurface surface{};
	RollPressure pressure{};
	void observe( const Rig& rig, const City& city ) {
		if ( surface.age == age )
			return;
		RollPressure::Frame frame{};
		frame.age = age;
		frame.root = rig.position.xy;
		auto report = [&]( unsigned id, const M4& bone, V2 centre, const auto& touch, float c, float s,
						   float radius ) {
			const float floor = touch.height, gap = touch.gap();
			if ( !( gap >= -.04f && gap <= .85f ) )
				return;
			auto& a = frame.site[id];
			frame.mask |= uint8_t( 1u << id );
			a.centre = centre;
			a.floor = floor;
			a.share = std::max( .001f, .85f - gap );
			for ( int j = 0; j < 3; ++j ) {
				const auto col = bone.columns[j];
				a.along[j] = col.x * c - col.y * s;
				a.across[j] = col.y * c + col.x * s;
				a.down[j] = -radius * col.z;
			}
		};
		auto next = RollSurface::measure( rig, city, age, floorZ, report );
		next.compare( surface );
		surface = next;
		pressure.observe( frame, tick );
	}
	player::FloorRelease release{};
	player::PathChoice path{ &resources::LowTravel::Skip };
	graph::FloorTransfer::Outputs shape{};
	V3 origin{};
	V2 planned{}, residueCm{}, landing{};
	V3 slipCmps{};
	float floorZ = 0, peakSupportN = 0, workJ = 0, launchCmps = 0, vz = 0;
	// Keep the pressed edge and its intended world direction during
	// an unsupported stride. No guide path or effort is committed in air.
	struct Catch {
		ActionKey edge = ActionKey::Count;
		V2 axis{};
		bool collecting = false;
		float alongLimit = 0;
		bool pending() const { return edge != ActionKey::Count; }
	} request;
	// The wrist is a moving link. Its support is one point on the glove
	// material in the same ground frame used by the treads. The projection
	// anticipates with achieved velocity until load begins, then freezes.
	V2 anchor{};
	bool anchored = false;
	static constexpr float halfHold = .023f;
	float palmPhase( float yaw ) const {
		const V2 forward{ cosf( yaw ), sinf( yaw ) };
		return simd_dot( path.state.axis, forward ) < 0.f ? .548f : .357f;
	}
	void address( V3 point, V2 cmps, float yaw ) {
		if ( !roll() || anchored )
			return;
		const float left = palmPhase( yaw ) - fraction();
		const float seconds = std::clamp( left * path.state.intervals * tick, 0.f, .14f );
		anchor = point.xy - origin.xy + cmps * seconds;
		anchored = left <= halfHold;
	}

	// Per-transfer reservation. Reading a pose does not advance this state.
	// Propagate only the unsatisfied part of the current physical request.
	// The destination belongs to the world once the first boot buys it.
	V2 receipt{};
	bool addressed = false;
	void receiveAt( const Registry& world, const City& city, const Cast& cast,
					const physics::SupportRequest& from, const physics::SupportTravel& actual ) {
		const float begin = roll() ? .928f : .12f;
		const auto& plan = path.state;
		const V2 here = actual.reachedCm.xy - origin.xy;
		landing = here + plan.axis * ( plan.length * ( 1.f - shape.move ) );
		if ( shape.lead < begin )
			return;
		const bool struck = simd_length_squared( from.deltaCmps ) > 0.f;
		if ( !addressed || struck ) {
			// A single short prediction on the approach, or on a fresh
			// external impulse. No action, effort, journal, or state writes
			// for the projected intervals. Reuse the actual support component.
			auto q = from;
			q.deltaCmps = {};
			q.launchCmps = 0.f;
			auto run = actual;
			auto future = release;
			const auto actor = world.resolve( impact::nell );
			for ( unsigned i = age + 1; i <= plan.intervals; ++i ) {
				const float u = future.phase( i, plan.intervals );
				const auto s = graph::FloorTransfer::evaluate( { u, plan.rolling } );
				// Until the first real plant the shoes cannot pull us towards
				// a mark. Forecast with the same velocity and load as live travel.
				const auto move = future.request( i, s, run.velocityCmps.xy );
				q.desiredDeltaCm = simd_make_float3( move / float( SimulationHz ), 0.f );
				q.supportMask = 0;
				q.fromCm = run.reachedCm;
				q.velocityCmps = run.velocityCmps;
				q.slipCmps = run.slipCmps;
				q.residueCm = run.residueCm;
				q.snow = std::clamp( city.climate( q.fromCm ).snowCover, 0.f, 1.f );
				q.load = player::transferLoad( s );
				// The first received tread restores the support budget.

				if ( s.lead >= 1.f )
					q.supportMask = s.trail >= 1.f ? 3 : uint8_t( 1u << receiver );
				run = physics::resolveSupport( world, actor, q, city, cast );
				if ( s.move >= 1.f && run.supported && simd_length_squared( run.velocityCmps ) == 0.f )
					break;
			}
			receipt = run.reachedCm.xy - origin.xy;
			addressed = true;
		}
		const float mix = float( ease( ( shape.lead - begin ) / ( ( roll() ? 1.f : .52f ) - begin ) ) );
		landing += ( receipt - landing ) * mix;
	}

	uint8_t departing = 3;
	uint8_t bearing = 3;
	bool supported = true;
	unsigned age = 0;
	// The leg free in the incoming stride may be the one
	// folding behind the new reaching foot.
	int lead = 0, receiver = 0;
	M4 entry[18]{};
	bool active() const { return path.state.valid(); }
	bool roll() const { return path.state.rolling; }
	ActionKey key() const { return roll() ? ActionKey::Roll : ActionKey::Step; }
	float fraction() const { return active() ? release.phase( age, path.state.intervals ) : 0.f; }
	float exchange() const {
		if ( lead == receiver || age <= release.lift || release.land <= release.lift )
			return 0.f;
		const float u = float( age - release.lift ) / float( release.land - release.lift );
		// Complete the change before either shoe starts loading.
		return FMath::SmoothStep( 0.f, .69f, u );
	}
	float swing( int side ) const {
		const float early = side == lead ? shape.lead : shape.trail;
		const float late = side == receiver ? shape.lead : shape.trail;
		return std::lerp( early, late, exchange() );
	}
	uint8_t grounded() const {
		unsigned mask = 0;
		for ( int i = 0; i < 2; i++ )
			if ( ( ( departing & ( 1u << i ) ) && swing( i ) <= 0.f ) || swing( i ) >= 1.f )
				mask |= 1u << i;
		return uint8_t( mask );
	}
	bool airborne() const { return active() && !supported; }
	uint8_t purchase() const {
		const auto feet = grounded();
		return roll() ? uint8_t( feet | surface.request( age ) ) : feet;
	}
	float takeoff() const {
		if ( roll() )
			return 0;
		const unsigned free = release.land > release.lift ? release.land - release.lift : 0;
		return free ? .5f * physics::gravityCmS2 * tick * ( free + .875f ) : 0.f;
	}
	void visit( const auto& add ) const {
		add( request.pending() );
		if ( request.pending() ) {
			add( unsigned( request.edge ) );
			add( request.axis.x );
			add( request.axis.y );
			add( request.collecting );
			add( request.alongLimit );
		}
		add( active() );
		if ( !active() )
			return;
		add( roll() );
		if ( roll() ) {
			surface.visit( add );
			pressure.visit( add );
		}
		release.visit( add );
		add( age );
		add( lead );
		add( receiver );
		add( departing );
		add( path.state.intervals );
		add( path.state.length );
		for ( float f : { origin.x,
						  origin.y,
						  origin.z,
						  path.state.axis.x,
						  path.state.axis.y,
						  path.state.departure.x,
						  path.state.departure.y,
						  planned.x,
						  planned.y,
						  residueCm.x,
						  residueCm.y,
						  landing.x,
						  landing.y,
						  slipCmps.x,
						  slipCmps.y,
						  slipCmps.z,
						  floorZ,
						  peakSupportN,
						  workJ,
						  launchCmps,
						  vz } )
			add( f );
		add( anchor.x );
		add( anchor.y );
		add( anchored );
		add( addressed );
		if ( addressed ) {
			add( receipt.x );
			add( receipt.y );
		}
		add( bearing );
		add( supported );
		for ( const auto& m : entry )
			for ( const auto& c : m.columns )
				for ( unsigned i = 0; i < 4; i++ )
					add( c[i] );
	}
} escape;
void admitEscape( Rig& rig, V2 wish, PlayerIntent input, const City& city, const Cast& cast, Registry* entities,
				  bool blocked, bool parry, FVector before ) {
	auto& request = escape.request;
	if ( escape.active() || ( !request.pending() && !combat::evasionEdge( input ) ) )
		return;
	// A fresh explicit action supersedes a buffered stride. A held
	// direction on its own cannot replace the requested direction.
	if ( request.pending() && ( input.pressed || blocked || parry || gear.busy() ) ) {
		request = {};
		if ( !combat::evasionEdge( input ) )
			return;
	}
	if ( request.pending() ) {
		input.pressed = PlayerIntent::bit( request.edge );
		wish = request.axis;
	}
	Registry& world = performance( entities );
	auto path = [&]( int i ) { return PathCapacity( i ); };
	const auto& move = expression.counter;
	const bool ready = !blocked && !lift.active && !burstTicks && !jump.active() && !traversal.engaged() &&
					   !traversal.waitingForFoot() && traversal.low < .02f && !walk.onRun &&
					   !expression.transfer.active() && !health.wounds.depleted() &&
					   !input.tap( ActionKey::Crouch );
	const combat::EvasionGate gate{
		ready,
		Nell.Grounded,
		!blocked && !gear.busy(),
		parry,
		move.active() || move.queued != combat::Command::None,
		combat::bilateral( path, OrraMuscle::Vastus, OrraMuscle::GluteMax, OrraMuscle::Calf ),
		coreReserve(),
		combat::bilateral( path, OrraMuscle::Biceps, OrraMuscle::Deltoid, OrraMuscle::Forearm ) };
	uint8_t contact = 3;
	if ( stride.active ) {
		contact = uint8_t( stride.boot[0].planted | ( unsigned( stride.boot[1].planted ) << 1 ) );
		if ( !contact ) {
			if ( !ready || !gate.gearReady || parry || gate.combatBusy || input.tap( ActionKey::GuardLeft ) ||
				 input.tap( ActionKey::GuardRight ) || input.tap( ActionKey::Traverse ) ||
				 input.tap( ActionKey::Stow ) ) {
				request = {};
			} else if ( !request.pending() ) {
				request.edge = input.tap( ActionKey::Step ) ? ActionKey::Step : ActionKey::Roll;
				const V2 ahead{ cosf( rig.yaw ), sinf( rig.yaw ) };
				request.axis = simd_length_squared( wish ) > .0064f ? simd_normalize( wish )
							   : request.edge == ActionKey::Step	? -ahead
																	: ahead;
				if ( request.edge == ActionKey::Step ) {
					// In flight only the nominal stride is known. Recruit for
					// the next support without admitting a step, charging it or
					// predicting a foothold. Contact replaces this estimate.
					const auto actor = world.resolve( impact::nell );
					const auto* footing = world.get<player::Footing>( actor );
					const auto* action = world.get<combat::Footwork>( actor );
					const auto* plan = action ? resources::CombatEvasion::find( action->step ) : nullptr;
					if ( !footing || !footing->step || !footing->step->uuid || !plan || plan->data.roll ||
						 !combat::validEvasion( plan->data ) || !( footing->step->data.strideCm > 0.f ) )
						throw std::logic_error( "No step profile for support preparation" );
					request.alongLimit = footing->step->data.strideCm * SimulationHz / plan->data.duration;
				}
			}
			return;
		}
	} else if ( walk.active() && walk.feet[walk.moving].clearance > .002 ) {
		contact = uint8_t( 1u << ( 1 - walk.moving ) );
	}
	request = {};
	const auto choice = combat::evade( input, gate, Effort, &world );
	if ( !choice.accepted() )
		return;
	const bool roll = choice.style == combat::EvasionStyle::Roll;
	const V2 facing{ cosf( rig.yaw ), sinf( rig.yaw ) }, side{ -facing.y, facing.x };
	V2 axis = simd_length_squared( wish ) > .0064f ? simd_normalize( wish ) : roll ? facing : -facing;
	auto course = player::course( world, world.resolve( impact::nell ),
								  { rig.position,
									axis,
									{ float( before.X ), float( before.Y ) },
									std::clamp( BootWater, 0.f, 1.f ),
									choice.duration,
									roll },
								  { city, cast } );
	if ( !course.state.valid() )
		return;
	player::ReleaseBudget budget{};
	{
		player::TreadLoad prior{};
		if ( stride.active && contact ) {
			const Footfall gait( before );
			// The incoming gait supports only while its original stance lasts.
			// A shorter pending reach cannot extend or renew that load.
			const double left = std::max( 0., gait.contactFraction - double( stride.through ) );
			prior.remaining = float( left * gait.stepSeconds * SimulationHz );
			prior.supporting = float( std::clamp( 1. / std::max( .01, gait.contactFraction ), 1., 12. ) );
		}
		budget = player::releaseBudget( world, world.resolve( impact::nell ), roll, choice.duration,
										std::clamp( BootWater, 0.f, 1.f ),
										std::clamp( city.climate( rig.position ).snowCover, 0.f, 1.f ), prior,
										contact, purchase.active() && purchase.sliding );
		if ( !( budget.brakeCmps2 > 0.f ) )
			return;
		const V2 incoming{ float( before.X ), float( before.Y ) };
		bool attainable =
			( roll || budget.ready( incoming, course.state ) ) && budget.release.fit( course.state, incoming );
		// During a continuing stride the next plant may already carry
		// part of the preparation. Try the fullest impulse first. A
		// shorter stance must pay for both braking and heading change
		// before this socket can pass beyond its measured ankle.
		bool collect = false;
		if ( !roll && ( stride.active || walk.active() ) ) {
			const int trailing = contact == 3 ? int( simd_dot( axis, side ) <= .1f ) : int( contact == 2 );
			const auto& mark = stride.active ? stride.boot[trailing].pose : walk.feet[trailing];
			FVector ankle;
			FQuat sole;
			mark.target( { rig.position.x, rig.position.y, 0. }, rig.yaw, ankle, sole );
			const auto entity = world.resolve( impact::nell );
			const auto* tread = world.get<physics::SupportMotion>( entity );
			const float peak = tread->sole->data.peakWeight;
			attainable = false;
			do {
				auto& law = budget.release;
				if ( !law.fit( course.state, incoming ) )
					continue;
				if ( !budget.ready( incoming, course.state ) ) {
					// An already aligned component is useful if the
					// remaining traction can fund the full destination.
					// Reject a sprint that can only pay for a short hop.
					const float advance = simd_dot( incoming, axis );
					const float distance =
						( simd_dot( law.cruising, axis ) * law.travelWeight + law.startWeight * advance ) *
						tick;
					if ( advance <= 0.f || distance < course.state.length - .001f )
						continue;
				}
				const V2 delta = ( law.startWeight * ( law.entering - law.cruising ) +
								   float( law.lift - 1 ) * law.cruising ) *
								 tick;
				const auto away = local( { delta.x, delta.y, 0. }, rig.yaw );
				const auto socket =
					FVector( 0., trailing ? 8.8 : -8.8, hipCentre.Z - course.base->data.receiveCm ) + away;
				if ( ( socket - ankle ).Size() <= 75.91 ) {
					attainable = true;
					break;
				}
				collect = true;
			} while ( budget.tighten( course.state.intervals, peak ) );
		}
		if ( !attainable ) {
			// The root can finish braking before the opposite tread
			// arrives. A foot already in transit retains the request
			// through that touchdown, subject to the same conflict gate.
			if ( simd_length_squared( incoming ) < .001f && !( collect && ( stride.active || walk.active() ) ) )
				return;
			request.edge = roll ? ActionKey::Roll : ActionKey::Step;
			request.axis = axis;
			request.collecting = true;
			request.alongLimit = collect ? 0.f : course.state.paceCmps();
			return;
		}
	}
	project( rig, listening / 120.f );
	// Transfer an ongoing slide only across a real, continuous receiving
	// tread. The velocity already includes the unpaid part of that motion.
	if ( purchase.active() && purchase.sliding && ( contact & purchase.prior.mask() ) )
		escape.slipCmps = { float( before.X ), float( before.Y ), 0.f };
	escape.release = budget.release;
	std::copy_n( rig.bones, 18, escape.entry );
	escape.path = course;
	escape.origin = rig.position;
	escape.floorZ = rig.position.z;
	escape.launchCmps = escape.takeoff();
	// During single support the unweighted leg must leave first.
	escape.departing = escape.bearing = contact;
	const float across = simd_dot( axis, side );
	escape.lead = contact == 3 ? int( across > .1f ) : int( contact == 1 );
	escape.receiver = !roll && std::abs( across ) > .1f ? int( across > 0.f ) : escape.lead;
	Effort = choice.effort;
	DodgeTime = choice.duration * tick;
	DodgeStyle = roll ? EDodge::Roll : EDodge::Step;
	walk = {};
	stride = {};
	jump = {};
	residue = {};
	drive = strideDrive = strideVelocity = launchPoint = {};
	DashRun = DashJump = false;
	SpringTime = SpringLeft = 0;
	burstTicks = 0;
	strolling = true;
}
FVector travelEscape( Rig& rig, const City& city, const Cast& cast, FVector before, bool& pushed,
					  Registry* entities, const combat::GuardImpact& impactOnGuard ) {
	auto& e = escape;
	const auto& plan = e.path.state;
	auto prev = e.grounded();
	++e.age;
	float t = e.fraction();
	e.shape = graph::FloorTransfer::evaluate( { t, plan.rolling } );
	uint8_t support = e.grounded();
	if ( unsigned lifted = prev & ~support )
		signals.record( player::Change::Lift, e.key(), lifted );
	physics::SupportRequest req;
	req.fromCm = rig.position;
	req.velocityCmps = { float( before.X ), float( before.Y ), e.vz };
	const auto request = e.release.request( e.age, e.shape, req.velocityCmps.xy );
	req.desiredDeltaCm = simd_make_float3( request / float( SimulationHz ), 0 );
	const V2 planned = e.planned + req.desiredDeltaCm.xy;
	req.massKg = float( supportedMassKg() );
	req.radiusCm = e.path.base->data.shellCm;
	req.wet = std::clamp( BootWater, 0.f, 1.f );
	req.snow = std::clamp( city.climate( rig.position ).snowCover, 0.f, 1.f );
	if ( damageEvents.size() || impactOnGuard.serial ) {
		const auto footing = e.supported ? combat::Footing::Grounded : combat::Footing::Airborne;
		const auto impulse =
			recoil.receive( damageEvents, impact::nell, { req.massKg, 114.f }, footing, impactOnGuard );
		req.deltaCmps = impulse.deltaCmps;
		pushed = simd_length_squared( req.deltaCmps ) > 0;
	}
	req.slipCmps = e.slipCmps;
	req.residueCm = e.residueCm;
	req.supportMask = e.purchase();
	req.load = e.release.load( e.age, e.shape );
	req.heightCm = e.roll() ? 114.f : 167.f;
	if ( !e.roll() && prev && !support )
		req.launchCmps = e.launchCmps;
	Registry& world = performance( entities );
	const auto motion = physics::resolveSupport( world, world.resolve( impact::nell ), req, city, cast );
	if ( unsigned planted = support & ~( e.supported ? prev : 0 ); planted && motion.supported )
		signals.record( player::Change::Plant, e.key(), planted );
	if ( e.bearing != req.supportMask )
		e.peakSupportN = 0;
	e.bearing = req.supportMask;
	e.peakSupportN = std::max( e.peakSupportN, motion.peakSupportN );
	e.workJ += motion.supportWorkJ;
	e.planned = planned;
	e.floorZ = motion.floorCm;
	e.vz = motion.velocityCmps.z;
	e.supported = motion.supported;
	e.residueCm = motion.residueCm;
	e.slipCmps = motion.slipCmps;
	rig.position = lastPosition = motion.reachedCm;
	e.receiveAt( world, city, cast, req, motion );
	const V2 velocity = motion.velocityCmps.xy;
	e.address( rig.position, velocity, rig.yaw );
	const FVector v{ velocity.x, velocity.y, 0 };
	rig.speed = simd_length( velocity );
	FacingRate = 0;
	Nell.Vel = v;
	Nell.Vel.Z = e.vz;
	Nell.Grounded = e.supported;
	Dash = DodgeTime * ( 1.f - t );
	SupportForce.Capacity( simd_length( motion.counterNs.xy ) / tick, before.Size2D(),
						   ( ( v - before ) | before ) < 0, tick );
	return v;
}