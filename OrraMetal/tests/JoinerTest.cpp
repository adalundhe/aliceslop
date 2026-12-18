#include "Game/City/TideMark.h"
#include "Game/City/City.hpp"
#include "Game/City/Joiner.h"
#include "Game/Graphs/Generated/Boatyard.hpp"
#include <cassert>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
using namespace orra;
namespace {
using namespace orra::joiner;
void chart() {
	assert( decode( 0 ).key == 0 );
	assert( board( V2{ 1, 1 }, 1900, 1 ) == 0 );
	for ( float l : { .25f, 1.5f, 19.75f, 21.f, 35.5f, 256.5f, 1023.75f } )
		for ( float w : { .25f, 1.5f, 7.f, 21.5f, 150.f, 255.75f } ) {
			if ( w > l )
				continue;
			float key = 0;
			for ( int a : { -1, 1 } )
				for ( int b : { -1, 1 } ) {
					const V2 pos{ a * .5f * l, b * .5f * w };
					auto f = decode( board( pos, l, w ) );
					assert( f.key > 64 && f.key < 5000000.f && ( !key || key == f.key ) );
					key = f.key;
					assert( simd_equal( f.local, V2{ float( a ), float( b ) } ) );
					assert( simd_equal( halfSize( key ), V2{ l * .5f, w * .5f } ) );
					assert( simd_equal( gap( f ), V2{ 0, 0 } ) );
				}
		}
	std::set<unsigned> words;
	unsigned comparisons = 0;
	for ( unsigned slot = 0; slot < 7; ++slot )
		for ( unsigned seal = 0; seal < 3; ++seal )
			for ( unsigned splice = 0; splice < 2; ++splice )
				for ( float space : { 54.f, 57.f, 60.f } )
					for ( unsigned age = 0; age < 128; ++age )
						for ( float damp : { 0.f, .2f, .6f, 1.f } ) {
							float key = 0;
							V2 sum{};
							for ( unsigned i = 0; i < 4; ++i ) {
								float v = caseEnd( i, slot, seal, splice, age / 127.f, space, damp );
								auto f = decode( v );
								assert( v < 0 && f.key >= 5000000 && ( key == 0 || key == f.key ) );
								key = f.key;
								sum += f.local;
								auto m = die( f.key );
								assert( m.slat == slot && m.seal == seal && m.splice == bool( splice ) );
								assert( m.age == age / 127.f && m.stain == damp && m.spacing == space );
								++comparisons;
							}
							assert( words.insert( unsigned( key ) ).second );
							assert( simd_equal( sum, V2{ 0, 0 } ) );
						}
	unsigned areas[3]{};
	for ( unsigned k = 0; k < 3; ++k ) {
		for ( unsigned slot = 0; slot < 7; ++slot ) {
			auto m = die( decode( caseEnd( 0, slot, k, false, .5f, 57, .5f ) ).key );
			for ( int u = -20; u <= 20; u++ )
				for ( int z = -110; z <= 110; z++ ) {
					const float v = edgeOfMark( V2{ u / 20.f, z / 110.f }, m );
					if ( v <= 0 )
						++areas[k];
					if ( std::abs( z ) > 94 || slot == 0 || slot == 6 )
						assert( v > 0 );
				}
		}
		assert( areas[k] > 3800 && areas[k] < 7700 );
	}
	assert( areas[1] > areas[0] && areas[2] > areas[1] );
	float error = 0;
	for ( int i = -2300; i <= 2300; i += 7 )
		for ( int k = -2100; k <= 2100; k += 17 ) {
			const V2 a{ i * .045f, k * .047f };
			auto f = decode( strake( a.x, a.y ) );
			assert( f.key == 64.f );
			error = std::max( error, simd_reduce_max( simd_abs( f.local - a ) ) );
		}
	assert( error < .06252f );
	auto control = graph::Boatyard::evaluate( { 62, 18, .2f, .4f, 0.f, .6f, .2f } );
	auto cut = graph::Boatyard::evaluate( { 0, 0, .8f, .9f, .13f, .21f, .91f } );
	assert( control.damp == 0 && control.chip == 0 && control.rub == 0 && control.crack == 0 );
	assert( cut.chip > .98f && cut.rub > .7f && cut.damp > .7f && cut.crack > .8f );
	printf( "Joiner %u mark round trips, areas %u/%u/%u, maximum tide or sheer error %.6f cm\n", comparisons,
			areas[0], areas[1], areas[2], error );
}
struct Counts {
	unsigned board = 0, keel = 0, painted = 0, other = 0;
	std::set<unsigned> lots;
	void inspect( const Mesh& m ) {
		for ( size_t j = 0; j < m.indices.size(); j += 3 ) {
			auto at = [&]( unsigned i ) -> const Vertex& { return m.vertices.at( m.indices.at( j + i ) ); };
			auto& v = at( 0 );
			if ( v.p.w != 47 || shore::stock( v.p.w, v.uv.w ) != 10 )
				continue;
			auto a = decode( v.uv.z );
			for ( unsigned i = 0; i < 3; ++i ) {
				const Vertex& u = at( i );
				assert( u.p.w == 47 && shore::stock( u.p.w, u.uv.w ) == 10 && decode( u.uv.z ).key == a.key );
				for ( int k = 0; k < 4; ++k )
					assert( std::isfinite( u.uv[k] ) );
			}
			if ( a.key == 0 ) {
				++other;
				continue;
			}
			if ( a.key == 64 ) {
				++keel;
				for ( unsigned k = 0; k < 3; k++ ) {
					const auto& b = at( k );
					const V2 q = decode( b.uv.z ).local;
					const float h = b.p.z - q.x;
					assert( h >= -54.7f && h <= -45.3f );
					assert( b.p.z - q.y > -4.f && b.p.z - q.y < 42.f );
				}
			} else if ( a.key >= 5000000 ) {
				++painted;
				lots.insert( unsigned( a.key ) );
			} else {
				++board;
				const V2 half = halfSize( a.key );
				assert( half.x >= half.y && half.y > 0 );
				for ( unsigned k = 0; k < 3; k++ ) {
					auto first = at( k );
					auto last = at( ( k + 1 ) % 3 );
					const auto d = ( decode( first.uv.z ).local - decode( last.uv.z ).local ) * half;
					assert( std::abs( simd_length( first.p.xyz - last.p.xyz ) - simd_length( d ) ) < .32f );
				}
			}
		}
	}
};
void loaded( int x, int y ) {
	City city;
	std::set<unsigned> lots;
	for ( int detail : { 0, 1, 2 } ) {
		bool seen = false;
		city.stream( V3{ ( x + .5f + detail ) * City::block, ( y + .5f ) * City::block, 0 },
					 [&]( const City::Parcel& p, const Mesh& m ) {
						 if ( p.x != x || p.y != y )
							 return;
						 assert( !seen && p.lod == detail );
						 Counts c;
						 c.inspect( m );
						 if ( detail < 2 ) {
							 assert( c.board > 100 && c.painted == 28 && c.lots.size() == 7 );
							 assert( c.keel == ( detail == 0 ? 384u : 320u ) );
							 if ( detail == 0 )
								 lots = c.lots;
							 else
								 assert( c.lots == lots );
						 } else
							 assert( !c.painted && !c.keel );
						 printf( "Quay %d,%d level%d. Stock %u, strakes %u, marked %u, free shapes %u\n", x, y,
								 detail, c.board, c.keel, c.painted, c.other );
						 seen = true;
					 } );
		assert( seen );
	}
}
} // namespace
int main() {
	chart();
	loaded( 2, 0 );
	loaded( 12, -1 );
}
