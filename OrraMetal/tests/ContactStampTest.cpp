// A component restored before publication cannot grant an earlier
// observation retroactive authority. Use the two-site campaign fixture.
#include "Game/Combat/Exchange.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <source_location>
#include <stdexcept>
#include <string>

namespace {
using namespace orra;
using namespace orra::impact;
constexpr uint32_t actor = 4207, other = 4208;

void check( bool ok, std::source_location p = std::source_location::current() ) {
	if ( !ok )
		throw std::logic_error( "Contact stamp line " + std::to_string( p.line() ) );
}

enum class Channel { Independent, Palm, Restamp, AfterGather, BetweenSamples, DuringScan, OtherComponent };
void inspect( uint32_t changed, bool remove, Channel channel ) {
	Registry world;
	for ( auto id : { actor, other, nell } ) {
		const auto owner = world.create();
		check( world.bind( id, owner ) );
		attachContact( world, owner, id );
	}
	Receiver r{};
	for ( auto& m : r.frame )
		m = matrix_identity_float4x4;
	r.gloves.body.put( applause::Receipt::Edging, { 18, 0, 114 }, 3.5f, anatomy::Carried );
	r.gloves.body.put( applause::Receipt::Trunk, { 0, 0, 114 }, 7.f, anatomy::Thorax );
	Exchange x;
	const auto binding = x.bind( &world );
	x.select( actor );
	x.begin( r, {}, SimulationTick );
	x.finishFlights();
	const auto owner = world.resolve( changed );
	const auto disconnect = [&] {
		if ( channel == Channel::OtherComponent )
			check( world.remove<Protection>( owner ) );
		else
			check( remove ? world.remove<ContactBody>( owner ) : world.replace( owner, ContactBody{ 9001 } ) );
	};
	const auto reconnect = [&] {
		if ( channel == Channel::OtherComponent )
			check( world.attach( owner, Protection{} ) );
		else
			check( remove ? world.attach( owner, ContactBody{ changed } )
						  : world.replace( owner, ContactBody{ changed } ) );
		check( world.resolve( changed ) == owner );
	};

	const bool connected = changed == other || channel == Channel::OtherComponent;
	if ( channel == Channel::BetweenSamples ) {
		disconnect();
		reconnect();
	}
	x.begin( r, {}, SimulationTick );
	check( x.ready() == ( connected || channel != Channel::BetweenSamples ) );
	Crossing at;
	const auto gather = [&] { x.gather( at, { { 35, 0, 114 }, { -5, 0, 114 } }, 1, 0 ); };
	if ( channel == Channel::BetweenSamples ) {
		gather();
	} else if ( channel == Channel::DuringScan ) {
		// start/finish alone cannot see a withdrawal inside the producer.
		x.start();
		disconnect();
		x.sample( 0, { 17, 0, 114 }, 1.f, false );
		reconnect();
		check( !x.finish().arrived() );
		gather();
	} else {
		if ( channel == Channel::AfterGather )
			gather();
		disconnect();
		if ( channel != Channel::AfterGather )
			gather();
		if ( channel == Channel::Palm )
			at = x.palm( at, 0 );
		reconnect();
		if ( channel == Channel::Restamp )
			at = x.palm( at, 0 );
	}
	const auto before = x.digest();
	const bool paid = at.arrived() && x.commit( r, { impact::Object::Stone, Action::Strike, 2, { 3, 3 } }, at,
												{ {}, { 1, 0, 0 }, 0 }, { Medium::Iron, 10 }, false );
	check( paid == connected );
	if ( !paid )
		check( x.digest() == before && x.returns().empty() && !x.delivered().loaded() );
	x.finishFlights();
	check( x.injuries( actor ).active() == paid && x.delivered().count == unsigned( paid ) &&
		   x.returns().size() == unsigned( paid ) );
}
} // namespace

int main() {
	for ( auto channel : { Channel::Independent, Channel::Palm, Channel::Restamp, Channel::AfterGather,
						   Channel::BetweenSamples, Channel::DuringScan, Channel::OtherComponent } )
		for ( auto id : { other, actor, nell } )
			for ( bool remove : { false, true } )
				inspect( id, remove, channel );
}
