#include "Game/Runtime/Observe.hpp"
#include "Game/Combat/GuardLoad.hpp"
#include "Game/Combat/Recoil.hpp"
#include "Game/Combat/EncounterContact.hpp"
#include <cstdio>
#include <stdexcept>

using namespace orra;
using namespace orra::impact;

namespace {
constexpr auto caller = 17u;
constexpr Part source{ Medium::Iron, 10 };
constexpr Location tip{ {}, { 1, 0, 0 }, 0 };
void check( bool ok, const char* message ) {
	if ( !ok )
		throw std::logic_error( message );
}
struct Turn {
	Shape arriving{};
	combat::GuardImpact returned{};
	Transfer other{};
	impact::Reply credit{};
	Hit contact{};
};
Turn intercept( float kg, V3 stepCm = { -10, 0, 0 }, bool timed = true, uint8_t site = anatomy::Carried,
				uint8_t guarding = 0 ) {
	Turn result{};
	result.arriving = { impact::Object::Palm, Action::Strike, kg, { 8, 11 } };
	Receiver r{};
	for ( auto& m : r.frame )
		m = matrix_identity_float4x4;
	r.carried = matrix_identity_float4x4;
	r.gloves.body.put( applause::Receipt::Edging, V3{ 18, 0, 114 }, 3.5f, site );
	r.gloves.body.put( applause::Receipt::Trunk, V3{ 0, 0, 114 }, 7.f, anatomy::Thorax );
	r.parryTarget = timed ? caller : 0;
	r.action.guard = guarding;
	Exchange x;
	x.select( caller );
	for ( int i = 0; i < 2; ++i ) {
		x.begin( r, {}, SimulationTick );
		x.finishFlights();
	}
	Crossing q;
	const V3 start{ 26, 0, 114 };
	x.gather( q, { start, start + stepCm }, 1, 21 );
	check( q.arrived() && q.station == 0, "Missing first crossing" );
	check( x.commit( r, result.arriving, x.palm( q, 0 ), tip, source, true ), "Missing paid pair" );
	check( x.returns().size() == 1, "Missing reciprocal contact" );
	const auto& out = *x.returns().begin();
	result.other = out.response.transfer;
	if ( timed ) {
		check( x.intercept().confirmed( caller ) && !x.delivered().count, "Timed turn charged a direct hit" );
		result.credit = x.intercept().reply;
		result.returned = result.credit.support();
		check( result.returned.serial == out.hit.serial &&
				   simd_all( result.returned.impulseNs == -result.other.impulseNs ),
			   "Unbalanced turn" );
		Injuries worn;
		const auto life = worn.vitals().life;
		check( worn.confirm( result.credit ) && !worn.confirm( result.credit ) && worn.vitals().life == life,
			   "Turn repeated or lost vitality" );
	} else {
		check( !x.intercept().confirmed( caller ) && x.delivered().count == 1,
			   "Failed offer received a free turn" );
		result.contact = x.delivered().lastContact();
	}
	return result;
}
void directions() {
	for ( float kg : { .75f, 4.f, 25.f, 225.f } ) {
		for ( float v : { -4.f, 0.f, 4.f } ) {
			const auto t = intercept( kg, V3{ -10, v, 1 } );
			const auto control = intercept( kg, V3{ -10, v, 1 }, false );
			const auto& a = t.returned;
			check( a.drive.source == caller && a.drive.matches( a.site, a.impulseNs ) &&
					   a.drive.shape.massKg == kg && a.drive.shape.object == impact::Object::Palm &&
					   a.drive.site.part == anatomy::Carried && a.drive.shape.action == Action::Strike &&
					   !a.drive.measuredAcceleration,
				   "Missing or invented evidence" );
			check( a.fraction == control.contact.contact.fraction &&
					   simd_all( a.pointCm == control.contact.contact.pointCm ) &&
					   simd_all( a.drive.normal == control.contact.contact.normal ) &&
					   simd_all( a.drive.velocityMps == control.contact.contact.velocityMps ) &&
					   simd_all( a.drive.site.bindCm == control.contact.site.bindCm ),
				   "Turn changed the original contact" );
			auto h = control.contact;
			h.share = {};
			const auto pair = solvePair( h, anatomy::tissue( h.site.part ), source );
			check( a.drive.share.energyJ + t.other.energyJ == pair.energyJ &&
					   t.other.normalNs == pair.normalNs && t.other.slideNs == pair.slideNs &&
					   a.drive.share.areaCm2 == pair.areaCm2 && simd_all( a.impulseNs == pair.impulseNs ),
				   "Split changed the solved impulse or created work" );
			check( validSupport( a, a.serial ), "Physical turn rejected" );
			auto altered = a;
			altered.drive.site.part = anatomy::CuffR;
			check( !validSupport( altered, a.serial ), "Opposite mount accepted" );
			altered = a;
			altered.drive.velocityMps = -a.drive.velocityMps;
			check( !validSupport( altered, a.serial ), "Receding witness accepted" );
			altered = a;
			altered.drive.share.energyJ = NAN;
			check( !validSupport( altered, a.serial ), "Invalid assigned energy" );
			altered = a;
			altered.drive.share.normalNs *= 2.f;
			check( !validSupport( altered, a.serial ), "Duplicated payment" );
			altered = a;
			altered.drive.measuredAcceleration = true;
			check( altered.drive.digest() != a.drive.digest() && !a.drive.same( altered.drive ),
				   "Measured zero aliased a missing derivative" );
		}
	}
}
void bearing() {
	for ( const auto site : { anatomy::CuffL, anatomy::CuffR, anatomy::Carried } ) {
		const auto heavy = intercept( 226.79619f, V3{ -10, 0, 0 }, true, site );
		const auto light = intercept( .75f, V3{ -10, 0, 0 }, true, site );
		Injuries h, l;
		Events received;
		check( received.confirm( h, heavy.credit ) && l.confirm( light.credit ), "Missing payment" );
		const auto first = h.snapshot();
		check( !received.size() && h.vitals().life == combat::Vitality::full &&
				   first.vitals == l.snapshot().vitals,
			   "A successful turn caused an incoming hit" );
		const auto k = anatomy::bone( site );
		const auto& b = first.parts[k];
		check( b.stain > l.part( k ).stain && b.shock > 0 && b.strain > 0,
			   "Missing load under protected fitting" );
		check( b.opening == 0 && b.integrityLoss == 0 && !b.detached, "Protected compression opened skin" );
		for ( unsigned i = 0; i < first.parts.size(); ++i )
			if ( i != unsigned( k ) )
				check( first.parts[i] == Condition{}, "Compression reached an unrelated part" );
		for ( const auto& m : first.surface )
			check( !m.active(), "Guessed a surface mark from a rigid contact" );
		received.clear();
		check( !received.confirm( h, heavy.credit ) && h.snapshot() == first,
			   "A repeated reply loaded the joint again" );
		Injuries saved{ first };
		h.advance( .25f );
		saved.advance( .25f );
		check( h.snapshot() == saved.snapshot() && h.part( k ).shock < b.shock,
			   "Compression lost identity on save or did not settle" );
		h.advance( 1800.f );
		check( h.part( k ) == Condition{}, "Protected compression stayed forever" );
		std::printf( "Bearing site %u part %u stain light %.6f heavy %.6f strain %.6f life %u\n",
					 unsigned( site ), unsigned( k ), l.part( k ).stain, b.stain, b.strain, h.vitals().life );
	}
}
void heldContact() {
	for ( const auto site : { anatomy::CuffL, anatomy::CuffR, anatomy::Carried } ) {
		const auto side = 1u << anatomy::armSide( site );
		const auto blocked = intercept( 225, V3{ -10, 1, 0 }, false, site, side );
		const auto missed = intercept( 225, V3{ -10, 1, 0 }, false, site, 3u ^ side );
		check( blocked.contact.guarded && !missed.contact.guarded, "Held side authority changed" );
		Injuries left, right;
		const auto tissue = anatomy::tissue( site );
		const auto r = left.receive( blocked.contact, tissue );
		const auto other = right.receive( missed.contact, tissue );
		const auto k = anatomy::bone( site );
		check( r.transfer.moving() && simd_all( r.transfer.impulseNs == other.transfer.impulseNs ),
			   "Active hold changed a paid pair" );
		check( left.part( k ).stain > 0 && left.part( k ).shock > 0 && right.part( k ) == Condition{},
			   "Held fitting did not transmit its local support load" );
		const auto once = left.snapshot();
		check( !left.receive( blocked.contact, tissue ).effective() && once == left.snapshot(),
			   "Held support repeated" );
		std::printf( "Hold site %u guarded loss %u vs %u stain %.4f\n", unsigned( site ),
					 combat::Vitality::full - left.vitals().life, combat::Vitality::full - right.vitals().life,
					 left.part( k ).stain );
	}
}
void capacity() {
	Registry world;
	const auto owner = world.create();
	check( world.bind( nell, owner ), "Missing owner" );
	attachContact( world, owner, nell );
	for ( const auto site : { anatomy::CuffL, anatomy::CuffR, anatomy::Carried } ) {
		const uint8_t side = 1u << anatomy::armSide( site );
		const auto sample = intercept( 4, V3{ -8, 0, 0 }, false, site, side );
		const auto h = sample.contact;
		const auto mat = anatomy::tissue( site );
		const auto tryLoad = [&]( combat::GuardSupport support, bool holds ) {
			ContactState state{ owner, {} };
			Events events;
			auto offer = prepare( world, state.wounds, h, mat, support );
			check( bool( offer ) && !state.wounds.physical(), "Offer changed body state" );
			const Event* event = offer.value().publish( world, state, events );
			check( event && events.size() == 1 && !event->disabled, "Support changed armor integrity" );
			check( !offer.value().publish( world, state, events ), "Stale exposure" );
			Perception::Blocks blocks;
			blocks.include( *event );
			const auto& r = event->response;
			check( ( r.outcome.guard == ( holds ? combat::Guard::Blocked : combat::Guard::Broken ) ) &&
					   blocks.retained( side ) == holds,
				   "Held defense ignored available support" );
			check( simd_all( r.transfer.impulseNs == -sample.other.impulseNs ), "Guard loss changed recoil" );
			combat::Recoil recoil;
			const auto once = recoil.transport( events, nell, support.massKg, combat::Footing::Grounded );
			check(
				simd_all( once.impulseNs == r.transfer.impulseNs ) &&
					!simd_length_squared(
						recoil.transport( events, nell, support.massKg, combat::Footing::Grounded ).impulseNs ),
				"Held load applied twice" );
			return r.outcome.lost;
		};
		const auto healthy = tryLoad( { 60, 1, 1, 1, 1, 1, true }, true );
		const auto tired = tryLoad( { 60, .03f, .03f, .1f, .08f, 1, true }, false );
		const auto air = tryLoad( { 60, 1, 1, 1, 1, 1, false }, false );
		check( healthy == tired && tired == air, "Loss of stance charged a second hit" );
	}
}
void binding() {
	Receiver receiver{};
	for ( auto& m : receiver.frame )
		m = matrix_identity_float4x4;
	receiver.gloves.body.put( applause::Receipt::Edging, V3{ 18, 0, 114 }, 3.5f, anatomy::Carried );
	const auto read = [&]() { return receiver.anchor( 0, { 3, 0, 0 }, { 1, 0, 0 }, {} ).surface; };
	bool rejected = false;
	try {
		(void)read();
	} catch ( const std::logic_error& ) {
		rejected = true;
	}
	check( rejected, "An unbound carried contact borrowed the wearer's joint" );
	receiver.carried = matrix_identity_float4x4;
	receiver.carried.columns[3] = { 18, 0, 114, 1 };
	const auto site = read();
	check( site.part == anatomy::Carried && simd_all( site.bindCm == V3{ 3, 0, 0 } ),
		   "Carried contact used the wrong local frame" );
}
void mass() {
	const auto light = intercept( .75f );
	const auto heavy = intercept( 225.f );
	const auto unturned = intercept( 225.f, V3{ -10, 0, 0 }, false );
	std::printf( "turn kg %.3f -> %.7f Ns, kg %.3f -> %.7f Ns, unturned %.7f Ns\n", light.arriving.massKg,
				 light.other.normalNs, heavy.arriving.massKg, heavy.other.normalNs, unturned.other.normalNs );
	check( heavy.other.normalNs > light.other.normalNs, "Turn ignored incoming effective mass" );
	check( heavy.other.normalNs == unturned.other.normalNs, "Offer changed the physical pair" );
}
} // namespace
int main() {
	try {
		binding();
		mass();
		directions();
		bearing();
		capacity();
		heldContact();
		std::puts( "GuardTransferTest passed" );
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "GuardTransferTest failed %s\n", e.what() );
		return 1;
	}
}
