#include "Game/Wildlife/DovePose.hpp"
#include <cassert>
#include <cstdio>
#include <limits>

using namespace orra;
using namespace orra::doves;
namespace {
float inspect( const Mesh& mesh, uint32_t wingStart, const Dove& b ) {
	const auto pose = doves::Pose::at( b, {} );
	const uint32_t firstWing = mesh.indices.at( wingStart );
	float contact = 1000, spread = 0;
	for ( size_t i = 0; i < mesh.vertices.size(); ++i ) {
		const auto& v = mesh.vertices[i];
		assert( v.uv.w >= 1 && v.uv.w <= 4 && v.p.w == Plumage::material );
		const unsigned link = unsigned( v.uv.w ) - 1 + ( i >= firstWing ? 4 : 0 );
		const auto m = simd_mul( pose.model, pose.link[link] );
		const auto p = simd_mul( m, simd_make_float4( v.p.xyz, 1 ) ).xyz;
		const auto n = simd_mul( m, simd_make_float4( v.n.xyz, 0 ) ).xyz;
		assert( std::abs( simd_length( n ) - 1 ) < .0001f );
		assert( simd_length( p - b.root() - V3{ 0, 0, 11 } ) < 48.f );
		assert( p.z >= -.01f && p.z <= 290.f );
		assert( std::abs( p.y - b.site[b.from].y ) < 66.f );
		if ( link == 2 )
			contact = std::min( contact, p.z );
		if ( link >= 4 )
			spread = std::max( spread, simd_distance( p.xy, b.root().xy ) );
	}
	if ( b.root().z == 0 )
		assert( std::abs( contact ) <= .06f );
	return spread;
}

void feeding( const City& city, const Mesh& mesh, uint32_t wingStart, Dove bird ) {
	bird.phase = bird.alert = bird.feed = 0;
	float closest = 1000;
	unsigned first = 0, second = 0;
	for ( unsigned i = 0; i < SimulationHz; ++i ) {
		bird.advance( city, bird.site[Grain] - V3{ 0, 0, 512 }, 0, resources::Bird::RockDove.data );
		assert( !bird.active() );
		const auto pose = doves::Pose::at( bird, bird.site[Grain] );
		const float eye = simd_mul( pose.link[1], V4{ 9, 2.52f, 19.6f, 1 } ).z;
		first += eye > 8.4f && eye < 8.9f;
		second += eye > 5.45f && eye < 5.7f;
		float foot[2] = { 1000, 1000 };
		for ( size_t j = 0; j < mesh.indices[wingStart]; ++j ) {
			const auto& v = mesh.vertices[j];
			const auto k = unsigned( v.uv.w ) - 1;
			const V3 p = simd_mul( pose.link[k], simd_make_float4( v.p.xyz, 1 ) ).xyz;
			assert( p.z >= -.001f );
			if ( k == 1 )
				closest = std::min( closest, float( p.z ) );
			if ( k == 2 ) {
				const unsigned side = p.y > 0;
				foot[side] = std::min( foot[side], float( p.z ) );
			}
		}
		assert( std::abs( foot[0] ) < .001f && std::abs( foot[1] ) < .001f );
	}
	std::printf( "Dove eye bands %u %u samples, closest head %.3f cm\n", first, second, closest );
	assert( first >= 2 && second >= 2 && closest > 0 && closest < .04f );
}

// Exercise one complete reception, including the last airborne sample,
// the first planted toe and the return to the folded pose.
void receive( const City& city, const Mesh& mesh, uint32_t wingStart, Dove bird ) {
	const Station target = bird.to;
	const auto contact = bird.settings.liftTicks + bird.duration;
	for ( unsigned i = bird.age; i < contact + bird.settings.settleTicks; ++i ) {
		assert( bird.active() && bird.age == i );
		inspect( mesh, wingStart, bird );
		const auto chest = doves::Pose::at( bird, {} ).link[0].columns[0].z;
		if ( bird.age + 26 == contact )
			assert( chest > .6f );
		if ( bird.age + 1 == contact )
			assert( bird.root().z > 0 && bird.root().z < .20f );
		if ( bird.age >= contact ) {
			assert( simd_all( bird.root() == bird.site[target] ) );
			if ( bird.age <= contact + 6 )
				assert( chest > .31f );
		}
		if ( bird.age == contact + 26 )
			assert( std::abs( chest ) < .001f );
		// An observer directly below the destination in the sewer must
		// neither cancel the descent nor redirect the recovery.
		const float yaw = bird.yaw();
		bird.advance( city, bird.site[target] - V3{ 0, 0, 512 }, 720, resources::Bird::RockDove.data );
		if ( bird.flyIn && i < unsigned( bird.settings.liftTicks + bird.settings.descentTicks ) ) {
			assert( bird.root().z >= 208.f );
			assert( std::abs( std::remainder( bird.yaw() - yaw, 2 * doves::pi ) ) < .06f );
		}
		assert( !bird.flyPast );
	}
	assert( !bird.active() && bird.from == target && !bird.flyIn );
	inspect( mesh, wingStart, bird );
}

void occupied( const City& city, const Mesh& mesh, uint32_t wingStart, Dove bird, Station end, Station away ) {
	Flock flight;
	Registry localWorld;
	Dove b = bird;
	b.go( end, 4.f );
	const auto pass = b.settings.liftTicks + b.duration;
	History history;
	const Visibility all( matrix_identity_float4x4 );
	const V3 origin{ 2500, -2500, 0 };
	for ( unsigned i = 0; i < pass; ++i ) {
		const auto before = doves::Pose::at( b, {} );
		const float yaw = b.yaw();
		if ( i + 1 == pass ) {
			flight.place( localWorld, 0, b );
			history.prepare( localWorld, flight, {}, false );
			history.submit( all, true, true, wingStart, mesh.indices.size(),
							[]( const Object&, uint32_t, uint32_t ) {} );
		}
		// Sprint down Bell Street to the eastern site. The other cases
		// hold the target from the beginning of the incoming leg.
		const bool chase = end == East;
		const V3 feet = chase ? V3{ std::min( b.site[end].x, 270.f + 6.f * i ), 90, 0 } : b.site[end];
		b.advance( city, feet, chase ? 720.f : 0.f, resources::Bird::RockDove.data );
		inspect( mesh, wingStart, b );
		if ( i + 1 + b.settings.descentTicks >= pass ) {
			assert( b.root().z >= 208.f );
			assert( std::abs( std::remainder( b.yaw() - yaw, 2 * doves::pi ) ) < .06f );
		}
		if ( i + 1 == pass ) {
			assert( b.flyIn && !b.flyPast && b.from == end && b.to == away && b.active() );
			assert( localWorld.replace<Memory>( flight.birds[0],
												Memory{ BirdInstance{ &resources::Bird::RockDove, b } } ) );
			history.prepare( localWorld, flight, origin, false );
			assert( history.entries[0].valid );
			for ( unsigned part = 0; part < 2; ++part ) {
				const auto packet = history.entries[0].object( part );
				assert( simd_all( packet.prior.columns[3] == before.model.columns[3] ) );
				assert( simd_distance( packet.model.columns[3].xyz + origin, before.model.columns[3].xyz ) <
						2 );
				for ( unsigned j = 0; j < 4; ++j )
					for ( unsigned k = 0; k < 4; ++k )
						assert( simd_all( packet.joints.prev[j].columns[k] ==
										  before.link[4 * part + j].columns[k] ) );
			}
		}
	}
	receive( city, mesh, wingStart, b );
}
// Exercise graph boundaries through the actual receiver's behavior.
void decisions( City& city, const Dove& initial ) {
	const auto saved = city.sky;
	city.sky = weather::Sky::at( 0, true );
	auto once = [&]( Dove b, V3 feet, float rain, float speed = 0.f ) {
		city.sky.precipitation = rain;
		b.advance( city, feet, speed, resources::Bird::RockDove.data );
		return b;
	};
	const V3 g = initial.site[Grain], w = initial.site[West], e = initial.site[East];
	const float fright = 237.f + float( initial.id % 16 );
	assert( !once( initial, g - V3{ fright, 0, 0 }, .54f ).active() );
	assert( once( initial, g - V3{ fright - 1, 0, 0 }, 1 ).to == East );
	assert( once( initial, g, 1 ).to == West );
	assert( !once( initial, g - V3{ 0, 0, 50 }, 0 ).active() );
	assert( !once( initial, g + V3{ 0, 0, 170 }, 0 ).active() );

	auto both = initial;
	both.cover[East] = true;
	assert( !once( both, w + V3{ 375, 0, 0 }, 1 ).active() );
	assert( once( both, w + V3{ 376, 0, 0 }, 1 ).to == West );
	both.cover[West] = false;
	assert( once( both, w, 1 ).to == East );
	both.cover[Grain] = true;
	assert( !once( both, w, 1 ).active() );

	auto perched = initial;
	perched.from = perched.to = East;
	const unsigned limit = 4 * SimulationHz + initial.id % 157;
	perched.quiet = limit - 2;
	assert( once( perched, w, .12f ).quiet == 0 );
	assert( once( perched, g - V3{ 512, 0, 0 }, 0 ).quiet == 0 );
	const auto waiting = once( perched, g - V3{ 513, 0, 0 }, 0 );
	assert( waiting.quiet == limit - 1 && !waiting.active() );
	const auto back = once( waiting, w, 0 );
	assert( back.quiet == limit && back.to == Grain && back.active() );
	assert( once( waiting, e, 1 ).to == West );

	auto approach = initial;
	approach.go( East, 0 );
	approach.age = approach.settings.liftTicks + approach.duration - approach.settings.descentTicks - 1;
	assert( !once( approach, e - V3{ 672, 0, 0 }, 1, 720 ).flyPast );
	const auto diverted = once( approach, e - V3{ 671, 0, 0 }, 1, 720 );
	assert( diverted.flyPast && once( diverted, w, 0 ).flyPast );
	city.sky = saved;
}

void configuredFlock( const City& city, const Flock& control, const Registry& baseline ) {
	auto registry = ::game::orra::runtime::projectRegistry();
	registry->setGameOverrideJson( "Wildlife/RockDoves", R"({
        "flock_capacity":1, "suspend_below_z_cm":-400, "territory_offset_x_cm":1100
    })" );
	Flock limited( *registry );
	Registry small;
	limited.locate( small, city, {} );
	assert( limited.count == 1 && small.size() == 1 && control.count >= 2 );
	const auto slot = limited.active[0];
	const auto saved = limited.state( small, slot );
	assert( saved.id == control.state( baseline, slot ).id );
	limited.observe( small, city, {}, 0, .5 / SimulationHz );
	assert( limited.remaining == 500000 );
	limited.observeTicks( small, city, V3{ 0, 0, -401 }, 0, 1 );
	assert( limited.suspended && limited.remaining == 500000 );
	assert( limited.state( small, slot ).phase == saved.phase );
	History hidden;
	hidden.prepare( small, limited, {}, false );
	assert( !hidden.entries[slot].now.id );
	limited.observe( small, city, V3{ 0, 0, -400 }, 0, .5 / SimulationHz );
	assert( !limited.suspended && !limited.remaining && limited.state( small, slot ).phase != saved.phase );
	hidden.prepare( small, limited, {}, false );
	assert( hidden.entries[slot].now.id == saved.id && !hidden.entries[slot].valid );
	limited.locate( small, city, V3{ 1100, 0, 0 } );
	assert( limited.west == 0 && limited.count <= 1 && small.size() == limited.count );

	registry->setGameOverrideJson( "Wildlife/RockDoves", R"({
        "lift_ticks":21,"settle_ticks":32,"climb_ticks":55,"descent_ticks":68,
        "retreat_stride_ticks":31,"retreat_step_cm":3,"cruise_altitude_base_cm":218,
        "alert_ground_slew":0.5,"alert_flight_slew":0.25,"observer_max_z_cm":130
    })" );
	Flock tuned( *registry );
	Registry world;
	tuned.locate( world, city, {} );
	const auto initial = control.state( baseline, 0 );
	const auto g = initial.site[Grain];
	const auto observed = tuned.state( world, 0 );
	assert( observed.id == initial.id && simd_all( observed.root() == initial.root() ) );
	assert( observed.retreatTicks() == 93 && initial.retreatTicks() == 96 );
	const auto sky = city.climate( g, false );
	const auto high = g + V3{ 0, 0, 145 };
	assert( initial.survey( sky, high, 0, resources::Bird::RockDove.data ).onStreet );
	assert( !observed.survey( sky, high, 0, resources::Bird::RockDove.data ).onStreet );
	tuned.observeTicks( world, city, g, 0, 1 );
	auto bird = tuned.state( world, 0 );
	assert( bird.active() && !bird.age && bird.alert == .5f );
	tuned.observeTicks( world, city, g, 0, 1 );
	assert( tuned.state( world, 0 ).alert == .625f );
	tuned.observeTicks( world, city, g, 0, 20 );
	bird = tuned.state( world, 0 );
	assert( bird.age == 21 && bird.altitude() == 0 );
	tuned.observeTicks( world, city, g, 0, 55 );
	bird = tuned.state( world, 0 );
	assert( bird.altitude() == 218.f + float( bird.id % 21 ) );
	History pose;
	pose.prepare( world, tuned, {}, false );
	assert( pose.entries[0].now.model.columns[3].z == bird.root().z );
	assert( limited.settings.flockCapacity == 1 && limited.settings.liftTicks == 19 );
	for ( auto invalid :
		  { R"({"flock_capacity":9})", R"({"territory_offset_x_cm":1250})", R"({"settle_ticks":26})",
			R"({"descent_ticks":26})", R"({"cruise_altitude_base_cm":300})" } ) {
		registry->setGameOverrideJson( "Wildlife/RockDoves", invalid );
		assert( !DoveSettings::loadDefaultConfig( *registry ) );
	}
	const auto missing =
		registry->loadFromMemory<DoveSettings>( "MissingTerritory", R"({"schema_version":1})" );
	assert( !missing && missing.error().keyPath == "flock_capacity" );
	std::puts(
		"Dove identity, budget, suspension, exact ticks, launch, altitude, pose and missing settings passed" );
}
} // namespace

int main() {
	Mesh mesh;
	Plumage plumage;
	plumage.build( mesh );
	assert( !mesh.indices.empty() && mesh.indices.size() % 3 == 0 );
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const auto& a = mesh.vertices.at( mesh.indices[i] );
		const auto& b = mesh.vertices.at( mesh.indices[i + 1] );
		const auto& c = mesh.vertices.at( mesh.indices[i + 2] );
		const V3 n = simd_cross( b.p.xyz - a.p.xyz, c.p.xyz - a.p.xyz );
		assert( simd_dot( n, a.n.xyz + b.n.xyz + c.n.xyz ) > 0 );
	}
	City city;
	city.stream( V3{} );
	Registry world;
	Flock birds;
	birds.locate( world, city, {} );
	auto first = birds.state( world, 0 );
	assert( first.id && birds.state( world, 1 ).id && !first.active() );
	assert( first.cover[West] && !first.cover[Grain] && !first.cover[East] );
	city.sky = weather::Sky::at( 0, true );
	configuredFlock( city, birds, world );
	feeding( city, mesh, plumage.wingStart, first );
	decisions( city, first );
	for ( Station end : { East, West } ) {
		auto direct = first;
		direct.go( end, -4.f );
		receive( city, mesh, plumage.wingStart, direct );
	}
	occupied( city, mesh, plumage.wingStart, first, East, West );
	occupied( city, mesh, plumage.wingStart, birds.state( world, 1 ), West, East );
	auto returning = first;
	returning.from = returning.to = East;
	occupied( city, mesh, plumage.wingStart, returning, Grain, East );
	const auto stable = first.id;
	const auto baseline = birds.digest( world );
	try {
		birds.observe( world, city, {}, std::numeric_limits<float>::quiet_NaN(), 1. / SimulationHz );
		assert( false );
	} catch ( const std::invalid_argument& ) {
		assert( birds.digest( world ) == baseline );
	}
	History history;
	const Visibility all( matrix_identity_float4x4 );
	const auto draw = []( const Object&, uint32_t, uint32_t ) {};
	history.prepare( world, birds, {}, false );
	history.submit( all, true, false, plumage.wingStart, mesh.indices.size(), draw );
	history.prepare( world, birds, {}, false );
	assert( !history.entries[0].valid );
	history.submit( all, true, true, plumage.wingStart, mesh.indices.size(), draw );
	history.prepare( world, birds, { 2500, 0, 0 }, false );
	assert( history.entries[0].valid );
	auto body = history.entries[0].object( 0 );
	assert( body.prior.columns[3].x - body.model.columns[3].x == 2500 );
	history.prepare( world, birds, {}, true );
	assert( !history.entries[0].valid );
	try {
		history.submit( all, true, true, 0, mesh.indices.size(), draw );
		assert( false );
	} catch ( const std::invalid_argument& ) {
	}
	assert( birds.digest( world ) == baseline );

	Dove far = first;
	const V3 shift = { 985000, -730000, 0 };
	for ( auto& p : far.site )
		p += shift;
	auto local = first;
	far.go( East, 1.7f );
	local.go( East, 1.7f );
	far.age = local.age = 53;
	assert( simd_all( far.root( shift ) == local.root() ) );

	auto replay = birds;
	auto twin = world;
	const auto original = birds.birds[0];
	auto newcomers = world;
	auto replaced = birds;
	History recycled;
	recycled.prepare( newcomers, replaced, {}, false );
	recycled.submit( all, true, true, plumage.wingStart, mesh.indices.size(), draw );
	replaced.place( newcomers, 0, first );
	assert( replaced.birds[0] != original && !newcomers.alive( original ) );
	recycled.prepare( newcomers, replaced, {}, false );
	assert( !recycled.entries[0].valid );
	auto wary = resources::Bird::RockDove.data;
	wary.startleCm = 5.f;
	auto test = first;
	test.advance( city, V3{ 270, 90, 0 }, 0, wary );
	assert( !test.active() );

	const auto* resident = world.get<Memory>( original );
	const auto* neighbour = world.get<Memory>( birds.birds[1] );
	assert( resident && neighbour && resident != neighbour );
	const auto* base = resident->instance.base;
	assert( base && base == neighbour->instance.base && base == resources::Bird::find( base->uuid ) );
	assert( base->data.startleCm == 237.f && base->data.quietSeconds == 4 );
	assert( resident->instance.state.id != neighbour->instance.state.id );
	auto absent = world;
	try {
		(void)BirdInstance{ nullptr, first };
		assert( false );
	} catch ( const std::invalid_argument& ) {
	}
	auto invalid = resident->instance;
	invalid.base = nullptr;
	assert( absent.replace<Memory>( original, Memory{ invalid } ) );
	const Air reject{ city };
	assert( !original.send( Observe{ {}, 0, 1 } ).run( Context<Air>{ absent, reject } ) );

	const Air air{ city };
	const auto plan = original.send( Observe{ { 270, 90, 0 }, 0, 1 } );
	auto delivery = plan.run( Context<Air>{ world, air } );
	assert( delivery && delivery.value().integrated && delivery.value().next->state.active() );
	assert( !birds.state( world, 0 ).active() && birds.digest( world ) == baseline );
	auto broken = world;
	broken.remove<Memory>( original );
	assert( !plan.run( Context<Air>{ broken, air } ) );
	broken.destroy( original );
	assert( !plan.run( Context<Air>{ broken, air } ) );
	auto invisible = world;
	invisible.remove<Feathering>( original );
	History missing;
	missing.prepare( invisible, birds, {}, false );
	assert( !missing.entries[0].now.id );
	auto paused = world;
	paused.remove<Instinct>( original );
	auto passive = plan.run( Context<Air>{ paused, air } );
	assert( passive && !passive.value().integrated );
	const auto stopped = birds.digest( paused );
	auto blocked = birds;
	for ( V3 eye : { V3{}, V3{ 270, 90, 0 }, V3{ 270, 180, 0 } } ) {
		try {
			blocked.observe( paused, city, eye, 0, 1. / SimulationHz );
			assert( false );
		} catch ( const std::logic_error& ) {
			assert( blocked.digest( paused ) == stopped && blocked.birds == birds.birds );
			size_t retained = 0;
			paused.each<Memory>( [&]( Entity, const Memory& ) { ++retained; } );
			assert( retained == birds.count );
		}
	}

	float span = 0, highest = 0, bite = 0;
	for ( int k = 0; k < 1900; ++k ) {
		const V3 feet = k < 500 ? V3{} : k < 600 ? V3{ 270, 90, 0 } : V3{ -500, 0, 0 };
		city.sky = weather::Sky::at( k );
		birds.observeTicks( world, city, feet, 0, 1 );
		first = birds.state( world, 0 );
		replay.observe( twin, city, feet, 0, .5 / SimulationHz );
		replay.observe( twin, city, feet, 0, .5 / SimulationHz );
		assert( birds.digest( world ) == replay.digest( twin ) && first.id == stable );
		if ( k < 500 )
			assert( !first.active() );
		if ( k == 500 )
			assert( first.active() && first.to == East );
		bite = std::max( bite, first.feed );
		span = std::max( span, inspect( mesh, plumage.wingStart, first ) );
		highest = std::max( highest, first.root().z );
	}
	assert( span > 29.f && highest > 200 && bite > .93f && first.from == Grain && !first.active() );
	auto quiet = birds;
	auto below = world;
	quiet.observe( below, city, first.site[Grain] - V3{ 0, 0, 512 }, 500, 1. / SimulationHz );
	assert( !quiet.state( below, 0 ).active() );
	city.sky = weather::Sky::at( 120, true );
	for ( int k = 0; k < 375; ++k ) {
		birds.observe( world, city, {}, 0, 1. / SimulationHz );
		first = birds.state( world, 0 );
		inspect( mesh, plumage.wingStart, first );
	}
	assert( !first.active() && first.from == West && first.root().z == 0 );
	assert( !quiet.state( below, 0 ).active() && quiet.state( below, 0 ).from == Grain );
	for ( float x : { 1249.f, 1251.f, 1249.f } ) {
		city.stream( V3{ x, 0, 0 } );
		birds.locate( world, city, { x, 0, 0 } );
		assert( birds.state( world, 0 ).id == stable && birds.state( world, 0 ).from == West );
	}
	printf( "Rock doves: %zu vertices, %zu triangles. Max projected wing radius %.2f cm, apex %.2f cm, feeding "
			"%.3f\n",
			mesh.vertices.size(), mesh.indices.size() / 3, span, highest, bite );
}
