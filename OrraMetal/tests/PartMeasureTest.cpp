#include "Game/Environment/PartMeasure.hpp"
#include <cstdio>
#include <iostream>
#include <fstream>
#include <cstring>
#include <vector>
#include <zlib.h>
#include <stdexcept>
using namespace orra;
using namespace orra::environment::parts;
static void require( bool ok ) {
	if ( !ok )
		throw std::runtime_error( "Failed part measurement" );
}
static bool near( double x, double y ) {
	return std::abs( x - y ) <= 1.e-8 * std::max( 1.e-16, std::abs( y ) );
}
static Mesh box( V3 offset ) {
	Mesh mesh;
	// 30 x 20 x 10 cm. Every corner split between all incident faces.
	unsigned list[] = { 0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6, 0, 1, 5, 0, 5, 4,
						2, 6, 7, 2, 7, 3, 0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5 };
	for ( auto v : list ) {
		V3 p = offset + V3{ v & 1 ? 30.f : 0.f, v & 2 ? 20.f : 0.f, v & 4 ? 10.f : 0.f };
		mesh.indices.push_back( uint32_t( mesh.vertices.size() ) );
		Vertex a{};
		a.p.xyz = p;
		mesh.vertices.push_back( a );
	}
	return mesh;
}
static void boxTest() {
	unsigned rejected = 0;
	auto invalid = [&]( auto fn ) {
		try {
			fn();
		} catch ( const std::invalid_argument& ) {
			++rejected;
			return;
		}
		throw std::runtime_error( "Expected invalid part" );
	};
	for ( auto v : { V3{}, V3{ -12500, 11100, 234 }, V3{ 100000, 40000, -3300 } } ) {
		auto mesh = box( v );
		const auto p = measure( mesh, mesh.indices );
		D3 centre = D3{ v.x + 15., v.y + 10., v.z + 5. } * .01;
		require( near( p.volumeM3, .006 ) && near( p.areaM2, .22 ) && near( p.massKg( 800 ), 4.8 ) );
		require( simd_length( p.centreM - centre ) < 1.e-10 );
		require( simd_length( p.productM2 ) < 1.e-10 );
		require( near( p.inertiaKgM2( 800, centre, D3{ 0, 0, 1 } ), 4.8 * ( .09 + .04 ) / 12. ) );
		require( near( p.inertiaKgM2( 800, centre + D3{ 0, .3, 0 }, D3{ 0, 0, 5 } ),
					   4.8 * ( ( .09 + .04 ) / 12. + .09 ) ) );
		auto hole = mesh;
		hole.indices.resize( hole.indices.size() - 3 );
		invalid( [&] { (void)measure( hole, hole.indices ); } );
		auto doubleFace = mesh;
		doubleFace.indices.insert( doubleFace.indices.end(), { 0, 1, 2, 0, 2, 1 } );
		invalid( [&] { (void)measure( doubleFace, doubleFace.indices ); } );
		auto wedge = mesh;
		wedge.vertices[0].p.y -= .125f;
		invalid( [&] { (void)measure( wedge, wedge.indices ); } );
		std::reverse( mesh.indices.begin(), mesh.indices.end() );
		invalid( [&] { (void)measure( mesh, mesh.indices ); } );
		invalid( [&] { (void)p.massKg( -1. ); } );
		invalid( [&] { (void)p.inertiaKgM2( 1., centre, D3{} ); } );
		invalid( [&] {
			mesh.vertices[0].p.x = NAN;
			(void)measure( mesh, mesh.indices );
		} );
	}
	std::printf( "Three translations. %u bad specimens rejected.\n", rejected );
}
int main() {
	boxTest();
}
