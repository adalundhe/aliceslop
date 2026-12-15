// Exercise one physically accepted crossing through the component, arm
// load and subsequent recovery, including held input after a broken stance.
void testReturn( const impact::Reply& reply ) {
	using namespace orra::combat;
	using Phase = Sequence::Phase;
	const auto load = reply.support();
	check( load.serial && validSupport( load, reply.serial() ) );
	check( !validSupport( load, reply.serial() + 1 ) );
	for ( float u : { -0.001f, 0.f, 0.5f, 1.f, 1.001f, std::numeric_limits<float>::quiet_NaN() } ) {
		auto sample = load;
		sample.fraction = u;
		check( validSupport( sample, reply.serial() ) == ( u >= 0.f && u <= 1.f ) );
	}
	for ( auto site : { 0, int( anatomy::Head ), int( anatomy::Count ), 255 } ) {
		auto invalid = load;
		invalid.site = uint8_t( site );
		check( !validSupport( invalid, reply.serial() ) );
	}
	Registry world;
	const auto owner = world.create();
	check( world.bind( nell, owner ) );
	attachContact( world, owner, nell );
	Injuries injury;
	const auto effect = owner.send( CreditRequest{ reply } );
	const ContactServices services{ injury };
	const Context<ContactServices> context{ world, services };
	const auto credit = effect.run( context );
	check( credit && credit.value().support().serial == load.serial && injury.accepts( reply ) );
	check( injury.confirm( credit.value() ) && !effect.run( context ) &&
		   injury.vitals().life == Vitality::full );

	constexpr Admission free{ true, true, true, 0, 1, 1, 1, 1 };
	Perception approach{};
	approach.target = approach.challenger = 17;
	Sequence start;
	check( start.step( approach, Command::Return, free ) > 0 );
	for ( int age = 1; age < plan( Command::Return ).open; ++age )
		start.step( approach, Command::None, free );
	check( start.eligible() == 17 );
	for ( bool broken : { false, true } ) {
		auto sequence = start;
		auto paid = approach;
		paid.reply = reply;
		// Keep the transfer fixed. Changing only the remaining integrity
		// must determine whether it can be followed by a fresh offer.
		const float reserve = 2.f * simd_length( load.impulseNs ) / plantedGuard.data.limitMps;
		paid.guardImpact = guardLoad( load, { reserve, 1, 1, 1, 1, broken ? 0.f : 1.f, true } );
		check( paid.guardImpact.broken == broken );
		sequence.step( paid, Command::None, free );
		check( sequence.received( paid ) && !sequence.guard && !sequence.eligible() );
		check( sequence.phase == ( broken ? Phase::Interrupted : Phase::Return ) );
		for ( int i = 1; i < Sequence::receiveSteps; ++i ) {
			auto held = free;
			held.held = 1;
			sequence.step( paid, Command::None, held );
			check( !sequence.received( paid ) && !sequence.guard && !sequence.eligible() );
		}
		auto fresh = approach;
		fresh.target = fresh.challenger = 18;
		const float cost = sequence.step( fresh, Command::Return, free );
		check( broken ? cost == 0 && sequence.phase == Phase::Interrupted
					  : cost > 0 && sequence.phase == Phase::Offer && sequence.id == 18 );
		if ( broken ) {
			for ( int i = Sequence::receiveSteps + 1; i < 46; ++i )
				sequence.step( fresh, Command::None, free );
			check( !sequence.active() && sequence.step( fresh, Command::Return, free ) > 0 );
		}
	}
	std::puts( "Returned contact spends support exactly once, can break with zero loss, and recovers" );
}
