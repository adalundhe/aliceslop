// Link with City.o and its usual dependencies, run at the project root.
#include "Game/City/City.hpp"
#include "Game/Lighting/Casement.h"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace orra;
namespace {
struct Chart {
	int code, u, v;
	int level() const { return ( code - 1 ) / 4; }
	int family() const { return ( code - 1 ) % 4; }
};
Chart chart( const Vertex& v ) {
	// The material selects the chart first, as in chartedGeometry.
	// Boards use negative words too, including hulls and cargo ends.
	if ( v.p.w != 45 || v.uv.z > -65536.f )
		return {};
	assert( v.p.w == 45 && v.uv.w > 0 && v.uv.w < 0x1p24f && std::trunc( v.uv.w ) == v.uv.w && v.n.w == .23f );
	assert( v.c.w == 0 || v.c.w == .96f );
	assert( v.uv.z >= -float( 13 << 16 ) && std::trunc( v.uv.z ) == v.uv.z );
	const int word = int( -v.uv.z );
	Chart q{ word >> 16, ( word >> 8 ) & 255, word & 255 };
	assert( q.code <= 12 && q.u <= 254 && q.v <= 254 );
	const auto room = casement::decode( q.code, v.uv.w, v.c.w > 0 );
	assert( room.width > 0 && room.spring > 0 && room.pattern < 256 );
	return q;
}
// Check the backs of the east court and the west return, which face -X.
// The runtime camera projects +Y to the right in this orientation.
struct Opening {
	int family = -1, verts = 0, frame = 0, bars = 0, left = 0, right = 0;
	float emission = -1, metrics = -1;
	void observe( const Vertex& v, float depth, int level ) {
		if ( v.p.w == 43 && std::abs( depth - ( level == 0 ? 15 : 8 ) ) < .05f )
			++frame;
		if ( v.p.w == 44 && v.n.x < -.99f && ( std::abs( depth - 7 ) < .05f || std::abs( depth - 9 ) < .05f ) )
			++bars;
		if ( std::abs( depth - 2 ) > .05f || v.p.w != 45 )
			return;
		auto q = chart( v );
		assert( q.code && q.level() == level && v.n.x < -.99f );
		if ( !verts ) {
			family = q.family();
			emission = v.c.w;
			metrics = v.uv.w;
		}
		assert( family == q.family() && emission == v.c.w && metrics == v.uv.w );
		if ( v.p.z == 460 ) {
			assert( q.v == 0 );
			left += q.u == 0;
			right += q.u == 254;
		}
		++verts;
	}
	void check( int level ) const {
		assert( left == 1 && right == 1 );
		assert( verts == ( level < 2 ? 12 : emission > 0 ? 4 : 8 ) );
		assert( level == 2 ? !frame && !bars : frame >= 12 && bars >= 8 );
	}
};
} // namespace

int main() {
	City city;
	Vertex wrong{};
	wrong.uv.z = -float( 1u << 16 );
	wrong.uv.w = casement::measurements( 99, 135, 1 );
	wrong.n.w = .23f;
	wrong.p.w = 47;
	assert( !chart( wrong ).code );
	wrong.p.w = 45;
	assert( chart( wrong ).code == 1 );
	std::array<Opening, 3> street{}, court{};
	unsigned tags = 0, fixtures = 0, control = 0, negative = 0, quay = 0;
	std::array<unsigned, 12> variants{};
	for ( int level : { 0, 1, 2 } ) {
		bool seen = false;
		const V3 eye{ 2500.f + 5000 * level, level ? 2500.f : 7500.f, 0 };
		city.stream( eye, [&]( const City::Parcel& p, const Mesh& mesh ) {
			const bool chapel = p.x == 0 && p.y == 0;
			const bool mews = p.x == 0 && p.y == 1;
			if ( mews ) {
				seen = true;
				assert( p.lod == level );
			}
			unsigned dock = 0, hot = 0;
			for ( const auto& v : mesh.vertices ) {
				if ( v.p.w == 45 && v.uv.w < 0 ) {
					++fixtures;
					assert( v.c.w >= 2 && !chart( v ).code && -v.uv.w <= city.lightCount( p ) );
				}
				if ( chapel && v.p.w == 45 ) {
					++control;
					assert( !chart( v ).code );
				}
				if ( mews && v.p.z >= 460 && v.p.z <= 755 ) {
					if ( v.p.y > 1200 && v.p.y < 1550 )
						street[level].observe( v, 700 - v.p.x, level );
					if ( v.p.y > 2200 && v.p.y < 2400 )
						court[level].observe( v, 700 + 2.f * 3580 / 3 - v.p.x, level );
				}
				auto q = chart( v );
				if ( !q.code )
					continue;
				assert( q.level() >= std::min( p.lod, 2 ) && ( p.lod != 3 || v.c.w > 0 ) );
				++variants.at( q.code - 1 );
				negative += p.x < 0 && p.y < 0;
				const V3 world = p.origin + v.p.xyz;
				const V2 plane = std::abs( v.n.x ) > .65f ? world.yz : world.xz;
				assert( simd_distance( .01f * plane, v.uv.xy ) < .002f );
				if ( p.x == 2 && p.y == 0 && p.lod < 2 ) {
					// The new southern tenancies have flat heads and distinct area.
					if ( v.p.y < 1500 ) {
						assert( v.c.w == 0 && q.level() == ( p.lod ? 2 : 0 ) );
						continue;
					}
					assert( v.p.y == 3581 && v.n.y < -.99f && q.level() == p.lod );
					++dock;
					hot += v.c.w > 0;
				}
			}
			if ( p.x == 2 && p.y == 0 && p.lod < 2 ) {
				assert( dock == 9 * 12 && hot == 7 * 12 );
				quay |= 1u << p.lod;
			}
			for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
				auto at = [&]( int k ) { return chart( mesh.vertices.at( mesh.indices[i + k] ) ); };
				const auto a = at( 0 ), b = at( 1 ), c = at( 2 );
				assert( a.code == b.code && a.code == c.code );
				if ( a.code ) {
					auto metrics = [&]( int k ) { return mesh.vertices.at( mesh.indices[i + k] ).uv.w; };
					assert( metrics( 0 ) == metrics( 1 ) && metrics( 0 ) == metrics( 2 ) );
					// Winding points out of the wall. U points right in the runtime camera.
					assert( ( b.u - a.u ) * ( c.v - a.v ) - ( b.v - a.v ) * ( c.u - a.u ) < 0 );
					++tags;
				}
			}
		} );
		assert( seen );
		street[level].check( level );
		assert( street[level].metrics == street[0].metrics );
		assert( street[level].family == street[0].family && street[level].emission == street[0].emission );
		if ( level < 2 ) {
			court[level].check( level );
			assert( court[level].metrics == court[0].metrics );
			assert( court[level].family == court[0].family && court[level].emission == 0 );
		} else
			assert( !court[level].verts );
	}
	assert( tags && negative && control && fixtures && quay == 3 );
	for ( auto n : variants )
		assert( n );
	std::printf( "%u tagged triangles, %u fixture and %u chapel glass control vertices\n", tags, fixtures,
				 control );
}
