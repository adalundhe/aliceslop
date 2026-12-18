// A checkpoint restores the ledger. Only a supported interval admitted by
// the current owner may grant passive recovery. Compare identical threats.
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include <stdexcept>

using namespace orra;
int main() {
	City city;
	city.stream( {} );
	const Cast cast{};
	Perception danger{};
	danger.target = danger.challenger = 991;
	danger.warning = .6f;
	const auto step = [&]( Rig& rig, const Perception& cue ) {
		rig.stepTick( {}, false, city, cast, false, false, cue );
	};
	Recovery seed;
	auto& status = seed.damage.vitals;
	status.lose( 1100, combat::Effect::None, false );
	status.advance( combat::Vitality::delay - 1, false );
	Rig live( seed ), quiet( seed );
	step( live, danger );
	step( quiet, {} );
	const auto saved = live.recovery();
	if ( saved.damage.vitals.quietTicks || saved.damage.vitals.life != status.life ||
		 live.injuries().atRest() || !quiet.injuries().atRest() )
		throw std::logic_error( "Did not reach the passive recovery boundary" );
	Rig resumed( saved );
	step( live, danger );
	step( resumed, danger );
	step( quiet, {} );
	if ( quiet.injuries().vitals().life <= status.life || live.injuries().vitals().life != status.life )
		throw std::logic_error( "Only the settled control should gain life" );
	if ( resumed.injuries().atRest() || resumed.injuries().vitals() != live.injuries().vitals() )
		throw std::logic_error( "Restored under pressure with unearned passive recovery" );
}
