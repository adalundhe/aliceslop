#include "Game/Physics/MarkerProjection.hpp"
#include "Game/Physics/Coating.hpp"
#include "Game/Physics/Fracture.hpp"
#include <cstdio>
#include <memory>

namespace {
using namespace orra;
using namespace orra::physics;
namespace sf = orra::physics::surface;
using Kind = sf::Anchor::Kind;
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}
bool near( V3 a, V3 b, float epsilon = .0001f ) {
	return simd_distance( a, b ) < epsilon;
}
constexpr uint64_t wood = 1ull << 60;
const Shape panel{ Geometry::Box, { 4, 4, 2 } };
const auto top = sf::localSite( wood, Material::Wood, panel, V3{ 0, 0, 2 } );
const auto bottom = sf::localSite( wood, Material::Wood, panel, V3{ 0, 0, -2 } );
template <size_t N> sf::Anchor cast( const sf::Site& site, const V3 ( &facets )[N] ) {
	return sf::projectShell( site, std::span<const V3>( facets ), []( V3 p ) { return p; } );
}
void geometry() {
	const V3 split[]{ { -3, -3, .5f },	{ 3, -3, .5f },	 { 3, 3, .5f },		{ -2, -2, 1.25f },
					  { 2, -2, 1.25f }, { 2, 2, 1.25f }, { -2, -2, 1.25f }, { 2, 2, 1.25f },
					  { -2, 2, 1.25f }, { -3, -3, -1 },	 { 0, 3, -1 },		{ 3, -3, -1 } };
	const auto front = cast( top, split ), back = cast( bottom, split );
	check( front.kind == Kind::Shell && near( front.pointRadiusCm.xyz, V3{ 0, 0, 1.25f } ) &&
			   near( front.normal(), top.normal ) && front.pointRadiusCm.w == top.radiusCm,
		   "Direct chart or nearest front lost" );
	check( back.kind == Kind::Shell && near( back.pointRadiusCm.xyz, V3{ 0, 0, -1 } ) &&
			   near( back.normal(), bottom.normal ),
		   "Negative chart crossed through support" );
	const V3 bevel[]{ { -2, -2, .5f }, { 2, -2, 1.5f }, { 0, 2, 1 } };
	const auto facet = cast( top, bevel );
	check( facet.kind == Kind::Shell && near( facet.pointRadiusCm.xyz, V3{ 0, 0, 1 } ) &&
			   near( facet.normal(), simd_normalize( V3{ -.25f, 0, 1 } ) ),
		   "Slope lost face or normal" );
	const V3 partial[]{ { .5f, -3, 1 }, { 3, 0, 1 }, { .5f, 3, 1 } };
	const auto clip = cast( top, partial );
	check( clip.kind == Kind::Shell && near( clip.pointRadiusCm.xyz, V3{ .5f, 0, 1 } ) &&
			   clip.pointRadiusCm.w == 1.5f,
		   "Grazing disk extended off support" );
	const V3 missed[]{ { 2.1f, -3, 1 }, { 3, 0, 1 }, { 2.1f, 3, 1 } };
	const V3 far[]{ { -1, -1, -1 }, { 1, -1, -1 }, { 0, 1, -1 } };
	const V3 broken[]{ { 1, 0, 1 }, { 1, 0, 1 }, { 2, 0, 1 } };
	check( cast( top, missed ).kind == Kind::Hidden && cast( top, far ).kind == Kind::Hidden &&
			   cast( bottom, partial ).kind == Kind::Hidden && cast( top, broken ).kind == Kind::Invalid,
		   "Wrong signed extent, missing face, back or degenerate input" );
	check( marker::project( wood, top ).kind == Kind::Native &&
			   marker::project( wood + 1, top ).kind == Kind::Invalid,
		   "Unrelated scene shape consumed marker geometry" );
	std::printf( "projection first %.6g cm, signed back %.6g cm, clipped support %.6g cm\n",
				 front.pointRadiusCm.z, back.pointRadiusCm.z, clip.pointRadiusCm.w );
}

constexpr sf::Project missing = []( uint64_t, const sf::Site& ) { return sf::Anchor{}; };
constexpr sf::Project hidden = []( uint64_t, const sf::Site& ) { return sf::Anchor::hidden(); };
const sf::Parcel ember{ FieldKind::Ember, .0000002, .18, .0005f };
void rejection() {
	Registry registry;
	const auto entity = registry.create();
	check( registry.attach( entity, sf::Layer{} ), "Missing receiver" );
	auto native = std::make_unique<sf::Ledger>();
	auto clipped = std::make_unique<sf::Ledger>();
	const auto reject = sf::settle( registry, entity, *clipped, top, ember, {}, missing );
	check( reject.status == sf::Status::Invalid && !reject.retainedKg && reject.rejectedKg == ember.kg &&
			   reject.rejectedHeatJ == ember.heatJ && !clipped->size(),
		   "Bad table consumed heat or mass" );
	const auto one = sf::settle( registry, entity, *native, top, ember );
	const auto none = sf::settle( registry, entity, *clipped, top, ember, {}, hidden );
	check( one.retainedKg == ember.kg && none.retainedKg == one.retainedKg &&
			   none.retainedHeatJ == one.retainedHeatJ &&
			   native->sample( top, 0, 0 ).gripRatio == clipped->sample( top, 0, 0 ).gripRatio &&
			   native->digest() != clipped->digest(),
		   "Insufficient visual support changed the physical record" );
	const auto frame = sf::orientedFrame( {}, panel, identity );
	unsigned shown = 0, masked = 0;
	native->visit( wood, frame, [&]( const auto& row ) {
		++shown;
		check( near( row.centreRadiusCm.xyz, top.pointCm ), "Native receiver moved" );
	} );
	clipped->visit( wood, frame, [&]( const auto& ) { ++masked; } );
	check( shown == 1 && !masked, "Missing visible support drew a floating mark" );
}

struct TestWorld {
	Registry registry;
	Coating coating;
	Members members;
	District district;
	RigidWorld world;
	Coating::Commit command{ coating, district, world, members, registry, 8, 0, 18, marker::project };
	explicit TestWorld( const Collider& c ) {
		members.reserve( registry );
		Body member;
		member.id = c.id;
		member.material = c.material;
		member.shape = c.shape;
		member.densityKgM3 = substance( c.material ).densityKgM3;
		members.add( registry, world.add( member ), {} );
	}
};
void moving( const Collider& plate ) {
	auto stage = std::make_unique<TestWorld>( plate );
	auto& ledger = stage->coating.ledger;
	auto& send = stage->command;
	const auto& c = plate;
	const V3 point{ c.shape.halfCm.x, 0, 0 };
	const auto site = sf::localSite( c.id, c.material, c.shape, point );
	const auto glyph = marker::project( c.id, site );
	const float lost = simd_distance( point, glyph.pointRadiusCm.xyz );
	check( glyph.kind == Kind::Shell && lost > site.toleranceCm, "Original OBB misses were not exercised" );
	check( send.deposit( c.id, point, ember ).retainedKg == ember.kg && ledger.size() == 1,
		   "No receiver captured matter" );
	send.project = missing;
	check( send.deposit( c.id, point, ember ).retainedKg == ember.kg && ledger.size() == 1 &&
			   send.deposit( c.id, -point, ember ).status == sf::Status::Invalid,
		   "Repeat arrival rebuilt the chart or another chart lacked validation" );
	check( ledger.grains( site, { 8 } ).kg() == 2. * ember.kg && stage->coating.heldKg == 2. * ember.kg,
		   "Projected site changed mechanical ownership" );
	send.project = marker::project;
	Collision hit;
	hit.a = c.id;
	hit.localPointACm = -point;
	hit.dissipatedJ = 1.f;
	send.pair( hit, 0 );
	check( ledger.size() == 2, "Mechanical wear did not use the same shell" );
	const auto copy = std::make_unique<Coating>( stage->coating );
	const auto initial = ledger.digest();
	auto* body = stage->world.find( c.id );
	body->rotation = simd_quaternion( 1.1f, V3{ 0, 1, 0 } ).vector;
	body->positionCm = { 9, 10, 11 };
	const V3 delta{ 2500, -2500, 0 };
	stage->world.shift( delta );
	std::array<uint64_t, 32> owners{};
	const auto page = copy->pack( stage->district, stage->world, body->positionCm, -delta, &owners, 8 );
	check( page.count == 2 && owners[0] == c.id && owners[1] == c.id && ledger.digest() == initial &&
			   copy->ledger.digest() == initial,
		   "Origin or replay changed mark identity" );
	for ( unsigned i = 0; i < page.count; ++i ) {
		const auto& row = page.rows[i];
		const bool grain = row.response.z > 0.f;
		const auto anchor =
			marker::project( c.id, sf::localSite( c.id, c.material, c.shape, grain ? point : -point ) );
		const auto q = simd_quaternion( body->rotation );
		check( near( row.centreRadiusCm.xyz, body->positionCm - delta + simd_act( q, anchor.pointRadiusCm.xyz ),
					 .001f ) &&
				   near( row.normalDepthCm.xyz, simd_act( q, anchor.normal() ) ),
			   "Moving display left signed shell chart" );
	}
	std::printf( "projection material %u, uncorrected %.8g cm vs %.8g cm acceptance, normal %.8g %.8g %.8g\n",
				 unsigned( c.material ), lost, site.toleranceCm, glyph.normal().x, glyph.normal().y,
				 glyph.normal().z );
}
void authored() {
	const auto scene = std::make_unique<FractureWorld>();
	scene->stream( {}, {} );
	Collider post{}, stone{};
	std::array<bool, marker::slots> seen{};
	unsigned faces = 0, missed = 0, analytic = 0;
	for ( const auto& c : scene->colliders() ) {
		const auto index = marker::slot( c.id );
		if ( !index ) {
			check( c.material == Material::Glass &&
					   marker::project( c.id, sf::localSite( c.id, c.material, c.shape, {} ) ).kind ==
						   Kind::Native,
				   "Analytic pane changed representation" );
			++analytic;
			continue;
		}
		if ( seen[index] )
			continue;
		seen[index] = true;
		for ( unsigned axis = 0; axis < 3; ++axis )
			for ( float sign : { -1.f, 1.f } ) {
				V3 p{};
				p[axis] = sign * c.shape.halfCm[axis];
				const auto chart = sf::localSite( c.id, c.material, c.shape, p );
				const auto selected = marker::project( c.id, chart );
				check( selected.kind == Kind::Shell && selected.valid( chart ) &&
						   simd_dot( chart.normal, selected.pointRadiusCm.xyz ) > 0.f,
					   "Signed centre missed authored shell" );
				++faces;
				missed += simd_dot( chart.normal, p - selected.pointRadiusCm.xyz ) >= chart.toleranceCm;
			}
		const auto id = marker::members[index]->uuid;
		if ( id == resources::BreakablePart::GlassMarkerWood4.uuid )
			post = c;
		if ( id == resources::BreakablePart::PorcelainMarkerLimestone9.uuid )
			stone = c;
	}
	check( faces == 126 && missed && analytic && post.id && stone.id, "Incomplete paired family control" );
	const auto index = marker::slot( post.id );
	const auto x = sf::localSite( post.id, post.material, post.shape, V3{ post.shape.halfCm.x, 0, 0 } );
	const auto broken = std::make_unique<marker::Table>( marker::table() );
	broken->count[index] = 0;
	check( marker::faceAnchor( index, *broken, x ).kind == Kind::Invalid &&
			   marker::faceAnchor( marker::slot( stone.id ), marker::table(), x ).kind == Kind::Invalid,
		   "Missing face table or wrong matter UUID silently accepted" );
	auto mount = marker::project( post.id, x );
	check( near( mount.pointRadiusCm.xyz, V3{ 3.51f, 0, 0 } ) && near( mount.normal(), V3{ 1, 0, 0 } ),
		   "Recessed shaft retained its collision half width" );
	moving( post );
	moving( stone );
	std::printf(
		"projection %u signed face centres, %u outside previous depth, %u unchanged panes, ledger %zu B\n",
		faces, missed, analytic, sizeof( sf::Ledger ) );
}
} // namespace
int main() {
	geometry();
	rejection();
	authored();
	std::printf( "Projection passed\n" );
	return 0;
}
