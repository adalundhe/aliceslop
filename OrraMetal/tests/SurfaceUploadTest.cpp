#include "Game/Physics/SurfaceUpload.hpp"
#include "Game/Physics/Submission.hpp"
#include <array>
#include <cstdio>
#include <memory>
#include <stdexcept>

namespace {
using namespace orra;
using namespace orra::physics;
namespace sf = orra::physics::surface;
constexpr uint64_t receiver = ( 5ull << 60 ) + 1;
constexpr unsigned crowd = 879;
void require( bool ok, const char* why ) {
	if ( !ok )
		throw std::logic_error( why );
}
const auto table = lighting::opticalTable();
sf::Lens looking( float eye ) {
	const float x = 2000.f / 2002.f, y = 2000.f / 1002.f, q = -2.f / 99998.f;
	const auto clip = simd_matrix( V4{ x, 0, 0, 0 }, V4{ 0, y, 0, 0 }, V4{ 0, 0, q, 1 },
								   V4{ -eye * x, 0, -100000.f * q, 0 } );
	return { clip, V4{ eye, 0, 0, 1000 }, V4{ 2000, 1000, 0, 500 }, V4{ 200, 0, 1, 0 }, table };
}
void receiverOrder() {
	Registry registry;
	auto district = std::make_unique<District>();
	auto field = std::make_unique<Coating>();
	auto upload = std::make_unique<SurfaceDraw>();
	auto history = std::make_unique<Submission>();
	RigidWorld bodies;
	const auto glassKeys = ( crowd / 2u );
	for ( unsigned group = 0; group < 2; ++group ) {
		Body b;
		b.id = receiver + group;
		b.shape = { Geometry::Box, { 32, 32, 2 } };
		b.positionCm = { group ? 44.f : -44.f, 0, 200 };
		b.rotation = simd_quaternion( .15f, V3{ 1, 0, 0 } ).vector;
		b.material = group ? Material::Wood : Material::Glass;
		b.wetness = group ? .75f : .1f;
		bodies.add( b );
		const auto e = registry.create();
		require( registry.attach( e, sf::Layer{} ), "Layer address" );
		unsigned count = group ? crowd - glassKeys : glassKeys;
		for ( unsigned i = count; i-- > 0; ) {
			const auto point = V3{ 2.f * float( i % 22 ) - 20, 2.f * float( i / 22 ) - 20, -2 };
			const auto site = sf::localSite( b.id, b.material, b.shape, point );
			require( sf::apply( registry, e, field->ledger, { site, .1f } ).changed, "Ignored surface work" );
		}
	}
	const auto before = field->ledger.digest();
	const auto camera = looking( 0 ), aside = looking( 1000 );
	std::array<ParticleInstance, 2> instances{};
	auto submit = [&]( const Coating& coating, const sf::Lens& lens, V3 origin, bool cut, unsigned expected ) {
		const auto state = bodies.digest();
		SurfaceUpload pack( upload.get(), coating, *district, bodies, -origin, origin, 8, 0, 18, &lens );
		const auto counts =
			history->write( instances, origin, cut, {}, bodies.bodies(), {}, origin, pack.bindings(), true );
		pack.finish( counts.opaque );
		const auto& index = upload->atlas;
		require( counts.opaque == 1 && counts.transparent == bodies.bodies().size() - 1u &&
					 upload->volumeBase == 1 && index.count == expected && !index.unbound && !index.town &&
					 !upload->page.dropped && upload->page.count == std::min( 32u, expected ),
				 "Page, owner or material pass" );
		require( before == field->ledger.digest() && state == bodies.digest(),
				 "Render modified a body or contact ledger" );
		for ( unsigned i = 0; i < expected; ++i ) {
			const unsigned slot = expected == crowd && i < glassKeys ? 2u : 1u;
			const auto p = index.rows[i].centreRadiusCm.xyz;
			const auto range = chart_grid::lookup( index, p, slot );
			bool found = false;
			for ( unsigned j = range.first; j < range.last && chart_grid::belongs( range, index.codes[j] );
				  ++j )
				found |= ( index.codes[j] & chart_grid::rowMask ) == i;
			require( index.frameSlot[i] == slot && found && ( slot == 2 ? p.x < 0 : p.x > 0 ) &&
						 simd_distance( instances[slot - 1].centre.xyz, p ) < 31.f,
					 "Wrong glass, opaque or rebase address" );
		}
	};
	submit( *field, camera, V3{}, true, crowd );
	submit( *field, aside, V3{}, true, 0 );
	require( upload->page.spare[1] == crowd, "Unreported out-of-view charts" );
	const V3 delta{ 2500, -2500, 0 };
	bodies.shift( delta );
	submit( *field, camera, -delta, false, crowd );
	const auto prior = *bodies.find( receiver );
	require( bodies.remove( receiver ), "Retire moving receiver" );
	submit( *field, camera, -delta, false, crowd - glassKeys );
	bodies.add( prior );
	submit( *field, camera, -delta, false, crowd );
	auto empty = std::make_unique<Coating>();
	submit( *empty, camera, -delta, false, 0 );
	require( !upload->page.spare[1] && !upload->atlas.used, "Index leaked across clear" );
	std::printf(
		"Upload passed %u moving glass / %u wet wood, signed rebase, retirement, return, stale clear, %zu B\n",
		glassKeys, crowd - glassKeys, sizeof( SurfaceDraw ) );
}
} // namespace
int main() {
	receiverOrder();
	return 0;
}
