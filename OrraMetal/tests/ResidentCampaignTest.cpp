// Public Exchange only. CampaignType street keys in x 1..174 and y 11..27.
// Synthetic stationary supports and a moving probe exercise actual paired
// settlement. This is independent of street navigation and asset loading.
#include "Game/Combat/Exchange.hpp"
#include <cstdio>
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <source_location>
#include <stdexcept>
#include <string>

namespace {
using namespace orra;
using namespace orra::impact;
constexpr std::array cells{ 64628u, 64706u, 64710u, 64726u, 64729u, 65120u, 65149u, 65153u, 65405u, 65844u,
							66253u, 66266u, 66320u, 66623u, 66709u, 66732u, 66740u, 67536u, 67574u, 67871u,
							67900u, 67929u, 68237u, 68626u, 68746u, 69143u, 69436u, 69440u, 69538u, 69541u,
							69846u, 69863u, 70255u, 70296u, 70322u, 70339u, 71115u, 71128u };
constexpr uint32_t resident( size_t i ) {
	return 240001u + cells.at( i );
}
static_assert( std::adjacent_find( cells.begin(), cells.end(), std::greater_equal<>{} ) == cells.end() );

void check( bool ok, std::source_location at = std::source_location::current() ) {
	if ( !ok )
		throw std::logic_error( "Resident campaign line " + std::to_string( at.line() ) );
}

struct Visit {
	Registry world;
	Exchange exchange;
	Receiver receiver{};
	uint64_t serial = 0;
	Entity admit( uint32_t id ) {
		const auto e = world.create();
		check( world.bind( id, e ) );
		attachContact( world, e, id );
		return e;
	}
	Visit() {
		admit( nell );
		for ( auto& m : receiver.frame )
			m = matrix_identity_float4x4;
		auto& body = receiver.gloves.body;
		body.put( applause::Receipt::Edging, { 18, 0, 114 }, 3.5f, anatomy::Carried );
		body.put( applause::Receipt::Trunk, { 0, 0, 114 }, 7.f, anatomy::Thorax );
	}
	void step( float seconds, ResidentActivity activity = {} ) {
		exchange.begin( receiver, {}, seconds, []( uint32_t, combat::AnchorResponse& ) {}, nullptr, activity );
		exchange.finishFlights();
	}
	Crossing gather( uint32_t id ) {
		exchange.select( id );
		step( SimulationTick );
		exchange.begin( receiver, {}, SimulationTick );
		Crossing at;
		exchange.gather( at, { { 35, 0, 114 }, { -5, 0, 114 } }, 1, 0 );
		check( exchange.ready() && at.arrived() && at.emitter == id && at.source == world.resolve( id ) );
		return at;
	}
	bool commit( const Crossing& at, size_t chart ) {
		return exchange.commit( receiver, { impact::Object::Stone, Action::Strike, 2, { 3, 3 } }, at,
								{ { float( chart ), 0, 0 }, { 1, 0, 0 }, 0 }, { Medium::Iron, 10 }, false );
	}
	void reject( const Crossing& at ) {
		const auto before = exchange.digest();
		check( !commit( at, 0 ) && exchange.digest() == before && exchange.returns().empty() &&
			   !exchange.delivered().loaded() );
	}
	uint32_t settle( const Crossing& at, size_t i ) {
		check( commit( at, i ) && !commit( at, i ) );
		exchange.finishFlights();
		check( exchange.returns().size() == 1 && exchange.delivered().count == 1 );
		const auto& event = *exchange.returns().begin();
		const auto& received = exchange.delivered().lastContact();
		++serial;
		check( event.hit.source == nell && event.hit.recipient == resident( i ) && event.hit.serial == serial &&
			   received.source == resident( i ) && received.recipient == nell && received.serial == serial &&
			   !event.reply().serial() && event.response.outcome.lost );
		const auto& injured = exchange.injuries( resident( i ) );
		check( injured.physical() && injured.part( 0 ).integrityLoss > 0 && injured.vitals().reclaimTicks &&
			   injured.vitals().quietTicks == combat::Vitality::delay );
		return injured.vitals().life;
	}
};

auto campaign( bool reverse ) {
	Visit v;
	auto& x = v.exchange;
	auto& world = v.world;
	const auto binding = x.bind( &world );
	std::array<uint32_t, cells.size()> life{};
	for ( size_t i = 0; i < cells.size(); ++i ) {
		const auto id = resident( i );
		const auto owner = v.admit( id );
		check( !x.injuries( id ).active() );
		life[i] = v.settle( v.gather( id ), i );
		check( life[i] && life[i] < combat::Vitality::full );
		x.select( 0 );
		check( world.destroy( owner ) );
		v.step( 2.f );
		const auto during = x.injuries( id ).vitals();
		check( during.life == life[i] && !during.reclaimTicks && during.quietTicks == 240 &&
			   !x.injuries( id ).atRest() && x.injuries( id ).nextVitalChange() == 2. );
	}
	// Fully settle transient load and mark ageing while all owners are absent.
	for ( unsigned n = 0; n < 30; ++n )
		v.step( 60.f );
	std::array<uint64_t, cells.size()> frozen{};
	for ( size_t i = 0; i < cells.size(); ++i ) {
		const auto& w = x.injuries( resident( i ) );
		check( w.physical() && w.part( 0 ).integrityLoss > 0 && w.vitals().life == life[i] && !w.awake() &&
			   !w.atRest() && std::isinf( w.nextVitalChange() ) );
		const auto marks = w.marks();
		check( std::any_of( marks.begin(), marks.end(), [&]( const auto& mark ) {
			return mark.active() && mark.site.bindCm.x == float( i ) && mark.material == Medium::Iron;
		} ) );
		frozen[i] = w.digest();
	}

	// The registration order can change, the campaign contact order cannot.
	constexpr auto first = resident( 0 ), last = resident( cells.size() - 1 );
	v.admit( reverse ? last : first );
	v.admit( reverse ? first : last );
	const auto former = world.resolve( last );
	const auto stale = former.send( RestRequest{ last, { true, false, false, false, false, false, false } } );
	const ResidentActivity occupied{ .stroke = first };
	v.step( 1.f / 240, occupied );
	check( !x.injuries( first ).atRest() && x.injuries( last ).atRest() &&
		   x.injuries( last ).snapshot().residual == 32768 );
	check( world.destroy( former ) );
	v.step( 1.f, occupied );
	const auto current = v.admit( last );
	check( current != former && !stale.run( Context<ContactServices>{ world, { x.injuries( last ) } } ) );
	check( world.replace( current, ContactBody{ first } ) );
	v.step( 1.f, occupied );
	check( !x.injuries( last ).atRest() && x.injuries( last ).vitals().life == life.back() &&
		   x.injuries( last ).snapshot().residual == 32768 );
	check( world.replace( current, ContactBody{ last } ) );
	v.step( 1.f / 240, occupied );
	check( x.injuries( last ).vitals().life == life.back() + 3 &&
		   x.injuries( first ).vitals().life == life.front() );
	v.step( 60.f, occupied );
	check( x.injuries( last ).vitals().life == combat::Vitality::full && x.injuries( last ).physical() &&
		   x.injuries( last ).part( 0 ).integrityLoss > 0 && !x.injuries( last ).awake() &&
		   x.injuries( first ).vitals().life == life.front() );

	const auto old = v.gather( first );
	check( world.destroy( old.source ) );
	const auto replacement = v.admit( first );
	check( replacement != old.source );
	v.reject( old );
	x.finishFlights();
	v.step( SimulationTick );
	check( x.changedOwner() && !x.ready() );
	const auto fresh = v.gather( first );
	v.reject( old );
	auto forged = fresh;
	forged.source = old.source;
	v.reject( forged );
	forged.source = current;
	v.reject( forged );
	forged = fresh;
	forged.emitter = last;
	v.reject( forged );
	const auto prior = x.injuries( first ).part( 0 ).integrityLoss;
	const auto balance = x.injuries( first ).vitals().life;
	check( prior > 0 && v.settle( fresh, 0 ) < balance && x.injuries( first ).part( 0 ).integrityLoss > prior );
	for ( size_t i = 1; i + 1 < cells.size(); ++i )
		check( x.injuries( resident( i ) ).digest() == frozen[i] );
	x.dismiss( resident( 1 ) );
	check( !x.injuries( resident( 1 ) ).active() && x.injuries( resident( 2 ) ).digest() == frozen[2] );
	for ( size_t i = 0; i < cells.size(); ++i )
		frozen[i] = x.injuries( resident( i ) ).digest();
	x.resetEncounter();
	for ( size_t i = 0; i < cells.size(); ++i )
		check( !x.injuries( resident( i ) ).active() );
	return frozen;
}
} // namespace

int main() try {
	const auto ordered = campaign( false );
	check( ordered == campaign( true ) );
	std::puts( "38 lasting injuries, dormant clocks, restored authority, registration order and stale refusal "
			   "passed" );
	return 0;
} catch ( const std::exception& e ) {
	std::fprintf( stderr, "%s\n", e.what() );
	return 1;
}
