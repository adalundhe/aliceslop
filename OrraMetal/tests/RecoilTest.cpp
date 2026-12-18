#include "Game/Combat/Recoil.hpp"
#include "Game/Combat/GuardLoad.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <cstdio>
#include <stdexcept>
using namespace orra;
namespace {
using namespace orra::combat;
constexpr uint32_t mobile = 17;
constexpr Mobility profile{ 72.f, 132.f };
constexpr auto openSpace = []( V3, V3 to, float ) { return to; };

void check( bool ok, const char* reason ) {
	if ( !ok )
		throw std::logic_error( reason );
}
void invalid( auto f ) {
	try {
		f();
	} catch ( const std::invalid_argument& ) {
		return;
	}
	throw std::logic_error( "Invalid recoil input accepted" );
}
impact::Hit sample( uint64_t serial, uint32_t who, V3 direction ) {
	impact::Hit h{};
	h.serial = serial;
	h.source = who == impact::nell ? mobile : impact::nell;
	h.recipient = who;
	h.shape = { impact::Object::Palm, impact::Action::Strike, 24.f, { 25, 18 } };
	h.contact = { { 2, 0, 104 }, direction, 6.f * direction, {}, .375f };
	h.site = { { -3, -24, 103 }, -direction, 4 };
	return h;
}
void apply( impact::Events& events, const impact::Hit& hit ) {
	impact::Injuries injuries;
	check( events.apply( injuries, hit, { impact::Medium::Skin, 9.f } ), "No committed game contact" );
}

// The mobile character is free to leave a floor in either lateral direction.
// A movement bound at an encounter anchor must never eat a body impulse.
void mobileTransfer() {
	impact::Events events;
	for ( float dz : { -30.f, 0.f, 30.f } )
		for ( float sign : { -1.f, 1.f } ) {
			const GuardImpact guard{ { sign * 120.f, -90.f, dz }, { 0, 0, 122 }, 4, 0, anatomy::CuffR };
			for ( Footing footing : { Footing::Grounded, Footing::Airborne } ) {
				Recoil push;
				const auto paid = push.transport( events, impact::nell, 60.f, footing, guard );
				const float down = footing == Footing::Airborne ? 0.f : std::min( dz, 0.f );
				check( simd_all( paid.impulseNs == guard.impulseNs ) &&
						   simd_all( paid.constrainedNs == V3{ 0, 0, down } ) &&
						   !simd_length_squared( paid.limitedNs ) &&
						   simd_distance( .6f * paid.deltaCmps + paid.constrainedNs, guard.impulseNs ) < .0001f,
					   "Mobile response silently discarded momentum" );
				check( !simd_length_squared(
						   push.transport( events, impact::nell, 60.f, footing, guard ).deltaCmps ),
					   "Repeated free response" );
			}
		}
	Recoil push;
	invalid( [&] { push.transport( events, impact::nell, 0, Footing::Grounded, {} ); } );
	invalid( [&] { push.transport( events, impact::nell, NAN, Footing::Airborne, {} ); } );
	for ( const uint64_t serial : { 6u, 8u } ) {
		impact::Events batch;
		apply( batch, sample( serial, impact::nell, V3{ 1, 0, 0 } ) );
		auto opposite = -batch.begin()->response.transfer.impulseNs;
		const GuardImpact guard{ opposite, { 0, 0, 126 }, 7, 0, anatomy::Carried };
		Recoil sum;
		const auto net = sum.transport( batch, impact::nell, 53.f, Footing::Grounded, guard );
		check( !simd_length_squared( net.deltaCmps ) && sum.digest() == std::max( serial, guard.serial ),
			   "Opposed contacts spent twice or out of order" );
	}
}
void parry() {
	const GuardSupport strong{ 59, 1, 1, 1, 1, 1, true };
	const GuardImpact catchLoad{ { -12, 12, -36 }, { 2, -39, 114 }, 7, 0, anatomy::CuffL };
	const auto held = guardLoad( catchLoad, strong );
	check( !held.broken && held.load > 0 && held.load < 1 && simd_all( catchLoad.impulseNs == held.impulseNs ),
		   "Clean turn discarded contact" );
	for ( int branch = 0; branch < 5; ++branch ) {
		auto weak = strong;
		auto force = catchLoad;
		if ( branch == 0 )
			weak.arm = .12f;
		if ( branch == 1 )
			weak.legs = .12f;
		if ( branch == 2 )
			weak.integrity = .37f;
		if ( branch == 3 )
			weak.planted = false;
		if ( branch == 4 )
			force.impulseNs *= 3;
		auto over = guardLoad( force, weak );
		check( over.broken && over.load == 1 && simd_all( force.impulseNs == over.impulseNs ),
			   "Overload lost support" );
	}
	auto medium = strong;
	medium.burst = .4f;
	check( guardLoad( catchLoad, medium ).load > held.load, "Exertion ignored" );
	auto lower = catchLoad;
	lower.impulseNs *= .5f;
	check( guardLoad( lower, strong ).load < held.load, "Light return not cheaper" );
	check( !guardLoad( {}, strong ).serial, "Phantom load" );
	invalid( [&] {
		auto bad = strong;
		bad.arm = NAN;
		guardLoad( catchLoad, bad );
	} );
	invalid( [&] {
		auto bad = catchLoad;
		bad.site = anatomy::Head;
		guardLoad( bad, strong );
	} );
	Recoil recoil;
	impact::Events none;
	auto first = recoil.receive( none, impact::nell, { 60, 35 }, Footing::Airborne, held );
	check( simd_all( first.impulseNs == held.impulseNs ) && std::abs( first.deltaCmps.x + 20 ) < .001f &&
			   std::abs( first.deltaCmps.z + 60 ) < .001f && !simd_length( first.constrainedNs ),
		   "Lost or misdirected signed impulse" );
	const auto ground = Recoil{}.receive( none, impact::nell, { 60, 35 }, Footing::Grounded, held );
	check( ground.deltaCmps.z == 0 && ground.constrainedNs.z == -36 &&
			   simd_all( ground.deltaCmps.xy == first.deltaCmps.xy ),
		   "Support erased tangential recoil" );
	auto flying = held;
	flying.impulseNs = { 1000, 1000, 15 };
	const auto free = Recoil{}.receive( none, impact::nell, { 60, 35 }, Footing::Airborne, flying );
	const auto stopped = Recoil{}.receive( none, impact::nell, { 60, 35 }, Footing::Grounded, flying );
	check( simd_length( free.deltaCmps.xy ) > 2300 && std::abs( stopped.deltaCmps.z - 25 ) < .001f &&
			   std::abs( simd_length( stopped.deltaCmps.xy ) - 35 ) < .001f &&
			   simd_length( stopped.limitedNs ) > 1000 &&
			   simd_distance( stopped.deltaCmps * .6f + stopped.limitedNs + stopped.constrainedNs,
							  stopped.impulseNs ) < .0001f,
		   "Limit or vertical accounting" );
	check( !simd_length( recoil.receive( none, impact::nell, { 60, 35 }, Footing::Airborne, held ).impulseNs ),
		   "Replayed turn" );
	for ( unsigned serial : { 6u, 8u } ) {
		impact::Events mixed;
		apply( mixed, sample( serial, impact::nell, V3{ 0, 1, 0 } ) );
		auto j = mixed.begin()->response.transfer.impulseNs;
		Recoil shared;
		const auto result = shared.receive( mixed, impact::nell, profile, Footing::Airborne, held );
		check( simd_all( result.impulseNs == j + held.impulseNs ) && !simd_length( result.constrainedNs ) &&
				   simd_distance( result.deltaCmps, ( held.impulseNs + j ) * ( 100.f / profile.massKg ) ) <
					   .0001f &&
				   shared.digest() == std::max( uint64_t( serial ), held.serial ),
			   "Out of order batch discarded impulse" );
		check(
			!simd_length( shared.receive( mixed, impact::nell, profile, Footing::Airborne, held ).impulseNs ),
			"Repeated mixed response" );
	}
	std::printf( "Parry support clean %.5f, signed impulse %.3f %.3f %.3f, five overloads, two mixed orders, "
				 "no repeats\n",
				 held.load, held.impulseNs.x, held.impulseNs.y, held.impulseNs.z );
}
void recipients() {
	impact::Events events;
	auto hit = sample( 1, impact::nell, V3{ 0, -1, 0 } );
	apply( events, hit );
	const auto impulse = events.begin()->response.transfer.impulseNs;
	apply( events, sample( 2, mobile, V3{ 1, 0, 0 } ) );
	Recoil player, other;
	const auto left = player.consume( events, impact::nell, profile );
	check( left.y < 0 && left.x == 0 && std::abs( left.y - impulse.y * 100.f / profile.massKg ) < .001f,
		   "Wrong direction, units or recipient" );
	const auto key = player.digest();
	check( key && !simd_length_squared( player.consume( events, impact::nell, profile ) ) &&
			   player.digest() == key,
		   "Repeated serial kicked twice" );
	check( other.consume( events, mobile, profile ).x > 0 && other.digest() != key, "Lost enemy response" );
	check( std::abs( Recoil{}.consume( events, impact::nell, { 1.f, 17.f } ).y + 17.f ) < .001f,
		   "Missing speed limit" );
	events.clear();
	hit.shape.action = impact::Action::Pin;
	apply( events, hit );
	check( simd_all( Recoil{}.consume( events, impact::nell, profile ) == left ),
		   "Pin erased lateral momentum" );
	events.clear();
	apply( events, sample( 3, impact::nell, V3{ 0, 0, 1 } ) );
	check( !simd_length_squared( player.consume( events, impact::nell, profile ) ), "Vertical hit steered" );
	events.clear();
	apply( events, sample( 4, impact::nell, V3{ 0, 1, 0 } ) );
	check( player.consume( events, impact::nell, profile ).y == -left.y, "Asymmetric lateral response" );
	apply( events, sample( 5, impact::nell, V3{ 0, -1, 0 } ) );
	check( !simd_length_squared( Recoil{}.consume( events, impact::nell, { 1.f, 5.f } ) ),
		   "Capped before summing opposite receipts" );
	invalid( [&] { player.consume( events, 0, profile ); } );
	invalid( [&] { player.consume( events, mobile, { NAN, 1 } ); } );
	invalid( [&] { player.consume( events, mobile, { 1, -1 } ); } );
}

void displacement() {
	const V3 start{ 5000, 2500, 0 };
	impact::Events events;
	apply( events, sample( 1, mobile, V3{ .6f, .8f, 0 } ) );
	AnchorResponse fixed, free, stopped;
	fixed.kick( events, mobile, {}, start, 50 );
	fixed.advance( SimulationTick, openSpace );
	check( !fixed.active() && !simd_length_squared( fixed.offsetCm() ), "Anchored base moved" );
	free.kick( events, mobile, profile, start, 50 );
	const auto receipt = free.digest();
	free.advance( 0, openSpace );
	check( receipt && free.digest() == receipt && !simd_length_squared( free.offsetCm() ),
		   "Event teleported the base" );
	stopped = free;
	free.kick( events, mobile, profile, start, 50 );
	check( free.digest() == receipt, "Enemy counted a repeated event" );
	stopped.advance( SimulationTick, [&]( V3 from, V3 to, float radius ) {
		check( simd_all( from == start ) && radius == 50 && to.x > from.x && to.y > from.y, "Wall query" );
		to.x = from.x;
		return to;
	} );
	free.advance( SimulationTick, openSpace );
	check( stopped.offsetCm().x == 0 && free.offsetCm().x > 0 && stopped.offsetCm().y == free.offsetCm().y,
		   "Clipping lost tangent" );
	auto replay = free;
	float peak = 0;
	for ( int i = 0; i < 300; ++i ) {
		peak = std::max( peak, simd_length( free.offsetCm() ) );
		free.advance( SimulationTick, openSpace );
		replay.advance( SimulationTick, openSpace );
		stopped.advance( SimulationTick, openSpace );
		check( free.digest() == replay.digest() && stopped.offsetCm().x == 0,
			   "Divergence or delayed wall push" );
	}
	check( peak > 0 && peak < 18 && !free.active() && !stopped.active() &&
			   !simd_length_squared( free.offsetCm() ),
		   "No recovery" );
	invalid( [&] { free.advance( NAN, openSpace ); } );
	invalid( [&] { free.kick( events, mobile, profile, start, -1 ); } );
	for ( unsigned n = 2; n < 150; ++n ) {
		events.clear();
		apply( events, sample( n, mobile, V3{ 1, 0, 0 } ) );
		free.kick( events, mobile, { 1, 300 }, start, 50 );
		free.advance( SimulationTick, openSpace );
		check( simd_length( free.offsetCm() ) <= 18.001f, "Successive impulses left the encounter" );
	}
	std::printf(
		"RecoilTest: peak %.4f cm, clipping, opposite impulses, pin, duplicate, recovery and replay passed.\n",
		peak );
}
} // namespace
int main() {
	mobileTransfer();
	parry();
	recipients();
	displacement();
}
