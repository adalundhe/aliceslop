#include "Game/Physics/Fluid.hpp"
#include "Game/Physics/Members.hpp"
#include "Game/Physics/Rigid.hpp"
#include <cstdio>
#include <memory>
namespace {
using namespace orra;
using namespace orra::physics;
void check( bool ok, const char* reason ) {
	if ( !ok )
		throw std::logic_error( reason );
}
void near( double got, double want, double tolerance, const char* reason ) {
	if ( !( std::abs( got - want ) <= tolerance ) ) {
		std::fprintf( stderr, "%s actual %.15g expected %.15g tolerance %.3g\n", reason, got, want, tolerance );
		throw std::logic_error( reason );
	}
}
void near( V3 a, V3 b, float tolerance, const char* reason ) {
	for ( int i = 0; i < 3; ++i )
		near( double( a[i] ), double( b[i] ), double( tolerance ), reason );
}
Body board( Material material = Material::Wood ) {
	Body b;
	b.id = 91;
	b.material = material;
	b.densityKgM3 = substance( material ).densityKgM3;
	b.friction = substance( material ).friction;
	b.restitution = 0;
	b.shape.halfCm = { 10, 5, 1 };
	return b;
}
double capacity( const Body& b ) {
	return porous::capacityKg( b.material, volumeM3( b.shape ) );
}
double kinetic( const Body& b ) {
	const auto w = simd_act( simd_conjugate( simd_quaternion( b.rotation ) ), b.angularRadS );
	return .5 * ( massKg( b ) * simd_length_squared( b.velocityMps ) + simd_dot( w, inertiaKgM2( b ) * w ) );
}
water::Contact bath( const Body& b, float level ) {
	const auto section = water::section( b, level, -100.f );
	check( section.fraction > 0, "Dry test source" );
	return { 1,
			 b.positionCm + 100.f * section.momentM / section.fraction,
			 V3{ .7f, 0, 0 },
			 section.fraction,
			 SimulationTick,
			 1000,
			 volumeM3( b.shape ) * section.fraction,
			 1.,
			 b.positionCm,
			 level,
			 -100.f };
}
void materials() {
	for ( auto material : { Material::Limestone, Material::Chip, Material::Wood, Material::Splinter } ) {
		Body b = board( material );
		const auto* p = porous::profile( material );
		check( p && p->data.substance == matterResource( material ).uuid && porous::valid( p->data ),
			   "UUID link" );
		auto corrupt = p->data;
		corrupt.substance = {};
		check( !porous::valid( corrupt ), "Unknown substance" );
		corrupt = p->data;
		corrupt.capillaryFraction = corrupt.connectedFraction + 1;
		check( !porous::valid( corrupt ), "Overfull capillaries" );
		const auto mass = massKg( b );
		const auto principal = inertiaKgM2( b );
		check( mass == massKg( b.shape, b.densityKgM3 ), "Dry identity" );
		b.wetness = 1;
		check( massKg( b ) == mass, "Surface film is not retained mass" );
		b.poreKg = capacity( b );
		near( massKg( b ), mass + b.poreKg, 2.e-7, "Saturated mass" );
		near( bulkDensityKgM3( b ), b.densityKgM3 + 1000. * p->data.connectedFraction, .0004, "Wet density" );
		near( inertiaKgM2( b ), principal * ( massKg( b ) / mass ), 1.e-8, "Wet inertia" );
		const auto torque = V3{ 1.f, 2.f, -.3f };
		near( inverseInertia( b, torque ) * inertiaKgM2( b ), torque, 1.e-6f, "Wet inverse inertia" );
	}
	for ( auto m : { Material::Iron, Material::Glass } ) {
		auto b = board( m );
		check( capacity( b ) == 0 && !porous::profile( m ), "Sealed finish acquired pores" );
	}
	for ( double q :
		  { -.01, std::nextafter( capacity( board() ), 1. ), std::numeric_limits<double>::quiet_NaN() } ) {
		auto b = board();
		b.poreKg = q;
		bool invalid = false;
		try {
			(void)massKg( b );
		} catch ( const std::invalid_argument& ) {
			invalid = true;
		}
		check( invalid, "Corrupt retained mass accepted" );
	}
}
void wetAreas() {
	const auto b = board();
	const auto& d = porous::profile( b.material )->data;
	const auto low = porous::exposed( b, d, bath( b, -.96f ) );
	near( low.wetM2, .02 + .6 * .0004, 3.e-9, "Thin wetted band" );
	near( low.wetKgRootS, .004 * ( .02 + .4 * .0004 ) + .013 * .2 * .0004, 2.e-11, "End grain rate" );
	const auto half = porous::exposed( b, d, bath( b, 0 ) );
	near( half.wetM2, .026, 2.e-8, "Half board" );
	const auto full = porous::exposed( b, d, bath( b, 20 ) );
	near( full.wetM2, .052, 2.e-8, "All faces" );
	near( full.rainM2, .02, 1.e-9, "Projected area" );
	near( full.wetKgRootS, .013 * .004 + .004 * .048, 2.e-11, "Whole anisotropic supply" );
	auto tilted = b;
	tilted.rotation = simd_quaternion( .7825f, simd_normalize( V3{ 1, -2, 3 } ) ).vector;
	const auto cut = porous::exposed( tilted, d, bath( tilted, 0 ) );
	near( cut.wetM2, half.wetM2, 2.e-8, "Tilted box section" );
	near( cut.wetKgRootS, half.wetKgRootS, 2.e-10, "Tilted grain" );
	tilted.rotation = simd_quaternion( float( std::numbers::pi / 2 ), V3{ 0, 1, 0 } ).vector;
	near( porous::exposed( tilted, d, {} ).rainM2, .002, 5.e-9, "Vertical plank catchment" );
	auto ball = b;
	ball.shape = { Geometry::Sphere, { 4, 4, 4 } };
	const auto cap = porous::exposed( ball, d, bath( ball, -2 ) );
	near( cap.wetM2, .0016 * std::numbers::pi, 2.e-9, "Sphere zone area" );
	for ( double a : { .5, 3., 12. } )
		for ( double z : { -1., -.2, 0., 1. } ) {
			near( porous::below( z, a, 1. ) + porous::below( -z, a, 1. ), 1., 1.e-14, "Plane complement" );
		}
	double stored = 0;
	for ( int step = 0; step < SimulationHz * 4; ++step )
		stored += porous::absorbed( stored, full.wetKgRootS, 1. / SimulationHz );
	near( stored, full.wetKgRootS * 2., 1.e-16, "Square-root exposure changed with subdivision" );
	const double small = 1.e-17;
	check( porous::accepted( .1, 1., 1., small ) <= small, "Sub-ulp overdraw" );
	near( porous::dried( .4, .1, .1 ), .1, 1.e-13, "First stage flux" );
	near( porous::dried( .1, .1, .1 ), .075, 1.e-13, "Second stage flux" );
	near( porous::dried( .1, .1, .2 ), .1, 1.e-13, "No infinite drying tail" );
	double m = .4;
	for ( int i = 0; i < 80; ++i )
		m -= porous::dried( m, .1, .005 );
	near( m, .025, 1.e-13, "Drying subdivision" );
	std::printf( "pore uptake rate %.9g kg/sqrt(s), 4 s %.9g kg, shallow %.8f m2\n", full.wetKgRootS, stored,
				 low.wetM2 );
}
void transfer() {
	auto b = board();
	const V3 source = { -1, 2, 1 };
	b.velocityMps = { 2, -1, 1 };
	b.angularRadS = { -.5f, 4, 2 };
	b.rotation = simd_quaternion( .38f, simd_normalize( V3{ 1, 2, 3 } ) ).vector;
	for ( const V3 offset : { V3{}, V3{ 1, -2, 0 }, V3{ .01f, .06f, -.08f } } ) {
		const double amount = capacity( b ) * .5;
		MassExchange report{ b.velocityMps, b.angularRadS };
		porous::mix( b, amount, source, offset, report );
		Body next = b;
		next.poreKg = amount;
		next.velocityMps = report.velocityMps;
		next.angularRadS = report.angularRadS;
		near( massKg( next ) * next.velocityMps, massKg( b ) * b.velocityMps + float( amount ) * source, 5.e-7f,
			  "Linear momentum" );
		check( kinetic( next ) <= kinetic( b ) + .5 * amount * simd_length_squared( source ) + 1.e-6,
			   "Intake created work" );
		if ( simd_all( offset == V3{} ) )
			near( inertiaKgM2( next ) * next.angularRadS, inertiaKgM2( b ) * b.angularRadS, 1.e-8f,
				  "Central spin" );
		auto moving = b;
		const V3 shift = { 2.5f, 1.f, -4.f };
		moving.velocityMps += shift;
		MassExchange transformed{ moving.velocityMps, moving.angularRadS };
		porous::mix( moving, amount, source + shift, offset, transformed );
		near( transformed.velocityMps, report.velocityMps + shift, 6.e-7f, "Counter motion" );
		near( transformed.angularRadS, report.angularRadS, 6.e-7f, "Frame dependent intake torque" );
	}
	const weather::Exposure air;
	const porous::Environment env{ air, earth, false };
	const auto& property = porous::profile( b.material )->data;
	auto contact = bath( b, 100.f );
	contact.availableM3 = 1.1e-9;
	const auto limited = porous::plan( property, b, contact, env );
	near( limited.receipt.liquidKg, contact.availableM3 * contact.densityKgM3, 1.e-17, "Supply bound" );
	contact.availableM3 = 0;
	const auto empty = porous::plan( property, b, contact, env );
	check( empty.poreKg == 0 && empty.receipt.liquidKg == 0, "Empty source" );
	auto wet = b;
	wet.poreKg = capacity( wet );
	contact = bath( wet, 0 );
	const auto reverse = porous::plan( property, wet, contact, env );
	check( reverse.receipt.liquidKg < 0 && reverse.poreKg < wet.poreKg, "Immersed desorption" );
	near( reverse.receipt.velocityMps, wet.velocityMps, 0.f, "Comoving drainage kick" );
	near( reverse.receipt.angularRadS, wet.angularRadS, 0.f, "Comoving drainage spin" );
	near( reverse.poreKg - wet.poreKg, reverse.receipt.liquidKg, 1.e-16, "Signed receipt" );
}
void kick() {
	auto b = board();
	b.positionCm = { 1, 2, 3 };
	b.velocityMps = { 1, 0, 0 };
	RigidWorld r;
	r.add( b );
	const V3 incoming = { 1.8f, .5f, -2 };
	const V3 force = { .1f, .2f, .4f };
	r.stepActive( {}, earth, [&]( Body& candidate ) {
		const double quantity = capacity( candidate ) * .1;
		candidate.poreKg = quantity;
		candidate.velocityMps = incoming + force;
		return MassExchange{ incoming, {}, quantity };
	} );
	const auto& end = *r.find( b.id );
	near( end.velocityMps, incoming + force + earth * SimulationTick, 2.e-6f, "Force after uptake" );
	near( end.positionCm,
		  b.positionCm + ( 100.f * SimulationTick ) * ( incoming + .5f * ( force + SimulationTick * earth ) ),
		  2.e-6f, "Start kick was halved" );
	check( end.poreKg > 0, "Mass not committed" );
	auto altered = r;
	altered.find( b.id )->poreKg *= .99999999;
	check( altered.digest() != r.digest(), "Pore state missing from replay" );
	bool invalid = false;
	try {
		r.stepActive( {}, earth, [&]( Body& c ) {
			c.poreKg = 0;
			return MassExchange{ c.velocityMps, c.angularRadS };
		} );
	} catch ( const std::invalid_argument& ) {
		invalid = true;
	}
	check( invalid, "Unbalanced receipt" );
	RigidWorld simple;
	simple.add( b );
	simple.stepActive( {}, V3{}, [&]( Body& c ) {
		c.poreKg = .0001;
		c.velocityMps = incoming;
	} );
	near( simple.find( b.id )->positionCm, b.positionCm + incoming * ( 100.f * SimulationTick ), 2.e-6f,
		  "Direct mass callback" );
}

struct Fixture {
	Registry registry;
	Members members;
	RigidWorld rigid;
	FluidWorld fluid;
	weather::Exposure air;
	Fixture() { members.reserve( registry ); }
	void add( const Body& b ) {
		members.add( registry, b, {} );
		rigid.add( b );
	}
	MassExchange step( uint64_t k, std::span<const Collider> floor = {}, bool sheltered = false ) {
		members.wakeExchange( rigid, k, air.rain, air.relativeHumidity );
		MassExchange reply{};
		if ( !rigid.needsStep() ) {
			rigid.clearEvents();
			return reply;
		}
		rigid.stepActive( floor, earth, [&]( Body& candidate ) {
			auto receipt = members.exchange( registry, candidate, fluid, earth, k, air, sheltered );
			if ( candidate.id == 91 )
				reply = receipt;
			return receipt;
		} );
		for ( auto id : rigid.newlySlept() ) {
			fluid.sleep( *rigid.find( id ) );
			members.sleepExchange( id, k );
		}
		for ( const auto& b : rigid.bodies() )
			members.publish( registry, b, {} );
		return reply;
	}
};
void immersed() {
	for ( auto material : { Material::Wood, Material::Limestone, Material::Glass } ) {
		for ( bool loaded : { false, true } ) {
			auto fixture = std::make_unique<Fixture>();
			auto& f = *fixture;
			const FluidBox pool{ 918, { -450, -450, -200 }, { 450, 450, 0 } };
			check( f.fluid.setWater( { &pool, 1 } ), "Water source" );
			auto b = board( material );
			b.positionCm.z = -20;
			if ( loaded )
				b.poreKg = capacity( b );
			f.add( b );
			const double initial = f.fluid.balance().liquidM3;
			const auto reply = f.step( 0 );
			const auto& actual = *f.rigid.find( b.id );
			const double gained = actual.poreKg - b.poreKg;
			check( ( material == Material::Glass || loaded ) ? gained == 0. : gained > 0.,
				   "Sealed or saturated uptake" );
			near( gained, reply.liquidKg, 1.e-16, "Water receipt" );
			near( f.fluid.balance().exchangeM3 * 1000., gained, 1.e-13, "Liquid ledger" );
			near( ( initial - f.fluid.balance().liquidM3 ) * 1000., gained, 1.e-9, "Mass disappeared" );
			const float ratio = volumeM3( actual.shape ) * pool.densityKgM3 / massKg( actual );
			near( actual.velocityMps.z, earth.z * SimulationTick * ( 1.f - ratio ), 3.e-7,
				  "Stale buoyancy mass" );
			check( ( actual.velocityMps.z > 0 ) == ( material == Material::Wood && !loaded ),
				   "Wrong buoyancy sign" );
			const auto* snap = f.registry.get<Motion>( f.members.find( b.id ) );
			check( snap && snap->state.poreKg == actual.poreKg, "Unpublished snapshot" );
			const auto* coating = f.registry.get<porous::Layer>( f.members.find( b.id ) );
			check( bool( coating ) == ( material != Material::Glass ), "Material binding" );
			std::printf( "pore immersed %u %s %.6f kg/m3, liquid %+.10g kg, dz/dt %+.8g m/s\n",
						 unsigned( material ), loaded ? "filled" : "dry", bulkDensityKgM3( actual ), gained,
						 actual.velocityMps.z );
		}
	}
	auto fixture = std::make_unique<Fixture>();
	const FluidBox bathBox{ 8, { -450, -450, -200 }, { 450, 450, 0 } };
	check( fixture->fluid.setWater( { &bathBox, 1 } ), "Drainage source" );
	auto b = board();
	b.poreKg = capacity( b );
	fixture->add( b );
	const auto drained = fixture->step( 0 );
	check( drained.liquidKg < 0, "Part immersion did not return free water" );
	near( fixture->fluid.balance().exchangeM3 * 1000., drained.liquidKg, 1.e-12, "Returned mass not received" );
}
void atmosphere() {
	auto fixture = std::make_unique<Fixture>();
	auto& f = *fixture;
	auto b = board();
	f.add( b );
	f.air.rain = 1;
	const auto& p = porous::profile( b.material )->data;
	const auto upright = porous::plan( p, b, {}, porous::Environment{ f.air, earth, false } );
	const auto side = porous::plan( p, b, {}, porous::Environment{ f.air, V3{ earth.z, 0, 0 }, false } );
	const auto zero = porous::plan( p, b, {}, porous::Environment{ f.air, {}, false } );
	near( side.receipt.rainKg, .1 * upright.receipt.rainKg, 1.e-13, "Rain projected on gravity" );
	check( !zero.receipt.rainKg && side.receipt.velocityMps.x < 0 && side.receipt.velocityMps.z == 0,
		   "Rain impulse direction or absent gravity" );
	const auto covered = f.step( 0, {}, true );
	check( covered.rainKg == 0 && !f.rigid.find( b.id )->poreKg, "Rain through cover" );
	const auto first = f.step( 1 );
	near( first.rainKg, 25.2 * .02 * SimulationTick / 3600., 3.e-13, "Unphysical rain clock or catchment" );
	check( first.liquidKg == 0 && first.evaporatedKg == 0 && first.velocityMps.z < earth.z * SimulationTick,
		   "Dry reservoir debit or lost rain momentum" );
	f.air.rain = 0;
	f.air.relativeHumidity = 1;
	const auto muggy = f.step( 2 );
	near( muggy.evaporatedKg, 0., 0., "Drying at saturation" );
	f.air.relativeHumidity = .4f;
	const auto warm = f.step( 3 );
	check( warm.liquidKg == 0 && warm.evaporatedKg > 0 && warm.rainKg == 0, "Air exchange signs" );
	near( first.rainKg, f.rigid.find( b.id )->poreKg + warm.evaporatedKg, 1.e-14, "Air mass balance" );
	const auto e = f.members.find( b.id );
	const auto before = f.rigid.find( b.id )->poreKg;
	const auto read = e.send( porous::Exchange{ *f.rigid.find( b.id ), {} } );
	const porous::Environment env{ f.air, earth, false };
	const auto dry = read.run( Context<porous::Environment>{ f.registry, env } );
	check( dry && f.rigid.find( b.id )->poreKg == before && dry.value().poreKg < before,
		   "Effect mutated body" );
	f.members.retire( f.registry, b.id );
	check( !read.run( Context<porous::Environment>{ f.registry, env } ),
		   "Retired generation handled exchange" );
	std::printf( "pore rain %.10g kg, evaporation %.10g kg\n", first.rainKg, warm.evaporatedKg );
}
Collider ground() {
	Collider floor;
	floor.id = 15;
	floor.positionCm.z = -5;
	floor.shape.halfCm = { 500, 500, 5 };
	floor.material = Material::Limestone;
	floor.friction = substance( floor.material ).friction;
	floor.restitution = 0;
	return floor;
}
void sleeping() {
	auto fixture = std::make_unique<Fixture>();
	auto& f = *fixture;
	auto b = board();
	b.positionCm.z = b.shape.halfCm.z;
	b.poreKg = .24 * capacity( b );
	f.add( b );
	auto iron = board( Material::Iron );
	iron.id = 103;
	iron.positionCm = { 0, 30, 1 };
	f.add( iron );
	const auto floor = ground();
	const std::span<const Collider> scene{ &floor, 1 };
	uint64_t step = 0;
	while ( f.rigid.needsStep() && step < 120 )
		f.step( step++, scene );
	check( !f.rigid.needsStep() && f.members.exchangeDigest(), "No dormant deadline" );
	const auto awakeSteps = step;
	const auto dormant = f.rigid.find( b.id )->poreKg;
	const auto before = f.rigid.digest();
	auto copy = std::make_unique<Fixture>( f );
	unsigned sources = 0;
	while ( step < awakeSteps + 3 * SimulationHz ) {
		const auto receipt = f.step( step, scene );
		const auto repeated = copy->step( step, scene );
		check( receipt.evaporatedKg == repeated.evaporatedKg &&
				   copy->members.exchangeDigest() == f.members.exchangeDigest(),
			   "Sleep schedule diverged" );
		if ( receipt.evaporatedKg > 0 ) {
			++sources;
			check( !f.rigid.needsStep() && f.rigid.newlySlept().size() == 1 && f.rigid.newlySlept()[0] == b.id,
				   "Idle source woke unrelated bodies" );
			check( f.rigid.digest() == copy->rigid.digest(), "Sleep copy mismatch" );
			near( dormant - f.rigid.find( b.id )->poreKg, receipt.evaporatedKg, 1.e-14, "Missed active mass" );
		} else
			check( f.rigid.find( b.id )->poreKg == ( sources ? copy->rigid.find( b.id )->poreKg : dormant ),
				   "Per-frame dormant mutation" );
		++step;
	}
	check( sources == 1 && f.rigid.digest() != before, "Pending deadline was lost or polled" );
	f.air.relativeHumidity = 1;
	const auto slow = f.step( step++, scene );
	check( slow.evaporatedKg > 0 && !f.rigid.needsStep(), "Pending dry interval lost at humidity edge" );
	const auto retained = f.rigid.find( b.id )->poreKg;
	for ( unsigned n = 0; n < 3 * SimulationHz; ++n ) {
		f.step( step++, scene );
		check( f.rigid.newlySlept().empty() && f.rigid.find( b.id )->poreKg == retained,
			   "Saturated still air polled" );
	}
	f.air.relativeHumidity = .78f;
	const auto resumed = f.step( step++, scene );
	check( resumed.evaporatedKg > 0 && resumed.evaporatedKg < 1.e-7, "Drying retroactively charged" );
	f.air.rain = .7f;
	const auto rain = f.step( step++, scene );
	check( rain.rainKg > 0 && rain.rainKg < 1.e-6 && f.rigid.find( iron.id )->asleep,
		   "Retroactive rain or sealed wake" );
	f.members.retire( f.registry, b.id );
	f.rigid.remove( b.id );
	const auto digest = f.members.exchangeDigest();
	f.members.wakeExchange( f.rigid, step + 1000, f.air.rain );
	check( !f.rigid.needsStep() && digest == f.members.exchangeDigest(),
		   "Stale deadline awakened another member" );
	std::printf( "pore sleep after %llu steps, %u review in 3 s, resuming rain %.8g kg\n",
				 static_cast<unsigned long long>( awakeSteps ), sources, rain.rainKg );
}
float slide( bool filled, bool film ) {
	RigidWorld w;
	auto b = board();
	b.positionCm.z = 1;
	if ( filled )
		b.poreKg = capacity( b );
	b.wetness = film ? 1.f : 0.f;
	impulse( b, V3{ .4f, 0, 0 }, b.positionCm );
	w.add( b );
	const auto floor = ground();
	surface::Ledger ledger;
	bool loaded = false;
	for ( int i = 0; i < 240 && w.needsStep(); ++i ) {
		w.stepActive(
			{ &floor, 1 }, earth, []( Body& ) {}, rigid::InlineBatch{},
			[&]( const rigid::CollisionSite& h ) { return surface::grip( ledger, h, 0, 0 ); } );
		for ( const auto& hit : w.contacts() ) {
			check( hit.materialB == floor.material && hit.frictionB == floor.friction &&
					   hit.restitutionB == floor.restitution,
				   "Lost contact material" );
			loaded = true;
		}
	}
	check( loaded && !w.needsStep(), "No slide or settling" );
	return w.find( b.id )->positionCm.x;
}
void traction() {
	const auto dry = slide( false, false ), saturated = slide( true, false ), wet = slide( true, true );
	check( saturated < dry && saturated < wet, "Traction conflated with retained mass" );
	std::printf( "pore fixed push dry %.7g cm, saturated %.7g cm, saturated with film %.7g cm\n", dry,
				 saturated, wet );
}
} // namespace
int main() {
	std::printf( "pore storage body %zu B, member table %zu B, porous instance %zu B\n", sizeof( Body ),
				 sizeof( Members ), sizeof( porous::Layer ) );
	materials();
	wetAreas();
	transfer();
	kick();
	immersed();
	atmosphere();
	sleeping();
	traction();
	std::printf( "Porosity passed mass, grains, signed transfer, buoyancy, rain, rest and grip\n" );
	return 0;
}
