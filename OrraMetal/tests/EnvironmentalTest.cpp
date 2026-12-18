#include "Game/Combat/Environmental.hpp"
#include <limits>
#include <source_location>
#include <string>

namespace {
using namespace orra;
using namespace orra::impact;
using physics::Arrival;
using physics::Material;
void check( bool condition, std::source_location at = std::source_location::current() ) {
	if ( !condition )
		throw std::logic_error( "Environmental transfer line " + std::to_string( at.line() ) );
}
Entity attach( Registry& world, uint32_t id ) {
	const auto e = world.create();
	check( world.bind( id, e ) );
	attachContact( world, e, id );
	return e;
}
Arrival dynamic() {
	Arrival a{};
	a.serial = ( 1ull << 40 ) + 7;
	a.source = 0x4000000000000042ull;
	a.site = 0x2000000000000042ull;
	a.instance = nell;
	a.worldCm = { 4321, -87, 104 };
	a.normal = { -1, 0, 0 };
	a.impulseNs = { -4, 1, -.5f };
	a.relativeMps = { 3, -2, .25f };
	a.dissipatedJ = 4.0000000001;
	a.recipientJ = 1.5;
	a.slidingJ = .1250000001;
	a.fraction = .375f;
	a.material = Material::Iron;
	a.part = anatomy::ForearmL;
	a.bindCm = { 3, -2, 1 };
	a.bindNormal = { 0, 1, 0 };
	a.patchAreaCm2 = 3.25f;
	a.chart = true;
	return a;
}
Arrival landing() {
	auto a = dynamic();
	a.cause = Arrival::Cause::Landing;
	a.appliedToRecipient = true;
	a.normal = { 0, 0, 1 };
	a.impulseNs = { 0, 0, 4 };
	a.relativeMps = { 0, 0, -2 };
	a.slidingJ = 0;
	a.fraction = 1;
	a.material = Material::Limestone;
	a.part = UINT8_MAX;
	a.chart = false;
	a.patchAreaCm2 = 0;
	a.bindCm = a.bindNormal = {};
	a.site = ( a.site & ~0xffffull ) | 0xffffu;
	a.source = 0x1000000000000042ull;
	return a;
}
void directions() {
	Registry world;
	const auto owner = attach( world, nell );
	const Injuries wounds;
	const auto prior = wounds.digest();
	for ( auto a : { dynamic(), landing() } ) {
		const auto original = a;
		const auto effect = owner.send( EnvironmentRequest{ a } );
		a = {};
		for ( int read = 0; read < 2; ++read ) {
			const auto out =
				effect.run( Context<EnvironmentServices>{ world, { wounds, original.serial - 1 } } );
			check( out && out.value().accepted );
			const auto& q = out.value();
			check( simd_all( q.contact.pointCm == original.worldCm ) &&
				   simd_all( q.contact.normal == original.normal ) &&
				   simd_all( q.contact.velocityMps == -original.relativeMps ) &&
				   simd_all( q.contact.accelerationMps2 == V3{} ) &&
				   simd_all( q.impulseNs == original.impulseNs ) && q.contact.fraction == original.fraction );
			check( q.recipientJ == original.recipientJ && q.fitted == original.chart &&
				   q.dissipatedJ == original.dissipatedJ && q.slidingJ == original.slidingJ &&
				   q.material == original.material && q.patchAreaCm2 == original.patchAreaCm2 &&
				   q.appliedToRecipient == original.appliedToRecipient );
			check( q.site.part == original.part && simd_all( q.site.bindCm == original.bindCm ) &&
				   simd_all( q.site.facing == original.bindNormal ) && wounds.digest() == prior );
		}
		for ( auto cursor : { original.serial, original.serial + 1 } ) {
			const auto stale = effect.run( Context<EnvironmentServices>{ world, { wounds, cursor } } );
			check( !stale && std::get<Fault>( stale.error() ) == Fault::Stale );
		}
	}
}
void invalid() {
	Registry world;
	const auto owner = attach( world, nell );
	const Injuries wounds;
	constexpr auto inf = std::numeric_limits<float>::infinity();
	constexpr auto nan = std::numeric_limits<double>::quiet_NaN();
	const auto attempt = [&]( const auto& change, Fault fault = Fault::Invalid ) {
		auto a = dynamic();
		change( a );
		const auto out =
			owner.send( EnvironmentRequest{ a } ).run( Context<EnvironmentServices>{ world, { wounds, 0 } } );
		check( !out && std::get<Fault>( out.error() ) == fault );
	};
	attempt( []( auto& a ) { a.instance = 66; }, Fault::WrongRecipient );
	attempt( []( auto& a ) { a.serial = 0; } );
	attempt( []( auto& a ) { a.source = 0; } );
	attempt( []( auto& a ) { a.site = 0; } );
	attempt( []( auto& a ) { a.chart = false; } );
	attempt( []( auto& a ) { a.part = anatomy::Count; } );
	attempt( []( auto& a ) { a.bindNormal = {}; } );
	attempt( []( auto& a ) { a.bindCm.z = inf; } );
	attempt( []( auto& a ) { a.material = Material::None; } );
	attempt( []( auto& a ) { a.material = Material::Count; } );
	attempt( []( auto& a ) { a.cause = Arrival::Cause( 255 ); } );
	attempt( []( auto& a ) {
		a = landing();
		a.appliedToRecipient = false;
	} );
	attempt( []( auto& a ) { a.fraction = -1; } );
	attempt( []( auto& a ) { a.normal = { 2, 0, 0 }; } );
	attempt( []( auto& a ) { a.worldCm.x = inf; } );
	attempt( []( auto& a ) { a.relativeMps.z = inf; } );
	attempt( []( auto& a ) { a.impulseNs.y = inf; } );
	attempt( []( auto& a ) { a.impulseNs = -a.impulseNs; } );
	attempt( []( auto& a ) { a.impulseNs = {}; } );
	attempt( []( auto& a ) { a.patchAreaCm2 = 0; } );
	attempt( []( auto& a ) { a.patchAreaCm2 = inf; } );
	attempt( []( auto& a ) { a.dissipatedJ = nan; } );
	attempt( []( auto& a ) { a.recipientJ = nan; } );
	attempt( []( auto& a ) { a.recipientJ = -1; } );
	attempt( []( auto& a ) { a.recipientJ = a.dissipatedJ + 1; } );
	attempt( []( auto& a ) { a.dissipatedJ = -1; } );
	attempt( []( auto& a ) { a.slidingJ = nan; } );
	attempt( []( auto& a ) { a.slidingJ = -1; } );
	attempt( []( auto& a ) { a.slidingJ = a.dissipatedJ + 1; } );
}
void quiet() {
	Registry world;
	const auto actor = attach( world, 83 );
	auto a = dynamic();
	a.instance = 83;
	a.part = Location::capacity - 1;
	a.fraction = 0;
	const Injuries sound;
	const auto read = [&]( const Injuries& before ) {
		return actor.send( EnvironmentRequest{ a } )
			.run( Context<EnvironmentServices>{ world, { before, 0 } } );
	};
	const auto control = read( sound );
	check( control && control.value().accepted );
	Record missing{};
	missing.parts[a.part] = { .disabled = true, .detached = true };
	const auto gone = read( Injuries( missing ) );
	check( gone && !gone.value().accepted );
	const auto rest = [&] {
		const auto out = read( sound );
		check( out && !out.value().accepted && !out.value().dissipatedJ &&
			   simd_all( out.value().impulseNs == V3{} ) );
	};
	a.relativeMps = -a.relativeMps;
	rest();
	a.relativeMps.x = 0;
	const auto slipping = read( sound );
	check( slipping && slipping.value().accepted && !slipping.value().fitted );
	a.relativeMps = {};
	a.recipientJ = a.dissipatedJ = a.slidingJ = 0;
	rest();
	a.relativeMps = dynamic().relativeMps;
	const auto elastic = read( sound );
	check( elastic && elastic.value().accepted && !elastic.value().fitted &&
		   simd_all( elastic.value().impulseNs == a.impulseNs ) );
	const auto pending = actor.send( EnvironmentRequest{ a } );
	check( world.remove<ContactBody>( actor ) );
	const auto absent = pending.run( Context<EnvironmentServices>{ world, { sound, 0 } } );
	check( !absent && std::get<orra::Delivery>( absent.error() ) == orra::Delivery::Unhandled );
	check( world.destroy( actor ) );
	const auto replacement = attach( world, 83 );
	check( replacement != actor );
	const auto retired = pending.run( Context<EnvironmentServices>{ world, { sound, 0 } } );
	check( !retired && std::get<orra::Delivery>( retired.error() ) == orra::Delivery::Stale );
}
} // namespace

int main() {
	directions();
	invalid();
	quiet();
}
