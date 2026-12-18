#include "Game/Physics/Obstruction.hpp"
#include "Game/Physics/Members.hpp"
#include "Game/Physics/Rigid.hpp"
#include <cstdio>

namespace {
using namespace orra;
using namespace orra::physics;
inline constexpr uint32_t high = 1u << 31;
void require( bool ok, const char* label ) {
	if ( !ok )
		throw std::runtime_error( label );
}
void near( float got, float expected, float tolerance, const char* label ) {
	if ( !( std::abs( got - expected ) <= tolerance ) ) {
		std::fprintf( stderr, "%s got %.10g expected %.10g\n", label, got, expected );
		throw std::runtime_error( label );
	}
}
Collider wall( uint64_t id, float x, CollisionFilter filter ) {
	Collider c;
	c.id = id;
	c.shape.halfCm = { 5, 60, 85 };
	c.positionCm = { x, 0, 85 };
	c.group = filter.group;
	c.mask = filter.mask;
	c.restitution = 0;
	return c;
}
Body cube( uint64_t id, float x, float z = 5.f ) {
	Body b;
	b.id = id;
	b.shape.halfCm = { 5, 5, 5 };
	b.positionCm = { x, 0, z };
	b.restitution = 0;
	return b;
}
Collider ground() {
	Collider c;
	c.id = 900;
	c.positionCm.z = -.2f;
	c.shape.halfCm = { 500, 500, .2f };
	c.restitution = 0;
	return c;
}
void selectors() {
	// Query visibility follows membership. Reciprocal response needs
	// two consents. A query-only panel must not shadow a physical one.
	const auto disabled = wall( 7, 60, { 0, ~0u } );
	const auto visible = wall( 11, 100, { high, 0 } );
	const auto solid = wall( 9, 175, { sceneryGroup, drivenGroup } );
	const Collider shapes[] = { visible, disabled, solid };
	std::optional<RigidIndex> tree;
	const V3 eye{ 0, 0, 85 }, end{ 300, 0, 85 };
	const auto check = [&]( std::span<const Collider> scene, CollisionQuery q, uint64_t expect, float stop ) {
		obstruction::bind( tree, scene, {}, {} );
		const auto direct = sweepSphere( eye, end, 28, scene, {}, q.mask, q.skip );
		const auto indexed = tree->sweepSphere( eye, end, 28, q.mask, q.skip );
		const auto feet = obstruction::travel( V3{}, V3{ 300, 0, 0 }, 28, tree, V3{}, q );
		if ( direct.b != expect || indexed.b != expect ) {
			std::fprintf(
				stderr, "mask %x skip %llu primitive %llu indexed %llu expected %llu\n", q.mask,
				static_cast<unsigned long long>( q.skip ), static_cast<unsigned long long>( direct.b ),
				static_cast<unsigned long long>( indexed.b ), static_cast<unsigned long long>( expect ) );
			throw std::runtime_error( "Primitive and indexed filters disagree" );
		}
		near( feet.x, stop, .001f, "Capsule and query filters disagree" );
	};
	check( shapes, {}, visible.id, 66.988f );
	check( shapes, { high, 0 }, visible.id, 66.988f );
	check( shapes, { sceneryGroup, 0 }, solid.id, 141.988f );
	check( shapes, { ~0u, visible.id }, solid.id, 141.988f );
	check( shapes, { 0, 0 }, 0, 300 );
	check( shapes, { high, visible.id }, 0, 300 );
	const auto lookup = obstruction::travel( V3{}, V3{ 300, 0, 0 }, 28, tree, V3{}, {} );
	near( lookup.x, 66.988f, .001f, "Explicit all-group query gained two-way response" );
	const auto physical = obstruction::travel( V3{}, V3{ 300, 0, 0 }, 28, tree, V3{} );
	near( physical.x, 141.988f, .001f, "Query-only wall blocked physical walker" );
	const auto other = wall( 10, 80, { high, bodyGroup } );
	const Collider restricted[] = { visible, disabled, other };
	check( restricted, { high, 0 }, other.id, 46.988f );
	check( restricted, { high, other.id }, visible.id, 66.988f );
	check( restricted, { sceneryGroup, 0 }, 0, 300.f );
	const V3 outside{ 300, 0, 0 };
	require( simd_all( obstruction::travel( {}, outside, 28, tree, {} ) == outside ),
			 "A nonparticipant shortened the requested walk" );
	const V3 centre{ 80, 0, 0 };
	require( simd_all( obstruction::travel( centre, centre, 28, tree, {} ) == centre ),
			 "A nonparticipant expelled an embedded walker" );
	const auto matched = wall( 10, 80, { high, drivenGroup } );
	obstruction::bind( tree, { &matched, 1 }, {}, {} );
	near( obstruction::travel( {}, outside, 28, tree, {} ).x, 46.988f, .001f,
		  "High-bit physical membership was ignored" );
	std::printf( "filter physical walk %.9g one-way query %.9g\n", physical.x, lookup.x );
	const auto point = sweepSphere( eye, end, 0, shapes );
	require( point.b == visible.id, "Point query ignored a query-only panel" );
	near( point.fraction, 95.f / 300, 1.e-6f, "Point query radius changed" );
	const CollisionFilter toward{ drivenGroup, high | sceneryGroup };
	require( !acceptsPair( toward, visible ) && acceptsPair( solid, toward ) &&
				 !acceptsPair( disabled, toward ),
			 "Physical masks were treated as a one-way query" );
	auto source = cube( 42, 0, 85 );
	source.group = toward.group;
	source.mask = toward.mask;
	source.velocityMps.x = 360;
	source.shape.kind = Geometry::Sphere;
	RigidWorld world;
	world.add( source );
	world.step( shapes, {} );
	require( world.contacts().size() == 1 && world.contacts()[0].b == solid.id,
			 "Query-only pair stole a physical impact" );
	std::printf( "filter selectors hidden %llu visible %llu first solid %llu\n",
				 static_cast<unsigned long long>( disabled.id ), static_cast<unsigned long long>( point.b ),
				 static_cast<unsigned long long>( world.contacts()[0].b ) );
}
void moving() {
	for ( const uint32_t bits : { high, 0u } ) {
		auto ball = cube( 403, -30, 0 );
		ball.group = bits;
		ball.mask = 0;
		ball.shape = { Geometry::Sphere, { 1, 1, 1 } };
		ball.velocityMps.x = 72;
		RigidWorld w;
		w.add( ball );
		RigidIndex index( RigidIndex::Capture{} );
		w.stepActive( {}, {}, []( Body& ) {}, rigid::InlineBatch{}, rigid::DrySurface{}, index.recording() );
		index.buildSolved( {}, w.bodies() );
		const auto a = sweepSphere( {}, {}, 1, {}, { &ball, 1 }, high, 0 );
		const auto b = index.sweepSphere( {}, {}, 1, high, 0 );
		require( a.b == ( bits ? ball.id : 0 ) && b.b == a.b, "Moving visibility changed at solve" );
		if ( bits ) {
			near( b.fraction, 28.f / 60, 1.e-6f, "Fast pass time" );
			near( b.fraction, a.fraction, 1.e-6f, "Primitive/accepted time" );
		}
		require( !index.sweepSphere( {}, {}, 1, ~0u, ball.id ).b && !index.sweepSphere( {}, {}, 1, 0, 0 ).b,
				 "Moving query skip or category" );
		require( w.contacts().empty(), "A query produced reaction work" );
		auto copy = index;
		auto old = CollisionFilter::of( ball );
		require( w.refilter( ball.id, old, { old.group ^ high, old.mask } ) == FilterResult::Changed,
				 "Travel mutation" );
		bool rejected = false;
		try {
			index.buildSolved( {}, w.bodies() );
		} catch ( const std::logic_error& ) {
			rejected = true;
		}
		require( rejected && copy.sweepSphere( {}, {}, 1, high, 0 ).b == b.b,
				 "A newly edited filter relabelled prior travel" );
	}
	std::printf( "filter moving crossing %.9g observer %zu B\n", 28.f / 60, sizeof( rigid::Travel ) );
}
RigidWorld asleep( uint32_t mask, bool stack ) {
	RigidWorld w;
	const auto floor = ground();
	auto first = cube( 1, 0 );
	first.mask = mask;
	w.add( first );
	if ( stack )
		w.add( cube( 2, 0, 15 ) );
	w.add( cube( 3, 80 ) );
	for ( int i = 0; i < 180 && w.needsStep(); ++i )
		w.stepActive( { &floor, 1 } );
	require( !w.needsStep(), "Stack did not sleep" );
	return w;
}
void footprints() {
	auto w = asleep( sceneryGroup, false );
	w.clearEvents();
	const auto base = w.digest();
	const auto area = rigid::swept( { -12, 0, 5 }, { 0, 0, 5 }, V3{ 2, 2, 2 } );
	require( !w.wakeInfluenced( area, { drivenGroup, ~0u } ) &&
				 !w.wakeInfluenced( area, { sceneryGroup, ~bodyGroup } ) &&
				 !w.wakeInfluenced( area, { sceneryGroup, 0 } ),
			 "An impossible pair disturbed sleep" );
	unsigned receipts = 0;
	const auto floor = ground();
	w.stepActive( { &floor, 1 }, earth, [&]( Body& ) { ++receipts; } );
	require( w.digest() == base && !receipts && !w.needsStep(), "Filtered wake still triggered forces" );
	auto full = w;
	require( w.wakeInfluenced( area, CollisionFilter::of( floor ) ) && full.wake( area ),
			 "Lost terrain or liquid wake" );
	require( !w.find( 1 )->asleep && w.find( 3 )->asleep && w.digest() == full.digest(),
			 "A valid wake disturbed the wrong island" );
	auto driven = asleep( sceneryGroup | drivenGroup, false );
	require( driven.wakeInfluenced( area, { drivenGroup, ~0u } ) && !driven.find( 1 )->asleep &&
				 driven.find( 3 )->asleep,
			 "Driven retirement ignored a valid mask" );
	std::printf( "filter footprints disallowed force receipts %u valid wake and liquid wake agree\n",
				 receipts );
}

void revisions( bool stack ) {
	auto w = asleep( ~0u, stack );
	const auto floor = ground();
	auto control = w;
	const auto prior = w.digest();
	const CollisionFilter expected = CollisionFilter::of( *w.find( 1 ) );
	const CollisionFilter withoutFloor{ bodyGroup, bodyGroup };
	Registry entities;
	Members members;
	members.reserve( entities );
	for ( const auto& b : w.bodies() )
		members.add( entities, b, {} );
	const auto motion = [&]( uint64_t id ) -> const Body& {
		const auto* component = entities.get<Motion>( members.find( id ) );
		require( component && component->state.id == id, "Stale motion identity" );
		return component->state;
	};
	auto edit = [&]( Refilter request ) { return members.refilter( entities, w, request, {} ); };
	require( edit( { 1, expected, expected } ) == FilterResult::Unchanged &&
				 edit( { 1, withoutFloor, expected } ) == FilterResult::Stale &&
				 edit( { 41, expected, withoutFloor } ) == FilterResult::Missing && w.digest() == prior &&
				 !w.needsStep(),
			 "Rejected or idempotent edit woke a body" );
	const Refilter removeFloor{ 1, expected, withoutFloor };
	const auto deferred = members.find( 1 ).send( removeFloor );
	const auto grant = deferred.run( Context<MechanicsSpace>{ entities, {} } );
	require( grant && grant.value().allowed && w.digest() == prior && motion( 1 ).asleep,
			 "Pure filter grant changed state" );
	if ( stack ) {
		auto trial = entities;
		require( trial.remove<Motion>( members.find( 2 ) ), "Missing stack member" );
		require( members.refilter( trial, w, removeFloor, {} ) == FilterResult::Rejected &&
					 w.digest() == prior && !w.needsStep(),
				 "Incomplete island received a partial edit" );
	}
	require( edit( removeFloor ) == FilterResult::Changed && edit( removeFloor ) == FilterResult::Stale,
			 "Expected-state revision did not commit exactly once" );
	require( !motion( 1 ).asleep && ( !stack || !motion( 2 ).asleep ) && motion( 3 ).asleep &&
				 CollisionFilter::of( motion( 1 ) ) == withoutFloor && !w.find( 1 )->asleep &&
				 ( !stack || !w.find( 2 )->asleep ) && w.find( 3 )->asleep,
			 "Woken members disagree with committed motion snapshots" );
	for ( const auto& support : w.sleepContacts() )
		require( support.a != 1 && support.b != 1, "Removed pair retained a warm load" );
	// The manual control retires the previous event batch, updates the
	// same mask and explicitly wakes the old island.
	control.clearEvents();
	control.find( 1 )->mask = withoutFloor.mask;
	control.wake( 1 );
	unsigned samples = 0;
	w.stepActive( { &floor, 1 }, earth, [&]( Body& ) { ++samples; } );
	control.stepActive( { &floor, 1 } );
	require( w.digest() == control.digest() && samples == ( stack ? 2u : 1u ) && w.find( 3 )->asleep,
			 "Detached island disagrees with the notified control" );
	near( w.find( 1 )->velocityMps.z, earth.z * SimulationTick, 2.e-5f, "Support still supplied load" );
	for ( const auto& c : w.contacts() )
		require( c.a != 1 || c.b != floor.id, "Removed support reported impulse" );
	const auto id = members.find( 1 );
	members.retire( entities, 1 );
	members.add( entities, *w.find( 1 ), {} );
	require( id != members.find( 1 ) && !deferred.run( Context<MechanicsSpace>{ entities, {} } ),
			 "Retired entity's delayed edit reached its successor" );
	require( edit( { 1, withoutFloor, expected } ) == FilterResult::Changed,
			 "Could not restore a retired support pair" );
	w.stepActive( { &floor, 1 } );
	bool supported = false;
	for ( const auto& c : w.contacts() )
		supported |= c.a == 1 && c.b == floor.id && c.impulseNs.z > 0;
	require( supported && w.find( 3 )->asleep, "Restored support never reacted" );
	std::printf( "filter support stack %d force receipts %u unsupported speed %.9g restored %d\n", int( stack ),
				 samples, control.find( 1 )->velocityMps.z, int( supported ) );
}
void movingPair( bool reversed, bool enabled ) {
	const auto make = [&]( uint64_t id, float x, CollisionFilter filter ) {
		Body b = cube( id, x );
		b.shape.kind = Geometry::Sphere;
		b.velocityMps.x = x < 0 ? 24 : -24;
		b.group = filter.group;
		b.mask = filter.mask;
		return b;
	};
	const Body a = make( 41, -16, { bodyGroup, high } );
	const Body b = make( 12, 16, { high, enabled ? bodyGroup | drivenGroup : drivenGroup } );
	RigidWorld w;
	w.add( reversed ? b : a );
	w.add( reversed ? a : b );
	w.stepActive( {}, {} );
	require( enabled == !w.contacts().empty(), "Moving reciprocal pair mismatch" );
	if ( enabled ) {
		near( w.find( a.id )->velocityMps.x, 0, .001f, "First member did not stop" );
		near( w.find( b.id )->velocityMps.x, 0, .001f, "Second member did not stop" );
	} else {
		near( w.find( a.id )->positionCm.x, 4, .0001f, "Ignored pair shortened travel" );
		near( w.find( b.id )->positionCm.x, -4, .0001f, "Ignored pair shortened return" );
	}
}
} // namespace

int main() {
	std::setbuf( stdout, nullptr );
	selectors();
	moving();
	footprints();
	for ( bool variant : { false, true } ) {
		revisions( variant );
		movingPair( variant, false );
		movingPair( variant, true );
	}
	std::puts( "Filter passed" );
	return 0;
}
