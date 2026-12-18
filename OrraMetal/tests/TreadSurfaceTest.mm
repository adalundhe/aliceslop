// Compare the material used by the liquid solver with the final submitted
// skin on both sides of a contact. The visibility history must use the
// last submitted pose, even if several local intervals elapsed.
#define FVector CarbonFormattingVector
#include "tests/SurfaceProbe.hpp"
#undef FVector
#include "Game/Physics/Press.hpp"
#include "Game/Runtime/Observe.hpp"
#include <cstdio>
#include <stdexcept>
namespace {
using namespace orra;
using namespace physics;
void check( bool v, const char* what ) {
	if ( !v )
		throw std::runtime_error( what );
}
void run() {
	auto pass = std::make_unique<SurfaceProbe>();
	auto& mesh = pass->hero.mesh;
	auto panels = tread::fit( mesh, { 5, 6 }, resources::TreadResponse::Welted.data );
	std::array<std::vector<unsigned>, 2> station;
	std::vector<bool> mark( mesh.vertices.size() );
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const auto& a = mesh.vertices[mesh.indices[i]];
		const int k = a.uv.w == 5 ? 0 : a.uv.w == 6 ? 1 : -1;
		if ( k < 0 )
			continue;
		if ( std::min(
				 { a.p.z, mesh.vertices[mesh.indices[i + 1]].p.z, mesh.vertices[mesh.indices[i + 2]].p.z } ) >=
			 resources::TreadResponse::Welted.data.cutCm )
			continue;
		for ( unsigned j = 0; j < 3; ++j ) {
			const auto v = mesh.indices[i + j];
			if ( !mark[v] ) {
				mark[v] = true;
				station[k].push_back( v );
			}
		}
	}
	for ( int k : { 0, 1 } )
		check( station[k].size() > 150 && panels->sole[k].points.size() > 1000, "Missing evaluated sole" );
	auto city = std::make_unique<City>();
	city->stream( V3{} );
	Cast cast;
	cast.load();
	Rig rig;
	rig.attachEyes( pass->study );
	rig.attachDress( pass->hero.dress );
	rig.attachSettings( pass->hero.settings );
	pass->attachContact( rig );
	cast.step( 0, rig.position, *city );
	std::array<M4, 2> last{};
	unsigned pictures{}, seen{}, rested{}, lifted{}, reset{};
	float error = 0, prior = 0, bad = 0, angle = 0, envelope = 0, below = 0;
	for ( unsigned i = 0; i <= 252; ++i ) {
		if ( i ) {
			const auto wish = i < 74 ? V2{ 1, 0 } : i < 150 ? V2{ .4f, .8f } : V2{};
			rig.stepTick( wish, i < 140, *city, cast, i == 74 );
			cast.step( SimulationTick, rig.position, *city );
		}
		if ( i % 12 && !( i >= 73 && i <= 77 ) && !( i >= 161 && i <= 164 ) )
			continue;
		const bool cut = !pictures || i == 76;
		const auto state = rig.digest();
		pass->update( rig, i, cut );
		const auto* p = pass->read();
		for ( int k : { 0, 1 } ) {
			const auto& m = rig.bones[11 + 3 * k];
			if ( cut )
				last[k] = m;
			float z = 1.e6f;
			for ( const auto v : station[k] ) {
				const auto a = mesh.vertices[v];
				const auto submitted = p[v].pos.xyz;
				const auto q = tread::transform( m, a.p );
				const auto q0 = tread::transform( last[k], a.p );
				const auto n = simd_normalize( simd_mul( m, simd_make_float4( a.n.xyz, 0.f ) ).xyz );
				check( simd_all( simd_abs( submitted ) < 1000.f ) &&
						   simd_all( simd_abs( p[v].prior.xyz ) < 1000.f ) &&
						   simd_length( p[v].normal.xyz ) > .95f && simd_length( n ) > .99f,
					   "Invalid submitted frame" );
				error = std::max( error, simd_distance( submitted, q ) );
				prior = std::max( prior, simd_distance( p[v].prior.xyz, q0 ) );
				if ( !cut )
					bad = std::max( bad, simd_distance( p[v].prior.xyz, q ) );
				angle = std::max( angle, 1.f - simd_dot( n, simd_normalize( p[v].normal.xyz ) ) );
				z = std::min( z, submitted.z );
				++seen;
			}
			const auto world = tread::facing( m, rig.yaw, rig.position );
			float floor = 1.e6f;
			for ( auto a : panels->sole[k].points )
				floor = std::min( floor, tread::transform( world, a ).z );
			envelope = std::max( envelope, std::abs( z + rig.position.z - floor ) );
			below = std::min( below, z + rig.position.z );
			rested += floor < .5f;
			lifted += floor > 5.f;
			last[k] = m;
		}
		++pictures;
		reset += cut;
		check( rig.digest() == state, "Render advanced tread state" );
	}
	std::printf( "Tread skin %u submitted pages, %u paired material corners. Position %.7g cm previous %.7g cm "
				 "dropped-history %.5f cm normal-dot loss %.8g. Envelope max %.6g cm, min vertex %.6g cm, %u "
				 "near %u lifted %u cuts\n",
				 pictures, seen, error, prior, bad, angle, envelope, below, rested, lifted, reset );
	check( rested && lifted && reset == 2 && bad > 2.f, "No airborne, rest or history counterexample" );
	check( error < .0001f && prior < .0001f && angle < .0005f, "Binding diverges from submitted material" );
	// One fine-grid diagonal plus bevel. Report the actual error above.
	check( envelope < .2f, "Sampled surface missed the lowest support" );
}
} // namespace
int main() {
	@autoreleasepool {
		try {
			run();
			puts( "Tread skin passed" );
			return 0;
		} catch ( const std::exception& x ) {
			std::fprintf( stderr, "TreadSurfaceTest %s\n", x.what() );
			return 1;
		}
	}
}
