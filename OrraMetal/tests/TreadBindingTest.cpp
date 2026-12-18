// The current cooked mesh, resident characters, collision world and boot
// transforms. Two independent weather histories share one immutable shape.
#include "Game/Physics/Press.hpp"
#include "Game/Physics/World.hpp"
#include "Game/Runtime/Residency.hpp"
#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Runtime/Observe.hpp"
#include <cstdio>
#include <stdexcept>
using namespace orra;
using namespace orra::physics;
namespace {
void require( bool value, const char* what ) {
	if ( !value )
		throw std::runtime_error( what );
}
void place( int weather, bool rain ) {
	Registry entities;
	Residency live;
	Entity player, camera;
	live.initialize( entities, player, camera );
	auto model = std::make_unique<Nell>();
	model->load( entities, player );
	attachTreads( entities, player, model->mesh );
	const auto* sole = entities.get<tread::Outsole>( player );
	require( sole && sole->shape.base == &resources::TreadResponse::Welted, "Missing live support component" );
	auto panels = sole->shape.state;
	for ( unsigned i : { 0u, 1u } ) {
		auto& f = panels->sole[i];
		require( f.faces > 100 && f.points.size() > 1000 && f.areaM2() > .006 && f.areaM2() < .02,
				 "Unbound tread" );
		std::printf( "Tread %u %u faces %zu columns %.5f cm2 %.6f..%.6f cm\n", i, f.faces, f.points.size(),
					 1.e4 * f.areaM2(), f.low.z, f.high.z );
	}
	auto city = std::make_unique<City>();
	city->startWeather( weather );
	city->stream( V3{} );
	Rig rig;
	rig.attachDress( model->dress );
	rig.attachSettings( model->settings );
	Cast cast;
	cast.load();
	Procession actors;
	actors.load();
	actors.review( -1 );
	actors.step( 0, rig.position, {}, nullptr, nullptr, nullptr, &entities );
	cast.step( 0, rig.position, *city );
	live.publish( entities, cast, actors );
	actors.RegisterContact( cast );
	World world;
	world.reset( *city, rig.position, cast, entities );
	const auto before = world.digest();
	World copy;
	Registry owners;
	constexpr int split = 90, duration = 240;
	double peak = 0, minGap = 1.e9;
	int covered = 0;
	for ( int t = 1; t <= duration; ++t ) {
		city->weatherFor( SimulationTick, &entities );
		const auto wish = t < 100 ? V2{ 1, 0 } : t < 155 ? V2{ .8f, .6f } : V2{};
		rig.stepTick( wish, t < 115, *city, cast, t == 72, false, {}, false, {}, &entities );
		const auto pose = receiver( rig, rig.parryTarget() );
		actors.step( SimulationTick, rig.position, pose, nullptr, nullptr, nullptr, &entities );
		cast.step( SimulationTick, rig.position, *city );
		live.publish( entities, cast, actors );
		actors.RegisterContact( cast );
		const auto measure = [&]( World& w, Registry& registry ) {
			const auto state = rig.digest();
			w.step( *city, rig, pose, cast, actors, registry );
			w.deliver( []( const Arrival& ) {} );
			require( rig.digest() == state, "Tread response wrote into the supported pose" );
		};
		measure( world, entities );
		if ( t == split ) {
			copy = world;
			owners = entities;
			require( panels == owners.get<tread::Outsole>( player )->shape.state,
					 "Snapshot cloned static panel" );
		} else if ( t > split ) {
			measure( copy, owners );
			require( copy.digest() == world.digest(), "Replayed pressure diverged" );
		}
		for ( unsigned k : { 0u, 1u } ) {
			const auto m = tread::facing( rig.bones[11 + 3 * k], rig.yaw, rig.position );
			const auto& f = panels->sole[k];
			if ( tread::Bounds( f, m ).low.z >= 2.f )
				continue;
			V3 point = { 0, 0, 1000 };
			for ( auto p : f.points ) {
				const auto q = tread::transform( m, p );
				if ( q.z < point.z )
					point = q;
			}
			const auto sample = world.streetWater( point );
			if ( !sample.valid )
				continue;
			minGap = std::min( minGap, double( point.z - sample.depthCm ) );
			peak = std::max( peak, double( sample.depthCm ) );
			covered += sample.wetness > 0.f;
		}
	}
	const auto& r = world.report();
	const auto sheet = world.filmBalance();
	const auto& flow = world.runoffAccount();
	std::printf( "Tread %d covered %d peak %.7g cm minimum %.7g cm wet patches %llu rims %llu held %llu swept "
				 "%.10g mL extracted %.10g mL launch %.9g/%.9g J liquid residual %.8g %.8g m3\n",
				 weather, covered, peak, minGap, (unsigned long long)r.wetPatches,
				 (unsigned long long)r.rimPairs, (unsigned long long)r.heldPairs, 1.e6 * r.sweptM3,
				 1.e6 * sheet.ejectedM3, r.footLaunchJ, r.footWorkJ, sheet.errorM3(), flow.errorM3() );
	require( world.digest() != before && minGap < 1.e8, "No measured street support" );
	require( r.footLaunchJ <= r.footWorkJ + 1.e-11 && r.rimPairs == flow.sheetPairs &&
				 sheet.ejectedM3 == flow.fromFilmM3 && std::abs( sheet.errorM3() ) < 1.e-8 &&
				 std::abs( flow.errorM3() ) < 1.e-8 && !r.heldPairs,
			 "Loaded transfer loss" );
	if ( !rain )
		require( !covered && !r.wetPatches && !r.rimPairs, "Dry route gained liquid" );
	else
		require( covered > 0, "No precipitation on the measured route" );
	require( entities.remove<tread::Outsole>( player ), "Removal control" );
	bool refused = false;
	try {
		world.step( *city, rig, receiver( rig ), cast, actors, entities );
	} catch ( const std::logic_error& x ) {
		refused = std::string_view( x.what() ) == "Lost bound sole";
	}
	require( refused, "Removed sole silently substituted" );
}
} // namespace
int main() {
	try {
		place( 0, false );
		place( 104, true );
		puts( "Loaded tread contacts passed" );
	} catch ( const std::exception& x ) {
		std::fprintf( stderr, "TreadBindingTest %s\n", x.what() );
		return 1;
	}
}
