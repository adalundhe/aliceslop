#include "Game/Physics/SurfaceUpload.hpp"
#include "Game/Physics/AirCargo.hpp"
#include <algorithm>
#include <cstdio>
#include <memory>

namespace {
using namespace orra;
using namespace orra::physics;
namespace sf = orra::physics::surface;
namespace air = orra::physics::field;
constexpr uint64_t stone = ( 1ull << 60 ) + 302;
constexpr uint64_t metal = stone + 5011;
constexpr uint64_t linked = ( 4ull << 60 ) + 304;
constexpr uint64_t mobile = linked + 3;
constexpr V3 upper{ 0, 0, 2 };
constexpr Shape slab{ Geometry::Box, { 1000, 1000, 2 } };
constexpr V3 rebase{ -2500, 2500, 0 };
void require( bool condition, const char* why ) {
	if ( !condition )
		throw std::logic_error( why );
}
void near( double a, double b, const char* why ) {
	require( std::abs( a - b ) < 1.e-14 + std::abs( b ) * 1.e-10, why );
}
sf::Parcel ash( double kg, float closing = 0 ) {
	return { FieldKind::Ash, kg, .0, sf::settled::referenceM( FieldKind::Ash ), closing, 0 };
}
sf::Parcel ember( double kg ) {
	auto kind = FieldKind::Ember;
	return { kind, kg, kg * grain( kind ).heatJkgK * 1030., sf::settled::referenceM( kind ) };
}
struct Scene {
	Registry registry;
	Members members;
	District district;
	RigidWorld bodies;
	Coating field;
	sf::Ledger& ledger = field.ledger;
	Coating::Commit commit{ field, district, bodies, members, registry };
	Scene() {
		members.reserve( registry );
		auto& ground = district.shapes[0];
		ground.id = stone;
		ground.positionCm = { 0, 0, -2 };
		ground.shape = slab;
		require( ground.material == Material::Limestone, "Collider default changed" );
		district.fixed = district.still = district.total = 1;
	}
	void extra() {
		auto& trim = district.shapes[1];
		trim.id = metal;
		trim.material = Material::Iron;
		trim.positionCm = { 500, 0, 20 };
		trim.shape = slab;
		district.fixed = district.still = district.total = 2;
		Body b;
		b.id = mobile;
		b.shape = slab;
		b.material = Material::Wood;
		b.densityKgM3 = substance( b.material ).densityKgM3;
		b.positionCm = { 0, 0, 100 };
		bodies.add( b );
		members.add( registry, b, {} );
	}
	void shift( V3 delta ) {
		for ( unsigned i = 0; i < district.total; ++i )
			district.shapes[i].positionCm += delta;
		bodies.shift( delta );
	}
};

void capacity() {
	auto s = std::make_unique<Scene>();
	const auto reserved = s->ledger.reservedBytes();
	require( !s->ledger.occupiedBytes() && reserved <= 16u * 1024u * 1024u, "Empty storage construction" );
	const auto point = []( unsigned i ) {
		return V3{ 2.f * float( int( i % 256 ) - 128 ), 2.f * float( int( i / 256 ) - 128 ), 2 };
	};
	const auto at = [&]( V3 p ) { return sf::localSite( stone, Material::Limestone, slab, p ); };
	const auto fresh = V3{ -802, 12, 2 };
	const auto fast = ash( 1.e-8, 5 );
	const auto incoming = ember( 1.e-8 );
	const auto impact = [&]( V3 p, const sf::Parcel& arrival ) {
		return s->commit.deposit( stone, p, arrival );
	};
	const auto decoy = [&] {
		const auto digest = s->ledger.digest();
		const auto response = impact( fresh, fast );
		require( response.status == sf::Status::Unchanged && response.rejectedKg == fast.kg &&
					 !response.retainedKg && digest == s->ledger.digest() && !s->field.overflow,
				 "A fast nonsticking incident consumed a storage address" );
	};
	decoy();
	const double limit = at( upper ).areaM2() * sf::finish( Material::Limestone )->data.dustLimitKgM2;
	const auto trace = ash( 1.e-8 );
	const auto siteCount = sf::Ledger::capacity;
	static_assert( siteCount == 65536 );
	for ( unsigned i = 0; i < siteCount; ++i ) {
		const unsigned key = ( i * 40503u + 31u ) & 65535u;
		const auto arrival = key ? trace : ash( limit );
		const auto response = impact( point( key ), arrival );
		require( response.retainedKg == arrival.kg, "Premature loss from a signed chart" );
		if ( i == 1023 ) {
			decoy();
			std::printf( "Working set %zu B after 1024 of %u charts\n", s->ledger.occupiedBytes(), siteCount );
		}
	}
	decoy();
	const auto frozen = s->ledger.digest();
	const auto full = impact( point( 0 ), incoming );
	const auto skipped = impact( point( 0 ), fast );
	const auto overflow = impact( fresh, incoming );
	const auto& service = s->field.service;
	require( full.status == sf::Status::Full && skipped.status == sf::Status::Unchanged &&
				 overflow.status == sf::Status::Capacity && s->field.overflow == 1 && service.storage == 1 &&
				 service.nonsticking == 4 && service.saturated == 1 && frozen == s->ledger.digest() &&
				 service.blockedKg == incoming.kg && service.blockedJ == incoming.heatJ &&
				 overflow.rejectedKg == incoming.kg && overflow.rejectedHeatJ == incoming.heatJ,
			 "Local fullness, deflection and exhausted storage must differ" );
	const auto other = point( 20123 );
	const auto took = impact( other + V3{ .25f, -.25f, 0 }, incoming );
	require( took.retainedKg == incoming.kg && service.merged == 1 && s->ledger.size() == siteCount &&
				 s->ledger.reservedBytes() == reserved,
			 "Page split blocked or mismerged an existing address" );
	const auto bed = s->ledger.grains( at( other ) );
	near( bed.kg(), trace.kg + incoming.kg, "Nearest-address mass" );
	near( bed.heat(), incoming.heatJ, "Nearest-address heat" );
	const auto saved = s->ledger;
	const auto hash = saved.digest();
	const auto cool = saved.grains( at( other ), { 1200 } );
	require( cool.heat() < bed.heat() && cool.kg() == bed.kg() && saved.digest() == hash &&
				 saved.occupiedBytes() == s->ledger.occupiedBytes(),
			 "Aging lost material or touched a snapshot" );
	s->commit.step = 240;
	const auto again = impact( other, incoming );
	const auto held = s->ledger.grains( at( other ), { 240 } );
	near( held.heat() + again.cooledJ, 2 * incoming.heatJ, "Transaction cooling" );
	require( hash != s->ledger.digest() && hash == saved.digest(), "History aliased" );
	Collision work;
	work.b = stone;
	work.localPointBCm = fresh;
	work.dissipatedJ = .01f;
	s->commit.pair( work, 0 );
	require( service.workStorage == 1 && service.storage == 1 && s->field.overflow == 2,
			 "Missing structural denial" );
	require( service.town == siteCount + 2 && service.all.captured == service.town &&
				 service.finishes[unsigned( Material::Limestone )].captured == service.town,
			 "Wrong surface, material or chart count" );
	std::printf( "Ledger %u occupied %zu B reserved %zu B header %zu B, same on copy. Four deflections, "
				 "one saturated, one admission and one work refusal\n",
				 siteCount, saved.occupiedBytes(), reserved, sizeof( saved ) );
}

void continuity() {
	auto s = std::make_unique<Scene>();
	s->extra();
	Collider member;
	member.id = linked;
	member.material = Material::Glass;
	member.shape = { Geometry::Box, { 32, 14, 2 } };
	member.positionCm = { 15, 31, 52 };
	const std::span<const Collider> pieces{ &member, 1 };
	s->district.fixtures( pieces );
	FractureResidency edge;
	edge.compare( {}, pieces );
	s->members.stream( s->registry, edge, pieces, {} );
	const auto arrival = ember( 2.e-7 );
	const V3 local{ -18, 4, 2 };
	const auto site = sf::localSite( linked, member.material, member.shape, local );
	auto& coat = s->commit;
	require( coat.deposit( linked, local, arrival ).retainedKg == arrival.kg, "No glass deposit" );
	const auto hash = s->ledger.digest();
	Body piece;
	piece.id = linked;
	piece.positionCm = member.positionCm;
	piece.shape = member.shape;
	piece.material = member.material;
	piece.densityKgM3 = substance( piece.material ).densityKgM3;
	s->district.fixtures( {} );
	auto& body = s->bodies.add( s->members.release( s->registry, piece, {} ) );
	body.rotation = simd_quaternion( .8f, V3{ 1, 0, 0 } ).vector;
	body.positionCm += V3{ 22, -19, 7 };
	const V3 expected = body.positionCm + simd_act( simd_quaternion( body.rotation ), local );
	s->shift( rebase );
	std::array<uint64_t, 32> owners{};
	const auto draw = [&] { return s->field.pack( s->district, s->bodies, {}, -rebase, &owners, 1 ); };
	const auto after = draw();
	require( after.count == 1 && owners[0] == linked && s->ledger.digest() == hash &&
				 simd_distance( after.rows[0].centreRadiusCm.xyz, expected ) < .0005f,
			 "A released chart lost its local pose" );
	const auto archived = body;
	const auto address = s->members.find( linked );
	s->members.retire( s->registry, linked );
	require( s->bodies.remove( linked ) && !draw().count &&
				 coat.deposit( linked, local, arrival ).status == sf::Status::Unsupported &&
				 s->ledger.digest() == hash,
			 "Dormant address leaked into current region" );
	s->bodies.add( archived );
	s->members.add( s->registry, archived, -rebase );
	require( s->members.find( linked ) != address && draw().count == 1 &&
				 s->ledger.grains( site ).kg() == arrival.kg,
			 "Restreamed entity lost the stable glass chart" );
	const auto dust = ash( 1.e-8 );
	require( coat.deposit( linked, local, dust ).retainedKg == dust.kg &&
				 coat.deposit( linked, V3{ local.x, local.y, -2 }, dust ).retainedKg == dust.kg &&
				 coat.deposit( stone, upper, dust ).retainedKg == dust.kg &&
				 coat.deposit( metal, upper, dust ).retainedKg == dust.kg &&
				 coat.deposit( mobile, upper, dust ).retainedKg == dust.kg,
			 "Independent supports" );
	const auto rain = sf::Parcel{ FieldKind::Rain, .0001, 0., .001f };
	require( coat.deposit( stone, upper, rain ).status == sf::Status::Unsupported,
			 "Rain entered loose grains" );
	auto& plate = s->district.shapes[1];
	plate.material = Material::None;
	require( coat.deposit( metal, upper, dust ).status == sf::Status::Unsupported, "Invented floor" );
	plate.material = Material::Iron;
	const auto& totals = s->field.service;
	require( totals.town == 2 && totals.released == 3 && totals.linked == 1 && totals.noFamily == 1 &&
				 totals.noTarget == 2 && !totals.invalid && totals.merged == 1 &&
				 totals.phases[unsigned( FieldKind::Ash )].captured == 5 &&
				 totals.finishes[unsigned( Material::Glass )].captured == 3,
			 "Incorrect receiver attribution" );
	near( s->field.heldKg, arrival.kg + 5 * dust.kg, "Member attribution balance" );
	std::printf(
		"Glass linked, detached, rotated, dormant and restored. Wood, iron and stone stayed separate\n" );
}

void restoredEffects() {
	auto a = std::make_unique<Scene>();
	auto b = std::make_unique<Scene>();
	const auto point = []( unsigned i ) { return V3{ 2.f * float( int( i ) - 200 ), -10, 2 }; };
	for ( unsigned i = 0; i < 400; ++i ) {
		const auto packet = ash( 1.e-8 );
		require( a->commit.deposit( stone, point( i ), packet ).retainedKg &&
					 b->commit.deposit( stone, point( 399 - i ), packet ).retainedKg,
				 "Storage order" );
	}
	const auto before = a->ledger.digest();
	require( b->ledger.digest() == before, "Layout entered deterministic state" );
	const auto site = sf::localSite( stone, Material::Limestone, slab, point( 123 ) );
	const sf::Contact contact{ site, .1f, .031f };
	const auto request = a->field.deposits.send( sf::Request{ contact } );
	const auto change = request.run( Context<sf::Read>{ a->registry, { a->ledger } } );
	require( change && b->ledger.commit( change.value() ).changed && a->ledger.digest() == before &&
				 a->ledger.commit( change.value() ).changed && a->ledger.digest() == b->ledger.digest() &&
				 b->ledger.commit( change.value() ).status == sf::Status::Stale,
			 "Effect changed a private storage slot instead of a receiver" );
	const auto after = b->ledger.sample( site, 0, 0 );
	require( after.compression > 0 && after.wear > 0 && after.coverage > 0, "Lost material state" );
	std::puts( "Cross-copy effect addresses matched across opposite insertion orders" );
}

void packedOverflow() {
	auto scene = std::make_unique<Scene>();
	scene->extra();
	auto* body = scene->bodies.find( mobile );
	body->positionCm = { 18, 11, 324 };
	body->rotation = simd_quaternion( .2f, V3{ 1, 0, 0 } ).vector;
	body->wetness = .66f;
	auto& top = scene->district.shapes[0];
	top.positionCm = { -18, 11, 323 };
	constexpr unsigned each = 1320;
	for ( unsigned i = each; i-- > 0; ) {
		const V3 point{ 2.f * ( int( i % 44 ) - 22 ), 2.f * ( int( i / 44 ) - 15 ), -2 };
		const double kg = double( 1 + ( i * 41 ) % 101 ) * 1.e-8;
		require( scene->commit.deposit( mobile, point, i % 11 ? ash( kg ) : ember( kg ) ).retainedKg &&
					 scene->commit.deposit( stone, point, ash( kg ) ).retainedKg,
				 "Interior deposit" );
	}
	const auto& book = scene->ledger;
	const auto original = book.digest();
	const auto table = lighting::opticalTable();
	const auto lensAt = [&]( float eye, float width = 2000.f ) {
		const float x = 2000.f / ( width + 2.f ), y = 2000.f / 1002.f, q = -2.f / 99998.f;
		const auto clip = simd_matrix( V4{ x, 0, 0, 0 }, V4{ 0, y, 0, 0 }, V4{ 0, 0, q, 1 },
									   V4{ -eye * x, 0, -100000.f * q, 0 } );
		return sf::Lens{ clip, V4{ eye, 0, 0, 1000 }, V4{ width, 1000, 0, 500 }, V4{ 200, 0, 1, 0 }, table };
	};
	const auto camera = lensAt( 0 ), aside = lensAt( 1800 );
	// The full lens admits more than the budget from each individual
	// receiver. A narrower crop guarantees both survive the ranking.
	const auto overlap = lensAt( 0, 180 ), staticOnly = lensAt( -56, 70 ), movingOnly = lensAt( 56, 70 );
	enum class Mix { Ranked, Both, Static, Moving };
	struct Row {
		chart_grid::Rank rank;
		uint64_t owner;
		V4 point;
	};
	auto output = std::make_unique<SurfaceDraw>();
	const auto measure = [&]( const sf::Lens* lens, V3 origin, Mix mix = Mix::Ranked ) {
		const auto frame = [&]( const auto& b ) {
			return sf::orientedFrame( b.positionCm + origin, b.shape, b.rotation );
		};
		std::vector<Row> expected;
		auto add = [&]( const auto& b, float wet ) {
			book.visit(
				b.id, frame( b ),
				[&]( const SurfaceStamp& item ) {
					const auto p = item.centreRadiusCm;
					if ( lens && !lens->visible( p.xyz, p.w, item.normalDepthCm.xyz, item.response.w ) )
						return;
					const float cost = lens ? -lens->importance( item, b.material, wet ) : 0.f;
					expected.push_back(
						{ { cost, simd_length_squared( p.xyz ), unsigned( expected.size() ) }, b.id, p } );
				},
				sf::Climate{ 4, wet, 18 } );
		};
		add( top, 0 );
		add( *body, body->wetness );
		const auto visible = expected.size();
		const size_t fixedSeen = std::count_if( expected.begin(), expected.end(),
												[]( const Row& row ) { return row.owner == stone; } );
		if ( mix == Mix::Both )
			require( visible > chart_grid::capacity && fixedSeen < chart_grid::capacity &&
						 visible - fixedSeen < chart_grid::capacity,
					 "Crop did not force both receiver classes" );
		if ( mix == Mix::Static || mix == Mix::Moving )
			require( visible > 32 && fixedSeen == ( mix == Mix::Static ? visible : 0u ),
					 "Single receiver crop" );
		std::sort( expected.begin(), expected.end(), []( const Row& a, const Row& b ) {
			if ( a.rank.cost != b.rank.cost )
				return a.rank.cost < b.rank.cost;
			if ( a.rank.distance != b.rank.distance )
				return a.rank.distance < b.rank.distance;
			return a.rank.order < b.rank.order;
		} );
		if ( visible > chart_grid::capacity )
			expected.resize( chart_grid::capacity );
		std::sort( expected.begin(), expected.end(),
				   []( const Row& a, const Row& b ) { return a.rank.order < b.rank.order; } );
		SurfaceUpload upload( output.get(), scene->field, scene->district, scene->bodies, -origin, origin, 4, 0,
							  18, lens );
		constexpr unsigned slot = 33;
		if ( upload.bindings().expanded )
			upload.bindings().expanded->place( mobile, slot - 1 );
		upload.finish( 1 );
		const auto& index = output->atlas;
		require( index.count == expected.size() && output->page.dropped == visible - expected.size() &&
					 output->page.spare[1] == 2 * each - visible && !index.unbound && book.digest() == original,
				 "Physical storage, clipping or visible capacity confused" );
		for ( unsigned i = 0; i < expected.size(); ++i )
			require( simd_all( expected[i].point == index.rows[i].centreRadiusCm ) &&
						 index.frameSlot[i] == ( expected[i].owner == mobile ? slot : 0u ),
					 "Selection differed from sorted physical reference" );
		const size_t fixedKept = std::count_if( expected.begin(), expected.end(),
												[]( const Row& row ) { return row.owner == stone; } );
		require( index.town == fixedKept, "Town count differs from the ranked owner list" );
		if ( mix == Mix::Both )
			require( index.town > 0 && index.town < expected.size(), "Lost a receiver" );
		std::printf( "Views %zu static + %zu moving, kept %u static + %u moving, both required %u\n", fixedSeen,
					 visible - fixedSeen, index.town, index.count - index.town, unsigned( mix == Mix::Both ) );
		return visible;
	};
	require( measure( &camera, {} ) == 2 * each && !measure( &aside, {} ), "Off-screen chart" );
	measure( &overlap, {}, Mix::Both );
	measure( &staticOnly, {}, Mix::Static );
	measure( &movingOnly, {}, Mix::Moving );
	scene->shift( rebase );
	require( measure( &camera, -rebase ) == 2 * each && measure( nullptr, -rebase ) == 2 * each,
			 "Signed origin or compact control" );
	measure( &overlap, -rebase, Mix::Both );
	std::printf( "Selected %u of %u, matched sorted reference on wet, moving, hidden and signed views. "
				 "Packing %zu B\n",
				 chart_grid::capacity, 2 * each, sizeof( chart_grid::Packing ) );
}

void outlets() {
	auto scene = std::make_unique<Scene>();
	auto cargo = std::make_unique<air::AirCargo>();
	auto index = std::make_unique<RigidIndex>();
	index->build( scene->district.staticBounds() );
	air::Vents vents;
	const std::array<air::Mouth, 4> mouths{ {
		{ { -240, -24, 73 }, 101, 17, City::Source::Brazier },
		{ { -95, -34, 91 }, 102, 17, City::Source::Brazier },
		{ { 158, 51, 71 }, 103, 17, City::Source::Brazier },
		{ { 295, 37, 69 }, 104, 17, City::Source::Brazier },
	} };
	vents.publish( scene->registry, mouths );
	const air::Forcing weather{ { .38f, -.14f, 0 }, earth, 0, 0, 0, 18, .8f };
	for ( unsigned i = 0; i < 480; ++i ) {
		auto& receiver = scene->commit;
		receiver.step = i;
		vents.advance(
			scene->registry, 1. / SimulationHz,
			[&]( const air::Mouth& ) { return air::Supply{ weather.airC, weather.humidity, 0, false }; },
			[&]( const auto& e ) { cargo->supply( e, {}, e.ambientK ); } );
		cargo->step( *index, scene->district.shelter, weather, {},
					 [&]( uint64_t id, V3 local, const auto& packet ) {
						 require( id == stone, "Unknown contact recipient" );
						 return receiver.deposit( id, local, packet );
					 } );
	}
	const auto& a = cargo->balance();
	const auto& f = scene->field;
	const auto& t = f.service;
	double mass = 0, heat = 0;
	for ( const auto& q : cargo->active() ) {
		mass += q.kg;
		heat += q.heatJ;
	}
	near( a.offered.kg, mass + a.retired.kg + a.refused.kg + a.settled.kg, "Parcel balance" );
	near( a.offered.heatJ, heat + a.retired.heatJ + a.refused.heatJ + a.settled.heatJ + a.cooledJ,
		  "Excess heat balance" );
	near( a.settled.kg, t.all.takenKg, "Service mass" );
	near( a.settled.heatJ, t.all.takenJ, "Service excess heat" );
	require( a.collisions >= t.all.hits && t.all.captured > 0 && t.nonsticking && !t.invalid && !t.storage &&
				 !a.denials && !f.overflow && t.all.captured == f.ledger.size() + t.merged,
			 "Untested or rejected outlet transfer" );
	std::printf( "Four dry braziers %llu births %llu incidences, %llu captures, %llu merges, %llu bounced, "
				 "%llu saturated, %llu storage refusals, %.12g kg %.12g J retained\n",
				 (unsigned long long)a.births, (unsigned long long)a.collisions,
				 (unsigned long long)t.all.captured, (unsigned long long)t.merged,
				 (unsigned long long)t.nonsticking, (unsigned long long)t.saturated,
				 (unsigned long long)t.storage, t.all.takenKg, t.all.takenJ );
}
} // namespace
int main() {
	capacity();
	continuity();
	restoredEffects();
	packedOverflow();
	outlets();
	std::puts( "Surface service passed" );
}
