#include "Game/Physics/Coating.hpp"
#include "Game/Physics/SurfaceDraw.h"
#include "Game/Physics/World.hpp"
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>

namespace {
using namespace orra;
using namespace orra::physics;
namespace sf = orra::physics::surface;

constexpr uint64_t town = 1ull << 60, movingId = 5ull << 60;
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}
void near( float value, float expected, float tolerance, const char* why ) {
	if ( !( std::abs( value - expected ) <= tolerance ) ) {
		std::fprintf( stderr, "%s %.9g expected %.9g\n", why, value, expected );
		throw std::logic_error( why );
	}
}
const auto table = lighting::opticalTable();
// Looking down +Z. Use the engine's reversed-depth matrix and the same
// one-pixel guard as a held view. Width 2000, height 1000, square pixels.
M4 clip( V3 eye, float f ) {
	const float x = 2.f * f / 2002.f, y = 2.f * f / 1002.f;
	const float q = -2.f / 99998.f;
	return simd_matrix( V4{ x, 0, 0, 0 }, V4{ 0, y, 0, 0 }, V4{ 0, 0, q, 1 },
						V4{ -eye.x * x, -eye.y * y, -( eye.z + 100000.f ) * q, -eye.z } );
}
sf::Lens camera( V3 eye = {}, float f = 1000, float focus = 100, float aperture = 500 ) {
	return { clip( eye, f ), simd_make_float4( eye, f ), V4{ 2000, 1000, 0, aperture }, V4{ focus, 0, 1, 0 },
			 table };
}
SurfaceStamp stain( V3 centre, float radius = 1.f, float powder = .2f, float heat = 0.f ) {
	SurfaceStamp s{ simd_make_float4( centre, radius ), { 0, 0, -1, 0 }, { 0, 0, powder, .15f } };
	s.pigment.colorRough = __builtin_convertvector( V4{ .01f, .01f, .01f, .64f }, simd_half4 );
	s.pigment.glow = __builtin_convertvector( V4{ heat, .25f * heat, .03f * heat, .01f }, simd_half4 );
	return s;
}

void crossing( V3 offset ) {
	const auto lens = camera( offset );
	sf::Writer prior( offset ), seen( offset, &lens );
	const auto add = [&]( uint64_t id, V3 centre ) {
		const auto s = stain( centre + offset );
		prior.add( id, s );
		seen.add( id, s, Material::Limestone );
	};
	for ( unsigned i = 0; i < 32; ++i )
		add( town + i + 1, V3{ 0, 0, -4.f - i } );
	add( movingId + 1, V3{ 0, 0, 100 } );
	add( town + 42, V3{ 20, 0, 100 } );
	std::array<uint64_t, 32> owners{};
	const auto old = prior.finish( &owners );
	check( old.count == 32 && old.dropped == 2 && owners[31] == town + 32, "Original omission missing" );
	SurfaceDraw result{};
	result.page = seen.finish( &owners );
	const auto& page = result.page;
	check( page.count == 2 && !page.dropped && page.spare[1] == 32 && owners[0] == movingId + 1 &&
			   owners[1] == town + 42 && page.spare[0] == 2u,
		   "Outside marks displaced visible ones" );
	SurfaceLinks slots{ &result, owners };
	slots.place( movingId + 1, 27 );
	check( result.frameSlot[0] == 28 && result.frameSlot[1] == 0, "Owner index did not follow sorting" );
	check( surfaceCandidates( page, offset + V3{ 0, 0, 100 } ) & 1u, "Origin removed visible candidate" );
	std::printf( "surface lens old kept 32 outside, guarded %u selected %u outside %.0f cm rebase\n",
				 page.count, page.spare[1], offset.x );
}
void bounds() {
	const auto lens = camera();
	sf::Writer w( {}, &lens );
	for ( auto centre : { V3{ 101, 0, 100 }, V3{ -101, 0, 100 }, V3{ 0, 51, 100 }, V3{ 0, -51, 100 } } )
		w.add( movingId, stain( centre, 2 ), Material::Glass );
	auto tangent = stain( V3{ 0, 0, 100 }, 1, 0 );
	tangent.normalDepthCm = { 1, 0, 0, 0 };
	w.add( movingId, tangent, Material::Glass );
	w.add( movingId, stain( V3{ 0, 0, 1.9f }, .25f ), Material::Iron );
	w.add( movingId, stain( V3{ 0, 0, 100000 } ), Material::Iron );
	w.add( movingId, stain( V3{ 0, 0, 1.f }, .25f ), Material::Iron );
	w.add( movingId, stain( V3{ 0, 0, 101000 } ), Material::Iron );
	w.add( movingId, stain( V3{ 104, 0, 100 }, 2 ), Material::Iron );
	w.add( movingId, stain( V3{ 0, -54, 100 }, 2 ), Material::Iron );
	const auto p = w.finish();
	check( p.count == 7 && !p.dropped && p.spare[1] == 4, "Guard, near plane, rim or grazing observation" );
	bool invalid = false;
	try {
		(void)camera( {}, 0 );
	} catch ( const std::invalid_argument& ) {
		invalid = true;
	}
	check( invalid, "Missing focal length accepted" );
	std::printf( "surface lens guard %u kept, %u clipped\n", p.count, p.spare[1] );
}

void importance() {
	const auto lens = camera(), longLens = camera( {}, 2000 ), blurred = camera( {}, 1000, 400, 1600 );
	const auto a = stain( V3{ 0, 0, 100 }, 1, .6f );
	auto tilted = a;
	tilted.normalDepthCm = { std::sqrt( .75f ), 0, -.5f, 0 };
	const auto p = lens.project( a );
	const auto distant = stain( V3{ 0, 0, 200 }, 1, .6f );
	near( p.weightedPixels, 100.f * std::numbers::pi_v<float> / 3.f, 1.e-4f, "Weighted disk" );
	near( lens.project( tilted ).weightedPixels, .5f * p.weightedPixels, .0001f, "Inclined area" );
	near( lens.project( distant ).weightedPixels, .25f * p.weightedPixels, .0001f, "Depth" );
	near( longLens.project( a ).weightedPixels, 4.f * p.weightedPixels, .0001f, "Focal size" );
	const auto at = [&]( const SurfaceStamp& s ) { return lens.importance( s, Material::Limestone, 0 ); };
	auto carrier = stain( V3{ 0, 0, 100 }, 1, .2f, 2.f );
	const auto cold = stain( V3{ 0, 0, 100 }, 1, .2f );
	check( at( a ) > at( cold ) && at( a ) > at( tilted ) && at( a ) > at( distant ) &&
			   at( carrier ) > at( cold ) && at( a ) > blurred.importance( a, Material::Limestone, 0 ),
		   "Contrast, glow or optical spread lost" );
	auto indentation = stain( V3{ 0, 0, 100 }, 1, 0 );
	indentation.normalDepthCm.w = .07f;
	check( at( indentation ) > 0, "Relief-only site lost its slope" );
	std::printf( "surface lens weighted %.9g px contrast %.9g hot %.9g tilted %.9g defocused %.9g\n",
				 p.weightedPixels, at( cold ), at( carrier ), at( tilted ),
				 blurred.importance( a, Material::Limestone, 0 ) );
}
void overflow() {
	const auto lens = camera();
	sf::Writer a( {}, &lens ), b( {}, &lens );
	std::array<uint64_t, 32> ids{}, reverse{};
	const auto insert = []( sf::Writer& w, unsigned i ) {
		const V3 centre = i == 879 ? V3{ 0, 0, 250 } : V3{ float( i % 31 ) - 15, float( i / 31 ) - 14, 100 };
		auto s = i == 879 ? stain( centre, 2.f, .5f, 3 ) : stain( centre, .1f, .01f );
		w.add( i == 879 ? movingId + 23 : town + i, s, Material::Wood );
	};
	for ( unsigned i = 1; i <= 879; ++i ) {
		insert( a, i );
		insert( b, 880 - i );
	}
	const auto selected = a.finish( &ids ), other = b.finish( &reverse );
	check( selected.count == 32 && selected.dropped == 847 && !selected.spare[1] && ids == reverse &&
			   ids[0] == movingId + 23 && selected.spare[0] == ~1u &&
			   !std::memcmp( &selected, &other, sizeof( selected ) ),
		   "Capacity used only distance or changed with submission order" );
	std::printf( "surface lens %u selected %u overflow, hot owner first %llu\n", selected.count,
				 selected.dropped, static_cast<unsigned long long>( ids[0] ) );
}

void moving() {
	auto district = std::make_unique<District>();
	auto coating = std::make_unique<Coating>();
	Registry registry;
	const auto owner = registry.create();
	check( registry.attach( owner, sf::Layer{} ), "Receiver failed registration" );
	RigidWorld world;
	Body b;
	b.id = movingId + 16;
	b.material = Material::Wood;
	b.shape = { Geometry::Box, { 5, 5, 5 } };
	b.positionCm = { 0, 0, 105 };
	auto& body = world.add( b );
	Collider floor;
	floor.id = town + 3;
	floor.shape = { Geometry::Box, { 100, 100, 1 } };
	floor.positionCm = { 0, 0, 99 };
	for ( unsigned i = 0; i < 240 && !body.asleep; ++i )
		world.step( { &floor, 1 } );
	check( body.asleep, "Test body never rested" );

	const V3 point{ 0, 0, -5 };
	const auto site = sf::localSite( b.id, b.material, b.shape, point );
	const sf::Parcel packet{ FieldKind::Ember, .0000002, .18, .0005f };
	const auto accepted = sf::settle( registry, owner, coating->ledger, site, packet, { 8, 0, 18 } );
	check( accepted.retainedKg == packet.kg && coating->ledger.size() == 1, "No material on receiver" );
	const auto signature = coating->ledger.digest();
	std::array<uint64_t, 32> owners{};
	const auto view = camera(), aside = camera( V3{ 800, 0, 0 } );
	const auto pack = [&]( const sf::Lens& lens, V3 shift = {} ) {
		const auto before = world.digest();
		auto result = coating->pack( *district, world, {}, shift, &owners, 8, 0, 18, &lens );
		check( signature == coating->ledger.digest() && before == world.digest(),
			   "Submission altered simulation" );
		return result;
	};
	const auto held = pack( view );
	check( held.count == 1 && !held.spare[0] && owners[0] == b.id && held.rows[0].response.z > 0 && body.asleep,
		   "Sleeping receiver suppressed or changed" );
	check( world.wake( b.id ), "Wake failed" );
	body.velocityMps = { 6, 0, 0 };
	body.angularRadS = { 0, 4, 0 };
	body.wetness = .35f;
	world.step( {}, V3{} );
	const auto moved = pack( view );
	const auto q = simd_quaternion( body.rotation );
	const auto expected = body.positionCm + simd_act( q, point );
	check( moved.count == 1 && owners[0] == b.id && !moved.spare[0] && !moved.spare[1] &&
			   simd_distance( expected, moved.rows[0].centreRadiusCm.xyz ) < .0001f &&
			   simd_distance( expected, held.rows[0].centreRadiusCm.xyz ) > 4.f &&
			   simd_distance( simd_act( q, site.normal ), moved.rows[0].normalDepthCm.xyz ) < .0001f,
		   "Woken mark failed to track its moving frame" );
	const auto rejected = pack( aside );
	check( !rejected.count && !rejected.dropped && rejected.spare[1] == 1 && !owners[0],
		   "View rejected a mark without clearing the owner" );
	const V3 delta{ 2500, -2500, 0 };
	world.shift( delta );
	const auto back = pack( view, -delta );
	check( back.count == 1 && owners[0] == b.id &&
			   simd_distance( expected, back.rows[0].centreRadiusCm.xyz ) < .0003f &&
			   ( surfaceCandidates( back, expected ) & 1u ) &&
			   coating->ledger.grains( site, { 8 } ).kg() == packet.kg,
		   "Changing view or origin altered mass, slot, or point" );
	std::printf( "surface lens wake %.9g cm movement, %.9g kg preserved\n",
				 simd_distance( expected, held.rows[0].centreRadiusCm.xyz ), packet.kg );
}
} // namespace
int main() {
	std::setbuf( stdout, nullptr );
	crossing( {} );
	crossing( V3{ -2500, 4500, 0 } );
	bounds();
	importance();
	overflow();
	moving();
	std::puts( "Surface lens passed" );
	return 0;
}
