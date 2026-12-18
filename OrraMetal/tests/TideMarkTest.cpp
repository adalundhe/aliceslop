#include "Game/City/City.hpp"
#include "Game/Environment/StormRelief.hpp"
#include "Game/City/Backwater.hpp"
#include "Game/Graphs/Generated/ContactLine.hpp"
#include "Game/City/TideMark.h"
#include <cassert>
#include <cstdio>

using namespace orra;
namespace {
constexpr float datum = City::Reach::datumCm;
struct Audit {
	size_t wall{}, pile{}, planks{}, landing{}, other{}, error{};
};
Audit tally( const Mesh& mesh, V3 toLot ) {
	Audit out;
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const Vertex& a = mesh.vertices[mesh.indices[i]];
		if ( !shore::marked( a.p.w, a.uv.w ) ) {
			++out.other;
			continue;
		}
		for ( unsigned j = 0; j < 3; ++j ) {
			const auto& v = mesh.vertices[mesh.indices[i + j]];
			if ( v.p.w != a.p.w || v.uv.w != a.uv.w || shore::level( v.uv.w ) != datum ||
				 !simd_equal( v.n.xyz, a.n.xyz ) )
				++out.error;
		}
		const auto key = shore::stock( a.p.w, a.uv.w );
		const V3 local = a.p.xyz + toLot;
		if ( a.p.w == 43 ) {
			++out.wall;
			if ( key != 8 || a.n.z != 0 || simd_dot( a.n.xy, V2{ 2500, 2535 } - local.xy ) < 400.f )
				++out.error;
		} else if ( a.p.w == 47 ) {
			if ( key != 10 )
				++out.error;
			if ( local.x >= 2840 && local.x <= 3940 && local.y >= 1760 && local.y <= 2330 ) {
				++out.landing;
				const V2 point = ( a.p.xy + mesh.vertices[mesh.indices[i + 1]].p.xy +
								   mesh.vertices[mesh.indices[i + 2]].p.xy ) /
									 3.f +
								 toLot.xy;
				auto in = []( V2 p ) {
					using T = environment::Backwater;
					for ( auto& post : T::piles )
						if ( post.contains( p ) )
							return true;
					return T::west.contains( p ) || T::north.contains( p ) || T::east.contains( p );
				};
				if ( a.n.z != 0 || !in( point - a.n.xy ) || in( point + a.n.xy ) )
					++out.error;
			} else if ( a.uv.z < 0 ) {
				++out.planks;
				if ( simd_dot( a.n.xy, local.xy - V2{ 1725, 3000 } ) < 70.f )
					++out.error;
			} else {
				++out.pile;
				const V2 c{ local.x < 1725 ? 1467.f : 1983.f, local.y < 3000 ? 2766.f : 3234.f };
				if ( a.n.z != 0 || simd_dot( a.n.xy, local.xy - c ) < 11.98f )
					++out.error;
			}
		} else
			++out.error;
	}
	return out;
}
void inspect( int x, int y ) {
	City city;
	const V3 low{ City::block * x, City::block * y, 0 };
	const auto r = City::reach( x, y );
	for ( int lod : { 0, 1, 2 } ) {
		bool done = false;
		city.stream(
			low + V3{ 2500, 2500 + City::block * lod, 0 }, [&]( const City::Parcel& p, const Mesh& m ) {
				if ( p.x != x || p.y != y )
					return;
				assert( p.lod == lod );
				const auto stats = tally( m, p.origin - low );
				std::printf( "Stock (%d,%d) LOD%d wall %zu piles %zu planks %zu other %zu errors %zu\n", x, y,
							 lod, stats.wall, stats.pile, stats.planks, stats.other, stats.error );
				assert( !stats.error && stats.other );
				assert( stats.wall == ( lod < 2 ? 2u * ( 6 + 3 * environment::StormRelief::present( x, y, r ) +
														 ( r.left > 0 ) + ( r.right < City::block ) )
												: 0 ) );
				assert( stats.pile == ( lod < 2 ? 32u : 0u ) );
				assert( stats.landing == ( lod < 2 && environment::Backwater::present( r ) ? 52u : 0u ) );
				assert( stats.planks == ( lod == 0 ? 384u : lod == 1 ? 320u : 0u ) );
				if ( lod == 0 ) {
					Mesh changed;
					for ( size_t j = 0; j < m.indices.size(); j += 3 ) {
						auto first = m.vertices[m.indices[j]];
						if ( !shore::marked( first.p.w, first.uv.w ) || first.p.w != 43 )
							continue;
						for ( unsigned k = 0; k < 3; ++k )
							changed.vertices.push_back( m.vertices[m.indices[j + k]] );
						changed.indices = { 0, 1, 2 };
						break;
					}
					assert( changed.indices.size() == 3 );
					changed.vertices[1].uv.w = 8.f;
					assert( tally( changed, p.origin - low ).error == 1 );
					changed.vertices[1].uv.w = changed.vertices[0].uv.w;
					for ( auto& a : changed.vertices )
						a.n.xyz = -a.n.xyz;
					assert( tally( changed, p.origin - low ).error == 1 );
				}
				done = true;
			} );
		assert( done );
	}
}
} // namespace
int main() {
	for ( float mat : { 0.f, 43.f, 45.f, 47.f, 48.f } )
		for ( float raw : { -14.f, 0.f, 8.f, 10.f, 11.f, 200.f, 65536.f } ) {
			assert( !shore::marked( mat, raw ) && shore::stock( mat, raw ) == raw );
		}
	for ( float mat : { 0.f, 45.f, 48.f } )
		assert( !shore::marked( mat, shore::centre + datum ) );
	for ( float z : { -2000.f, -57.f, 0.f, 125.375f, 1024.f } )
		assert( shore::level( shore::centre + z ) == z );
	unsigned n = 0;
	for ( bool wood : { true, false } )
		for ( float span : { .001f, .05f, .5f, 1.f, 16.f, 60.f } )
			for ( int grain = -2; grain <= 22; ++grain ) {
				float last = 1.f, lastWet = 1.f;
				for ( int j = -2048; j <= 2048; ++j ) {
					const auto s = graph::ContactLine::evaluate( { j / 32.f, span, grain / 20.f, wood } );
					assert( s.pore <= last + .00001f && s.coverage <= lastWet + .00001f );
					assert( s.coverage >= 0 && s.pore <= 1 && s.coverage <= s.pore + .00001f );
					if ( j == -2048 )
						assert( s.coverage == 1 && s.pore == 1 );
					if ( j == 2048 )
						assert( s.coverage == 0 && s.pore == 0 );
					last = s.pore;
					lastWet = s.coverage;
					++n;
				}
			}
	printf( "Contact through %u wet, immersed and dry transitions\n", n );
	inspect( 2, 0 );
	inspect( 3, 0 );
	inspect( 3, 2 );
	inspect( 7, -2 );
}
