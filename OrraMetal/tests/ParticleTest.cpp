#include "Game/Physics/Fluid.hpp"
#include "Game/Physics/ParticleExposure.h"
#include "Game/Physics/Submission.hpp"
#include <cstdio>
#include <stdexcept>

using namespace orra;
using namespace orra::physics;
namespace {
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}
#include "tests/ExposureStreak.inl"
#include "tests/Splash.inl"
void allotmentTest() {
	for ( auto m : { Material::Splinter, Material::Chip, Material::Dust, Material::Glass } ) {
		const Emission source{ 717, m, {}, { 0, 0, 1 }, { 150, 190, -400 }, 7500.f, 1.1f, .3f };
		Particles capped, normal;
		capped.emit( source, 0.f );
		check( capped.births() == 0, "Zero available work spawned fines" );
		for ( float invalid :
			  { -1.f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() } ) {
			bool rejected = false;
			try {
				capped.emit( source, invalid );
			} catch ( const std::invalid_argument& ) {
				rejected = true;
			}
			check( rejected && capped.active().empty(), "Invalid residual work accepted" );
		}
		normal.emit( source );
		constexpr float reserved = .0000003f;
		capped.emit( source, reserved );
		check( capped.births() && capped.births() == normal.births(),
			   "Changed population instead of limiting work" );
		double total = 0;
		for ( const auto& p : capped.active() ) {
			const double lengthM = .04 * p.radiusCm;
			total += .5 * p.massKg() *
					 ( simd_length_squared( p.velocityMps ) +
					   lengthM * lengthM * simd_length_squared( p.angularRadS ) );
		}
		check( total > 0 && total <= 1.00001 * reserved, "Fines exceeded available work" );
	}
}
void eventTest() {
	impact::Hit h;
	h.serial = 19;
	h.source = 414;
	h.recipient = impact::nell;
	h.shape = { impact::Object::Palm, impact::Action::Strike, 12.f, { 7, 8 } };
	h.contact = { { 101, 2, 37 }, { 0, 0, -1 }, { .55f, 1, -3 }, {}, .625f };
	h.site = { { -2, 1, 2 }, { 0, 0, 1 }, 5 };
	Registry world;
	auto e = world.create();
	check( world.bind( h.recipient, e ), "Bind test recipient" );
	attachCharacter( world, e, h.recipient );
	impact::Events events;
	impact::Injuries state;
	Particles particles;
	particles.receive( world, events, {}, false );
	check( !particles.births(), "Empty tick emitted" );
	const impact::Part fibre{ impact::Medium::Textile, 4, 1, 1 };
	events.begin( state, SimulationTick );
	const auto* event = events.apply( state, h, fibre );
	check( event && event->response.debris == impact::Debris::Thread, "Wrong effect" );
	float budget = event->response.transfer.energyJ;
	auto transfer = Transfer::from( *event, false );
	const auto message = e.send( transfer );
	auto inspect = message.zip( message ).run( Context<TransferSpace>{ world, {} } );
	check( inspect && !world.get<ParticleSource>( e )->consumed, "Effect ran during planning" );
	auto earlier = message.run( Context<TransferSpace>{ world, {} } );
	check( bool( earlier ), "Transfer failed" );

	particles.receive( world, events, { 100, 0, 0 }, false );
	check( particles.births() > 1, "No particles" );
	float kinetic = 0;
	for ( const auto& p : particles.active() ) {
		check( p.start == .625f && p.positionCm.z > 37 && std::abs( p.positionCm.x - 1 ) < 5 &&
				   p.material == Material::Thread,
			   "Contact timing or chart" );
		kinetic += .5f * p.massKg() * simd_length_squared( p.velocityMps );
	}
	check( kinetic > 0 && kinetic <= .012f * budget, "Created kinetic energy" );
	const auto digest = particles.digest();
	particles.receive( world, events, { 100, 0, 0 }, false );
	check( particles.digest() == digest && !consume( world, e, earlier.value() ),
		   "Replayed contact emitted twice" );
	beginTransfers( world );
	check( !consume( world, e, earlier.value() ), "Reused character accepted an earlier session" );
	auto freshSession = message.run( Context<TransferSpace>{ world, {} } );
	check( freshSession && consume( world, e, freshSession.value() ), "Reset encounter serial was censored" );
	check( world.destroy( e ), "Retirement failed" );
	auto fresh = world.create();
	check( fresh.index == e.index && fresh.generation != e.generation && world.bind( h.recipient, fresh ),
		   "Recycle receipt" );
	attachCharacter( world, fresh, h.recipient );
	auto stale = message.run( Context<TransferSpace>{ world, {} } );
	check( !stale && std::get<Delivery>( stale.error() ) == Delivery::Stale,
		   "Reused slot inherited a message" );
	events.begin( state, SimulationTick );
	check( !events.apply( state, h, fibre ), "Duplicate contact" );
	h.serial++;
	h.contact.velocityMps.z *= -1;
	check( !events.apply( state, h, fibre ), "Separation accepted" );
	particles.receive( world, events, {}, false );
	check( particles.digest() == digest, "Duplicate or separating contact emitted" );
}
void historyTest() {
	Submission frames;
	std::array<ParticleInstance, 4> out{};
	Body b{ .id = 111 };
	b.positionCm = { 1210, 40, 77 };
	Particle p{
		.id = 222, .positionCm = { 10, 0, 0 }, .radiusCm = .13f, .lifetime = 2, .material = Material::Spray };
	std::span<const Body> solid{ &b, 1 };
	std::span<const Particle> drop{ &p, 1 };
	auto count = frames.write( out, {}, false, {}, solid, drop );
	check( count.opaque == 1 && count.transparent == 1 && !out[1].prior.w, "First frame counts or motion" );
	for ( int i = 0; i < 5; ++i )
		b.positionCm.x += 1.f;
	p.id++;
	frames.write( out, { -2500, 0, 0 }, false, {}, solid, drop );
	check( out[0].centre.x == -1285.f && out[0].prior.x == 1210.f && out[0].prior.w == 1,
		   "Rebase lost previous submitted centre" );
	check( !out[1].prior.w, "Recycled slot inherited an old silhouette" );
	frames.write( out, { -2500, 0, 0 }, false, {}, solid, drop );
	check( out[0].prior.x == -1285 && out[1].prior.w == 1, "Repeated frame used a stale tick" );
	frames.write( out, {}, true, {}, solid, drop );
	check( !out[0].prior.w && !out[1].prior.w, "Camera cut retained history" );
	frames.write( out, {}, false, {}, {}, {} );
	frames.write( out, {}, false, {}, solid, drop );
	check( !out[0].prior.w, "Gap retained stale motion" );
	b.positionCm.x -= 2500;
	frames.write( out, {}, false, {}, solid, drop, { 2500, 0, 0 } );
	check( out[0].prior.w && !out[1].prior.w, "Simulation rebase or teleport history" );
	p.material = Material::Oil;
	b.shape.kind = Geometry::Sphere;
	frames.write( out, {}, false, {}, solid, drop, { 2500, 0, 0 } );
	check( !out[0].prior.w && !out[1].prior.w, "Replaced profile inherited motion" );
}
void moistAirTest() {
	check( std::abs( airDensityKgM3( 20.f ) - 1.20411832f ) < 1.e-6f &&
			   std::abs( airDensityKgM3( 20.f, .5f ) - 1.19886639f ) < 1.e-6f &&
			   std::abs( airDensityKgM3( 28.f, 1.f ) - 1.15560226f ) < 1.e-6f &&
			   std::abs( airDensityKgM3( -3.f, .355f ) - 1.30578712f ) < 1.e-6f,
		   "Humidity or temperature units changed" );
	bool caught = false;
	try {
		(void)airDensityKgM3( 15.f, 50.f );
	} catch ( const std::invalid_argument& ) {
		caught = true;
	}
	check( caught, "Accepted percent instead of relative fraction" );
	weather::Exposure dry;
	dry.airC = 28.f;
	dry.relativeHumidity = 0;
	dry.rain = 1;
	auto wet = dry;
	wet.relativeHumidity = 1;
	Particles a, b;
	a.weather( dry, {}, 77 );
	b.weather( wet, {}, 77 );
	check( a.births() && a.births() == b.births(), "Humidity changed onset" );
	const auto& p = a.active().front();
	const auto& q = b.active().front();
	check( p.radiusCm == q.radiusCm && p.id == q.id && q.velocityMps.z < p.velocityMps.z,
		   "Exterior humidity lost between climate and falling drop" );
}
void fallTest() {
	constexpr float rho = 1.2041f;
	float prior = 0;
	for ( float d : { .6f, 1.1f, 1.9f, 3.1f, 4.f, 5.8f } ) {
		const float r = .05f * d;
		const auto drag = aerosol::resistance( Material::Water, r, rho );
		const float g = gravityMps2 * ( 1.f - rho * .001f );
		const float v = drag.speed( g );
		check( v > prior && v < 10.f, "Rain ordering" );
		prior = v;
		if ( d == 1.1f )
			check( std::abs( v - 4.2f ) < .6f, "Rain small-bin reference" );
		if ( d == 1.9f )
			check( std::abs( v - 6.7f ) < .4f, "Rain middle-bin reference" );
		const auto aspect = aerosol::waterAspect( r, rho, v * v );
		const auto h = aerosol::halfAxes( r, aspect );
		check( std::abs( h.x * h.y * h.z / ( r * r * r ) - 1.f ) < .00001f && h.z < h.x, "Drop shape or mass" );
		if ( d == 4.f )
			check( std::abs( h.z / h.x - 3.35f / 4.4f ) < .025f, "Large drop is not oblate" );
		V3 rel{ 0, 0, -v };
		for ( int j = 0; j < 1200; ++j )
			rel = ( rel - V3{ 0, 0, g * SimulationTick } ) * drag.decay( rel, SimulationTick );
		check( std::abs( rel.z + v ) < .0001f, "Drifting rain terminal speed" );
	}
	const auto cold = airDensityKgM3( 0 ), hot = airDensityKgM3( 35 );
	check( cold > hot && aerosol::resistance( Material::Water, .1f, cold ).speed( gravityMps2 ) <
							 aerosol::resistance( Material::Water, .1f, hot ).speed( gravityMps2 ),
		   "Air density ignored" );
	Particles a, b;
	weather::Exposure sky;
	sky.rain = 1;
	sky.windMps = { 3, -1, .1f };
	for ( int j = 0; j < 600; ++j )
		b.weather( {}, {}, 3 );
	a.weather( sky, {}, 3 );
	b.weather( sky, {}, 3 );
	check( a.births() && a.digest() == b.digest(), "Dry duration changed the emitter" );
	RigidIndex scene;
	scene.build( {} );
	FluidWorld none;
	for ( int i = 0; i < 36; ++i )
		a.step( scene, none, sky, earth );
	for ( size_t i = 0; i < a.active().size(); ++i ) {
		const auto& q = a.active()[i];
		check( q.precipitation && q.aspect < 1 &&
				   simd_distance( q.velocityMps, b.active()[i].velocityMps ) < .001f,
			   "Wind-relative fall or shape drifted" );
	}
}
struct WeatherSite {
	static constexpr float shelterFloorCm = -80;
	template <class Box, class Plane> void forEachShelter( Box box, Plane plane ) const {
		box( V2{ 100, 100 }, V2{ 160, 170 }, 120.f, 10.f );
		plane( V3{ -200, 0, 170 }, V2{ .005f, 0 }, V2{ 0, .01f }, V2{ 100, -30 }, true );
		plane( V3{ 0, -300, 130 }, V2{ .01f, .01f }, V2{ -.01f, .01f }, V2{ 0, 20 }, false );
	}
};
void shelterTest() {
	Shelter roof;
	roof.load( WeatherSite{}, {} );
	check( roof.blocked( { 94, 100, 119 } ) && !roof.blocked( { 90, 100, 119 } ) &&
			   !roof.blocked( { 110, 110, 120 } ),
		   "Rounded box boundaries" );
	check( roof.blocked( { -100, 20, 213 } ) && !roof.blocked( { -100, 20, 214 } ) &&
			   !roof.blocked( { -100, 70, 169 } ),
		   "Sloped triangular roof" );
	check( roof.blocked( { 0, -249, 128 } ) && !roof.blocked( { 61, -249, 128 } ), "Oblique quad" );
	check( roof.crosses( { -500, 20, 450 }, { 300, 20, -30 } ) &&
			   !roof.crosses( { -500, 70, 450 }, { 300, 70, -30 } ),
		   "Fast diagonal roof crossing" );
	check( !roof.crosses( { -500, 20, 100 }, { -100, 20, 90 } ) &&
			   !roof.crosses( { -100, 20, 190 }, { -100, 20, 290 } ),
		   "Lateral entry or upward exit blocked" );
	roof.load( WeatherSite{}, V3{ 2500, 0, 0 } );
	check( roof.blocked( { -2600, 20, 213 } ) && !roof.blocked( { -100, 20, 213 } ) &&
			   roof.blocked( { -3, 0, -81 } ),
		   "Roof shift" );
}
void settleTest() {
	Particles particles;
	particles.emit( { 743, Material::Dust, { 0, 0, .4f }, { 0, 0, -1 }, { 0, 0, -1 }, .2f, .1f, 0 } );
	auto control = particles;
	auto inventory = []( const auto& p ) {
		double kg = 0;
		for ( const auto& q : p.active() )
			kg += q.massKg();
		return kg;
	};
	const double original = inventory( particles );
	check( original > 0, "Missing dust packet" );
	RigidIndex index;
	Collider stone{
		.id = ( 1ull << 60 ) + 3, .shape = { Geometry::Box, { 100, 100, 2 } }, .positionCm = { 3, 0, -2 } };
	index.build( { &stone, 1 } );
	FluidWorld water;
	weather::Exposure dry;
	double committed = 0;
	unsigned arrivals = 0;
	auto absorb = [&]( uint64_t key, V3 p, float kg ) {
		check( key == stone.id && std::abs( p.z - 2 ) < .01f && std::abs( p.x + 3 ) < 1, "Moving chart error" );
		++arrivals;
		auto absorbed = arrivals == 1 ? .375f * kg : kg;
		committed += absorbed;
		return absorbed;
	};
	for ( int i = 0; i < 24; ++i ) {
		particles.step( index, water, dry, earth, nullptr, nullptr, absorb );
		control.step( index, water, dry, earth );
		check( std::abs( inventory( particles ) + committed - original ) < original * 2.e-5,
			   "Powder counted twice" );
	}
	check( arrivals && committed > 0 && inventory( control ) == original,
		   "Missing powder, or unchanged control absorbed it" );
}
void orderTest() {
	Particles forward;
	weather::Exposure sky;
	sky.rain = 1;
	for ( int n = 0; n < 105; ++n )
		forward.weather( sky, { 0, 0, -570 }, 77 );
	auto reversed = forward;
	FluidWorld first, second;
	const FluidBox bay{ 1, { -1100, -1100, -100 }, { 1100, 1100, 0 } };
	check( first.setWater( { &bay, 1 } ) && second.setWater( { &bay, 1 } ), "Batch water input" );
	RigidIndex index;
	index.build( {} );
	for ( int n = 0; n < 12; ++n ) {
		forward.step( index, first, sky, earth );
		reversed.stepBatch( index, second, sky, earth, nullptr, nullptr, []( size_t count, auto run ) {
			for ( size_t i = count; i > 0; --i )
				run( i - 1 );
		} );
		first.step( earth );
		second.step( earth );
		check( forward.digest() == reversed.digest() && first.digest() == second.digest(),
			   "Particle merge depends on job order" );
	}
	check( forward.immersed() == forward.births() && forward.immersed() > 450, "No moving water batch" );
}
void environmentTest() {
	Particles dry;
	RigidIndex scene;
	Collider floor{
		.id = 1ull << 60, .shape = { Geometry::Box, { 1500, 1500, .5f } }, .positionCm = { 0, 0, -.5f } };
	scene.build( { &floor, 1 } );
	FluidWorld none;
	dry.weather( {}, {}, 1 );
	check( dry.births() == 0, "Indoor rain" );
	Emission e{ 771, Material::Oil, { 0, 0, 20 }, { 0, 0, 1 }, { 0, 0, -2 }, .45f, .1f, .125f };
	dry.emit( e );
	auto wet = dry;
	auto copy = dry;
	FluidWorld sheet;
	FluidBox film{ 77, { -150, -150, 0 }, { 150, 150, .1f } };
	check( sheet.setWater( { &film, 1 } ), "Film rejected" );
	for ( int i = 0; i < 120; i++ ) {
		wet.step( scene, sheet, {}, earth );
		dry.step( scene, none, {}, earth );
		copy.step( scene, none, {}, earth );
		check( copy.digest() == dry.digest(), "Replayed particles diverged" );
		sheet.step( earth );
	}
	check( wet.immersed() == wet.births() && wet.active().empty(), "Runoff missed a droplet" );
	check( !dry.immersed() && dry.impacts() >= dry.births() && dry.active().size() == dry.births(),
		   "Dry residue lost" );
	for ( const auto& p : dry.active() )
		check( p.deposited && p.positionCm.z >= 0 && p.positionCm.z < .05f, "Tunneled floor" );
	dry.shift( { -2500, 5000, 0 } );
	check( dry.digest() != copy.digest(), "Origin change ignored" );
	for ( int i = 0; i < 2500; ++i )
		dry.step( scene, none, {}, earth );
	check( dry.active().empty(), "Deposits never retired" );
	weather::Exposure weather;
	weather.rain = 1;
	for ( int i = 0; i < 500; i++ ) {
		dry.weather( weather, {}, i );
		dry.step( scene, none, weather, earth );
	}
	check( dry.births() > 2000 && dry.impacts() > 1200 && !dry.denied(), "Rain residency" );
	std::printf( "Rain and pigment %llu births, %u contacts, %zu resident, film intercepted %u\n",
				 (unsigned long long)dry.births(), dry.impacts(), dry.active().size(), wet.immersed() );
	while ( !dry.denied() )
		dry.emit( e );
	check( dry.active().size() == Particles::maximum, "Pool bounds" );
}
} // namespace
int main() {
	shutterTest();
	splashTest();
	allotmentTest();
	settleTest();
	orderTest();
	moistAirTest();
	fallTest();
	shelterTest();
	eventTest();
	historyTest();
	environmentTest();
	std::puts(
		"Particle sources, timing, energy, dry controls, rain, film, CCD, replay and render history passed" );
}
