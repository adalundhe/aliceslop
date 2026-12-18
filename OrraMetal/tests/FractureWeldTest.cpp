#include "Game/Physics/Fracture.hpp"
#include "Game/Physics/FracturePersistence.hpp"
#include <cstdio>
#include <memory>

namespace {
using namespace orra;
using namespace orra::physics;
void check( bool ok, const char* error ) {
	if ( !ok )
		throw std::logic_error( error );
}
template <class F> void reject( F fn ) {
	try {
		fn();
	} catch ( const std::logic_error& ) {
		return;
	}
	throw std::logic_error( "Invalid member graph accepted" );
}

// An asymmetric cap over a narrow foot. A lateral strike on the post
// breaks its mount without loading the seam at the free end.
struct Stand {
	static constexpr unsigned addresses = 2, maxSites = 2;
	static fracture::Region locate( V3 ) { return {}; }
	static void visit( fracture::Region, auto emit ) {
		emit( 1 );
		emit( 0 );
	}
	static fracture::Placement place( unsigned index ) {
		if ( index )
			return { 0, { 0, 70, 0 }, simd_quaternion( .73f, V3{ 0, 1, 0 } ).vector };
		return { 0, {} };
	}
	static const Resource<fracture::Pattern>& resource( unsigned ) {
		static const Resource<fracture::Pattern> base{
			Uuid{ { 0x4f, 0x5e, 0x52, 0xd0, 0x53, 0x8e, 0x4d, 0x50, 0x90, 0x1a, 0xa0, 0xa5, 0x5d, 0xc9, 0x96,
					0xc2 } },
			[] {
				fracture::Pattern p;
				p.course( Material::Limestone, 0, 0, 4, 5, 5 );
				p.course( Material::Wood, 0, 5, 10, 10, 20 );
				p.course( Material::Wood, 0, 25, 20, 10, 5 );
				return p;
			}() };
		return base;
	}
};
using Plan = FractureScene<Stand>;

template <class Graph> struct Family {
	Registry registry;
	Members members;
	Graph scene;
	RigidWorld world;
	DetachedArchive<16> archive{ 100 };
	V3 origin{};
	Family() {
		members.reserve( registry );
		registry.reserve<detached::Layer>( maxBodies );
		stream( {} );
	}
	void stream( V3 next ) {
		FractureResidency edges;
		scene.stream( next, next, edges );
		members.stream( registry, edges, scene.colliders(), next );
		world.shift( origin - next );
		origin = next;
	}
	void release( const FractureEvents& out ) {
		for ( const auto& b : out.released ) {
			world.add( members.release( registry, b, origin ) );
			detached::bind( registry, members, scene, b, world );
		}
	}
	uint64_t launch( unsigned index = 0 ) {
		const auto it = std::find_if( scene.colliders().begin(), scene.colliders().end(),
									  [=]( const Collider& c ) { return ( c.id & 31 ) == index * 16 + 1; } );
		check( it != scene.colliders().end(), "Missing support" );
		const auto id = it->id;
		Collision hit{ 7,	id,	  it->positionCm + V3{ 0, 5, 0 }, { 0, 1, 0 }, { 0, -30, 0 }, { 0, 10, 0 },
					   .5f, 150.f };
		const auto before = scene.digest();
		const auto shortfall = scene.step( {}, { &hit, 1 }, 1 );
		check( shortfall.released.empty() && shortfall.denied && scene.digest() == before,
			   "Room changed an incomplete group" );
		const auto out = scene.step( {}, { &hit, 1 }, 2 );
		check( out.released.size() == 2 && out.claimedJ( hit ) > 0, "No measured release" );
		release( out );
		check( scene.branch( id ).mask == 6 && world.weld( id ) && world.weld( id + 1 )->group == id,
			   "Surviving branch orphaned" );
		return id;
	}
	detached::Outcome depart( V3 next ) {
		return archive.depart( registry, members, scene, world.bodies(), origin, next, -1600.f,
							   [&]( uint64_t id ) {
								   members.retire( registry, id );
								   check( world.remove( id ), "Lost joined departure" );
							   } );
	}
	detached::Outcome restore( unsigned room ) {
		return archive.restore( members, scene, origin, room, [&]( const Body& b ) {
			members.add( registry, b, origin );
			world.add( b );
			detached::bind( registry, members, scene, b, world );
		} );
	}
};

struct Error {
	float distance{}, slip{};
	void measure( const auto& family ) {
		const auto& w = family.world;
		for ( const Body& a : w.bodies() ) {
			const auto branch = family.scene.branch( a.id );
			const auto& plan = branch.source->data;
			for ( unsigned i = 0; i < plan.joints; ++i ) {
				const auto& seam = plan.seams[i];
				if ( seam.a != ( a.id & 15 ) || fracture::lost( branch.wear, i ) == 15 )
					continue;
				const auto* b = w.find( branch.base | seam.b );
				check( b && w.weld( a.id ) && w.weld( b->id )->group == w.weld( a.id )->group,
					   "Partial surviving graph" );
				const auto offset = [&]( const Body& row ) {
					return simd_act( simd_quaternion( row.rotation ),
									 seam.centreCm - plan.pieces[row.id & 15].centreCm );
				};
				const auto da = offset( a ), db = offset( *b );
				distance = std::max( distance, simd_distance( a.positionCm + da, b->positionCm + db ) );
				slip =
					std::max( slip, simd_distance( a.velocityMps + .01f * simd_cross( a.angularRadS, da ),
												   b->velocityMps + .01f * simd_cross( b->angularRadS, db ) ) );
			}
		}
	}
	void report( const char* label, const auto& family ) const {
		std::printf( "weld %s members %zu constrained %u seam distance %.8g cm slip %.8g m/s\n", label,
					 family.world.bodies().size(), family.world.welded(), distance, slip );
		check( distance < .001f && slip < .0001f, "Surviving seam separated" );
	}
};
void launchPath() {
	auto s = std::make_unique<Family<Plan>>();
	s->launch();
	s->launch( 1 );
	Error e;
	for ( unsigned i = 0; i < 13; ++i ) {
		e.measure( *s );
		s->world.step( {}, earth );
	}
	e.report( "two stands", *s );
	auto city = std::make_unique<Family<FractureWorld>>();
	for ( const auto& c : city->scene.colliders() ) {
		if ( c.material != Material::Wood || c.positionCm.z != 37.f || simd_length( c.positionCm ) >= 1000.f )
			continue;
		const auto q = simd_quaternion( c.rotation );
		const V3 n = simd_act( q, V3{ 0, -1, 0 } );
		Collider probe;
		probe.id = 7;
		probe.shape = { Geometry::Sphere, { 2, 2, 2 } };
		probe.coupledKg = 2;
		probe.velocityMps = -14.f * n;
		probe.positionCm = c.positionCm + n * ( 2.5f + c.shape.halfCm.y ) + simd_act( q, V3{ 1.75f, 0, 0 } );
		const auto release = city->scene.step( { &probe, 1 }, {}, 112 );
		city->release( release );
		check( city->world.bodies().size() == 9 && city->world.welded() >= 2,
			   "Timber head lost its surviving seams" );
		Error actual;
		for ( unsigned i = 0; i < 13; ++i ) {
			actual.measure( *city );
			city->world.step( {}, earth );
		}
		actual.report( "street", *city );
		return;
	}
	throw std::logic_error( "Missing street fixture" );
}

void overhang() {
	for ( unsigned address : { 0u, 1u } ) {
		auto f = std::make_unique<Family<Plan>>();
		const auto top = f->scene.colliders()[3 * address + 2];
		const auto q = simd_quaternion( top.rotation );
		const auto normal = simd_act( q, V3{ 0, 0, -1 } );
		// An upward blow under the exposed lip pulls the cap off its post.
		Collision load{ 9,
						top.id,
						top.positionCm + simd_act( q, V3{ 7, 0, -2.5f } ),
						normal,
						-( 10000.f / 70.f ) * normal,
						70.f * normal,
						.4f,
						5000.f };
		auto out = f->scene.step( {}, { &load, 1 }, 2 );
		check( out.released.size() == 2 && out.bursts.size() == 1, "Cap did not release" );
		f->release( out );
		const auto& branch = f->scene.branch( top.id );
		const auto& pattern = branch.source->data;
		const auto& seam = pattern.seams[1];
		const auto common = top.positionCm + simd_act( q, seam.centreCm - pattern.pieces[2].centreCm );
		const auto speed = [&]( const Body& b ) {
			return b.velocityMps + simd_cross( b.angularRadS, .01f * ( common - b.positionCm ) );
		};
		const auto slip = simd_distance( speed( out.released[0] ), speed( out.released[1] ) );
		const auto& burst = out.bursts.front();
		std::printf( "weld overhang placement %u slip %.8g m/s work %.8g J residual %.8g J\n", address, slip,
					 burst.separationJ, burst.energyJ );
		check( branch.mask == 4 && !f->world.welded() && fracture::lost( branch.wear, 1 ) == 15 && slip > .01f,
			   "Torn cap retained its previous motion" );
		check( std::abs( burst.separationJ - seam.workJ - pattern.seams[0].workJ ) < .0001f &&
				   burst.energyJ >= burst.secondaryJ && out.claimedJ( load ) == load.dissipatedJ,
			   "Incorrect overhang work split" );
	}
}
void loading() {
	auto f = std::make_unique<Family<Plan>>();
	const auto id = f->launch();
	const auto old = f->scene.branch( id + 1 );
	const auto& seam = old.source->data.seams[1];
	auto impact = [&]( float load, float budget, V3 torque = V3{} ) {
		return fracture::stress( f->scene.branch( id + 1 ), 2, { { 0, 0, load }, torque }, budget,
								 [&]( unsigned k ) -> const Body& { return *f->world.find( old.base | k ); } );
	};
	const auto pull = impact( 60, 100 ), seated = impact( -60, 100 ), held = impact( 60, 0 ),
			   limited = impact( 60, .5f * seam.workJ );
	check( fracture::lost( pull.wear, 1 ) == 15 && pull.spentJ == seam.workJ && held.wear == old.wear &&
			   !held.spentJ,
		   "Unmeasured or missing pull" );
	check( seated.wear == old.wear && fracture::lost( limited.wear, 1 ) == 7 &&
			   limited.spentJ <= .5f * seam.workJ,
		   "Compression or incomplete work" );
	check( impact( 0, 100, V3{ 0, 0, 100 } ).spentJ > 0, "Twisting couple vanished" );
	reject( [&] { f->scene.commit( id, old, 0 ); } );
	auto invalid = old;
	invalid.source = nullptr;
	reject( [&] { f->scene.commit( id, invalid, pull.wear ); } );
	unsigned cycles = 0;
	float spent = 0;
	for ( ; cycles < 15 && f->scene.branch( id ).mask == 6; ++cycles ) {
		const auto prior = f->scene.branch( id );
		const auto result = impact( 30, 100 );
		check( result.spentJ > 0, "No repeated stress" );
		f->scene.commit( id, prior, result.wear );
		spent += result.spentJ;
	}
	reject( [&] { f->scene.commit( id, old, pull.wear ); } );
	check( cycles > 1 && cycles < 15 && std::abs( spent - seam.workJ ) < .00001f, "Fatigue repaid prior work" );
	std::printf( "weld fatigue %u contacts, bill %.8g J, measured full %.8g J\n", cycles, spent, seam.workJ );
}

void contact( bool restitution ) {
	auto f = std::make_unique<Family<Plan>>();
	const auto id = f->launch();
	auto& w = f->world;
	auto& scene = f->scene;
	const auto old = scene.branch( id );
	const auto bill = old.source->data.seams[1].workJ;
	// Both overhangs catch on matched, low-friction ledges. The post
	// clears the slot. There is no rigid impulse to spend a second time.
	Collider ledges[2]{};
	for ( unsigned k = 0; k < 2; ++k ) {
		auto& ledge = ledges[k];
		ledge.id = 40 + k;
		ledge.shape.halfCm = { 1, 7, 1 };
		ledge.positionCm = { k ? 8.f : -8.f, 0, 22 };
		ledge.friction = 0;
		ledge.restitution = restitution ? 1.f : 0.f;
	}
	for ( auto& b : w.bodies() ) {
		b.velocityMps = { 0, 0, -120 };
		b.angularRadS = {};
		b.friction = 0;
		b.restitution = ledges[0].restitution;
	}
	w.step( ledges, V3{} );
	check( w.contacts().size() == 2, "A ledge missed the falling cap" );
	float net = 0, claimed = 0, zImpulse = 0;
	V3 priorMomentum{};
	for ( const auto& b : w.bodies() )
		priorMomentum += massKg( b ) * b.velocityMps;
	for ( const auto& c : w.contacts() ) {
		const auto copied = c;
		reject( [&] { (void)w.reaction( copied, true ); } );
		check( c.a == id + 1 && c.impulseNs.z > 0, "Load reached hidden support" );
		const auto r = w.reaction( c, true );
		check( simd_distance( r.impulseNs, c.impulseNs ) < .05f, "Impulse lost component frame" );
		check( !detached::impact( f->registry, f->members, scene, w, c, c.dissipatedJ ),
			   "Spent the same work twice" );
		const float used = detached::impact( f->registry, f->members, scene, w, c, 0 );
		check( used >= 0 && used <= c.dissipatedJ, "Separation exceeded manifold work" );
		net += c.dissipatedJ;
		zImpulse += r.impulseNs.z;
		claimed += used;
	}
	V3 afterMomentum{};
	for ( const auto& b : w.bodies() )
		afterMomentum += massKg( b ) * b.velocityMps;
	const auto changed = scene.branch( id );
	std::printf( "weld ledges elastic %d net %.8g J spent %.8g J upward %.8g Ns survivors %u\n",
				 int( restitution ), net, claimed, zImpulse, w.welded() );
	check( simd_all( priorMomentum == afterMomentum ), "An internal split injected momentum" );
	if ( restitution ) {
		check( claimed == 0 && changed.wear == old.wear && w.welded() == 2, "Elastic touch damaged seam" );
	} else {
		check( std::abs( claimed - bill ) < .0001f && changed.mask == 2 && !w.welded(),
			   "Released impulse did not break surviving seam" );
		w.step( {}, V3{} );
		check( !w.welded() && scene.branch( id + 1 ).mask == 4, "A second step respawned torn seam" );
	}
}

void archive() {
	auto f = std::make_unique<Family<Plan>>();
	const auto id = f->launch( 1 );
	auto& w = f->world;
	auto& depot = f->archive;
	const auto entity = f->members.find( id );
	const auto old = f->scene.branch( id );
	const V3 edge{ -85, 0, 0 };
	check( w.find( id )->positionCm.x + 85 < 100 && w.find( id + 1 )->positionCm.x + 85 > 100,
		   "Archive witness off boundary" );
	const auto bad = depot.depart( f->registry, f->members, f->scene, w.bodies().subspan( 1 ), {}, edge,
								   -1600.f, []( uint64_t ) {} );
	check( bad.fault == detached::Fault::WrongMember && !depot.size(), "Admitted partial active island" );
	jobs::StopSource stop;
	stop.requestStop();
	const auto cancelled = depot.depart(
		f->registry, f->members, f->scene, w.bodies(), {}, edge, -1600.f, []( uint64_t ) {}, stop.token() );
	check( cancelled.fault == detached::Fault::Cancelled && !depot.size(), "Cancelled archive committed" );
	check( f->depart( edge ).count == 2 && depot.size() == 2 && w.bodies().empty() && !w.welded(),
		   "Partial island departure" );
	const auto hash = depot.digest();
	auto snapshot = depot;
	f->stream( edge );
	check( f->restore( 2 ).count == 0 && !depot.pending() && depot.digest() == hash,
		   "Partial overlap restored component" );
	f->stream( {} );
	check( f->restore( 1 ).count == 0 && depot.pending() == 2 && depot.digest() == hash,
		   "Capacity admitted half an island" );
	check( f->restore( 2 ).count == 2 && !depot.size() && !depot.digest() && snapshot.digest() == hash,
		   "Incomplete atomic restore" );
	check( f->members.find( id ) != entity && w.welded() == 2 && !w.find( id )->asleep &&
			   f->scene.branch( id ).wear == old.wear,
		   "Stale identity or lost link after re-entry" );
	w.step( {}, earth );
	Error e;
	e.measure( *f );
	e.report( "restore", *f );
	for ( auto& b : w.bodies() )
		b.positionCm.x += 85;
	check( f->depart( {} ).count == 2 && depot.size() == 2, "Motion crossing without rebase failed" );
	f->stream( { 85, 0, 0 } );
	check( f->restore( 2 ).count == 2, "Frozen component did not return" );
	for ( auto& b : w.bodies() )
		b.positionCm.z -= 1615;
	check( f->depart( f->origin ).count == 2 && !depot.size() && w.bodies().empty(),
		   "Terminal break kept a dangling member" );
}

void skipLarge() {
	auto f = std::make_unique<Family<Plan>>();
	const auto first = f->launch();
	const auto second = f->launch( 1 );
	const auto branch = f->scene.branch( second );
	f->scene.commit( second, branch, branch.wear | fracture::Wear( 0xf0 ) );
	f->world.weld( second, {} );
	f->world.weld( second + 1, {} );
	const V3 far{ 450, 0, 0 };
	check( f->depart( far ).count == 4, "Failed to archive mixed groups" );
	f->stream( far );
	check( f->restore( 4 ).count == 0, "Remote site admitted" );
	f->stream( {} );
	check( f->restore( 1 ).count == 1 && f->world.find( second ) && f->archive.pending() == 3,
		   "Skipped group blocked first singleton" );
	check( f->restore( 1 ).count == 1 && f->world.find( second + 1 ) && f->archive.pending() == 2,
		   "Skipped group blocked second singleton" );
	check( f->restore( 2 ).count == 2 && f->world.weld( first ) && !f->archive.pending(),
		   "Skipping lost grouped member" );
}
void externalPush() {
	Members members;
	Registry registry;
	RigidWorld w;
	members.reserve( registry );
	Body a, b;
	a.id = ( 5ull << 60 ) | 1;
	b.id = a.id + 1;
	a.material = b.material = Material::Wood;
	a.densityKgM3 = b.densityKgM3 = substance( Material::Wood ).densityKgM3;
	a.shape.halfCm = { 5, 5, 5 };
	b.shape.halfCm = { .5f, .5f, .5f };
	a.poreKg = .25;
	b.positionCm.x = 5.5f;
	for ( const auto& initial : { b, a } ) {
		members.add( registry, initial, {} );
		w.add( initial );
		w.weld( initial.id, { a.id, initial.positionCm } );
	}
	const V3 origin{ 2100, -1600, 50 };
	w.shift( -origin );
	const V3 point = b.positionCm - origin, force{ 0, 8, 0 };
	// Child alone would exceed the solver's 10000 m/s admission limit.
	const auto childSpeed = simd_length( force ) / massKg( b );
	check( childSpeed > 1.e4f, "Control needs a lighter tip" );
	auto push = [&]( uint64_t who, V3 j ) {
		return members.push( registry, w, Push{ who, j, point }, origin );
	};
	const auto before = w.digest();
	check( !push( b.id, V3{ 0, 1.e8f, 0 } ) && !push( b.id + 1, force ) && push( b.id, V3{} ) &&
			   w.digest() == before,
		   "Invalid or zero push changed state" );
	const auto target = members.find( b.id );
	const auto wrong =
		target.send( Push{ a.id, force, point } ).run( Context<MechanicsSpace>{ registry, { origin } } );
	check( !wrong && w.digest() == before, "Foreign push addressed an unrelated member" );
	const auto prior = *registry.get<Motion>( target );
	check( registry.remove<Motion>( target ) && !push( a.id, force ) && !push( b.id, force ) &&
			   w.digest() == before && registry.attach( target, prior ),
		   "Incomplete transaction changed a sibling" );
	const auto response = w.pointResponse( b.id, point );
	check( push( b.id, force ), "Aggregate-admissible push failed on a small tip" );
	V3 momentum{}, angular{};
	for ( const auto& item : w.bodies() ) {
		const auto* snap = registry.get<Motion>( members.find( item.id ) );
		check( snap && simd_all( snap->originCm == origin ) &&
				   simd_all( snap->state.positionCm == item.positionCm ) &&
				   simd_all( snap->state.velocityMps == item.velocityMps ) &&
				   simd_all( snap->state.angularRadS == item.angularRadS ),
			   "Unpublished motion after group push" );
		const V3 p = massKg( item ) * item.velocityMps;
		momentum += p;
		angular += inertiaKgM2( item ) * item.angularRadS + simd_cross( .01f * ( item.positionCm - point ), p );
	}
	const auto& base = *w.find( a.id );
	const auto& tip = *w.find( b.id );
	const auto slip =
		simd_distance( base.velocityMps + simd_cross( base.angularRadS, .01f * ( point - base.positionCm ) ),
					   tip.velocityMps );
	std::printf(
		"weld push isolated %.8g m/s, tip %.8g m/s, slip %.8g m/s, impulse %.8g Ns, torque drift %.8g Nms\n",
		childSpeed, tip.velocityMps.y, slip, momentum.y, simd_length( angular ) );
	check( simd_distance( momentum, force ) < .00001f && simd_length( angular ) < .00001f && slip < .0001f &&
			   simd_distance( tip.velocityMps, response.deltaMps( force ) ) < .0001f,
		   "Incomplete external impulse transfer" );
	w.weld( a.id, {} );
	w.weld( b.id, {} );
	const auto priorBase = base.velocityMps;
	const auto priorState = w.digest();
	check( !push( b.id, force ) && w.digest() == priorState, "Split tip accepted excessive speed" );
	auto reference = tip;
	const V3 light{ 0, .002f, 0 };
	impulse( reference, light, point );
	check( push( b.id, light ) && simd_all( reference.velocityMps == tip.velocityMps ) &&
			   simd_all( reference.angularRadS == tip.angularRadS ) &&
			   simd_all( base.velocityMps == priorBase ),
		   "Free push lost single-body response" );
}
} // namespace
int main() {
	externalPush();
	launchPath();
	overhang();
	loading();
	contact( false );
	contact( true );
	archive();
	skipLarge();
	std::printf( "Weld fracture passed, archive %zu B\n", DetachedStore::heapBytes );
	return 0;
}
