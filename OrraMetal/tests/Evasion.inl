// Included by CombatAdmissionTest. The policy sees only the previous
// committed effort. Edge timing and locomotion are tested by the rig.
namespace evasion {
using namespace orra;
using namespace orra::combat;
using Style = EvasionStyle;
constexpr EvasionGate ready{ true, true, true, false, false, 1, 1, 1 };
constexpr PlayerIntent tap( ActionKey key ) {
	return { PlayerIntent::bit( key ), 0 };
}
constexpr auto step = tap( ActionKey::Step ), roll = tap( ActionKey::Roll );
constexpr PlayerIntent pair( PlayerIntent a, PlayerIntent b ) {
	return { uint16_t( a.pressed | b.pressed ), uint16_t( a.held | b.held ) };
}
bool same( const Orra::FExertion& a, const Orra::FExertion& b ) {
	return a.Burst == b.Burst && a.BurstDebt == b.BurstDebt && a.Rhythm == b.Rhythm && a.Form == b.Form &&
		   a.Legs == b.Legs && a.Fuel == b.Fuel && a.Breath == b.Breath;
}
void test() {
	Orra::FExertion fresh;
	const auto declined = [&]( PlayerIntent key, EvasionGate gate, const Orra::FExertion& before ) {
		const auto decision = evade( key, gate, before );
		assert( !decision.accepted() && !decision.duration && !decision.profile &&
				same( decision.effort, before ) );
	};
	for ( auto key : { step, roll } ) {
		const auto a = evade( key, ready, fresh );
		const bool rolls = key == roll;
		assert( a.accepted() && a.style == ( rolls ? Style::Roll : Style::Step ) );
		assert( a.profile && a.profile->data.roll == rolls &&
				a.duration ==
					( rolls ? resources::CombatEvasion::ShoulderRoll : resources::CombatEvasion::ShortStep )
						.data.duration );
		auto expected = fresh;
		if ( rolls ) {
			const bool charged = expected.Roll();
			assert( charged );
		} else
			expected.StepTransfer();
		assert( same( a.effort, expected ) && fresh.Form == 1 && fresh.Burst == 1 && fresh.Legs == 0 );
		declined( { 0, key.pressed }, ready, fresh );
		for ( auto conflict :
			  { ActionKey::GuardLeft, ActionKey::GuardRight, ActionKey::Traverse, ActionKey::Stow } )
			declined( pair( key, tap( conflict ) ), ready, fresh );
		assert( evade( pair( key, tap( ActionKey::Cut ) ), ready, fresh ).style == a.style );
		for ( int mask = 1; mask < 32; ++mask ) {
			auto gate = ready;
			gate.free = !( mask & 1 );
			gate.supported = !( mask & 2 );
			gate.gearReady = !( mask & 4 );
			gate.parry = mask & 8;
			gate.combatBusy = mask & 16;
			declined( key, gate, fresh );
		}
		const auto& p = a.profile->data;
		for ( auto path : { &EvasionGate::legs, &EvasionGate::core, &EvasionGate::arms } ) {
			auto gate = ready;
			const bool arm = path == &EvasionGate::arms;
			const float floor = arm ? p.armFloor : path == &EvasionGate::legs ? p.legFloor : p.coreFloor;
			gate.*path = floor;
			assert( evade( key, gate, fresh ).accepted() == ( arm && !rolls ) );
			gate.*path = std::nextafter( floor, 1.f );
			assert( evade( key, gate, fresh ).accepted() );
			for ( float invalid : { -1.f, 2.f, std::numeric_limits<float>::quiet_NaN() } ) {
				gate.*path = invalid;
				declined( key, gate, fresh );
			}
		}
		auto tired = fresh;
		tired.Form = p.form;
		declined( key, ready, tired );
		tired.Form = 1;
		tired.Fuel = 0;
		tired.CentralFatigue = tired.HeatStress = 1;
		declined( key, ready, tired );
	}
	auto spent = fresh;
	spent.Burst = 0;
	declined( roll, ready, spent );
	assert( evade( step, ready, spent ).accepted() );
	spent.Burst = 1;
	spent.BurstDebt = .99f;
	declined( roll, ready, spent );
	spent.BurstDebt = 0;
	spent.Burst = .11f;
	declined( roll, ready, spent );
	spent.Rhythm = 1;
	assert( evade( roll, ready, spent ).accepted() );
	assert( evade( pair( step, roll ), ready, fresh ).style == Style::Step );
	// Component lookup and the immutable command both happen on run.
	Registry world;
	const auto player = world.create();
	assert( world.bind( impact::nell, player ) );
	const auto plan = player.send( Evade{ roll, ready } );
	const auto run = [&] { return plan.run( Context<Evade::Services>{ world, { fresh } } ); };
	const auto missing = run();
	assert( !missing && std::get<orra::Delivery>( missing.error() ) == orra::Delivery::Unhandled );
	attachEvasion( world, player );
	const auto before = run(), again = run();
	assert( before && again && before.value().style == Style::Roll &&
			same( before.value().effort, again.value().effort ) && fresh.Burst == 1 );
	auto invalid = Footwork{};
	invalid.roll = invalid.step;
	assert( world.replace( player, invalid ) );
	const auto other = run();
	assert( !other && std::get<EvasionFault>( other.error() ) == EvasionFault::InvalidProfile );
	invalid.roll = {};
	assert( world.replace( player, invalid ) );
	const auto unknown = run();
	assert( !unknown && std::get<EvasionFault>( unknown.error() ) == EvasionFault::Missing );
	assert( world.destroy( player ) );
	const auto stale = run();
	assert( !stale && std::get<orra::Delivery>( stale.error() ) == orra::Delivery::Stale );
}
} // namespace evasion
