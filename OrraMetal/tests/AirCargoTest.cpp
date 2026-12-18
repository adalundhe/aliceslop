#include "Game/Physics/AirHistory.hpp"
#include "Game/Physics/RigidQuery.hpp"
#include "Game/Physics/Shelter.hpp"
#include <cstdio>
#include <stdexcept>

namespace {
using namespace orra;
using namespace orra::physics;
namespace air = orra::physics::field;
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}
void verify( const air::AirCargo& cargo ) {
	const auto& t = cargo.balance();
	air::Budget live;
	for ( const auto& c : cargo.active() ) {
		check( c.kg > 0 && c.heatJ >= 0 && c.areaCm2() > 0 && simd_length_squared( c.localCm ) < 1.e14f,
			   "Invalid survivor" );
		live.add( c.kg, c.heatJ );
	}
	const double mass = t.offered.kg - live.kg - t.settled.kg - t.retired.kg - t.refused.kg;
	const double heat =
		t.offered.heatJ - live.heatJ - t.settled.heatJ - t.retired.heatJ - t.refused.heatJ - t.cooledJ;
	check( std::abs( mass ) < 1.e-14 + t.offered.kg * 1.e-10, "Airborne mass ledger" );
	check( std::abs( heat ) < 1.e-11 + t.offered.heatJ * 1.e-10, "Airborne heat ledger" );
}
void ports() {
	Registry first;
	air::Vents v;
	std::vector<air::Mouth> source;
	for ( unsigned i = 0; i < 58; ++i )
		source.push_back( { { float( i * 4 ), 0, 8 }, i + 1, 23, City::Source::Brazier } );
	v.publish( first, source );
	const auto supply = []( const air::Mouth& ) { return air::Supply{ 12, .9f, .3f, false }; };
	unsigned emitted = 0;
	auto count = [&]( const air::Release& r ) {
		check( r.massKg[1] > 0 && r.worldCm.x == float( ( r.source - 1 ) * 4 ), "Lost fixed outlet" );
		++emitted;
	};
	v.advance( first, 0, supply, count );
	const auto rev = v.glowRevision();
	check( v.glow().size() == 58 && rev && emitted == 0, "Visible source accrued history" );
	const auto firstID = v.glow()[0].source;
	check( v.glow()[1].source != firstID, "Shared emission identity" );
	auto w = v;
	auto second = first;
	std::reverse( source.begin(), source.end() );
	w.publish( second, source );
	v.advance( first, 1. / 12., supply, count );
	w.advance( second, 1. / 12., supply, count );
	check( emitted == 116 && v.glowRevision() == rev && w.glowRevision() == rev && v.digest() == w.digest(),
		   "Source history changed on reorder" );
	Entity owner{};
	first.each<air::Vent>( [&]( Entity e, const auto& vent ) {
		if ( vent.outlet.state.id == firstID )
			owner = e;
	} );
	check( bool( owner ), "Unbound outlet" );
	const auto* c = first.get<air::Vent>( owner );
	const auto old = c->outlet.mutation.last;
	const auto duplicate = owner.send( air::Discharge{ firstID, old, 1. / 12. } );
	check( !duplicate.run( Context<air::Supply>{ first, supply( c->outlet.state ) } ), "Replayed supply" );
	auto reject = source;
	reject.push_back( source[0] );
	bool bad = false;
	try {
		v.publish( first, reject );
	} catch ( const std::logic_error& ) {
		bad = true;
	}
	check( bad && v.size() == 58, "Invalid publication admitted" );
	v.clear( first );
	check( v.glow().empty() && !first.alive( owner ) && second.alive( owner ), "Crossed snapshot on release" );
	w.clear( second );
}
void flight() {
	air::AirCargo cargo;
	air::Release e;
	e.worldCm = { 0, 0, 35 };
	e.temperatureK = 1000;
	e.seed = 781;
	e.serial = 1;
	e.source = 1;
	e.radiusCm = 6;
	e.spread = .6f;
	e.outflowMps = 1.2f;
	e.massKg = { .00013, .000013, .00004, .000003 };
	cargo.supply( e, {}, 295 );
	verify( cargo );
	check( cargo.active().size() >= 4, "Lost product" );
	std::array<bool, unsigned( FieldKind::Count )> seen{};
	for ( const auto& c : cargo.active() )
		seen[unsigned( c.kind )] = true;
	for ( auto k : air::products )
		check( seen[unsigned( k )], "Missing class" );
	const auto before = cargo.digest();
	auto copy = cargo;
	air::AirHistory tape;
	std::array<FieldBatch, 256> rows{};
	air::Observer view{ {}, {}, matrix_identity_float4x4, false };
	view.clip.columns[0] = V4{ .95f, 0, 0, 0 };
	view.clip.columns[1] = V4{ 0, 1.69f, 0, 0 };
	view.clip.columns[2] = V4{ 0, 0, 0, 1 };
	view.clip.columns[3] = V4{ 0, 0, 2, 0 };
	check( tape.write( cargo.active(), {}, 22, view, rows ) == cargo.active().size() &&
			   rows.front().prior.w < 0,
		   "Stale history at birth" );
	for ( size_t i = 0; i < cargo.active().size(); ++i )
		check( std::abs( rows[i].lanes * rows[i].grain.y - cargo.active()[i].areaCm2() ) < 1.e-5,
			   "Optical packet duplicated" );
	const V3 shift{ 2500, -2500, 0 };
	copy.shift( -shift );
	check( tape.write( copy.active(), shift, 22, view, rows ) == copy.active().size() && rows[0].prior.w > 0 &&
			   simd_distance( rows[0].centre.xyz, rows[0].prior.xyz ) < .001f,
		   "Plume moved on rebase" );
	view.cut = true;
	const auto n = tape.write( cargo.active(), {}, 22, view, rows );
	check( n && rows[n - 1].prior.w < 0, "Plume retained cut" );
	const Collider ground{
		.id = 190, .shape = { Geometry::Box, { 1000, 1000, 20 } }, .positionCm = { 0, 0, -20 } };
	RigidIndex scene;
	scene.build( { &ground, 1 } );
	Shelter cover;
	unsigned deposits = 0;
	auto receive = [&]( uint64_t receiver, V3 local, const surface::Parcel& q ) {
		check( receiver == 190 && std::abs( local.z - 20 ) < .012f && surface::settled::valid( q ),
			   "Air contact chart" );
		++deposits;
		return surface::Receipt{ surface::Status::Partial, .5 * q.kg, .5 * q.kg, .5 * q.heatJ, .5 * q.heatJ };
	};
	const air::Forcing weather{ { .44f, -.2f, 0 }, earth, 0, 0, 0, 22.f, .8f };
	for ( int i = 0; i < 2400 && !cargo.active().empty(); ++i ) {
		cargo.step( scene, cover, weather, {}, receive );
		if ( i % 30 == 0 )
			verify( cargo );
	}
	verify( cargo );
	check( cargo.active().empty() && deposits && cargo.balance().settled.kg > 0 && cargo.balance().cooledJ > 0,
		   "Unsupported deposit" );
	check( copy.digest() != before && copy.active().size() == n, "Cargo snapshot changed" );
	const surface::Lift lift{ 190,	   {},	 V3{ 0, 0, 0 }, V3{ 0, 0, 1 }, FieldKind::Dust,
							  .000001, .012, .000002,		.0001,		   .00002f };
	check( cargo.lift( lift ) && cargo.balance().reentrained == 1 &&
			   std::abs( cargo.active()[0].velocityMps.z - 2 ) < .00001,
		   "Lift changed kinetic energy" );
	verify( cargo );
	std::printf( "Multiple products. %u deposits, %.10g kg retained, %.9g J cooled\n", deposits,
				 cargo.balance().settled.kg, cargo.balance().cooledJ );
}
} // namespace
int main() {
	ports();
	flight();
}
