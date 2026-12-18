#include "Game/City/TideMark.h"
#include "Game/City/City.hpp"
#include "Resources/Generated/Quarry.hpp"
#include "Game/Graphs/Generated/BuildingSkin.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <set>

using namespace orra;
namespace {
struct Coverage {
	unsigned boards = 0, diagonal = 0, abutments = 0, courses = 0, carvings = 0, lips = 0, lit = 0;
	std::set<int> boardsUsed;
	void inspect( const Mesh& mesh ) {
		using namespace resources::Quarry;
		for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
			const auto& a = mesh.vertices.at( mesh.indices.at( i ) );
			const auto& b = mesh.vertices.at( mesh.indices.at( i + 1 ) );
			const auto& c = mesh.vertices.at( mesh.indices.at( i + 2 ) );
			if ( a.p.w == 45 && a.uv.w < 0.f ) {
				assert( a.c.w > 0 );
				++lit;
			}
			if ( a.p.w == 48 && a.uv.w > 0.f )
				++lips;
			if ( a.p.w == 40 && a.uv.w == 12.f )
				++carvings;
			if ( a.p.w == 43 && shore::stock( a.p.w, a.uv.w ) == 8.f ) {
				assert( std::abs( a.n.z ) <= .14f );
				++abutments;
			}
			const bool slate = a.p.w == 46 && a.uv.w == 9.f;
			const bool oak = a.p.w == 47 && shore::stock( a.p.w, a.uv.w ) == 10.f;
			if ( !slate && !oak )
				continue;
			assert( b.p.w == a.p.w && c.p.w == a.p.w && b.uv.w == a.uv.w && c.uv.w == a.uv.w );
			const V2 scale = slate ? V2{ Countess.data.widthCm, Countess.data.heightCm }
								   : V2{ Stock.data.heightCm, Stock.data.heightCm };
			for ( const Vertex* v : { &b, &c } ) {
				const V3 edge = v->p.xyz - a.p.xyz;
				const V2 chart = ( v->uv.xy - a.uv.xy ) * scale;
				const float distance = simd_length( edge ), measured = simd_length( chart );
				assert( std::isfinite( measured ) );
				// The furthest parcels were generated as single-precision
				// world coordinates. Each endpoint can move by half a ULP.
				const float allowance = .19f;
				assert( measured <= distance + allowance );
				if ( slate ) {
					assert( a.n.z > 0.f );
					assert( std::abs( distance - measured ) < allowance );
					if ( edge.z > 1.f )
						assert( chart.y < -.1f );
					if ( edge.z < -1.f )
						assert( chart.y > .1f );
					if ( edge.z == 0.f )
						assert( std::abs( chart.y ) < allowance );
				} else if ( std::abs( edge.z ) > 20.f && simd_length( edge.xy ) > 20.f &&
							std::abs( chart.y ) < .05f ) {
					assert( std::abs( std::abs( chart.x ) - distance ) < allowance );
					++diagonal;
				}
			}
			if ( slate )
				++courses;
			if ( oak ) {
				++boards;
				boardsUsed.insert( int( std::floor( 4096.f * a.uv.x ) ) );
			}
		}
	}
};

void dirt() {
	using namespace graph::BuildingSkin;
	for ( int j = 0; j <= 32; ++j ) {
		const float wet = float( j ) / 32;
		const auto lower = evaluate( { 0, wet, .52f, .5f, 1 } );
		const auto limit = evaluate( { 130, wet, .52f, .5f, 1 } );
		const auto flat = evaluate( { 0, wet, .52f, .5f, 0 } );
		const auto clean = evaluate( { 0, wet, .52f, 1, 1 } );
		const auto edge = evaluate( { 14 + 90 * wet, wet, .52f, .5f, 1 } );
		assert( lower.toe > limit.toe && limit.toe == 0 && flat.toe == 0 && flat.bloom == 0 );
		assert( lower.soot > clean.soot && lower.bloom <= edge.bloom );
	}
}
} // namespace
int main() {
	dirt();
	Coverage total;
	City city;
	for ( V3 pos : { V3{}, V3{ 12500, 2500, 0 }, V3{ -495000, 140000, 0 }, V3{ 195000, 345000, 0 } } ) {
		city.stream( pos, [&]( const City::Parcel&, const Mesh& mesh ) { total.inspect( mesh ); } );
	}
	std::printf( "Stock. %u board triangles, %u oblique grain edges, %zu U origins, %u wall, %u roof, %u "
				 "arcade. %u water, %u linked emitters.\n",
				 total.boards, total.diagonal, total.boardsUsed.size(), total.abutments, total.courses,
				 total.carvings, total.lips, total.lit );
	assert( total.boards && total.diagonal && total.boardsUsed.size() > 128 );
	assert( total.abutments && total.courses && total.carvings && total.lips && total.lit );
}
