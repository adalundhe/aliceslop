#include "Physics/Fluid.hpp"
#include "Physics/Submission.hpp"
#include <cstdio>
#include <stdexcept>
using namespace orra;
using namespace orra::physics;
namespace {
void require( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}

void exchange() {
	const FluidBox basin{ 1, { -450, -450, -200 }, { 450, 450, 0 } };
	FluidWorld a;
	Particles f;
	require( a.setWater( { &basin, 1 } ), "fixture" );
	a.drive( 872, V3{ 0, 0, 6 }, 5 );
	a.step( earth );
	require( !a.balance().airborneKg && f.active().empty(), "quiet reach launched matter" );
	a.drive( 872, V3{ 0, 0, 3 }, 5, true );
	water::Cargo first;
	auto admit = [&]( const water::Splash& e ) {
		if ( !first.id )
			first = e.cargo;
		return f.admit( e );
	};
	const unsigned launches = a.drainSplashes( earth, admit );
	require( launches && launches == f.active().size() && !a.drainSplashes( earth, admit ),
			 "duplicate launch" );
	double kilograms = 0;
	for ( const auto& q : f.active() ) {
		require( q.material == Material::Spray && q.cargo.id && q.cargo.kg > 0 && !q.precipitation &&
					 q.massKg() == float( q.cargo.kg ) && std::abs( q.start - 1.f / 3.f ) < 2.e-6f,
				 "incomplete cargo" );
		kilograms += q.cargo.kg;
	}
	require( std::abs( a.balance().airborneKg - kilograms ) < 1.e-15, "missing airborne load" );
	auto reverse = f;
	auto b = a;
	RigidIndex scene;
	scene.build( {} );
	weather::Exposure dry;
	int n = 0;
	for ( ; n < 230 && !f.active().empty(); ++n ) {
		f.step( scene, a, dry, earth );
		reverse.stepBatch( scene, b, dry, earth, nullptr, nullptr, []( size_t count, auto action ) {
			while ( count )
				action( --count );
		} );
		a.step( earth );
		b.step( earth );
		require( f.digest() == reverse.digest() && a.digest() == b.digest(), "job order changed water" );
		double outstanding = 0;
		for ( const auto& q : f.active() )
			outstanding += q.cargo.kg;
		require( std::abs( a.balance().airborneKg - outstanding ) < 1.e-14, "stale airborne load" );
	}
	require( f.active().empty() && f.immersed() == launches && a.balance().exportedKg == 0,
			 "unreturned spray" );
	require( !a.settle( first, {}, {} ), "replayed cargo" );
	require( a.balance().rainM3 == 0 && std::abs( a.balance().sprayM3 ) < 1.e-14,
			 "spray counted as atmosphere" );
	std::printf( "Spray %u trajectories, %.9f g, %u liquid returns in %d intervals, exact reversed commit\n",
				 launches, kilograms * 1000, f.immersed(), n );
}

void exposure() {
	Particles p;
	weather::Exposure weather;
	weather.rain = 1;
	for ( int i = 0; i < 15; ++i )
		p.weather( weather, { 0, 0, 0 }, 18 );
	const unsigned weatherCount = unsigned( p.active().size() );
	require( weatherCount, "rain fixture" );
	p.emit( { 19, Material::Spray, {}, { 0, 0, 1 }, {}, 10, 1, .5f } );
	const auto n = p.active().size();
	require( n > weatherCount, "missing liquid" );
	std::vector<ParticleInstance> items( n );
	Submission cache;
	auto submitted = cache.write( items, {}, true, {}, {}, p.active(), {}, {}, true );
	require( submitted.transparent == n - weatherCount && !submitted.opaque, "rain and tracer overlap" );
	for ( size_t i = 0; i < n - weatherCount; ++i )
		require( items[i].exposure.z == 1.f, "non-atmospheric drops multiplied" );
	submitted = cache.write( items, {}, false, {}, {}, p.active() );
	require( submitted.transparent == n, "missing standalone rain" );
	unsigned matched = 0;
	for ( const auto& it : items )
		matched += it.prior.w > 0;
	require( matched == n - weatherCount, "submitted history leaked into a hidden draw" );
}
} // namespace
int main() {
	exchange();
	exposure();
	return 0;
}
