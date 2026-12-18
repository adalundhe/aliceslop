// FOrraSim owns one injury record across loads, teleports and camera cuts.
// Rates come from impact::Condition. This layer maps lost function to
// individual motor paths, without charging fatigue a second time.
impact::ContactBook contacts;
impact::ContactState health;
impact::RestGate restGate;
impact::Events damageEvents;

// Injury and reflexes consume the same committed records. An already
// consumed or separating packet cannot replay the acute body response.
Perception receive( const Perception& observed, float dt, const Registry* entities, float supportedKg ) {
	auto cue = observed;
	cue.blocks = {};
	cue.guardImpact = {};
	auto& wounds = health.wounds;
	damageEvents.begin( wounds, dt );
	// Resolve a reply against loss sustained before this exchange.
	// New incoming hits cannot be erased by simultaneous input.
	if ( !cue.reply.serial() && !cue.damage.loaded() )
		return cue;
	const auto& world = contacts.recipients( entities, impact::nell );
	const auto owner = world.resolve( impact::nell );
	const auto* receiver = world.get<impact::ContactBody>( owner );
	if ( !receiver || receiver->instance != impact::nell || ( entities && cue.damage.addressed != owner ) ) {
		// Drop only the withdrawn delivery. Preserve ordinary attention cues.
		cue.damage = {};
		cue.reply = {};
		cue.landedStroke = 0;
		cue.contact = cue.press = 0;
		cue.impulse = cue.travel = {};
		cue.travelSource = cue.serial = 0;
		return cue;
	}
	health.owner = owner;
	if ( cue.damage.support.active() ) {
		if ( wounds.admitSupport( cue.damage.support, impact::nell ) )
			damageEvents.carry( cue.damage.support );
		else
			cue.damage.support = {};
	}
	const auto stance = [&]( unsigned location ) {
		const int side = anatomy::armSide( location );
		float arm = 1.f, legs = 1.f;
		for ( int group : { OrraMuscle::Biceps, OrraMuscle::Deltoid, OrraMuscle::Forearm } )
			arm = std::min( arm, PathCapacity( 2 * group + side ) );
		for ( int group : { OrraMuscle::Vastus, OrraMuscle::GluteMax, OrraMuscle::Calf } )
			for ( int k = 0; k < 2; ++k )
				legs = std::min( legs, PathCapacity( 2 * group + k ) );
		const auto& site = wounds.part( location );
		return combat::GuardSupport{ supportedKg,  arm,			 legs,
									 Effort.Form,  Effort.Burst, site.disabled ? 0.f : 1.f - site.integrityLoss,
									 Nell.Grounded };
	};
	if ( cue.reply.serial() ) {
		const auto effect = owner.send( impact::CreditRequest{ cue.reply } );
		const auto result = effect.run( Context<impact::ContactServices>{ world, { wounds } } );
		if ( !result || !damageEvents.confirm( wounds, result.value() ) ) {
			cue.reply = {};
			cue.landedStroke = 0;
			if ( ( cue.serial & 0xf0u ) == 64u )
				cue.serial = 0;
		} else if ( const auto& load = result.value().support(); load.serial ) {
			cue.guardImpact = combat::guardLoad( load, stance( load.site ) );
			Effort.Action( cue.guardImpact.load * combat::plantedGuard.data.effortScale );
		}
	}
	if ( cue.damage.count ) {
		cue.contact = 0;
		cue.impulse = {};
	}
	bool traveling = false;
	for ( const auto& h : cue.damage ) {
		std::optional<combat::GuardSupport> support;
		if ( h.recipient == impact::nell && h.guarded && anatomy::carried( h.site.part ) )
			support = stance( h.site.part );
		const auto result = impact::prepare( world, wounds, h, anatomy::tissue( h.site.part ), support );
		if ( !result )
			continue;
		const auto* e = result.value().publish( world, health, damageEvents );
		if ( !e || !e->response.transfer.moving() )
			continue;
		if ( e->response.guardDemand > 0 )
			Effort.Action( e->response.guardDemand * combat::plantedGuard.data.effortScale );
		cue.blocks.include( *e );
		traveling |= h.source == cue.travelSource;
		cue.react( e->hit, e->response );
		if ( e->hit.shape.object == impact::Object::Water )
			impact::wetNell( *e, skin, Fabric );
	}
	if ( cue.damage.count && !traveling ) {
		cue.travel = {};
		cue.travelSource = 0;
	}
	wounds.sealDeliveries();
	return cue;
}

float pathFunction( int i ) const {
	const auto& wounds = health.wounds;
	if ( !wounds.physical() )
		return 1.f;
	using namespace anatomy;
	auto reserve = [&]( Site k, float share = 1.f ) {
		return 1.f - share * ( 1.f - wounds.part( k ).function() );
	};
	if ( i >= LimbCount + AxialCount ) {
		const int row = ( i - LimbCount - AxialCount ) / 2;
		return reserve( Pelvis, .52f - .19f * row ) * reserve( Lumbar, .89f - .16f * row ) *
			   reserve( Ribs, .26f + .31f * row ) * reserve( Thorax, .16f + .24f * row );
	}
	if ( i >= LimbCount ) {
		const auto& span = OrraMuscle::Axial[i - LimbCount].Span;
		const float h = float( span.A.Z + span.B.Z ) * .5f;
		const float high = FMath::SmoothStep( 8.f, 30.f, h );
		return reserve( Pelvis, .64f * ( 1.f - high ) ) * reserve( Lumbar, 1.f - .79f * high ) *
			   reserve( Ribs, .88f * high ) * reserve( Thorax, .62f * high );
	}
	const int side = i % 2;
	const auto limbReserve = [&]( Site left, float share = 1.f ) {
		return reserve( anatomy::limb( left, side ), share );
	};
	using namespace OrraMuscle;
	const int group = i / 2;
	if ( group < Biceps ) {
		if ( group >= Fibularis )
			return limbReserve( CalfL ) * limbReserve( FootL, group == Calf ? .74f : .93f );
		const bool knee = group == Vastus || group == RectusFemoris || group == Hamstring;
		return limbReserve( ThighL ) * reserve( Pelvis, knee ? .23f : .87f ) *
			   limbReserve( CalfL, knee ? .62f : .12f );
	}
	switch ( group ) {
		case SCM:
			return reserve( Head, .75f ) * reserve( Neck ) * reserve( Thorax, .31f );
		case Forearm:
			return limbReserve( ForearmL ) * limbReserve( HandL );
		case Biceps:
		case Brachialis:
		case Triceps:
			return limbReserve( ArmL ) * limbReserve( ForearmL, .71f );
		case Trapezius:
		case Levator:
			return reserve( Neck, .82f ) * reserve( Thorax, .56f ) * limbReserve( ArmL, .32f );
		case Latissimus:
		case Serratus:
		case Pectoral:
		case PecMinor:
		case Rhomboid:
			return reserve( Ribs, .79f ) * reserve( Thorax, .84f ) * limbReserve( ArmL, .53f );
		default:
			return limbReserve( ArmL ) * reserve( Thorax, .34f );
	}
}
