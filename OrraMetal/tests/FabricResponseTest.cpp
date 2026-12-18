#include "Game/Combat/Injuries.hpp"
#include <cstdio>
#include <stdexcept>
using namespace orra;
using namespace orra::impact;
namespace {
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}
Hit contact() {
	Hit h;
	h.serial = 19;
	h.source = 414;
	h.recipient = 728;
	h.shape = { Object::Palm, Action::Strike, 12.f, { 7, 8 } };
	h.contact = { { 101, 2, 37 }, { 0, 0, -1 }, { .55f, 1, -3 }, {}, .625f };
	h.site = { { -2, 1, 2 }, { 0, 0, 1 }, 5 };
	return h;
}
constexpr Part cloth{ Medium::Textile, 4, 1, 1 };
void brushing() {
	auto h = contact();
	h.contact.velocityMps = { .24f, .02f, -.32f };
	Injuries state;
	const auto r = state.receive( h, cloth );
	std::printf( "brush %.8f J, normal %.8f Ns, local %.8f, cut %.8f, debris %d\n", r.transfer.energyJ,
				 r.transfer.normalNs, r.local, r.cut, int( r.debris ) );
	check( r.effective() && r.transfer.normalNs > 0, "Brush lost its paid contact" );
	check( r.change != Change::Tear && r.debris == Debris::None && r.cut == 0 && r.stain == 0,
		   "Brush split intact cloth" );
	for ( const auto m : state.marks() )
		check( !m.active(), "A reversible contact left a permanent mark" );
	check( !state.receive( h, cloth ).effective(), "Duplicate brush" );
	check( state.vitals().life == combat::Vitality::full && !r.outcome.lost &&
			   r.outcome.applied == combat::Effect::None,
		   "A textile-only brush charged the actor" );
}
} // namespace
void separation() {
	auto h = contact();
	Injuries state;
	const auto hard = state.receive( h, cloth );
	check( hard.effective() && hard.change == Change::Tear && hard.cut > 0 && hard.debris == Debris::Thread &&
			   hard.stain == 0 && hard.transfer.normalNs > 0,
		   "Resolved textile damage lost" );
	bool recorded = false;
	for ( const auto& m : state.marks() )
		if ( m.active() ) {
			check( m.change == Change::Tear && m.material == Medium::Textile, "Wrong damage identity" );
			recorded = true;
		}
	check( recorded, "No retained mark for a tear" );
	auto padding = cloth;
	padding.compliance = .1f;
	const auto flex = evaluate( h, padding );
	check( flex.change == Change::Flex && flex.cut == 0 && flex.debris == Debris::None &&
			   flex.transfer.normalNs == hard.transfer.normalNs,
		   "Compliance changed momentum or failed to protect the cloth" );
	auto feather = cloth;
	feather.surface = Medium::Feather;
	const auto old = evaluate( h, feather );
	check( old.change == Change::Tear && old.debris == Debris::Pinion, "Feather inherited cloth response" );
	h.contact.velocityMps = { .024f, .002f, -.032f };
	Injuries small;
	const auto soft = small.receive( h, cloth );
	check( !soft.effective() && soft.transfer.moving() && soft.change == Change::Flex && !soft.outcome.lost,
		   "Low load was misclassified below the local mark threshold" );
	h.contact.velocityMps = -h.contact.velocityMps;
	const auto separating = evaluate( h, cloth );
	check( !separating.effective() && separating.debris == Debris::None, "Separating contact was paid" );
}
int main() {
	try {
		brushing();
		separation();
		std::puts( "FabricResponseTest passed" );
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "FabricResponseTest failed %s\n", e.what() );
		return 1;
	}
}
