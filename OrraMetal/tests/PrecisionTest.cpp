#include "Game/Physics/RigidQuery.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>
using namespace orra;
using namespace orra::physics;
namespace {
using D = simd_double3;
D wide( V3 p ) {
	return { p.x, p.y, p.z };
}
struct Verdict {
	unsigned misses{}, falseHits{}, contacts{}, total{};
	double worstMm{};
};
// Minimize squared distance to the entire solid using only a rotation and
// closest point. No face split, rounded slab test or float root is shared.
double witness( const Collider& c, V3 from, V3 to, float radius ) {
	const auto v = c.rotation;
	const auto q = simd_normalize( simd_quaternion( simd_double4{ v.x, v.y, v.z, v.w } ) );
	const D r = wide( c.shape.halfCm ), o = wide( c.positionCm );
	const D p = simd_act( simd_conjugate( q ), wide( from ) - o );
	const D d = simd_act( simd_conjugate( q ), wide( to ) - wide( from ) );
	auto gap = [&]( double t ) {
		const auto x = p + d * t;
		return x - simd_clamp( x, -r, r );
	};
	double l = 0, h = 1;
	for ( int i = 0; i < 50; ++i ) {
		double t = ( l + h ) * .5;
		if ( simd_dot( gap( t ), d ) < 0 )
			l = t;
		else
			h = t;
	}
	const double rr = double( radius ) * radius;
	if ( simd_length_squared( gap( h ) ) > rr )
		return 2.;
	l = 0.;
	for ( int i = 0; i < 50; ++i ) {
		double t = ( l + h ) * .5;
		if ( simd_length_squared( gap( t ) ) > rr )
			l = t;
		else
			h = t;
	}
	return h;
}
void verify( Verdict& v, const RigidIndex& index, const Collider& c, V3 from, V3 to, float radius ) {
	const double exact = witness( c, from, to, radius );
	const auto hit = index.sweepSphere( from, to, radius );
	++v.total;
	if ( ( exact <= 1. ) != ( hit.b != 0 ) ) {
		if ( hit.b )
			++v.falseHits;
		else
			++v.misses;
		if ( v.misses + v.falseHits <= 3 )
			std::printf( "Witness discrepancy %u at %.7g cm, t %.12f, reported %llu/%.9f\n", v.total,
						 double( radius ), exact, (unsigned long long)hit.b, double( hit.fraction ) );
		return;
	}
	if ( !hit.b )
		return;
	++v.contacts;
	if ( hit.b != c.id ||
		 !( hit.fraction >= 0 && hit.fraction <= 1 && std::abs( simd_length( hit.normal ) - 1.f ) < .001f ) )
		throw std::runtime_error( "Invalid cast witness" );
	const double mm = 10. * simd_distance( wide( from ), wide( to ) ) * std::abs( exact - hit.fraction );
	v.worstMm = std::max( v.worstMm, mm );
}
} // namespace
int main() {
	Verdict result;
	RigidIndex index;
	for ( int family = 0; family < 3; ++family )
		for ( int i = 0; i < 97; ++i ) {
			Collider c;
			c.id = static_cast<unsigned>( 100 + i );
			c.shape = { Geometry::Box, { 22.47f, 15.062f, 71.19f } };
			c.positionCm = V3{ float( i % 15 ) * 95.f - 720.f, float( i % 11 ) * 110.f - 600.f, 160.f };
			V3 axis = family == 0 ? V3{ 0, 0, 1 }
								  : simd_normalize( V3{ .8f + float( i % 13 ), .21f + float( i % 7 ),
														float( i % 3 ) - 1.f } );
			const auto q = simd_quaternion( .12341f + float( i ) * .5343f, axis );
			c.rotation = q.vector;
			if ( family == 2 )
				c.rotation *= -1.000062f; // valid normalized-input tolerance
			index.build( { &c, 1 } );
			for ( float radius : { .056f, .192f, 2.5f, 16.f } )
				for ( int j = 0; j < 16; ++j )
					for ( float m : { .000001f, .00002f, .001f } ) {
						float angle = .073f + float( j & 3 ) * .435f;
						V3 half = c.shape.halfCm;
						const float d = radius + ( j & 4 ? m : -m );
						V3 p = { ( half.x + std::cos( angle ) * d ) * ( j & 8 ? 1.f : -1.f ),
								 half.y + std::sin( angle ) * d, half.z + 44.f };
						V3 from = c.positionCm + simd_act( q, p );
						p.z = -half.z - 35.f;
						V3 to = c.positionCm + simd_act( q, p );
						verify( result, index, c, from, to, radius );
					}
		}
	std::printf( "Rotated edges %u tested %u hits %u missed %u false, worst travel error %.7f mm\n",
				 result.total, result.contacts, result.misses, result.falseHits, result.worstMm );
	std::fflush( stdout );
	return ( result.misses || result.falseHits || result.worstMm > .0015 || result.contacts < 12000 ) ? 1 : 0;
}
