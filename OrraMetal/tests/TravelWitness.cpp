#include <Physics/Boundary.hpp>
#ifndef ORRA_PLAIN_TRAVEL
#include <Physics/TravelCapture.hpp>
#include <Physics/TravelRead.hpp>
#include <Physics/Arrivals.hpp>
#endif
#include <cmath>
#include <memory>
#include <cstdio>
#include <cstdlib>
#include <bit>
#include <stdexcept>
using namespace orra;
using namespace orra::physics;
void check( bool test, const char* message ) {
	if ( !test )
		throw std::runtime_error( message );
}

#ifndef ORRA_PLAIN_TRAVEL
struct Readback {
	unsigned rows{};
	void update( const exchange::Batch& b ) {
		check( b.rows.size() == 1 && b.payment.has_value() && exchange::valid( b ), "bad constraint row" );
		const auto& r = b.rows[0];
		check( r.impulse && r.relativeBeforeMps && r.relativeAfterMps && r.a.owner == 123 && r.tick == 301 &&
				   !r.a.allocated && !r.a.areaCm2 && !r.a.chart && !r.b.allocated,
			   "unsupported authority" );
		if ( b.source == exchange::Source::Support ) {
			check( r.a.feature == 42 && r.b.owner == 11 && r.impulse->normalNs == 128 &&
					   b.payment->dissipatedJ == 128. && r.fraction == .25 && r.pointCm.z == 10 &&
					   r.relativeAfterMps->x == 3 && r.relativeAfterMps->z == 0.f,
				   "landing receipt differs" );
		} else
			check( b.source == exchange::Source::Travel && r.b.material && r.a.feature == 0,
				   "unregistered material" );
		++rows;
	}
};
const travel::Frame solved{ 301, 88, 123, 66, 77, V3{ 700.f, 0, -10.f } };
void landingControl() {
	auto queue = std::make_unique<Arrivals>();
	Touchdown hit{ 1, V3{ 700, 810, 0 }, V3{ 3, 1, -2 }, .25f, 64.f };
	queue->landing( 123, 42, 11, Material::Iron, hit );
	Readback reader{};
	auto visit = [&]( const Arrival& a ) {
		check( travel::landing( solved, 0, a, reader ), "missed delivery" );
		auto wrong = solved;
		wrong.binding = 0;
		check( !travel::landing( wrong, 0, a, reader ), "unbound response" );
		wrong = solved;
		wrong.receiver = 456;
		check( !travel::landing( wrong, 0, a, reader ), "changed body" );
		auto no = a;
		no.appliedToRecipient = false;
		check( !travel::landing( solved, 0, no, reader ), "uncommitted" );
		no = a;
		no.cause = Arrival::Cause::Dynamic;
		check( !travel::landing( solved, 0, no, reader ), "wrong provider" );
	};
	check( queue->deliver( visit ) == 1 && queue->deliver( visit ) == 0 && reader.rows == 1,
		   "duplicate landing" );
	hit.relativeMps.z = 2;
	queue->landing( 123, 42, 11, Material::Iron, hit );
	check( queue->deliver( visit ) == 0, "upward" );
	printf( "One committed landing, 128 Ns and 128 J, no chart or allocated damage, 5 negative controls\n" );
}
#endif
int main() {
	setvbuf( stdout, nullptr, _IONBF, 0 );
	auto city = std::make_unique<City>();
	city->startWeather( 104 );
#ifndef ORRA_PLAIN_TRAVEL
	landingControl();
#endif
	uint64_t digest = 0xcbf29ce484222325ULL;
	for ( const V2 lot : { V2{ 0, 0 }, V2{ 2, 0 }, V2{ 7, -2 }, V2{ -4, -1 } } ) {
		city->stream( simd_make_float3( ( lot + V2{ .5f, .5f } ) * City::block, 0 ) );
		int swept = 0, matched = 0;
		for ( auto p : city->parcels() ) {
			if ( p.x != lot.x || p.y != lot.y )
				continue;
			const auto list = city->boundaries( p );
			for ( uint32_t raw = 0; raw < list.size(); ++raw ) {
				auto b = list[raw];
				const auto c = boundaryCentre( p, b );
				if ( b.matter == City::Matter::Water || c.z + b.half.z <= 16.f || c.z - b.half.z >= 165.f )
					continue;
				for ( float height : { 165.f, 138.f, 161.25f } )
					for ( int k = 0; k < 2; ++k )
						for ( float s : { -1.f, 1.f } ) {
							if ( b.half[1 - k] < 1.f )
								continue;
							auto old = c;
							old.z = 0;
							old[k] = c[k] + s * ( b.half[k] + 29.f );
							auto to = old;
							to[1 - k] += .25f;
							to[k] -= s * 3.f;
							const auto after = city->travel( old, to, 28, height );
							if ( height == 165.f )
								check( simd_all( after == city->collide( old, to, 28 ) ),
									   "standing travel mismatch" );
							for ( int j = 0; j < 3; ++j )
								digest = ( digest ^ std::bit_cast<uint32_t>( after[j] ) ) * 1099511628211ULL;
							++swept;
#ifndef ORRA_PLAIN_TRAVEL
							travel::Trace t;
							t.old = old;
							t.afterCast = t.proposed = to;
							t.dt = 1. / 120.;
							t.kg = 63.;
							t.afterTravel = city->measuredTravel( old, to, 28, height, t );
							check( simd_all( t.afterTravel == after ), "changed sweep" );
							V3 before = ( to - old ) * 120.f;
							if ( after[k] == to[k] ) {
								check( !t.axes[k], "contact on free move" );
								continue;
							}
							const double achieved = ( after[k] - old[k] ) / t.dt;
							const double clipped = std::clamp( achieved, std::min( double( before[k] ), 0. ),
															   std::max( double( before[k] ), 0. ) );
							t.record( k, after, {}, before.x, before.y, clipped );
							if ( !t.settled.count )
								continue;
							const auto& r = t.settled.rows()[0];
							if ( r.surface != boundaryId( p, raw ) )
								continue;
							++matched;
							Readback rb{};
							check( r.face.material == boundaryMaterial( b.matter ) &&
									   travel::wall( solved, 0, r, rb ) && rb.rows == 1,
								   "rejected stop" );
							const auto edge = c[k] + s * b.half[k];
							check( r.axisPointCm[k] == edge && r.face.normal[k] == s && r.zMaxCm > r.zMinCm &&
									   simd_all( r.supportMps == V3{} ),
								   "wrong plane" );
							check( std::abs( r.axisFraction - 1. / 3. ) < .001 && r.beganApart(),
								   "wrong fraction" );
							check( std::abs( r.normalNs - 151.2 ) < .001 &&
									   std::abs( r.removedJ - 362.88 ) < .001,
								   "wrong bounded load" );
							check( r.relativeAfterMps[1 - k] == r.relativeBeforeMps[1 - k] &&
									   std::abs( r.relativeBeforeMps[1 - k] - .30f ) < 1.e-4,
								   "lost tangent" );
							auto invalid = [&]( auto change ) {
								auto q = t;
								q.settled = {};
								V3 at = after;
								FlightInterval f{};
								double bound = clipped;
								change( q, at, f, bound );
								q.record( k, at, f, before.x, before.y, bound );
								check( !q.settled.count, "spurious issuance" );
							};
							invalid( []( auto& q, V3&, auto&, double& ) { q.afterCast.x += 1.f; } );
							invalid( []( auto&, V3& v, auto&, double& ) { v.y += 1.f; } );
							invalid( []( auto&, V3&, auto& f, double& ) { f.capped = true; } );
							invalid( [&]( auto&, V3&, auto&, double& b0 ) { b0 = before[k]; } );
							invalid( [&]( auto& q, V3&, auto&, double& ) { q.axes[k].raw = UINT32_MAX; } );
							invalid( [&]( auto& q, V3&, auto& f, double& ) {
								q.aloft = true;
								q.old.z = float( r.face.highCm.z + 100. );
								f.heightCm = q.old.z - .5 * gravityCm * q.dt * q.dt;
							} );
							invalid( [&]( auto& q, V3&, auto&, double& ) {
								q.axes[k].lowCm[1 - k] = r.axisPointCm[1 - k] + .01f;
							} );
#endif
						}
			}
		}
		printf( "Parcel %g %g swept %d registered %d hash %llx\n", lot.x, lot.y, swept, matched,
				(unsigned long long)digest );
		check( swept > 0, "no sweep" );
#ifndef ORRA_PLAIN_TRAVEL
		check( matched > 0, "no physical response" );
#endif
	}
}
