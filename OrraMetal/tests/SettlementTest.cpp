#include "Game/Physics/Coating.hpp"
#include "Game/Physics/SurfaceDraw.h"
#include "Game/Graphs/Generated/ContactFinish.hpp"
#include <cstdio>
#include <cstring>
#include <memory>

namespace {
using namespace orra;
using namespace orra::physics;
namespace sf = orra::physics::surface;
namespace bed = sf::settled;
using Kind = FieldKind;
using Status = sf::Status;
void require( bool condition, const char* message ) {
	if ( !condition )
		throw std::logic_error( message );
}
void closeValue( double actual, double expected, double tolerance = 2.e-12 ) {
	if ( !( std::abs( actual - expected ) <= tolerance * std::max( 1.e-18, std::abs( expected ) ) ) ) {
		std::printf( "Value %.17g expected %.17g\n", actual, expected );
		throw std::logic_error( "Granular transfer exceeded tolerance" );
	}
}
constexpr Shape board{ Geometry::Box, { 32, 16, 1 } };
constexpr uint64_t support = ( 1ull << 60 ) | 1, freeMember = ( 4ull << 60 ) | 13;
const V3 upper{ 4, -2, 1 }, lower{ 4, -2, -1 };
const auto site = sf::localSite( freeMember, Material::Wood, board, upper );
const double limit = site.areaM2() * sf::finish( site.material )->data.dustLimitKgM2;
sf::Parcel item( Kind type, double kg, double kelvin = 0., float radius = 0.f ) {
	return { type, kg, kg * std::max( 0., kelvin - 291.15 ) * grain( type ).heatJkgK,
			 radius > 0 ? radius : bed::referenceM( type ) };
}
void capture() {
	static_assert( bed::count == 5 );
	static_assert( !bed::profile( Kind::None ) && !bed::profile( Kind::Snow ) && !bed::profile( Kind::Rain ) &&
				   !bed::profile( Kind::Count ) && !bed::profile( Kind( 255 ) ) );
	for ( auto type : { Kind::Ash, Kind::Dust, Kind::Soot, Kind::Ember, Kind::Spark } ) {
		const auto& p = *bed::profile( type );
		require( p.data.grain == grainResource( type ).uuid && bed::kind( bed::index( type ) ) == type,
				 "Wrong transport material" );
		auto parcel = item( type, .1 * limit );
		const double ref = p.data.captureMps;
		closeValue( bed::response( parcel, 0 ).thresholdMps, ref, 2.e-6 );
		parcel.closingMps = float( .75 * ref );
		const double dry = bed::response( parcel, 0 ).retention;
		closeValue( dry, ( 1. - .75 * .75 ) * 4. / 3., 2.e-6 );
		parcel.slipMps = 4 * ref;
		require( !bed::response( parcel, 0 ).retention, "Grazing packet stuck" );
		parcel.slipMps = 0;
		parcel.closingMps = 1.1 * ref;
		auto fine = parcel;
		fine.radiusM *= .5f;
		const auto response = bed::response( fine, 0 );
		closeValue( response.thresholdMps, ref * std::pow( 2., 5. / 6. ), 2.e-6 );
		require( !bed::response( parcel, 0 ).retention && bed::response( parcel, 1 ).retention > 0 &&
					 response.retention > 0,
				 "No mass, size or wet adhesion response" );
	}
}
struct Target {
	sf::Ledger ledger;
	Registry registry;
	Entity entity = registry.create();
	Target() { require( registry.attach( entity, sf::Layer{} ), "No surface receiver" ); }
	sf::Receipt put( sf::Parcel p, sf::Climate weather = {} ) {
		return sf::settle( registry, entity, ledger, site, p, weather );
	}
};
void rejection() {
	auto t = std::make_unique<Target>();
	auto ember = item( Kind::Ember, .3 * limit, 1325. );
	const auto decline = [&]( sf::Parcel p, Status status ) {
		const auto r = t->put( p );
		require( r.status == status && r.retainedKg == 0. && r.retainedHeatJ == 0. && !t->ledger.size() &&
					 !t->ledger.digest(),
				 "Rejected arrival changed a ledger" );
	};
	auto invalid = ember;
	invalid.radiusM = 0;
	decline( invalid, Status::Invalid );
	invalid = ember;
	invalid.closingMps = NAN;
	decline( invalid, Status::Invalid );
	invalid = ember;
	invalid.heatJ = -1;
	decline( invalid, Status::Invalid );
	invalid = ember;
	invalid.kg = NAN;
	decline( invalid, Status::Invalid );
	invalid = ember;
	invalid.kg = 0.;
	decline( invalid, Status::Invalid );
	decline( item( Kind::Ember, .1 * limit, 7000 ), Status::Invalid );
	decline( item( Kind::Rain, .1 * limit ), Status::Unsupported );
	auto fast = ember;
	fast.closingMps = 10;
	decline( fast, Status::Unchanged );
	const auto detached = t->registry.create();
	auto missing = sf::settle( t->registry, detached, t->ledger, site, ember );
	require( missing.status == Status::Unhandled && missing.rejectedKg == ember.kg &&
				 missing.rejectedHeatJ == ember.heatJ,
			 "Absent receiver consumed a carrier" );
	t->registry.destroy( detached );
	missing = sf::settle( t->registry, detached, t->ledger, site, ember );
	require( missing.status == Status::Stale && missing.rejectedKg == ember.kg &&
				 missing.rejectedHeatJ == ember.heatJ,
			 "Stale entity consumed a carrier" );
	const auto before = t->put( ember, { 14 } );
	require( before.status == Status::Applied && before.retainedKg == ember.kg &&
				 before.retainedHeatJ == ember.heatJ,
			 "Cold start lost heat" );
	const auto hash = t->ledger.digest();
	require( t->put( ember, { 13 } ).status == Status::Invalid && hash == t->ledger.digest(),
			 "Thermal time ran backwards" );
	auto partial = item( Kind::Ash, limit, 425 );
	const auto fill = t->put( partial, { 14 } );
	require( fill.status == Status::Partial, "Mass exceeded the holding limit" );
	closeValue( fill.retainedKg, .7 * limit );
	closeValue( fill.retainedKg + fill.rejectedKg, limit );
	closeValue( fill.retainedHeatJ, .7 * partial.heatJ );
	closeValue( fill.retainedHeatJ + fill.rejectedHeatJ, partial.heatJ );
	const auto last = t->put( ember, { 14 } );
	require( last.status == Status::Full && last.rejectedHeatJ == ember.heatJ && last.rejectedKg == ember.kg,
			 "Full patch destroyed a packet" );
	const auto held = t->ledger.grains( site, { 14 } );
	closeValue( held.heat(), ember.heatJ + fill.retainedHeatJ );
	closeValue( held.kg(), limit );
	std::printf( "settlement cap %.9g kg, %.9g J captured and %.9g J refused\n", limit, held.heat(),
				 fill.rejectedHeatJ );
}

V4 unpack( simd_half4 v ) {
	return __builtin_convertvector( v, V4 );
}
void optical() {
	const double area = site.areaM2();
	const sf::Climate dry{ 100, 0 }, wet{ 100, 1 };
	const auto solid = [&]( const sf::Parcel& p, sf::Climate c ) {
		bed::Mixture m;
		require( m.land( p, c, limit ).status == Status::Applied, "No optical capture" );
		return m;
	};
	const auto dryAsh = solid( item( Kind::Ash, .5 * limit ), dry );
	const auto soot = solid( item( Kind::Soot, .5 * limit ), dry );
	const auto ashTint = bed::appearance( dryAsh, area, limit, dry );
	const auto wetTint = bed::appearance( dryAsh, area, limit, wet );
	const auto sootTint = bed::appearance( soot, area, limit, dry );
	const auto atCentre = []( bed::Appearance a ) {
		const V4 mix = unpack( a.pigment.colorRough );
		return graph::ContactFinish::evaluate(
			{ { .4f, .32f, .24f }, .42f, 1, 0, 0, a.opacity, mix.xyz, mix.w } );
	};
	const auto ash = atCentre( ashTint );
	const auto black = atCentre( sootTint );
	const auto damp = atCentre( wetTint );
	require( ashTint.opacity > 0 && sootTint.opacity > ashTint.opacity && ash.albedo.x > damp.albedo.x &&
				 damp.albedo.x > black.albedo.x && black.metallic < ash.metallic &&
				 simd_all( unpack( sootTint.pigment.glow ) == V4{} ),
			 "No wet response or cold soot emitted light" );
	const auto hot = item( Kind::Ember, .3 * limit, 1430, .00075f );
	auto d = solid( hot, dry ), w = solid( hot, wet );
	const auto now = bed::appearance( d, area, limit, dry );
	const double occupied = .75 * hot.kg * grain( Kind::Ember ).emissivity /
							( area * hot.radiusM * grain( Kind::Ember ).densityKgM3 );
	closeValue( unpack( now.pigment.glow ).w, occupied, .001 );
	const auto after = bed::appearance( d, area, limit, { 130 } );
	const auto quenched = bed::appearance( w, area, limit, { 130, 1 } );
	const auto cold = bed::appearance( d, area, limit, { 1500 } );
	const auto red = []( const auto& a ) { return unpack( a.pigment.glow ).x; };
	require( red( now ) > red( after ) && red( after ) > red( quenched ) && !red( cold ) && cold.opacity > 0,
			 "Cooling stopped matter or kept it luminous" );
	closeValue( d.heat(), hot.heatJ );
	closeValue( w.heat(), hot.heatJ );
	auto fork = d;
	double cooling = 0.;
	for ( uint64_t step = 101; step <= 130; ++step )
		cooling += fork.cool( { step } );
	const double once = d.cool( { 130 } );
	closeValue( cooling, once );
	closeValue( d.heat(), fork.heat() );
	closeValue( d.heat() + once, hot.heatJ );
	auto mixed = solid( hot, dry );
	const auto spark = item( Kind::Spark, .4 * limit, 1930 );
	require( mixed.land( spark, dry, limit ).status == Status::Applied, "Rejected second species" );
	const auto combined = bed::appearance( mixed, area, limit, dry );
	const auto flash = bed::appearance( solid( spark, dry ), area, limit, dry );
	closeValue( red( combined ), red( now ) + red( flash ), .0015 );
	auto wide = hot;
	wide.radiusM *= 2;
	const auto second = mixed.land( wide, dry, limit );
	require( second.retainedKg > 0, "No radius mixture" );
	const auto& b = mixed.bins[bed::index( Kind::Ember )];
	closeValue( b.projectedM2( Kind::Ember ),
				.75 * ( hot.kg / hot.radiusM + second.retainedKg / wide.radiusM ) /
					grain( Kind::Ember ).densityKgM3,
				1.e-6 );
	std::printf(
		"settlement ash R %.7g damp %.7g soot %.7g, projected %.8g, glow %.8g dry %.8g wet %.8g after 0.25 s\n",
		ash.albedo.x, damp.albedo.x, black.albedo.x, occupied, red( now ), red( after ), red( quenched ) );
}
void budget() {
	const auto dust = item( Kind::Dust, .3 * limit ), hot = item( Kind::Ember, .4 * limit, 1350 );
	bed::Mixture m;
	require( m.land( dust, {}, limit ).retainedKg && m.land( hot, {}, limit ).retainedKg, "No candidate bed" );
	require( !bed::lifted( m, 0., 1., {} ).used && !bed::lifted( m, 1.e-24, 1., {} ).used,
			 "No resolvable loss launched a particle" );
	const auto dry = bed::lifted( m, .1, 1., {} );
	const auto wet = bed::lifted( m, .1, 1., { 0, 1 } );
	require( dry.used == 2 && wet.used == 2, "Missing candidate species" );
	for ( unsigned i = 0; i < dry.used; ++i )
		require( dry.items[i].kg > wet.items[i].kg, "Damp grains did not resist lift" );
	const auto bounded = bed::lifted( m, 1.e-10, 1.e-14, {} );
	require( bounded.used == 2, "Shared budget starved a material" );
	double required = 0.;
	for ( unsigned i = 0; i < bounded.used; ++i ) {
		const auto& q = bounded.items[i];
		const auto& p = bed::profile( q.kind )->data;
		closeValue( q.workJ, .5 * q.kg * p.launchMps * p.launchMps );
		closeValue( q.detachmentJ, .5 * q.kg * p.captureMps * p.captureMps, 1.e-6 );
		required += q.workJ + q.detachmentJ;
	}
	require( required > 9.9e-11 && required <= 1.e-10, "Exceeded available sliding work" );
	auto t = std::make_unique<Target>();
	require( t->put( hot, { 2 } ).retainedKg == hot.kg, "Unbound heated lift" );
	const sf::Request request{ { site, 0, .4f, 0, { 14 }, {}, true } };
	const auto e = t->entity.send( request ).run( Context<sf::Read>{ t->registry, { t->ledger } } );
	require( bool( e ), "Missing immutable lift plan" );
	unsigned calls = 0;
	const auto accepted = t->ledger.commit( e.value(), [&]( const sf::Lift& ) {
		++calls;
		const auto nested = t->ledger.commit( e.value() );
		require( nested.status == Status::Stale, "Reentrant lift consumed another packet" );
		return true;
	} );
	const auto repeated = t->ledger.commit( e.value(), [&]( const sf::Lift& ) {
		++calls;
		return true;
	} );
	require( accepted.scouredKg > 0. && repeated.status == Status::Stale && calls == 1, "Repeated lift" );
	const auto remainder = t->ledger.grains( site, { 14 } );
	closeValue( accepted.scouredKg + remainder.kg(), hot.kg );
	closeValue( accepted.carriedHeatJ + accepted.cooledJ + remainder.heat(), hot.heatJ );
	std::printf( "settlement shared %.12g J, candidate dry %.9g kg wet %.9g kg, cooled %.9g J\n", required,
				 dry.items[0].kg, wet.items[0].kg, accepted.cooledJ );
}

struct Simulation {
	Registry registry;
	Coating field;
	Members members;
	District district;
	RigidWorld world;
	Coating::Commit coat{ field, district, world, members, registry, 8 };
	Simulation() {
		members.reserve( registry );
		Body receiver;
		receiver.id = freeMember;
		receiver.shape = board;
		receiver.positionCm = { 15, 20, 32 };
		receiver.material = Material::Wood;
		receiver.densityKgM3 = substance( receiver.material ).densityKgM3;
		world.add( receiver );
		members.add( registry, receiver, {} );
		district.fixed = district.still = district.total = 1;
		district.shapes[0].id = support;
		district.shapes[0].shape = board;
		district.shapes[0].positionCm = { 15, 20, 34 };
	}
};
uint64_t forward() {
	auto s = std::make_unique<Simulation>();
	auto& field = s->field;
	auto& coat = s->coat;
	const auto ember = item( Kind::Ember, .2 * limit, 1350 );
	const auto dust = item( Kind::Dust, .1 * limit );
	const auto ash = item( Kind::Ash, .1 * limit );
	require( coat.deposit( 5, upper, ember ).rejectedKg == ember.kg &&
				 coat.deposit( support, lower, item( Kind::Rain, .1 * limit ) ).status == Status::Unsupported,
			 "No valid target captured matter" );
	require( coat.deposit( freeMember, upper, ember ).retainedKg == ember.kg &&
				 coat.deposit( freeMember, upper, dust ).retainedKg == dust.kg &&
				 coat.deposit( support, lower, ash ).retainedKg == ash.kg,
			 "Static and released members did not both receive deposits" );
	const double before = field.heldKg;
	const auto key = field.ledger.digest();
	const V3 relative{ 200, 400, 15 };
	std::array<uint64_t, 32> owners{};
	const auto packed = field.pack( s->district, s->world, {}, relative, &owners, 8 );
	auto again = field.pack( s->district, s->world, {}, relative, nullptr, 8 );
	require( packed.count == 2 && packed.spare[0] && !( packed.spare[0] & ( packed.spare[0] - 1 ) ) &&
				 std::memcmp( &packed, &again, sizeof( packed ) ) == 0 && field.ledger.digest() == key,
			 "Draw time changed the ledger or mixed active marks" );
	const unsigned dynamicRow = owners[0] == freeMember ? 0 : 1;
	require( owners[dynamicRow] == freeMember && owners[1 - dynamicRow] == support &&
				 unpack( packed.rows[dynamicRow].pigment.glow ).x > 0 &&
				 !unpack( packed.rows[1 - dynamicRow].pigment.glow ).x,
			 "A static surface borrowed glowing particles" );
	auto* body = s->world.find( freeMember );
	require( body, "Lost released member" );
	body->rotation = simd_quaternion( 1.1f, V3{ 1, 0, 0 } ).vector;
	const V3 delta{ -2500, 2500, 0 };
	s->world.shift( delta );
	const V3 point = body->positionCm + simd_act( simd_quaternion( body->rotation ), upper );
	const V3 normal = simd_act( simd_quaternion( body->rotation ), V3{ 0, 0, 1 } );
	again = field.pack( s->district, s->world, body->positionCm, relative - delta, &owners, 11 );
	require( owners[0] == freeMember && field.ledger.digest() == key &&
				 simd_length( again.rows[0].centreRadiusCm.xyz - ( point + relative - delta ) ) < .001f,
			 "Rendering lost a rotating stamp during rebase" );
	Collision event;
	event.a = freeMember;
	event.b = support;
	event.localPointACm = upper;
	event.localPointBCm = lower;
	event.dissipatedJ = .75f;
	event.slidingJ = .5f;
	coat.step = 12;
	unsigned calls = 0;
	const auto refuse = [&]( const sf::Lift& ) {
		++calls;
		return false;
	};
	coat.pair( event, event.dissipatedJ, refuse );
	require( !calls && field.ledger.digest() == key && !field.workJ, "Consumed fracture work twice" );
	event.slidingJ = 0.f;
	coat.pair( event, 0, refuse );
	require( !calls && field.heldKg == before && !field.removedKg,
			 "Pure compression created a moving carrier" );
	event.slidingJ = .5f;
	coat.pair( event, .125f, refuse );
	require( calls == 3 && field.declinedLifts == 3 && field.heldKg == before && !field.removedKg &&
				 !field.liftJ && !field.detachmentJ && !field.carriedHeatJ,
			 "Refused reservation debited mass, heat or launch work" );
	double captured = 0., carried = 0., work = 0.;
	const double prior = field.workJ;
	coat.pair( event, .125f, [&]( const sf::Lift& offer ) {
		if ( offer.kind == Kind::Dust )
			return false;
		if ( offer.receiver == freeMember )
			require( simd_length( offer.pointCm - point ) < .001f &&
						 simd_length( offer.normal - normal ) < .001f,
					 "Lift missed the moving member" );
		captured += offer.kg;
		carried += offer.heatJ;
		work += offer.workJ + offer.detachmentJ;
		return true;
	} );
	require( captured > 0. && carried > 0. && work > 0. && field.declinedLifts == 4,
			 "No mixed capacity response" );
	closeValue( field.heldKg + captured, before );
	closeValue( captured, field.removedKg );
	closeValue( work, field.liftJ + field.detachmentJ );
	closeValue( work + field.workJ - prior, event.dissipatedJ - .125 );
	closeValue( carried, field.carriedHeatJ );
	const auto left = field.ledger.grains( site, { 12 } );
	closeValue( carried + field.cooledJ + left.heat(), field.depositedHeatJ );
	closeValue( left.bins[bed::index( Kind::Dust )].kg, dust.kg );
	const auto snapshot = *body;
	s->members.retire( s->registry, freeMember );
	require( s->world.remove( freeMember ), "Could not retire member" );
	require( field.pack( s->district, s->world, {}, {} ).count == 1, "Dormant matter emitted a live mark" );
	s->world.add( snapshot );
	s->members.add( s->registry, snapshot, {} );
	require( field.pack( s->district, s->world, {}, {}, nullptr, 15 ).count == 2 &&
				 field.ledger.grains( site, { 12 } ) == left,
			 "Restored ID lost surface mass" );
	std::printf( "settlement transferred %.9g kg at %.9g J, %.9g J carried, %.9g J cooled\n", captured, work,
				 field.carriedHeatJ, field.cooledJ );
	return field.ledger.digest();
}

void patchAdmissible() {
	auto patchAt = []( float z, float spin ) {
		rigid::Support patch{};
		patch.normal = { 0, 0, 1 };
		patch.count = 4;
		for ( unsigned i = 0; i < 4; ++i ) {
			const V3 arm{ ( i & 1 ) ? 1.f : -1.f, ( i & 2 ) ? 1.f : -1.f, i == 3 ? z : 0.f };
			// A self-equilibrated radial reaction and a separate yaw moment.
			const V3 shear = { .2f * arm.x - spin * arm.y, .2f * arm.y + spin * arm.x, 1.f };
			patch.samples[i] = { arm, arm, shear };
		}
		return patch;
	};
	const V4 identity{ 0, 0, 0, 1 };
	const sf::TractionPatch flat( patchAt( 0, 0 ), identity, 1.f );
	const sf::TractionPatch twist( patchAt( 0, .3f ), identity, 1.f );
	const sf::TractionPatch warped( patchAt( .001f, .3f ), identity, 1.f );
	require( flat.alternative && twist.alternative && !warped.alternative, "Planarity guard lost" );
	for ( unsigned i = 0; i < 4; ++i ) {
		require( flat.redistributed[i] < 1.e-12f && std::abs( flat.demand[i] - .08f ) < 1.e-6f,
				 "Artificial internal shear" );
		require( std::abs( twist.redistributed[i] - .18f ) < 1.e-6f &&
					 std::abs( twist.demand[i] - .26f ) < 1.e-6f,
				 "Lost torsional traction" );
	}
	std::printf( "traction radial %.8g to %.8g, torsion %.8g to %.8g, warped rejected\n", flat.largest,
				 flat.redistributed[0], twist.largest, twist.redistributed[0] );
}

struct Slope {
	Registry registry;
	Coating field;
	Members members;
	District district;
	RigidWorld world;
	Coating::Commit coat{ field, district, world, members, registry };
	V3 downhill{};
	float angle{};
	explicit Slope( float grade, Material substanceA = Material::Glass ) {
		const auto rotation = simd_quaternion( atanf( grade ), V3{ 0, 1, 0 } );
		angle = atanf( grade );
		downhill = simd_act( rotation, V3{ 1, 0, 0 } );
		district.fixed = district.still = district.total = 1;
		auto& base = district.shapes[0];
		base.id = support;
		base.rotation = rotation.vector;
		base.positionCm = simd_act( rotation, V3{ 0, 0, -1 } );
		base.material = Material::Glass;
		base.friction = .5f;
		base.restitution = 0;
		base.shape.halfCm = { 250, 120, 1 };
		Body block;
		block.id = freeMember;
		block.shape.halfCm = { 20, 7, 2.5f };
		block.positionCm = simd_act( rotation, V3{ 0, 0, 2.5f } );
		block.rotation = rotation.vector;
		block.friction = .5f;
		block.restitution = 0;
		block.material = substanceA;
		block.densityKgM3 = substance( substanceA ).densityKgM3;
		world.add( block );
		members.reserve( registry );
		members.add( registry, block, {} );
		for ( unsigned i = 0; i < 160 && world.needsStep(); ++i )
			advance( 0 );
		require( !world.needsStep() && world.bodies()[0].asleep && world.sleepContacts().size() == 1,
				 "Inclined test support failed to settle" );
	}
	void advance( float wet, float snow = 0 ) {
		world.stepActive(
			district.scene(), earth, []( Body& ) {}, rigid::InlineBatch{},
			[&]( const rigid::CollisionSite& p ) { return sf::grip( field.ledger, p, wet, snow ); } );
		field.rememberGrip( district, world, wet, snow );
	}
	float speed() const { return simd_dot( world.bodies()[0].velocityMps, downhill ); }
};
void filmWake() {
	auto flat = std::make_unique<Slope>( 0 );
	require( !flat->field.traction.tracked() && !flat->field.traction.untracked(),
			 "Flat support retained a dormant weather poll" );
	const auto before = flat->world.digest();
	for ( unsigned i = 0; i <= 100; ++i )
		require( !flat->field.wakeGrip( flat->world, float( i ) * .01f, 0 ) && !flat->world.needsStep(),
				 "Flat support woke under rain" );
	require( flat->world.digest() == before, "Unchanged flat support moved" );
	for ( auto kind : { Material::Glass, Material::Iron } ) {
		auto s = std::make_unique<Slope>( .45f, kind );
		auto& guard = s->field.traction;
		auto& world = s->world;
		require( guard.tracked() && !guard.untracked() && !guard.dirty(), "No loaded slope witness" );
		auto protectedField = std::make_unique<Coating>();
		protectedField->traction.remember(
			world, protectedField->ledger, 0, 0,
			[&]( uint64_t id, auto visit ) { Coating::locate( id, s->district, world, visit ); },
			[]( V3 ) { return true; } );
		auto protectedState = world;
		const auto clean = protectedState.digest();
		require( !protectedField->wakeGrip( protectedState, 1, 0 ) && !protectedState.needsStep() &&
					 clean == protectedState.digest(),
				 "Covered slope woke in exposed rain" );
		auto missingEdge = world;
		unsigned reads = 0;
		missingEdge.stepActive(
			s->district.scene(), earth, []( Body& ) {}, rigid::InlineBatch{},
			[&]( const rigid::CollisionSite& point ) {
				++reads;
				return sf::grip( s->field.ledger, point, 1, 0 );
			} );
		require( !reads && missingEdge.bodies()[0].asleep && !missingEdge.needsStep(),
				 "Control expected an inactive manifold" );
		// Uniformly exposed points share one limit. On a planar incline
		// the required tangent/normal ratio is tan(theta). The contact
		// solver can distribute the same total demand across corners.
		const auto limitAt = [&]( float rain ) {
			return .5f * std::sqrt( std::lerp( 1.f, sf::finish( kind )->data.wetGripRatio, rain ) *
									std::lerp( 1.f, sf::finish( Material::Glass )->data.wetGripRatio, rain ) );
		};
		float lower = 0.f, upper = 1.f;
		for ( unsigned i = 0; i < 18; ++i ) {
			const float trial = .5f * ( lower + upper );
			if ( limitAt( trial ) > .45f )
				lower = trial;
			else
				upper = trial;
		}
		auto crossing = std::make_unique<Coating>( s->field );
		auto crossed = world;
		const float held = lower - .005f, past = upper + .005f;
		const sf::TractionPatch equilibrium( world.sleepContacts()[0], world.bodies()[0].rotation, .25f );
		const float balanced =
			*std::max_element( equilibrium.redistributed.begin(), equilibrium.redistributed.end() );
		std::printf( "traction demanded raw %.9g, balanced %.9g, alternative %d\n", equilibrium.largest,
					 balanced, int( equilibrium.alternative ) );
		require( !crossing->wakeGrip( crossed, held, 0 ) && !crossed.needsStep(),
				 "An admissible flat contact patch woke before its friction threshold" );
		require( crossing->wakeGrip( crossed, past, 0 ) == 1 && crossed.needsStep(),
				 "Grade exceeded the available friction without waking" );
		std::printf( "traction threshold wet %.8g, stable %.8g, moving %.8g\n", lower, held, past );
		const auto tracked = guard.tracked();
		require( !s->field.wakeGrip( world, .01f, 0 ) && !world.needsStep(),
				 "Light film woke a stable incline" );
		require( !s->field.wakeGrip( world, 1, 1 ) && !world.needsStep(), "Full snow failed to mask rain" );
		const auto saved = std::make_unique<Coating>( s->field );
		auto fork = world;
		require( s->field.wakeGrip( world, 1, 0 ) == 1 && world.needsStep() && !guard.tracked(),
				 "Sliding threshold crossed without a wake" );
		require( !s->field.wakeGrip( world, 1, 0 ) && saved->wakeGrip( fork, 1, 0 ) == 1 &&
					 world.digest() == fork.digest(),
				 "Duplicate or non-deterministic wake" );
		for ( unsigned i = 0; i < 24; ++i )
			s->advance( 1 );
		const float mu = .5f * std::sqrt( sf::finish( kind )->data.wetGripRatio *
										  sf::finish( Material::Glass )->data.wetGripRatio );
		const float predicted =
			24.f * SimulationTick * gravityMps2 * ( sinf( s->angle ) - mu * cosf( s->angle ) );
		require( std::abs( s->speed() - predicted ) < .005f && !s->world.bodies()[0].asleep,
				 "Woken support disagrees with inclined kinetic friction" );
		std::printf( "traction material %u, %u vulnerable points, wet expected %.8g m/s measured %.8g m/s\n",
					 unsigned( kind ), tracked, predicted, s->speed() );
	}
}
void chartWake() {
	auto s = std::make_unique<Slope>( .45f );
	auto& guard = s->field.traction;
	auto& world = s->world;
	const auto powder = item( Kind::Dust, 4. * limit );
	const auto far = s->coat.deposit( support, V3{ 97, 40, 1 }, powder );
	require( far.retainedKg > 0 && !guard.dirty() && !s->field.wakeGrip( world, 0, 0 ) && !world.needsStep(),
			 "A distant spot woke this island" );
	const auto& resting = world.sleepContacts()[0];
	for ( unsigned i = 0; i < resting.count; ++i ) {
		const V3 local = 100.f * resting.samples[i].localBM.vector();
		const auto transfer = s->coat.deposit( support, local, powder );
		require( transfer.retainedKg > 0 && transfer.rejectedKg > 0, "Failed to load sleeping support" );
	}
	const auto pending = guard.dirty();
	require( pending > 0 && pending <= guard.tracked(), "No local traction update or repeated site" );
	const auto copy = std::make_unique<Coating>( s->field );
	auto replay = world;
	require( copy->traction.digest() == guard.digest() && s->field.wakeGrip( world, 0, 0 ) == 1 &&
				 copy->wakeGrip( replay, 0, 0 ) == 1 && replay.digest() == world.digest() && !guard.dirty(),
			 "Queued chart edit failed to wake the receiver" );
	s->advance( 0 );
	require( s->speed() > 0 && world.needsStep(), "Loaded glass retained dry static traction" );
	std::printf( "traction local notices %u, dust speed %.9g m/s, cache %zu B\n", pending, s->speed(),
				 sizeof( sf::Grip ) );
}

} // namespace
int main() {
	patchAdmissible();
	filmWake();
	chartWake();
	capture();
	rejection();
	optical();
	budget();
	const auto first = forward();
	require( first == forward(), "Replay diverged" );
	std::printf( "Settlement passed. Ledger %zu B, packet %zu B, lift %zu B, draw %zu B.\n",
				 sizeof( sf::Ledger ), sizeof( sf::Parcel ), sizeof( sf::Lift ), sizeof( SurfaceDraw ) );
	return 0;
}
