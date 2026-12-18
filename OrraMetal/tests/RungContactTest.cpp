#include "Game/Physics/District.hpp"
#include "Game/Physics/Rigid.hpp"
#include "Resources/Generated/ChoirAccess.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <vector>
using namespace orra;
using namespace orra::physics;

namespace {
void check( bool ok, const char* reason ) {
	if ( !ok )
		throw std::runtime_error( reason );
}

// The physical top of each rung and the free space are measured from
// the same published support frame as the body controller. Probe the
// contact solids independently of the ladder approach reservation.
struct Receipt {
	unsigned ladders{}, probes{}, corners{}, free{}, rigid{}, removed{}, highWater{};
	float worst{}, earliest = 1.f;
	std::array<uint64_t, 64> skin{};
	void ladder( const TravelSurface& world, V3 offset, const District& district, bool repeated ) {
		TravelSurface frame = world;
		frame.origin -= offset;
		frame.baseZ -= offset.z;
		auto scene = district.staticBounds();
		RigidIndex index;
		index.build( scene );
		constexpr auto count = resources::ChoirAccess::OrganCase.data.ladderRungs;
		static_assert( count <= 64 );
		check( frame.valid() && frame.halfWidth > 29.f &&
				   fabsf( frame.origin.z - frame.baseZ - count * frame.rung ) < .001f,
			   "Rung origin or span" );
		check( fabsf( frame.forward.y ) < 1e-5f && frame.forward.x > .999f, "Rung orientation" );
		highWater = std::max( highWater, district.fixed );
		++ladders;
		for ( unsigned j = 0; j < count; ++j ) {
			const float h = -float( j ) * frame.rung;
			const auto point = [&]( float u, float v, float below ) { return frame.point( u, v, h - below ); };
			constexpr float start = -16.f, end = 9.f, r = .5f;
			const auto a = point( start, 0, 2.f ), b = point( end, 0, 2.f );
			const auto centre = index.sweepSphere( a, b, r );
			check( centre.b != 0, "Missing rung" );
			const auto distance = [&]( const Collision& hit ) {
				return start + ( end - start ) * hit.fraction;
			};
			const float depth = distance( centre );
			if ( fabsf( depth + 3.2f + r ) > .0015f )
				std::fprintf(
					stderr,
					"Rung %u accessible surface %.8g cm expected -3.2 relative to frame at %.8g %.8g %.8g\n", j,
					depth + r, world.origin.x, world.origin.y, world.origin.z );
			check( fabsf( depth + 3.2f + r ) < .0015f, "Missing raised front skin" );
			if ( repeated )
				check( skin[j] == centre.b, "Skin ID changed after rebase" );
			skin[j] = centre.b;
			// Remove the surface from a one-way query. Its backing is
			// 2 mm behind, and must remain independently collidable.
			const auto iron = index.sweepSphere( a, b, r, ~0u, centre.b );
			check( iron.b && iron.b != centre.b && fabsf( distance( iron ) + 3.f + r ) < .0015f,
				   "Missing backing" );
			++removed;
			for ( float side : { -1.f, 1.f } )
				for ( float y : { 0.f, 27.4f, 27.55f, 27.72f, 27.925f, 28.5f } )
					for ( float z : { .25f, .72f, 1.5f, 2.f, 3.f, 3.12f, 3.55f } ) {
						const auto from = point( start, y * side, z ), to = point( end, y * side, z );
						const auto hit = index.sweepSphere( from, to, r );
						const auto direct = sweepSphere( from, to, r, scene );
						check( hit.b && hit.b == direct.b && fabsf( hit.fraction - direct.fraction ) < .00002f,
							   "BVH and exact cast differ" );
						const float outsideY = std::max( 0.f, y - 27.5f ),
									outsideZ = std::max( 0.f, fabsf( z - 2.f ) - 1.f );
						const float d2 = outsideY * outsideY + outsideZ * outsideZ;
						float copper = d2 < r * r ? -3.2f - sqrtf( r * r - d2 ) : 0.f;
						const float expected = std::min( -3.f - r, copper );
						const float miss = fabsf( distance( hit ) - expected );
						worst = std::max( worst, miss );
						check( miss < .0015f, "Collision widened or missed the edge" );
						if ( copper < -3.f - r && d2 > 0.f )
							++corners;
						check( hit.b == ( copper < -3.f - r ? centre.b : iron.b ),
							   "Wrong first surface at seam" );
						++probes;
					}
			const auto opening = index.sweepSphere( point( start, 0, .5f * frame.rung ),
													point( end, 0, .5f * frame.rung ), 2.f );
			check( !opening.b, "Walk exclusion converted to an occupied gap" );
			++free;
			// Start and end on opposite sides in 1/120 s. Check an actual
			// committed rigid contact as well as the read-only cast.
			Body bead;
			bead.id = 27;
			bead.positionCm = a;
			bead.shape.halfCm = { r, r, r };
			bead.shape.kind = Geometry::Sphere;
			bead.velocityMps = { .01f * ( end - start ) / SimulationTick, 0, 0 };
			bead.restitution = 0;
			RigidWorld solve;
			solve.add( bead );
			solve.step( scene, V3{} );
			auto events = solve.contacts();
			check( !events.empty(), "Crossed the lip between solves" );
			const auto& hit = events.front();
			check( hit.b == centre.b && fabsf( hit.fraction - centre.fraction ) < .00015f,
				   "Rigid and cast first surface disagree" );
			check( hit.impulseNs.x < 0.f && hit.relativeMps.x > 0.f && hit.normal.x < -.99f,
				   "Unsigned reaction on rung" );
			const auto* final = solve.find( bead.id );
			check( final && frame.along( final->positionCm ) <= depth + .002f,
				   "Passed through the front face" );
			earliest = std::min( earliest, hit.fraction );
			++rigid;
		}
	}
};
void checkDistrict( City& city, V3 start, Receipt& result ) {
	city.stream( start );
	const auto surfaces = city.supports();
	auto site = std::find_if( surfaces.begin(), surfaces.end(),
							  []( const TravelSurface& s ) { return s.form == TravelSurface::Form::Ladder; } );
	check( site != surfaces.end(), "No registered ladder on page" );
	auto district = std::make_unique<District>();
	auto water = std::make_unique<FluidWorld>();
	auto here = districtOrigin( site->origin );
	bool repeated = false;
	for ( V3 move : { V3{}, V3{ -City::block * .5f, 0, 0 }, V3{ 0, -City::block * .5f, 0 } } ) {
		const auto offset = here + move;
		district->load( city, offset, *water );
		result.ladder( *site, offset, *district, repeated );
		repeated = true;
	}
}
} // namespace
int main() {
	try {
		City city;
		Receipt out;
		checkDistrict( city, {}, out );
		checkDistrict(
			city,
			V3{ float( City::choirX * City::block + 2980 ), float( City::choirY * City::block + 3370 ), 384.f },
			out );
		for ( V3 p : { V3{ 12500, 2500, 0 }, V3{ -12500, -2500, 0 }, V3{ -17500, 12500, 0 },
					   V3{ 12500, -17500, 0 } } ) {
			city.stream( p );
			auto district = std::make_unique<District>();
			auto water = std::make_unique<FluidWorld>();
			district->load( city, districtOrigin( p ), *water );
			out.highWater = std::max( out.highWater, district->fixed );
		}
		check( out.corners && out.ladders == 6 && out.free == out.rigid && out.removed == out.rigid,
			   "Insufficient rung coverage" );
		std::printf( "Ladder contact %u poses %u probes %u rounded %u gaps %u physical %u removed, max error "
					 "%.8g cm first %.7g high water %u/%u\n",
					 out.ladders, out.probes, out.corners, out.free, out.rigid, out.removed, out.worst,
					 out.earliest, out.highWater, District::solidLimit );
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "Ladder contact %s\n", e.what() );
		return 1;
	}
}
