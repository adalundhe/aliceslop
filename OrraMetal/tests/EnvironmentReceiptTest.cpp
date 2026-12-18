// Synthetic post-solve contacts exercise dispatch, publication and
// motion accounting independently of the world solver.
#include "Game/Combat/Exchange.hpp"
#include "Game/Physics/Driven.hpp"
#include "Game/Physics/Environmental.hpp"
#include "Game/Physics/Transfer.hpp"
#include <limits>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>

namespace {
using namespace orra;
using namespace orra::impact;
using physics::Arrival;
using physics::Material;

using Ingress = EnvironmentCommit ( Exchange::* )( const Registry&, const Arrival&, const Injuries& ) noexcept;
static_assert( std::is_same_v<decltype( &Exchange::environment ), Ingress> );
constexpr uint32_t active = 240021, other = 240022;
const Injuries playerState{};
constexpr uint64_t ticket = ( 1ull << 38 ) + 11;
void check( bool ok, std::source_location line = std::source_location::current() ) {
	if ( !ok )
		throw std::logic_error( "Environment receipt failed at line " + std::to_string( line.line() ) );
}

struct Fixture {
	Registry world;
	physics::DriveBindings drivers;
	Exchange exchange;
	void add( uint32_t id ) {
		const auto owner = world.create();
		check( world.bind( id, owner ) );
		attachContact( world, owner, id );
		physics::attachCharacter( world, owner, id );
		drivers.attach( world, owner, id,
						id == nell ? physics::patterns::Receiver : physics::patterns::PairedPalm );
	}
	void begin() {
		const auto bound = exchange.bind( &world );
		Receiver r{};
		for ( auto& m : r.frame )
			m = matrix_identity_float4x4;
		r.gloves.body.put( applause::Receipt::Free, { 6, -11, 102 }, 4, anatomy::ForearmL );
		r.gloves.body.put( applause::Receipt::Legs, { 0, 9, 9 }, 5, anatomy::FootR );
		exchange.begin( r, {}, SimulationTick );
	}
	Fixture() {
		for ( auto id : { nell, active, other } )
			add( id );
		exchange.select( active );
		begin();
		begin();
	}
	Arrival contact( uint32_t id, bool landing = false ) const {
		const auto* owner = world.get<physics::Driven>( world.resolve( id ) );
		check( owner && owner->shape.state.instance == id );
		// Synthetic suffixes follow DriveFrame's WornFrame and
		// ArticulatedFrame. Only the placement owner supplies the root.
		Arrival a{};
		a.serial = ticket;
		a.source = 0x4000000012345678ull;
		a.instance = id;
		a.site = owner->shape.state.root;
		if ( landing ) {
			a.site |= 0xffffu;
			a.source = 0x1000000000000042ull;
			a.part = UINT8_MAX;
			a.cause = Arrival::Cause::Landing;
			a.appliedToRecipient = true;
			a.worldCm = { 0, 9, 0 };
			a.normal = { 0, 0, 1 };
			a.relativeMps = { 0, 0, -4 };
			a.impulseNs = { 0, 0, 8 };
			a.bindNormal = { 0, 0, -1 };
		} else {
			if ( id == nell ) {
				a.part = anatomy::ForearmL;
				a.site |= ( unsigned( a.part ) << 8 ) | 1;
			} else {
				a.part = 7;
				a.site |= 0x101u; // First sample on the second palm.
			}
			a.worldCm = { 10, -11, 102 };
			a.normal = { -1, 0, 0 };
			a.relativeMps = { 4, -1, 0 };
			a.impulseNs = { -8, 1, 0 };
			a.slidingJ = .5;
			a.bindNormal = { 0, 1, 0 };
		}
		a.material = Material::Limestone;
		a.bindCm = { 2, 1, 3 };
		a.chart = true;
		a.fraction = .375f;
		a.patchAreaCm2 = 8.f;
		a.dissipatedJ = 25;
		a.recipientJ = 12.5;
		if ( landing ) {
			a.chart = false;
			a.bindCm = a.bindNormal = {};
			a.patchAreaCm2 = 0;
		}
		return a;
	}
	void reject( const Arrival& a ) {
		const auto prior = exchange.digest();
		const auto loss = exchange.injuries( active ).snapshot();
		check( !exchange.environment( world, a, playerState ) );
		check( exchange.digest() == prior && exchange.injuries( active ).snapshot() == loss );
	}
};

void event( const Event& e, const Arrival& a ) {
	const auto& h = e.hit;
	check( h.valid() && h.recipient == a.instance && h.site.part == a.part );
	check( !h.guarded && !h.stroke && !e.turned() && !e.reply().serial() );
	check( simd_all( h.contact.pointCm == a.worldCm ) && h.contact.fraction == a.fraction &&
		   simd_all( h.contact.normal == a.normal ) && simd_all( h.contact.velocityMps == -a.relativeMps ) );
	check( simd_all( h.site.bindCm == a.bindCm ) && simd_all( h.site.facing == a.bindNormal ) );
	const auto& t = e.response.transfer;
	check( simd_all( t.impulseNs == a.impulseNs ) && t.energyJ == float( a.recipientJ ) &&
		   h.external.source == a.source && h.external.serial == a.serial && h.external.site == a.site &&
		   h.serial < a.serial && t.areaCm2 == a.patchAreaCm2 && e.response.outcome.lost > 0 );
}

void payment( const Events& events, const Arrival& a ) {
	check( events.size() == 1 );
	event( *events.begin(), a );
	combat::Recoil motion;
	const combat::Mobility body{ 100.f, 100.f }; // Unit conversion is exactly one.
	const auto first = motion.receive( events, a.instance, body );
	const V3 expected = a.appliedToRecipient ? V3{} : a.impulseNs;
	check( simd_all( first.deltaCmps == expected ) );
	const auto paid = motion.digest();
	check( simd_all( motion.receive( events, a.instance, body ).deltaCmps == V3{} ) &&
		   motion.digest() == paid );
}

Record player( Fixture& f, const Arrival& a ) {
	const auto& batch = f.exchange.delivered();
	check( batch.valid() && batch.count == 1 && batch.addressed == f.world.resolve( nell ) &&
		   f.exchange.returns().empty() && !f.exchange.intercept().emitter );
	const auto& h = batch.records[0];
	ContactState state{ batch.addressed, {} };
	Events observations;
	const auto result = prepare( f.world, state.wounds, h, anatomy::tissue( h.site.part ) );
	check( result && result.value().publish( f.world, state, observations ) );
	const auto after = state.wounds.snapshot();
	check( after.vitals.life < combat::Vitality::full && after.surface.front().site.part == a.part );
	check( !result.value().publish( f.world, state, observations ) && state.wounds.snapshot() == after );
	payment( observations, a );
	return after;
}

void routes() {
	Fixture original;
	auto replay = original;
	auto already = original;
	auto a = original.contact( nell );
	check( original.exchange.environment( original.world, a, playerState ) );
	check( replay.exchange.environment( replay.world, a, playerState ) );
	check( replay.exchange.digest() == original.exchange.digest() );
	const auto receipt = player( original, a );
	check( player( replay, a ) == receipt );
	auto copy = original;
	copy.reject( a );
	original.reject( a );
	--a.serial;
	original.reject( a );
	++a.serial;
	a.appliedToRecipient = true;
	original.reject( a );
	// Equal physical contact and work, with only motion ownership changed.
	check( already.exchange.environment( already.world, a, playerState ) );
	check( player( already, a ) == receipt );
	check( already.exchange.digest() != original.exchange.digest() );
	original.begin();
	original.reject( a );
	Fixture touchdown;
	auto land = touchdown.contact( nell, true );
	check( touchdown.exchange.environment( touchdown.world, land, playerState ) );
	check( !touchdown.exchange.delivered().count );
	const auto& support = touchdown.exchange.delivered().support;
	check( support.active() && support.recipient == nell && simd_all( support.impulseNs == V3{} ) );
	touchdown.reject( land );
}

void opponent() {
	Fixture f;
	f.reject( f.contact( other ) );
	auto a = f.contact( active );
	check( f.exchange.environment( f.world, a, playerState ) );
	check( !f.exchange.delivered().count && !f.exchange.intercept().emitter &&
		   !f.exchange.injuries( other ).active() );
	const auto& log = f.exchange.injuries( active );
	check( log.vitals().life < combat::Vitality::full && log.snapshot().surface.front().site.part == a.part );
	payment( f.exchange.returns(), a );
	f.reject( a );
	auto copy = f;
	f.begin();
	copy.begin();
	f.reject( a );
	copy.reject( a );
	check( f.exchange.digest() == copy.exchange.digest() && f.exchange.returns().empty() );
}

void physicalOnly() {
	Fixture f;
	auto a = f.contact( nell );
	a.chart = false;
	a.bindCm = a.bindNormal = {};
	a.patchAreaCm2 = 0;
	check( f.exchange.environment( f.world, a, playerState ) );
	f.reject( a );
	++a.serial;
	check( f.exchange.environment( f.world, a, playerState ) );
	const auto& delivered = f.exchange.delivered();
	check( delivered.loaded() && !delivered.count && delivered.valid() && delivered.support.count == 2 );
	Events changes;
	check( changes.carry( delivered.support ) && !changes.carry( delivered.support ) );
	Injuries history;
	check( history.admitSupport( delivered.support, nell ) );
	const auto stored = history.digest();
	auto extended = delivered.support;
	check( extended.include( extended.serial + 1, nell, V3{ 1, 0, 0 }, 33, 20, 10 ) );
	check( !history.admitSupport( extended, nell ) && !history.admitSupport( delivered.support, nell ) &&
		   stored == history.digest() && !history.active() );
	combat::Recoil motion;
	const combat::Mobility body{ 100.f, 1000.f };
	const auto expected = 2.f * a.impulseNs;
	check( simd_all( motion.receive( changes, nell, body ).impulseNs == expected ) );
	check( simd_all( motion.receive( changes, nell, body ).impulseNs == V3{} ) );
	f.exchange.resetEncounter();
	f.exchange.select( active );
	f.begin();
	f.reject( a );
	++a.serial;
	check( f.exchange.environment( f.world, a, playerState ) );
	auto other = a;
	other.instance = active;
	other.site = f.contact( active ).site;
	other.part = f.contact( active ).part;
	++other.serial;
	check( f.exchange.environment( f.world, other, playerState ) );
	const auto& journal = f.exchange.returns();
	check( !journal.size() && journal.loaded() && !f.exchange.injuries( active ).active() );
	check( simd_all( motion.receive( journal, active, body ).impulseNs == a.impulseNs ) );
}
void lightContact() {
	for ( auto id : { nell, active } )
		for ( bool paid : { false, true } ) {
			Fixture f;
			auto a = f.contact( id );
			a.appliedToRecipient = paid;
			a.dissipatedJ = .002;
			a.recipientJ = .001;
			a.slidingJ = 0;
			a.relativeMps = { .1f, 0, 0 };
			a.impulseNs = { -.04f, 0, 0 };
			const auto receipt = f.exchange.environment( f.world, a, playerState );
			const auto& batch = f.exchange.delivered();
			const auto& events = f.exchange.returns();
			const auto& load = id == nell ? batch.support : events.load();
			const V3 expected = paid ? V3{} : a.impulseNs;
			check( receipt && !batch.count && !events.size() && load.valid() && load.count == 1 &&
				   load.recipient == id && load.serial == receipt.serial &&
				   simd_all( load.impulseNs == expected ) && simd_all( receipt.impulseNs == expected ) );
			f.reject( a );
			Events observed;
			check( observed.carry( load ) );
			combat::Recoil motion;
			const combat::Mobility body{ 100.f, 100.f };
			check( simd_all( motion.receive( observed, id, body ).impulseNs == expected ) &&
				   simd_all( motion.receive( observed, id, body ).impulseNs == V3{} ) );
			// A later material hit still has its slot and its own serial.
			a = f.contact( id );
			++a.serial;
			check( f.exchange.environment( f.world, a, playerState ) );
			check( load.count == 1 && batch.count + events.size() == 1 );
		}
}
void invalid() {
	for ( auto id : { nell, active } ) {
		Fixture f;
		const auto a = f.contact( id );
		const auto reject = [&]( const auto& change ) {
			auto wrong = a;
			change( wrong );
			f.reject( wrong );
		};
		reject( []( auto& q ) { q.serial = 0; } );
		reject( []( auto& q ) { q.source = 0; } );
		reject( []( auto& q ) { q.site = 0; } );
		reject( []( auto& q ) { q.chart = false; } );
		reject( []( auto& q ) { q.part = UINT8_MAX; } );
		reject( []( auto& q ) { q.bindNormal = {}; } );
		reject( []( auto& q ) { q.material = Material::None; } );
		reject( []( auto& q ) { q.relativeMps = -q.relativeMps; } );
		reject( []( auto& q ) { q.impulseNs = -q.impulseNs; } );
		reject( []( auto& q ) { q.dissipatedJ = q.slidingJ = 0; } );
		reject( []( auto& q ) { q.slidingJ = q.dissipatedJ + 1; } );
		reject( []( auto& q ) { q.patchAreaCm2 = 0; } );
		reject( []( auto& q ) { q.fraction = std::numeric_limits<float>::quiet_NaN(); } );
		check( f.exchange.environment( f.world, a, playerState ) );
	}
	Fixture stale;
	const auto previous = stale.contact( nell );
	check( stale.world.destroy( stale.world.resolve( nell ) ) );
	stale.add( nell );
	stale.reject( previous );
	stale.begin();
	stale.reject( previous );
	const auto current = stale.contact( nell );
	check( current.site != previous.site && stale.exchange.environment( stale.world, current, playerState ) );
}
} // namespace

int main() {
	routes();
	lightContact();
	physicalOnly();
	opponent();
	invalid();
}
