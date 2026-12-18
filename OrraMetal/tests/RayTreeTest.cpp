#include "Game/Lighting/Rays/StreetTree.hpp"
#include <cassert>
#include <cstdio>

namespace {
using namespace orra;
using namespace orra::rays;

void fail( StreetTree& tree, const Mesh& mesh ) {
	try {
		tree.build( { mesh.vertices, mesh.indices } );
		assert( false && "Invalid geometry accepted" );
	} catch ( const std::logic_error& ) {
	}
}

// Visit both children of every node independently of the GPU's escape
// loop. Every source triangle must occur once and fit its ancestor slabs.
uint32_t walk( const StreetTree& tree, Geometry mesh, uint32_t i, std::vector<bool>& seen ) {
	const Node& node = tree.nodes.at( i );
	assert( node.end > i && node.end <= tree.nodes.size() );
	if ( !node.leaf ) {
		uint32_t left = i + 1;
		uint32_t right = walk( tree, mesh, left, seen );
		assert( walk( tree, mesh, right, seen ) == node.end );
		for ( uint32_t child : { left, right } )
			for ( int axis = 0; axis < 3; ++axis ) {
				assert( node.low[axis] <= tree.nodes[child].low[axis] );
				assert( node.high[axis] >= tree.nodes[child].high[axis] );
			}
	} else {
		assert( node.end == i + 1 && ( node.leaf & 15 ) > 0 && ( node.leaf & 15 ) <= 4 );
		for ( uint32_t j = 0; j < ( node.leaf & 15 ); ++j ) {
			uint32_t primitive = tree.primitives.at( ( node.leaf >> 4 ) + j );
			assert( !seen.at( primitive ) );
			seen[primitive] = true;
			for ( uint32_t k = 0; k < 3; ++k ) {
				V3 p = mesh.point( primitive * 3 + k );
				for ( int axis = 0; axis < 3; ++axis )
					assert( node.low[axis] <= p[axis] && node.high[axis] >= p[axis] );
			}
		}
	}
	return node.end;
}

void check( StreetTree& tree, const Mesh& mesh ) {
	Geometry geometry{ mesh.vertices, mesh.indices };
	tree.build( geometry );
	std::vector<bool> seen( geometry.triangles() );
	assert( walk( tree, geometry, 0, seen ) == tree.nodes.size() );
	assert( std::all_of( seen.begin(), seen.end(), []( bool b ) { return b; } ) );
}
} // namespace

int main() {
	StreetTree tree;
	Mesh mesh;
	fail( tree, mesh );
	for ( int i = 0; i < 1027; ++i ) {
		float x = float( ( i * 247 ) % 89 ) - 30.f;
		float y = float( ( i * 59 ) % 597 );
		for ( V4 p : { V4{ x, y, 2, 45 }, V4{ x + .44f, y, 2, 45 }, V4{ x, y + .11f, 2, 45 } } ) {
			mesh.indices.push_back( uint32_t( mesh.vertices.size() ) );
			mesh.vertices.push_back( Vertex{ p, { 0, 0, 1, .2f }, { 1, .5f, .2f, 3 }, {} } );
		}
	}
	check( tree, mesh );
	for ( auto& i : mesh.indices )
		i %= 3;
	check( tree, mesh );
	// Equal boxes may have different winding, diagonal or material.
	// The order is local to the tree. The original span must survive.
	Mesh quads;
	for ( unsigned i = 0; i < 315; ++i ) {
		float x = std::ldexp( 1.f, int( i % 48 ) - 12 );
		const auto base = uint32_t( quads.vertices.size() );
		for ( V3 p : { V3{ x, -1, 0 }, V3{ x, 1, 0 }, V3{ x + .1f, 1, .12f }, V3{ x + .1f, -1, .12f } } )
			quads.vertices.push_back(
				Vertex{ simd_make_float4( p, 43 ), { 0, 0, 1, .2f }, { 1, .1f, .5f, 0 }, {} } );
		for ( unsigned j : { 0u, 1u, 2u, 2u, 3u, 0u } )
			quads.indices.push_back( base + j );
	}
	auto saved = quads.indices;
	check( tree, quads );
	auto sequence = tree.primitives;
	check( tree, quads );
	assert( sequence == tree.primitives && quads.indices == saved );
	mesh.indices.resize( 3 );
	check( tree, mesh );
	mesh.indices[2] = uint32_t( mesh.vertices.size() );
	fail( tree, mesh );
	mesh.indices[2] = 2;
	mesh.vertices[1].p.x = NAN;
	fail( tree, mesh );
	mesh.vertices[1].p.x = 1.f;
	mesh.indices.pop_back();
	fail( tree, mesh );
	std::puts( "Street BVH ancestry, permutation, coincident triangles and invalid inputs passed" );
}
