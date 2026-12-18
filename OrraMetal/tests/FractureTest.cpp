#include "Game/Physics/Fracture.hpp"
#include "Game/Physics/Rigid.hpp"
#include "Game/Physics/FracturePersistence.hpp"
#include <cstdio>

namespace {
using namespace orra;
using namespace orra::physics;

void check( bool pass, const char* reason ) {
	if ( !pass )
		throw std::logic_error( reason );
}
void reject( auto run ) {
	try {
		run();
	} catch ( const std::logic_error& ) {
		return;
	}
	throw std::logic_error( "Malformed breakable input accepted" );
}

void bridge() {
	// An independent bridge with equal supports, a load in the middle
	// and a removable left foot. No dependence on street asset indices.
	fracture::Pattern p;
	p.course( Material::Limestone, 0, 0, 40, 16, 5 );
	p.course( Material::Wood, -10, 5, 8, 8, 20 );
	p.course( Material::Wood, 10, 5, 8, 8, 20 );
	p.course( Material::Wood, 0, 25, 32, 12, 4 );
	check( p.joints == 4 && p.supported( 0 ) == 15, "Bridge seams" );
	const auto& stone = substance( Material::Limestone );
	const auto& wood = substance( Material::Wood );
	const auto& joint = p.seams[0];
	check( joint.strengthNs == 1000.f * .0045f * std::min( stone.shearKPa, wood.shearKPa ) * joint.areaM2 &&
			   joint.workJ == joint.areaM2 * std::min( stone.separationJm2, wood.separationJm2 ),
		   "Bond ignored material resource" );
	reject( [&] { p.course( Material::Dust, 0, 29, 1, 1, 1 ); } );
	float flow[fracture::seamLimit]{};
	p.split( 3, p.all(), 0, flow );
	check( flow[0] == .5f && flow[1] == .5f, "Asymmetric bridge reaction" );
	p.split( 3, p.all(), 15, flow );
	check( p.supported( 15 ) == 15 && flow[0] == 0 && flow[1] == 1, "Alternate load path lost" );
	check( p.supported( 255 ) == 1, "An island is floating after both supports fail" );
	check( !p.strike( 0, 3, { 0, 0, 27 }, { 0, 0, 200 }, 0 ).wear, "Free fracture energy" );
	const auto lift = p.strike( 0, 3, { 0, 0, 27 }, { 0, 0, 50 }, 250 );
	const auto seat = p.strike( 0, 3, { 0, 0, 27 }, { 0, 0, -50 }, 250 );
	check( lift.released && !seat.released, "No distinction between compression and tension" );
	const auto large = p.strike( 0, 3, { 0, 0, 27 }, { 0, 0, 50 }, 0x1p+34f );
	check( large.wear == lift.wear && large.spentJ == lift.spentJ && lift.spentJ > 0,
		   "Small bond cost disappeared from large budget" );
	reject( [&] { p.course( Material::Wood, 0, 26, 32, 12, 4 ); } );
	reject( [&] { p.course( Material::None, 0, 29, 1, 1, 1 ); } );
	reject( [&] { p.course( Material::Wood, NAN, 29, 1, 1, 1 ); } );
	reject( [&] { p.strike( 0, 32, {}, {}, 1 ); } );
}

Collider local( const FractureWorld& w, Material mat, float z ) {
	for ( auto c : w.colliders() )
		if ( c.material == mat && c.positionCm.z == z && simd_length( c.positionCm ) < 1000 )
			return c;
	throw std::logic_error( "Missing crossing furniture" );
}
V3 outward( const Collider& c ) {
	return simd_act( simd_quaternion( c.rotation ), V3{ 0, -1, 0 } );
}
Collider probe( const Collider& target, float speed, float offsetCm = 0 ) {
	Collider c;
	c.id = 7;
	c.shape = { Geometry::Sphere, { 2, 2, 2 } };
	c.coupledKg = 2;
	c.velocityMps = -speed * outward( target );
	c.positionCm = target.positionCm + outward( target ) * ( 2.5f + target.shape.halfCm.y ) +
				   simd_act( simd_quaternion( target.rotation ), V3{ offsetCm, 0, 0 } );
	return c;
}
Collision solved( const Collider& target, float speed, float impulseNs ) {
	const auto n = outward( target );
	return { 88, target.id, target.positionCm + n * target.shape.halfCm.y, n, -speed * n, impulseNs * n, .3f };
}

void constructionInputs() {
	using namespace fracture;
	const auto& all = resources::BreakablePart::all;
	const auto& first = *resources::Breakable::find( all.front().data.assembly );
	auto reversed = []<size_t... I>( std::index_sequence<I...> ) {
		const auto& rows = resources::BreakablePart::all;
		return std::array{ rows[rows.size() - 1 - I]... };
	}( std::make_index_sequence<resources::BreakablePart::all.size()>{} );
	for ( const auto* model : variants ) {
		const auto variant = model->data.variant;
		const auto p = assemble( *model, reversed );
		const auto& resident = Street::resource( variant );
		const auto& canonical = Street::pattern( variant );
		check( resident.uuid == model->uuid && &resident.data == &canonical &&
				   p.count == model->data.memberCount && p.anchors == canonical.anchors &&
				   p.joints == canonical.joints,
			   "Construction identity or shape changed" );
		for ( unsigned i = 0; i < p.count; ++i ) {
			const auto& x = p.pieces[i];
			const auto& y = canonical.pieces[i];
			check( x.material == y.material && simd_all( x.centreCm == y.centreCm ) &&
					   simd_all( x.halfCm == y.halfCm ),
				   "Authoring order changed a persistent member" );
		}
	}
	reject( [&] { assemble( first, std::span{ all }.subspan( 1 ) ); } );
	auto invalid = [&]( auto edit ) {
		auto d = all.front().data;
		edit( d );
		const auto changed = [&]<size_t... I>( std::index_sequence<I...> ) {
			return std::array{ Member{ all.front().uuid, d }, all[I + 1]... };
		}( std::make_index_sequence<resources::BreakablePart::all.size() - 1>{} );
		reject( [&] { assemble( first, changed ); } );
	};
	invalid( []( auto& d ) { d.substance = d.assembly; } );
	invalid( []( auto& d ) { d.assembly = {}; } );
	invalid( [&]( auto& d ) { d.ordinal = ( d.ordinal + 1 ) % first.data.memberCount; } );
	invalid( []( auto& d ) { d.sizeCm.z = 0; } );
	invalid( []( auto& d ) { d.sizeCm.x = -4; } );
	invalid( []( auto& d ) { d.centreCm.y = NAN; } );
	invalid( []( auto& d ) { d.substance = resources::Matter::Dust.uuid; } );
	reject( [] { (void)Street::resource( unsigned( variants.size() ) ); } );
}

void layout( const FractureWorld& w ) {
	const auto all = w.colliders();
	check( !all.empty() && all.size() <= FractureWorld::maxIntact, "Static budget" );
	uint64_t previous = 0;
	for ( const auto& c : all ) {
		check( FractureWorld::owns( c.id ) && c.id > previous, "Unstable or duplicate static ID" );
		previous = c.id;
		const auto extent = rigid::path( c ).initial.extent();
		const float x = std::remainder( c.positionCm.x, City::block );
		const float y = std::abs( std::remainder( c.positionCm.y, City::block ) );
		check( x - extent.x > 205 && x + extent.x < 350 && y - extent.y > 205 && y + extent.y < 350,
			   "Obstruction on compass, tram rail, stair or axial lane" );
		check( c.positionCm.z >= extent.z && ( ( c.id & 15 ) || c.positionCm.z == extent.z ),
			   "Street support" );
		for ( const auto& other : all ) {
			if ( other.id <= c.id || ( c.id >> 4 ) != ( other.id >> 4 ) )
				continue;
			const auto gap = rigid::distance( rigid::path( c ).initial, rigid::path( other ).initial );
			check( gap.cm > -.002f, "Fitted courses overlap" );
		}
	}
}

bool contains( const auto& w, uint64_t id ) {
	return std::any_of( w.colliders().begin(), w.colliders().end(),
						[&]( const auto& c ) { return c.id == id; } );
}
void particleBudget( const FractureBurst& burst ) {
	const auto m = fracture::shedding( burst.material );
	const auto expected = graph::EmissionYield::evaluate(
		{ burst.yieldBasisJ, simd_length( burst.incidentMps ), liquid( m ), cloud( m ) } );
	check( burst.secondaryJ >= 0 && burst.secondaryJ == expected.workBudgetJ &&
			   burst.secondaryJ <= burst.energyJ && burst.energyJ <= burst.yieldBasisJ,
		   "Nonrigid work or graph cap counted twice" );
}
void account( const auto& before, const auto& w, V3 incoming, float availableJ ) {
	check( !w.released().empty() && w.bursts().size() == 1, "Missing release" );
	check( w.released().size() + w.colliders().size() == before.colliders().size(),
		   "Lost or duplicated piece" );
	const auto& event = w.bursts().front();
	V3 p{}, spin{};
	float kinetic = 0;
	for ( const auto& b : w.released() ) {
		rigid::check( b );
		check( !contains( w, b.id ), "Static successor still blocks hole" );
		const auto pieces = before.colliders();
		const auto old =
			std::find_if( pieces.begin(), pieces.end(), [&]( const Collider& c ) { return c.id == b.id; } );
		check( old != pieces.end() && old->material == b.material && old->shape.kind == b.shape.kind &&
				   simd_all( old->shape.halfCm == b.shape.halfCm ) &&
				   simd_all( old->positionCm == b.positionCm ) && simd_all( old->rotation == b.rotation ) &&
				   massKg( b ) == massKg( old->shape, substance( old->material ).densityKgM3 ),
			   "Mass or pose changed" );
		const auto linear = b.velocityMps * massKg( b );
		const auto q = simd_quaternion( b.rotation );
		const auto angular = simd_act( q, inertiaKgM2( b ) * simd_act( simd_conjugate( q ), b.angularRadS ) );
		p += linear;
		spin += angular + simd_cross( .01f * ( b.positionCm - event.pointCm ), linear );
		kinetic += .5f * ( simd_dot( b.velocityMps, linear ) + simd_dot( b.angularRadS, angular ) );
	}
	check( simd_distance( p, event.impulseNs ) < .0001f &&
			   simd_distance( p + event.supportNs, incoming ) < .0001f,
		   "Linear impulse ledger" );
	check( simd_length( spin ) < .0001f, "Angular impulse about impact" );
	particleBudget( event );
	check( std::abs( event.yieldBasisJ + event.separationJ - availableJ ) < .001f,
		   "Incorrect post-separation graph basis" );
	check( event.energyJ >= 0 && event.separationJ > 0 && kinetic > 0 &&
			   std::abs( kinetic + event.energyJ + event.separationJ - availableJ ) < .001f,
		   "Kinetic, separation and secondary work" );
}

// The same interval and unrounded pose difference as the world probe.
// A direct transfer would use the entire available budget even before
// accounting for spin. Fine work must be reserved before that transfer.
void delivered( const FractureWorld& base ) {
	const auto panel = local( base, Material::Chip, 75 );
	const auto normal = outward( panel );
	auto mover = probe( panel, 0 );
	mover.id = ( 2ull << 60 ) + 77;
	auto w = base;
	check( w.step( { &mover, 1 }, {}, 112 ).changes == FractureChange::None, "Initial pose swept" );
	const auto next = mover.positionCm - normal * 2.5f;
	mover.velocityMps = ( next - mover.positionCm ) * ( .01f * SimulationHz );
	auto miss = w;
	const auto release = w.step( { &mover, 1 }, {}, 112 );
	check( release.released.size() == 1 && release.bursts.size() == 1, "No coupled release" );
	const auto& b = release.bursts.front();
	check( b.secondaryJ > 0 && b.energyJ >= b.secondaryJ, "No fine work after coupled release" );
	const float closing = -simd_dot( mover.velocityMps, b.normal );
	const float work = .5f * mover.coupledKg * closing * closing;
	const V3 j = -b.normal * ( mover.coupledKg * closing );
	const float direct = .5f * simd_length_squared( j ) / massKg( release.released.front() );
	check( direct > b.yieldBasisJ && std::abs( b.secondaryJ - b.energyJ ) < 1.e-6f,
		   "Constrained split spent secondary work twice" );
	account( base, w, j, work );
	std::printf(
		"Delivery input %.7g J separation %.7g J direct %.7g J basis %.7g J residual %.7g J cap %.7g J\n", work,
		b.separationJ, direct, b.yieldBasisJ, b.energyJ, b.secondaryJ );
	mover.velocityMps = -mover.velocityMps;
	const auto away = miss.step( { &mover, 1 }, {}, 112 );
	check( away.bursts.empty() && away.released.empty() && miss.digest() == base.digest(),
		   "Receding pose shed particles" );
}

template <Material M> struct Tile {
	static constexpr unsigned addresses = 1, maxSites = 1;
	static fracture::Region locate( V3 ) { return {}; }
	static void visit( fracture::Region, auto offer ) { offer( 0 ); }
	static fracture::Placement place( unsigned ) { return { 0, {} }; }
	static const fracture::Pattern& pattern( unsigned ) {
		static const auto model = []() {
			fracture::Pattern p;
			p.course( Material::Limestone, 0, 0, 8, 8, 1 );
			p.course( M, 0, 1, 8, 8, 2 );
			return p;
		}();
		return model;
	}
};
template <Material M> void releaseLimit() {
	FractureScene<Tile<M>> base;
	base.stream( {}, {} );
	auto hit = solved( base.colliders()[1], 6, 50 );
	const float limit = Tile<M>::pattern( 0 ).seams[0].workJ;
	for ( float work : { limit, limit + 1.f, limit + 20.f } ) {
		auto w = base;
		hit.dissipatedJ = work;
		const auto result = w.step( {}, { &hit, 1 }, 1 );
		check( result.bursts.size() == 1 && result.released.size() == 1 && result.claimedJ( hit ) == work,
			   "Single-seam allocation" );
		const auto& b = result.bursts.front();
		const auto& body = result.released.front();
		particleBudget( b );
		if ( work == limit ) {
			check( b.separationJ == limit && !b.yieldBasisJ && !b.secondaryJ && !b.energyJ &&
					   simd_all( body.velocityMps == V3{} ) && simd_all( body.angularRadS == V3{} ) &&
					   simd_all( b.supportNs == -hit.impulseNs ),
				   "Pure separation emitted free motion or powder" );
		} else {
			check( b.secondaryJ > 0, "Missing solid or cloud budget" );
			account( base, w, -hit.impulseNs, work );
		}
	}
}

void sweep( const FractureWorld& base ) {
	const auto glass = local( base, Material::Glass, 58.5f );
	const auto panel = local( base, Material::Chip, 75 );
	const auto timber = local( base, Material::Wood, 37 );
	for ( const auto& target : { glass, panel, timber } ) {
		auto w = base;
		const auto c = probe( target, 14, 1.75f );
		// The probe completely crosses both surfaces of each thin insert
		// between sample positions. Endpoint overlap would miss it.
		w.step( { &c, 1 }, {}, 112 );
		check( w.released().size() == ( target.id == timber.id ? 9 : 1 ), "Local failure became global" );
		const auto& hit = w.bursts().front();
		check( simd_all( hit.incidentMps == c.velocityMps ) && hit.fraction > 0 && hit.fraction < 1,
			   "Missing sub-tick emission" );
		check( hit.id == target.id && hit.material == target.material &&
				   simd_dot( hit.normal, outward( target ) ) > .999f,
			   "Surface ownership" );
		account( base, w, c.velocityMps * c.coupledKg,
				 .5f * c.coupledKg * simd_length_squared( c.velocityMps ) );
		check( simd_length( w.released().front().angularRadS ) > .1f, "Eccentric impulse lost" );
		if ( target.id == glass.id ) {
			const auto through =
				sweepSphere( c.positionCm, c.positionCm + c.velocityMps * ( 100 * SimulationTick ),
							 c.shape.halfCm.x, w.colliders() );
			check( !through.b, "Invisible glass remained solid" );
		}
		w.step( {}, {}, 112 );
		check( w.bursts().empty() && w.released().empty(), "Same release submitted twice" );
	}
}
void untouched( const FractureWorld& base ) {
	const auto glass = local( base, Material::Glass, 58.5f );
	auto w = base;
	const auto unchanged = [&]( Collider c ) {
		w.step( { &c, 1 }, {}, 112 );
		check( w.digest() == base.digest() && w.released().empty() && w.bursts().empty(), "False fracture" );
	};
	unchanged( probe( glass, .8f ) );
	unchanged( probe( glass, -12 ) );
	auto c = probe( glass, 6 );
	c.positionCm = glass.positionCm + outward( glass ) * 2.75f;
	unchanged( c );
	c = probe( glass, 12 );
	c.mask = 0;
	unchanged( c );
	c = probe( glass, 12 );
	c.coupledKg = 0;
	unchanged( c );
	c = probe( glass, 12 );
	c.velocityMps = { 0, 0, 3 };
	unchanged( c );
	c = probe( glass, 20 );
	c.positionCm.y = NAN;
	reject( [&] { w.step( { &c, 1 }, {}, 112 ); } );
	reject( [&] { w.shift( { NAN, 0, 0 } ); } );
	reject( [&] { w.stream( V3{ NAN, 0, 0 }, {} ); } );
	auto hit = solved( glass, 5, 12 );
	hit.normal *= 2.f;
	reject( [&] { w.step( {}, { &hit, 1 }, 112 ); } );
	check( w.digest() == base.digest(), "Failed input dirtied ledger" );
}

void impulses( const FractureWorld& base ) {
	const auto timber = local( base, Material::Wood, 37 );
	auto w = base;
	auto c = solved( timber, 7, 15 );
	w.step( {}, { &c, 1 }, 112 );
	account( base, w, -c.impulseNs, .5f * 7 * 15 * ( 1.f - timber.restitution ) );
	auto reverse = base;
	std::swap( c.a, c.b );
	c.normal = -c.normal;
	c.relativeMps = -c.relativeMps;
	c.impulseNs = -c.impulseNs;
	reverse.step( {}, { &c, 1 }, 112 );
	check( reverse.digest() == w.digest() && reverse.released().size() == w.released().size(), "Pair order" );
	for ( size_t i = 0; i < w.released().size(); ++i )
		check( simd_all( reverse.released()[i].velocityMps == w.released()[i].velocityMps ) &&
				   simd_all( reverse.released()[i].angularRadS == w.released()[i].angularRadS ),
			   "Reversed impulse" );
	w.step( {}, { &c, 1 }, 112 );
	check( w.released().empty(), "Replayed contact struck a detached body" );
}

void workAllocation( const FractureWorld& base ) {
	const auto glass = local( base, Material::Glass, 58.5f );
	auto w = base;
	auto light = solved( glass, 1.25f, 2.5f );
	light.dissipatedJ = .5f * 2.f * 1.25f * 1.25f;
	auto batch = w.step( {}, { &light, 1 }, 0 );
	float used = batch.claimedJ( light );
	check( batch.changes == FractureChange::Wear && used > 0 && used < light.dissipatedJ,
		   "Partial damage reserved full budget" );
	fracture::Pattern seam;
	seam.course( Material::Wood, 0, 0, 8, 8, 1 );
	seam.course( Material::Glass, 0, 1, 8, 8, 1 );
	const auto limit = seam.seams[0].workJ;
	const auto exact = seam.strike( 0, 1, { 0, 0, 1 }, { 0, 0, 50 }, limit );
	const auto shortfall = seam.strike( 0, 1, { 0, 0, 1 }, { 0, 0, 50 }, std::nextafter( limit, 0.f ) );
	check( exact.released == 2 && exact.spentJ == limit && !shortfall.released && shortfall.spentJ < limit,
		   "Exact work affordability" );
	auto reversed = light;
	std::swap( reversed.a, reversed.b );
	check( batch.claimedJ( reversed ) == used, "Reversed contact missed allocation" );
	auto unrelated = light;
	++unrelated.a;
	check( !batch.claimedJ( unrelated ), "Unrelated pair lost work" );
	auto hard = solved( glass, 6, 12 );
	hard.dissipatedJ = 36;
	auto rebound = hard;
	rebound.a += 2;
	rebound.dissipatedJ = 16;
	std::array hits{ rebound, hard };
	batch = w.step( {}, hits, 0 );
	check( batch.denied && !batch.claimedJ( hard ), "Refused release spent work" );
	batch = w.step( {}, hits, 1 );
	check( batch.released.size() == 1 && batch.claimedJ( hard ) == hard.dissipatedJ &&
			   !batch.claimedJ( rebound ),
		   "Losing contact paid for release" );
	batch = w.step( {}, { &hard, 1 }, 1 );
	check( !batch.claimedJ( hard ), "Repeated event inherited stale allocation" );
	w = base;
	auto support = hard;
	support.relativeMps = {};
	batch = w.step( {}, { &support, 1 }, 1 );
	check( !batch.claimedJ( support ) && !batch.released.size() && w.digest() == base.digest(),
		   "No fracture still spent work" );
	const auto panel = local( base, Material::Chip, 75 );
	auto broken = solved( panel, 6, 12 );
	broken.dissipatedJ = 36;
	broken.a = hard.a - 1;
	hits = { hard, broken };
	batch = w.step( {}, hits, 4 );
	check( batch.allocations.size() == 2 && batch.claimedJ( hard ) == 36 && batch.claimedJ( broken ) == 36,
		   "Mixed order claim lookup" );
}
void solvedWork( const FractureWorld& base ) {
	const auto pane = local( base, Material::Glass, 58.5f );
	for ( float e : { 0.f, .7f, 1.f } ) {
		auto assemblies = base;
		RigidWorld actual;
		Body b{};
		b.id = 0x5000000000000001ull;
		b.material = Material::Iron;
		b.densityKgM3 = substance( b.material ).densityKgM3;
		b.shape = { Geometry::Sphere, { 3, 3, 3 } };
		b.positionCm = pane.positionCm + ( b.shape.halfCm.x + pane.shape.halfCm.y + 1.f ) * outward( pane );
		b.velocityMps = -14.f * outward( pane );
		b.friction = 0;
		b.restitution = e;
		auto& ball = actual.add( b );
		const float start = .5f * massKg( b ) * simd_length_squared( b.velocityMps );
		actual.step( assemblies.colliders(), V3{} );
		check( actual.contacts().size() == 1, "Isolated sphere failed to hit glass pane" );
		const auto contact = actual.contacts().front();
		const float final = .5f * massKg( ball ) * simd_length_squared( ball.velocityMps );
		auto batch = assemblies.step( {}, actual.contacts(), maxBodies - 1 );
		const float estimate = .5f * ( -simd_dot( contact.relativeMps, contact.normal ) ) *
							   simd_dot( contact.impulseNs, contact.normal ) * ( 1.f - pane.restitution );
		printf(
			"pair e %.2f actual e %.2f before %.7f after %.7f work %.7f estimated %.7f bodies %zu changes %u\n",
			e, std::max( e, pane.restitution ), start, final, contact.dissipatedJ, estimate,
			batch.released.size(), unsigned( batch.changes ) );

		check( contact.b == pane.id && std::abs( start - final - contact.dissipatedJ ) < .002f,
			   "Pair endpoint work" );
		if ( e == 1 ) {
			check( !batch.claimedJ( contact ), "Elastic hit reserved solved work" );
			check( batch.changes == FractureChange::None && assemblies.digest() == base.digest(),
				   "Elastic transfer credited fracture" );
			auto approximation = base;
			auto legacy = contact;
			legacy.dissipatedJ = -1;
			check( approximation.step( {}, { &legacy, 1 }, 112 ).released.size() == 1,
				   "Synthetic contrast failed" );
		} else {
			check( batch.released.size() == 1 && batch.released[0].id == pane.id, "Wrong released member" );
			account( base, assemblies, -contact.impulseNs, contact.dissipatedJ );
			check( batch.claimedJ( contact ) == contact.dissipatedJ && batch.bursts.front().separationJ > 0 &&
					   batch.bursts.front().energyJ >= 0,
				   "Incorrect solved claim" );
			actual.add( batch.released.front() );
			actual.step( assemblies.colliders(), V3{} );
			check( actual.find( pane.id ) && !contains( assemblies, pane.id ), "Body failed after handoff" );
		}
	}
}

void poreWork( const FractureWorld& base ) {
	const auto pane = local( base, Material::Glass, 58.5f );
	float workPerKg = -1.f;
	for ( bool loaded : { false, true } ) {
		auto structures = base;
		RigidWorld world;
		Body b{};
		b.id = 0x5000000000000023ull;
		b.material = Material::Wood;
		b.densityKgM3 = substance( b.material ).densityKgM3;
		b.shape = { Geometry::Sphere, { 5, 5, 5 } };
		b.positionCm = pane.positionCm + ( 6.f + pane.shape.halfCm.y ) * outward( pane );
		b.velocityMps = -14.f * outward( pane );
		b.friction = b.restitution = 0;
		if ( loaded )
			b.poreKg = porous::capacityKg( b.material, volumeM3( b.shape ) );
		auto& body = world.add( b );
		world.step( { &pane, 1 }, V3{} );
		check( world.contacts().size() == 1, "Missed pore work control" );
		const auto& c = world.contacts().front();
		const float net =
			.5f * ( simd_length_squared( b.velocityMps ) - simd_length_squared( body.velocityMps ) );
		check( std::abs( massKg( b ) * net - c.dissipatedJ ) < .002f, "Retained mass missing at impact" );
		if ( loaded )
			check( std::abs( c.dissipatedJ / massKg( b ) - workPerKg ) < .002f,
				   "Dry and saturated specific work diverged" );
		else
			workPerKg = c.dissipatedJ / massKg( b );
		const auto release = structures.step( {}, world.contacts(), 1 );
		check( release.claimedJ( c ) <= c.dissipatedJ, "Paid twice from wet work" );
		if ( !release.released.empty() )
			account( base, structures, -c.impulseNs, c.dissipatedJ );
		printf( "pore impact kg %.7g total %.7g J, claimed %.7g J, released %zu\n", massKg( b ), c.dissipatedJ,
				release.claimedJ( c ), release.released.size() );
	}
}
void timing( const FractureWorld& base ) {
	const auto panel = local( base, Material::Chip, 75 );
	const auto leg = local( base, Material::Wood, 37 );
	std::array<Collision, 2> hits{ solved( leg, 8, 20 ), solved( panel, 6, 12 ) };
	hits[1].fraction = .12f;
	hits[0].fraction = .84f;
	auto first = base;
	first.step( {}, hits, 112 );
	check( first.bursts().size() == 2 && first.bursts()[0].id == panel.id && first.bursts()[1].id == leg.id &&
			   first.released().size() == 9,
		   "Out-of-order contacts" );
	std::swap( hits[0], hits[1] );
	auto second = base;
	second.step( {}, hits, 112 );
	check( first.digest() == second.digest() && first.released().size() == second.released().size(),
		   "Contact span order changed the break" );
	for ( size_t i = 0; i < first.released().size(); ++i )
		check( first.released()[i].id == second.released()[i].id &&
				   simd_all( first.released()[i].velocityMps == second.released()[i].velocityMps ),
			   "Release order" );
	std::swap( hits[0].fraction, hits[1].fraction );
	second = base;
	second.step( {}, hits, 112 );
	check( second.bursts().size() == 1 && second.bursts()[0].id == leg.id && second.released().size() == 9,
		   "Detached panel was struck again at the old pose" );
}
void streaming( const FractureWorld& base ) {
	const auto pane = local( base, Material::Glass, 58.5f );
	auto w = base;
	const auto light = probe( pane, 1.25f );
	w.step( { &light, 1 }, {}, 112 );
	const auto worn = w.digest();
	check( worn != base.digest() && w.released().empty(), "Hairline damage" );
	auto replay = w;
	const V3 remote{ 750000, -550000, 0 };
	check( w.stream( remote, remote ) && !contains( w, pane.id ), "Eviction" );
	layout( w );
	check( w.stream( {}, {} ) && w.digest() == worn, "Wear forgotten on return" );
	const auto strong = probe( pane, 4 );
	for ( auto* state : { &w, &replay } )
		state->step( { &strong, 1 }, {}, 112 );
	check( replay.digest() == w.digest() && replay.released().size() == 1 &&
			   simd_all( replay.released()[0].velocityMps == w.released()[0].velocityMps ),
		   "Replay drift" );
	const auto scar = w.digest();
	const auto hole = w.released()[0].positionCm;
	const V3 delta{ 5000, -2500, 112 };
	w.shift( delta );
	check( simd_distance( w.released()[0].positionCm, hole + delta ) < .001f &&
			   simd_distance( w.bursts()[0].pointCm, replay.bursts()[0].pointCm + delta ) < .001f,
		   "Shift direction" );
	w.step( {}, {}, 112 );
	w.stream( remote, remote );
	w.stream( {}, {} );
	check( scar == w.digest() && !contains( w, pane.id ) && contains( base, pane.id ),
		   "Piece respawn or aliased copy" );
	for ( const V3 corner :
		  { V3{ City::width / 2, City::depth / 2, 0 }, V3{ -City::width / 2, -City::depth / 2, 0 } } ) {
		w.stream( corner, corner );
		layout( w );
	}
}
void budget( const FractureWorld& base ) {
	auto w = base;
	const auto timber = local( base, Material::Wood, 37 );
	const auto leg = probe( timber, 8 );
	w.step( { &leg, 1 }, {}, 8 );
	check( w.denied() == 1 && w.digest() == base.digest() && w.released().empty() && w.bursts().empty(),
		   "Partial release when body slots exhausted" );
	std::vector<Collision> taps;
	uint64_t last = 0;
	for ( const auto& c : w.colliders() ) {
		if ( ( c.id >> 4 ) == last || c.material != Material::Wood )
			continue;
		taps.push_back( solved( c, 10, 32 ) );
		taps.push_back( taps.back() );
		last = c.id >> 4;
	}
	w.step( {}, taps, 1000 );
	check( w.denied() > 0 && w.released().size() <= FractureWorld::maxReleased &&
			   w.released().size() >= FractureWorld::maxReleased - fracture::pieceLimit &&
			   w.released().size() + w.colliders().size() == base.colliders().size(),
		   "Simultaneous fracture saturation" );
	uint64_t previous = 0;
	for ( const auto& piece : w.released() ) {
		check( piece.id > previous && !contains( w, piece.id ), "Duplicate at saturation" );
		previous = piece.id;
	}
	const auto accepted = w.released().size();
	const auto denied = w.denied();
	w.step( {}, taps, 112 );
	check( w.bursts().size() == denied && w.denied() == 0, "Denied island lost" );
	printf( "Fracture budget released %zu members, retained %u assemblies and released %zu members on retry\n",
			accepted, denied, w.released().size() );
}

void batches( const FractureWorld& base ) {
	using enum FractureChange;
	auto w = base;
	const auto glass = local( base, Material::Glass, 58.5f );
	const auto skim = probe( glass, .4f );
	check( w.step( { &skim, 1 }, {}, 0 ).changes == None && w.digest() == base.digest(),
		   "Subthreshold fixture change" );
	const auto light = probe( glass, 1.25f );
	auto b = w.step( { &light, 1 }, {}, 0 );
	check( b.changes == Wear && !b.changed( Fixtures ) && !b.denied && b.released.empty() && b.bursts.empty(),
		   "Partial wear invalidated fixture cache" );
	const auto worn = w.digest();
	const auto strong = probe( glass, 6 );
	b = w.step( { &strong, 1 }, {}, 0 );
	check( b.changes == Denied && b.denied == 1 && w.digest() == worn,
		   "Failed transfer changed fixture cache" );
	b = w.step( { &strong, 1 }, {}, 1 );
	check( b.changes == ( Wear | Fixtures ) && b.changed( Wear ) && b.changed( Fixtures ) && !b.denied &&
			   b.bursts.size() == 1 && b.released.size() == 1 && b.released[0].id == glass.id,
		   "Missing fixture invalidation" );
	size_t k = 0;
	for ( const auto& original : base.colliders() ) {
		if ( original.id == glass.id )
			continue;
		const auto& c = w.colliders()[k++];
		check( c.id == original.id && simd_all( c.positionCm == original.positionCm ) &&
				   simd_all( c.rotation == original.rotation ),
			   "Unrelated geometry changed" );
	}
	const auto scar = w.digest();
	check( !w.stream( V3{ 2, 1, 0 }, {} ) && w.digest() == scar, "Unchanged region rebuilt" );
	b = w.step( {}, {}, 112 );
	check( b.changes == None && !b.denied && b.released.empty() && b.bursts.empty() && w.digest() == scar,
		   "An empty batch republished old work" );
	const auto timber = local( w, Material::Wood, 37 );
	const auto c = probe( timber, 14, 1.75f );
	b = w.step( { &c, 1 }, {}, 112 );
	check( b.changed( Fixtures ) && b.released.size() == 9, "Compaction lost ownership of later site" );
}

V3 speedAt( const Body& b, V3 point ) {
	return b.velocityMps + simd_cross( b.angularRadS, .01f * ( point - b.positionCm ) );
}
void tiedSamples( const FractureWorld& base ) {
	const auto panel = local( base, Material::Chip, 75 );
	std::array<Collision, 2> hits{ solved( panel, 8, 19 ), solved( panel, 8, 19 ) };
	hits[0].pointCm.z -= 9;
	hits[1].pointCm.z += 9;
	auto a = base, b = base;
	const auto first = a.step( {}, hits, 112 );
	std::swap( hits[0], hits[1] );
	const auto second = b.step( {}, hits, 112 );
	check( first.released.size() == 1 && second.released.size() == 1 && a.digest() == b.digest() &&
			   simd_all( first.bursts[0].pointCm == second.bursts[0].pointCm ) &&
			   simd_all( first.released[0].velocityMps == second.released[0].velocityMps ) &&
			   simd_all( first.released[0].angularRadS == second.released[0].angularRadS ),
		   "Equal samples reordered the transferred moment" );
}
void releaseMotion( const FractureWorld& base ) {
	const auto wood = local( base, Material::Wood, 37 );
	const auto c = probe( wood, 14, 1.75f );
	auto w = base;
	const auto batch = w.step( { &c, 1 }, {}, 112 );
	const V3 plane = wood.positionCm + V3{ 0, 0, wood.shape.halfCm.z };
	const Body *upright = nullptr, *sill = nullptr;
	for ( const auto& b : batch.released ) {
		if ( b.id == wood.id )
			upright = &b;
		if ( b.material == Material::Iron && b.positionCm.z < 85 )
			sill = &b;
	}
	check( upright && sill, "Missing struck upright or sill" );
	const auto branch = w.branch( upright->id );
	const bool joined = branch.mask & ( 1u << ( sill->id & 15 ) );
	const auto slip = simd_distance( speedAt( *upright, plane ), speedAt( *sill, plane ) );
	check( !joined && slip > .01f, "Release motion disagrees with seam connectivity" );
	std::printf( "weld timber common interface connected %d slip %.8g m/s\n", int( joined ), slip );
}

// A symmetric span, separate from either scene provider. Its two ends
// represent equal inertial loads, fixed only through the centre member.
struct Span {
	static constexpr unsigned addresses = 1, maxSites = 1;
	static fracture::Region locate( V3 ) { return {}; }
	static void visit( fracture::Region, auto offer ) { offer( 0 ); }
	static fracture::Placement place( unsigned ) { return { 0, {} }; }
	static const fracture::Pattern& pattern( unsigned ) {
		static const auto p = [] {
			fracture::Pattern p;
			p.course( Material::Limestone, 0, 0, 6, 6, 5 );
			p.course( Material::Wood, 0, 5, 38, 10, 10 );
			p.course( Material::Wood, -12, 15, 10, 10, 6 );
			p.course( Material::Wood, 12, 15, 10, 10, 6 );
			return p;
		}();
		return p;
	}
};
void symmetric() {
	FractureScene<Span> base;
	base.stream( {}, {} );
	const auto target = base.colliders()[1];
	auto hit = solved( target, 14, 20 );
	auto idle = base;
	hit.dissipatedJ = 0;
	check( idle.step( {}, { &hit, 1 }, 3 ).changes == FractureChange::None && idle.digest() == base.digest(),
		   "Perfectly elastic hit paid for fracture" );
	hit.dissipatedJ = NAN;
	reject( [&] { idle.step( {}, { &hit, 1 }, 3 ); } );
	hit.dissipatedJ = -2;
	reject( [&] { idle.step( {}, { &hit, 1 }, 3 ); } );
	for ( float work : { 15.f, 80.f, 120.f } ) {
		auto w = base;
		hit.dissipatedJ = work;
		const auto batch = w.step( {}, { &hit, 1 }, 3 );
		check( batch.released.size() == 3 && batch.bursts.size() == 1, "Symmetric release count" );
		account( base, w, -hit.impulseNs, work );
		const auto& beam = batch.released[0];
		const auto& l = batch.released[1];
		const auto& r = batch.released[2];
		check( simd_distance( l.angularRadS, r.angularRadS ) < .0001f &&
				   simd_distance( l.velocityMps, r.velocityMps ) < .0001f &&
				   std::abs( beam.angularRadS.z ) < .0001f && std::abs( beam.angularRadS.y ) < .0001f,
			   "Symmetric release acquired lateral bias" );
		const V3 contact = l.positionCm - V3{ 0, 0, l.shape.halfCm.z };
		const auto relative = simd_distance( speedAt( beam, contact ), speedAt( l, contact ) );
		if ( work == 15 )
			check( relative < .0001f && simd_length( batch.bursts[0].supportNs ) > 1,
				   "Low-work hit added relative motion" );
		else
			check( relative < .0001f && simd_length( batch.bursts[0].supportNs ) < .0001f,
				   "Symmetric survivor slipped or lost momentum" );
	}
	// A downward impact to the exposed beam between the two ends
	// supplies both the bending load and work needed to tear one seam.
	auto torn = base;
	const V3 down{ 0, 0, -1 };
	Collision load{ 88,	 target.id, target.positionCm + V3{ 6, 0, 5 }, -down, 110.f * down, -220.f * down,
					.3f, 12100.f };
	const auto damage = torn.step( {}, { &load, 1 }, 3 );
	check( damage.released.size() == 3 && damage.bursts.size() == 1, "Incomplete span release" );
	account( base, torn, -load.impulseNs, load.dissipatedJ );
	const auto& p = Span::pattern( 0 );
	const auto& beam = damage.released[0];
	const auto slip = [&]( unsigned i ) {
		const auto& b = damage.released[i];
		const auto point = p.seams[i].centreCm;
		return simd_distance( speedAt( beam, point ), speedAt( b, point ) );
	};
	const float retained = slip( 1 ), split = slip( 2 );
	const auto& burst = damage.bursts.front();
	std::printf( "weld loaded span survivor %.8g m/s, torn %.8g m/s, separation %.8g J\n", retained, split,
				 burst.separationJ );
	check( std::abs( burst.separationJ - p.seams[0].workJ - p.seams[2].workJ ) < .0001f && retained < .0001f &&
			   split > .01f,
		   "Span lost an intact seam or locked a severed joint" );
}

// A different caller. Two independent attachments support an offset
// canopy. The first member is mobile. The neighbourhood changes by floor.
struct Canopies {
	static constexpr unsigned addresses = 3, maxSites = 2;
	static fracture::Region locate( V3 focus ) { return { 0, 0, int( std::floor( focus.z / 400.f ) ) }; }
	static void visit( fracture::Region region, auto offer ) {
		if ( region.z == 0 ) {
			offer( 2 );
			offer( 0 );
		} else if ( region.z == 1 )
			offer( 1 );
	}
	static fracture::Placement place( unsigned key ) {
		const V3 base{ 240.f * key, -57, key == 1 ? 400.f : 0.f };
		return { 0, base, simd_quaternion( .68f, simd_normalize( V3{ 1, 3, 2 } ) ).vector };
	}
	static const fracture::Pattern& pattern( unsigned ) {
		static const auto canopy = [] {
			fracture::Pattern p;
			p.member( Material::Glass, { 0, 6, 28 }, { 44, 30, 2 } );
			p.member( Material::Iron, { -14, -2, 13.5f }, { 4, 4, 27 }, true );
			p.member( Material::Wood, { 0, 23, 28 }, { 40, 4, 2 } );
			p.member( Material::Iron, { 14, 14, 13.5f }, { 4, 4, 27 }, true );
			return p;
		}();
		return canopy;
	}
};
struct Duplicate : Canopies {
	static void visit( fracture::Region region, auto offer ) {
		Canopies::visit( region, offer );
		if ( region.z == 1 )
			offer( 1 );
	}
};
void canopy() {
	const auto& plan = Canopies::pattern( 0 );
	plan.validate();
	auto invalid = plan;
	invalid.seams.front().b = 32;
	reject( [&] { invalid.validate(); } );
	check( plan.anchors == 10 && plan.supported( 15 ) == 15 && plan.supported( 0xF0F ) == 10,
		   "Offset canopy support paths" );
	float load[fracture::seamLimit]{};
	plan.split( 0, plan.all(), 0, load );
	check( load[0] == -.5f && load[2] == -.5f, "Multiple ground reactions" );
	plan.split( 0, plan.all(), 15, load );
	check( load[0] == 0 && load[2] == -1, "No transfer to second ground" );
	fracture::Pattern loose;
	loose.member( Material::Limestone, {}, { 6, 6, 6 } );
	reject( [&] { loose.validate(); } );
	loose.member( Material::Wood, { 6, 6, 0 }, { 6, 6, 6 }, true );
	reject( [&] { loose.validate(); } ); // An edge alone cannot transfer the load.
	FractureScene<Canopies> w;
	w.stream( {}, {} );
	check( w.colliders().size() == 8 && w.colliders().front().id == ( uint64_t( 4 ) << 60 ),
		   "Unordered placement source" );
	const auto roof = w.colliders().front();
	const auto hit = probe( roof, 8 );
	const auto installed = w;
	w.step( { &hit, 1 }, {}, 2 );
	account( installed, w, hit.velocityMps * hit.coupledKg,
			 .5f * hit.coupledKg * simd_length_squared( hit.velocityMps ) );
	check( w.released().size() == 2 && w.released()[0].id == roof.id &&
			   w.released()[1].material == Material::Wood && w.colliders().size() == 6,
		   "Canopy or its overhang did not separate" );
	check( w.colliders()[0].material == Material::Iron && w.colliders()[1].material == Material::Iron &&
			   w.colliders()[2].material == Material::Glass,
		   "Supports or other placement changed" );
	const auto before = w.digest();
	const V3 upper{ 0, 0, 400 };
	w.stream( upper, upper );
	check( w.colliders().size() == 4, "Floor streaming" );
	w.stream( {}, {} );
	check( w.digest() == before && w.colliders().size() == 6, "Canopy regenerated after return" );
	FractureScene<Duplicate> malformed;
	malformed.stream( {}, {} );
	const auto original = malformed.digest();
	reject( [&] { malformed.stream( upper, upper ); } );
	check( original == malformed.digest() && malformed.colliders().size() == 8,
		   "Failed placement damaged previous window" );
}

void residency() {
	FractureResidency edges;
	FractureScene<Canopies> world;
	auto none = [&] { return edges.activated().empty() && edges.retired().empty(); };
	check( world.stream( {}, {}, edges ) && edges.activated().size() == 8 && edges.retired().empty(),
		   "Activation of new supports" );
	for ( size_t i = 0; i < edges.activated().size(); ++i )
		check( edges.activated()[i] == world.colliders()[i].id, "Unordered activation" );
	check( !world.stream( {}, {}, edges ) && none(), "Reactivated unchanged components" );
	const V3 offset{ 150, -40, 3 };
	check( world.stream( {}, offset, edges ) && none(), "Rebase replaced components" );
	check( world.stream( {}, {}, edges ) && none(), "Return to origin replaced components" );
	const auto hit = probe( world.colliders().front(), 8 );
	auto released = world.step( { &hit, 1 }, {}, 2 );
	check( released.released.size() == 2, "Missing component transition" );
	const V3 upper{ 0, 0, 410 };
	check( world.stream( upper, upper, edges ) && edges.activated().size() == 4 && edges.retired().size() == 6,
		   "Streaming lifetime edges" );
	for ( auto id : edges.retired() )
		for ( const auto& b : released.released )
			check( id != b.id, "Retired body still controlled by rigid simulation" );
	check( world.stream( {}, {}, edges ) && edges.activated().size() == 6 && edges.retired().size() == 4,
		   "Retired assembly respawned" );
	FractureScene<Duplicate> bad;
	bad.stream( {}, {}, edges );
	reject( [&] { bad.stream( upper, upper, edges ); } );
	check( none(), "Failed residency emitted changes" );

	FractureWorld city;
	city.stream( {}, {}, edges );
	const V3 neighbour{ City::block, 0, 0 };
	check( city.stream( neighbour, neighbour, edges ) && edges.activated().size() == 69 &&
			   edges.retired().size() == 69,
		   "Overlapping neighbourhood churn" );
	for ( auto id : edges.activated() )
		check( contains( city, id ), "Missing activated member" );
	for ( auto id : edges.retired() )
		check( !contains( city, id ), "Retired member still resident" );
}

// The streaming hooks use real components, topology, the rigid solve and
// dense erasure. Time advances only where a test explicitly asks for it.
template <unsigned N = DetachedStore::capacity> struct Streaming {
	Registry registry;
	Members members;
	FractureWorld graph;
	DetachedArchive<N> store{ 3900 };
	RigidWorld rigid;
	V3 origin{};
	std::vector<uint64_t> archived, arrivals;
	Streaming() {
		members.reserve( registry );
		registry.reserve<detached::Layer>( maxBodies );
		stream( {} );
	}
	void stream( V3 next ) {
		FractureResidency edges;
		graph.stream( next, next, edges );
		members.stream( registry, edges, graph.colliders(), next );
		origin = next;
	}
	void release( std::span<const Body> bodies ) {
		for ( const auto& b : bodies ) {
			rigid.add( members.release( registry, b, origin ) );
			detached::bind( registry, members, graph, b );
		}
	}
	void damage( Material m, float z ) {
		const auto flow = probe( local( graph, m, z ), 14, 1.75f );
		const auto batch = graph.step( { &flow, 1 }, {}, store.room( rigid.bodies() ) );
		release( batch.released );
	}
	detached::Outcome depart( V3 next, std::span<const Body> bodies, jobs::StopToken stop = {} ) {
		return store.depart(
			registry, members, graph, bodies, origin, next, -1600.f,
			[&]( uint64_t id ) {
				archived.push_back( id );
				members.retire( registry, id );
				check( rigid.remove( id ), "Lost body during joined departure" );
			},
			stop );
	}
	detached::Outcome restore( unsigned slots = maxBodies, jobs::StopToken stop = {} ) {
		return store.restore(
			members, graph, origin, slots,
			[&]( const Body& b ) {
				arrivals.push_back( b.id );
				members.add( registry, b, origin );
				detached::bind( registry, members, graph, b );
				rigid.add( b );
			},
			stop );
	}
	uint64_t digest() const {
		return rigid.digest() ^ std::rotl( graph.digest(), 11 ) ^ std::rotl( store.digest(), 23 );
	}
	void checkMembers() const {
		unsigned linked = 0, moving = 0;
		registry.each<Mechanical>( [&]( Entity e, const Mechanical& part ) {
			const bool active = registry.get<Motion>( e );
			check( e == members.find( part.matter.state.id ) &&
					   active != bool( registry.get<Fastening>( e ) ) &&
					   active == bool( registry.get<detached::Layer>( e ) ),
				   "Phase tag or member lookup mismatch" );
			( active ? moving : linked )++;
		} );
		check( moving == rigid.bodies().size() && linked == graph.colliders().size(),
			   "Leaked archived components" );
	}
};
void compareSnapshot( const Body& b, const Body& original, V3 delta = {} ) {
	check( b.id == original.id && b.material == original.material && b.shape.kind == original.shape.kind &&
			   simd_all( b.shape.halfCm == original.shape.halfCm ) && massKg( b ) == massKg( original ) &&
			   simd_all( b.positionCm == original.positionCm + delta ) &&
			   simd_all( b.rotation == original.rotation ) &&
			   simd_all( b.velocityMps == original.velocityMps ) &&
			   simd_all( b.angularRadS == original.angularRadS ) && b.wetness == original.wetness &&
			   b.poreKg == original.poreKg && b.group == original.group && b.mask == original.mask &&
			   b.friction == original.friction && b.restitution == original.restitution && !b.asleep &&
			   !b.sleepTicks,
		   "Detached state changed across residency" );
}
void detachedReplay() {
	using enum detached::Fault;
	auto original = std::make_unique<Streaming<>>();
	auto& a = *original;
	const auto panel = local( a.graph, Material::Chip, 75 );
	const auto id = panel.id;
	check( !a.graph.detachedResource( id ), "Intact member archived" );
	a.damage( Material::Chip, 75 );
	check( a.rigid.bodies().size() == 1 && a.graph.detachedResource( id ), "No archival source" );
	const auto* asset = a.graph.detachedResource( id );
	check( !a.graph.detachedResource( ( id & ~15ull ) | 15 ) &&
			   !a.graph.detachedResource( id | ( uint64_t( 1 ) << 57 ) ) &&
			   !a.graph.detachedResource( id ^ ( uint64_t( 1 ) << 60 ) ),
		   "Invalid member ID accepted" );
	const auto actor = a.members.find( id );
	const auto* mechanical = a.registry.get<Mechanical>( actor );
	check( mechanical && mechanical->matter.base == &matterResource( panel.material ) &&
			   a.registry.get<detached::Layer>( actor )->member.base == asset,
		   "Wrong immutable resource identity" );
	auto& b = *a.rigid.find( id );
	b.positionCm = { 1.234567f, -36.3217f, 214.2719f };
	b.velocityMps = { 1.5f, 3.25f, -.75f };
	b.angularRadS = { .8f, -1.4f, 4 };
	b.rotation = simd_quaternion( .248f, simd_normalize( V3{ 1, 2, 3 } ) ).vector;
	b.wetness = .4135f;
	b.poreKg = porous::capacityKg( b.material, volumeM3( b.shape ) ) * .439154;
	check( b.poreKg > 0 && a.registry.get<porous::Layer>( actor ), "Missing porous release component" );
	b.friction = .571f;
	b.restitution = .095f;
	b.group = 7;
	b.mask = 1234567;
	const auto expected = b;
	const V3 far{ 15000, 0, 0 };
	const auto noOp = a.depart( { 2500, 0, 0 }, a.rigid.bodies() );
	check( noOp && !noOp.count && a.members.find( id ) == actor && !a.store.size(), "Overlap churn" );
	auto forged = expected;
	forged.shape.halfCm.x += .01f;
	const auto before = a.digest();
	check( a.depart( far, { &forged, 1 } ).fault == WrongMember, "Forged construction accepted" );
	forged = expected;
	forged.poreKg = 1. + porous::capacityKg( b.material, volumeM3( b.shape ) );
	check( a.depart( far, { &forged, 1 } ).fault == Invalid, "Over-capacity pore state archived" );
	forged = expected;
	forged.wetness = NAN;
	check( a.depart( far, { &forged, 1 } ).fault == Invalid, "Invalid wetness accepted" );
	const auto stale = actor.send( detached::Suspend{ expected, a.origin } );
	auto signal = a.registry.get<Mechanical>( actor )->matter;
	a.registry.replace( actor, Mechanical{ { &matterResource( Material::Iron ), signal.state } } );
	check( a.depart( far, a.rigid.bodies() ).fault == WrongMember, "Changed material binding accepted" );
	a.registry.replace( actor, Mechanical{ signal } );
	check( a.digest() == before && a.archived.empty(), "Validation changed residency" );
	const auto out = a.depart( far, a.rigid.bodies() );
	check( out && out.count == 1 && a.store.size() == 1 && a.store.digest() && !a.registry.alive( actor ),
		   "Missing dormant fragment or surviving entity generation" );
	check( a.depart( far, { &expected, 1 } ).fault == Duplicate, "Duplicate archived body" );
	a.stream( far );
	check( a.restore().count == 0 && !a.store.pending() && !a.rigid.find( id ) && !a.members.find( id ),
		   "Restored a remote fragment in empty space" );
	const auto old = stale.run( Context<detached::Read>{ a.registry, { a.registry, actor, asset } } );
	check( !old && std::get<Delivery>( old.error() ) == Delivery::Stale, "Retired entity accepted a message" );
	a.checkMembers();
	auto copied = std::make_unique<Streaming<>>( a );
	const auto distant = a.digest();
	a.stream( {} );
	check( a.restore( 0 ).count == 0 && a.store.pending() == 1 && a.store.size() == 1,
		   "Premature removal on full world" );
	check( a.restore( 1 ).count == 1 && !a.store.size() && !a.store.digest() && !a.store.pending() &&
			   copied->digest() == distant && copied->store.size() == 1,
		   "Lost reservation or shared replay storage" );
	check( a.members.find( id ) != actor && !contains( a.graph, id ) &&
			   a.registry.get<Mechanical>( a.members.find( id ) )->matter.base == signal.base,
		   "Broken fixture respawn or recycled generation" );
	a.checkMembers();
	compareSnapshot( *a.rigid.find( id ), expected );
	copied->stream( {} );
	check( copied->restore().count == 1 && copied->digest() == a.digest(), "Copied district replay diverged" );
	for ( unsigned i = 0; i < 4; ++i ) {
		a.rigid.step( {}, earth );
		copied->rigid.step( {}, earth );
		check( copied->digest() == a.digest(), "Post-restore solve diverged" );
	}
	auto& rest = *a.rigid.find( id );
	rest.asleep = true;
	rest.sleepTicks = 48;
	rest.velocityMps = rest.angularRadS = V3{};
	const auto sleeping = rest;
	check( a.depart( far, a.rigid.bodies() ).count == 1 && a.restore( 1 ).count == 1,
		   "Reused archival slot lost dormant state" );
	auto* awake = a.rigid.find( id );
	compareSnapshot( *awake, sleeping );
	a.rigid.step( {}, earth );
	check( a.rigid.find( id )->velocityMps.z < 0, "Restored body slept in empty air" );
	printf( "Detached archive reserves %zu bytes per simulation and %zu per independent copy, %zu per active "
			"layer\n",
			DetachedStore::heapBytes + sizeof( DetachedStore ),
			DetachedStore::heapBytes + sizeof( DetachedStore ), sizeof( detached::Layer ) );
}

void detachedEdges() {
	auto world = std::make_unique<Streaming<1>>();
	auto& w = *world;
	w.damage( Material::Glass, 58.5f );
	check( w.rigid.bodies().size() == 1 && w.store.room( w.rigid.bodies() ) == 0,
		   "Missing reservation for active piece" );
	const auto id = w.rigid.bodies().front().id;
	const float beyond = std::nextafter( 3900.f, INFINITY );
	for ( V3 start : { V3{}, V3{ 965000, -731250, 0 } } ) {
		// This chart may be far from the authoring site. Position
		// authority is the moving body, not the graph address.
		w.stream( start );
		auto& body = *w.rigid.find( id );
		body.positionCm = { 1.234567f, -.187523f, 75 };
		const auto precise = body;
		const auto away = start + V3{ 15000, 0, 0 };
		check( w.depart( away, w.rigid.bodies() ).count == 1 && w.store.room( {} ) == 0,
			   "Capacity leaked on archive" );
		w.stream( away );
		check( !w.restore().count && !w.store.pending(), "Remote destination restored at source site" );
		w.stream( start );
		check( w.restore( 1 ).count == 1, "Missing return to physical location" );
		compareSnapshot( *w.rigid.find( id ), precise );
		for ( unsigned axis : { 0u, 1u } )
			for ( float sign : { -1.f, 1.f } ) {
				auto& b = *w.rigid.find( id );
				b.positionCm = { 0, 0, 78 };
				b.positionCm[axis] = sign * 3900;
				check( !w.depart( start, w.rigid.bodies() ).count && w.rigid.find( id ),
					   "Closed district edge retired" );
				b.positionCm[axis] = sign * beyond;
				const auto last = b;
				check( w.depart( start, w.rigid.bodies() ).count == 1 && !w.rigid.find( id ) &&
						   !w.restore().count && !w.store.pending(),
					   "Active edge exit failed" );
				V3 delta{};
				delta[axis] = sign * 2500.f;
				w.stream( start + delta );
				check( w.restore( 1 ).count == 1, "Adjacent cell failed to return body" );
				compareSnapshot( *w.rigid.find( id ), last, -delta );
				w.rigid.shift( delta );
				w.stream( start );
			}
	}
	auto fallen = *w.rigid.find( id );
	fallen.positionCm = { 4000, 0, -1601 };
	auto foreign = fallen;
	foreign.positionCm.z = 0;
	foreign.id = 5ull << 60 | 1;
	const std::array objects{ fallen, foreign };
	auto outside = w.depart( w.origin, objects );
	check( outside && !outside.count && !w.store.size() && w.rigid.find( id ),
		   "Archive claimed another system or a terminal fall" );
	check( w.store.room( { &foreign, 1 } ) == 1, "Caller body consumed detached backing store" );
}
void detachedAdmission() {
	using enum detached::Fault;
	const V3 far{ 15000, 0, 0 };
	auto small = std::make_unique<Streaming<8>>();
	const auto previous = small->graph.digest();
	small->damage( Material::Wood, 37 );
	check( small->graph.denied() == 1 && previous == small->graph.digest() && small->rigid.bodies().empty() &&
			   !small->store.size(),
		   "Truncated a connected island at archive capacity" );
	auto world = std::make_unique<Streaming<128>>();
	auto& w = *world;
	std::vector<Collision> strikes;
	uint64_t site = 0;
	for ( const auto& c : w.graph.colliders() ) {
		if ( ( c.id >> 4 ) == site || c.material != Material::Wood )
			continue;
		strikes.push_back( solved( c, 10, 32 ) );
		site = c.id >> 4;
	}
	const auto batch = w.graph.step( {}, strikes, w.store.room( w.rigid.bodies() ) );
	w.release( batch.released );
	const unsigned n = unsigned( batch.released.size() );
	check( n > 64 && w.store.room( w.rigid.bodies() ) == 128 - n, "Incomplete active reservation" );
	for ( unsigned i = 0; i < n; ++i ) {
		auto& b = *w.rigid.find( batch.released[i].id );
		b.positionCm = { float( int( i % 12 ) - 6 ) * 120, float( int( i / 12 ) - 5 ) * 120, 170.f };
	}
	std::vector<Body> reversed( w.rigid.bodies().begin(), w.rigid.bodies().end() );
	std::reverse( reversed.begin(), reversed.end() );
	const auto before = w.digest();
	jobs::StopSource stop;
	stop.requestStop();
	check( w.depart( far, reversed, stop.token() ).fault == Cancelled, "Cancelled batch committed" );
	auto bad = reversed;
	bad.back().material = Material::Dust;
	check( w.depart( far, bad ).fault == WrongMember, "Malformed island was partially archived" );
	bad = reversed;
	bad.back() = bad.front();
	check( w.depart( far, bad ).fault == Duplicate && w.digest() == before && w.archived.empty(),
		   "Aborted archive changed body ownership" );
	auto mirror = std::make_unique<Streaming<128>>( w );
	check( w.depart( far, reversed ).count == n && mirror->depart( far, mirror->rigid.bodies() ).count == n &&
			   w.digest() == mirror->digest() && w.archived == mirror->archived &&
			   std::is_sorted( w.archived.begin(), w.archived.end() ) && w.store.room( {} ) == 128 - n,
		   "Parallel release order or vacant reserve changed" );
	w.stream( far );
	check( !w.restore().count, "Background pieces simulated" );
	w.stream( {} );
	const auto frozen = w.digest();
	check( w.restore( maxBodies, stop.token() ).fault == Cancelled && w.digest() == frozen &&
			   w.store.size() == n,
		   "Cancelled restore consumed poses" );
	check( w.restore( 0 ).count == 0 && w.store.pending() == n && w.restore( 1 ).count == 1 &&
			   w.store.pending() == n - 1 && w.store.room( w.rigid.bodies() ) == 128 - n,
		   "Vacancy starved pending members" );
	check( w.restore( n - 1 ).count == n - 1 && w.arrivals == w.archived && !w.store.size() &&
			   !w.store.digest() && !w.store.pending(),
		   "Deferred arrivals changed graph or order" );
	mirror->stream( far );
	mirror->stream( {} );
	check( mirror->restore().count == n && mirror->digest() == w.digest() && w.arrivals == mirror->arrivals,
		   "Worker order or vacancy schedule changed completed replay" );
	w.checkMembers();
	mirror->checkMembers();
	printf( "Detached archive validated %u joined departures, stable re-entry and capacity denial\n", n );
}

} // namespace

int main() {
	bridge();
	constructionInputs();
	canopy();
	residency();
	FractureWorld w;
	check( w.stream( {}, {} ) && !w.stream( {}, {} ), "Stream gating" );
	layout( w );
	sweep( w );
	delivered( w );
	releaseLimit<Material::Limestone>();
	releaseLimit<Material::Glass>();
	untouched( w );
	impulses( w );
	workAllocation( w );
	solvedWork( w );
	poreWork( w );
	timing( w );
	streaming( w );
	budget( w );
	batches( w );
	tiedSamples( w );
	releaseMotion( w );
	symmetric();
	detachedReplay();
	detachedEdges();
	detachedAdmission();
	printf( "Fracture passed graph, impulse, sweep, streaming and budget tests with %zu static members\n",
			w.colliders().size() );
	return 0;
}
