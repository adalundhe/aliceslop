#include "Game/Combat/SurfaceSweep.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
using namespace orra;
using namespace orra::combat;
namespace {
using MeshData = StrikingSkin;
void require( bool ok, const char* issue ) {
	if ( !ok )
		throw std::logic_error( issue );
}
void face( MeshData& mesh, V3 p, V3 q, V3 r, uint32_t corner ) {
	const auto i = uint32_t( mesh.size() );
	for ( V3 v : { p, q, r } ) {
		Vertex point{};
		point.p = simd_make_float4( v, 1.f );
		mesh.points.push_back( point );
	}
	mesh.faces.push_back( { { i, i + 1, i + 2 }, corner } );
}
VertexMotion moving( V3 p, V3 travel ) {
	return { p, p + travel };
}
MovingBounds group( const MeshData& mesh, const SurfaceIndex::Cluster& g, V3 d ) {
	const auto& keys = mesh.index.keys;
	MovingBounds out( moving( mesh.bind( keys[g.first] ), d ) );
	for ( uint32_t i = 1; i < g.count; ++i )
		out.add( moving( mesh.bind( keys[g.first + i] ), d ) );
	return out;
}
void saturation() {
	MeshData a{}, b{};
	constexpr uint32_t total = 3073;
	for ( uint32_t id = 0; id < total; ++id ) {
		face( a, V3{ -1, -1, 2 }, V3{ 1, -1, 2 }, V3{ 0, 1, 2 }, total - id );
		face( b, V3{ -.2f, -.2f, 0 }, V3{ .2f, -.2f, 0 }, V3{ 0, .2f, 0 }, id );
	}
	a.index.fit( a.faces, a );
	b.index.fit( b.faces, b );
	SurfaceSweep sweep;
	SurfaceSweep::Room room;
	room.include( a );
	sweep.bind( room, b );
	const V3 d{ 0, 0, -4 };
	auto ask = [&]( bool deny ) {
		return sweep.first(
			a, b, 0.f, 1.f, [&]( const auto& g ) { return group( a, g, d ); },
			[&]( const auto& g ) { return group( b, g, V3{} ); },
			[&]( const Vertex& v ) { return moving( v.p.xyz, d ); },
			[&]( uint32_t i ) { return moving( b.bind( i ), V3{} ); },
			[&]( const auto& f ) { return !deny && ( f.first == 1 || f.first == 999 || f.first == 3015 ); } );
	};
	// All boxes coincide. The earliest pair is at the end of the sender
	// frontier. Leaving an unresolved parent out loses its material ID.
	const auto p = ask( false );
	const auto isolated = sweep;
	require( isolated.ready( room, b ) && !isolated.sourceCount() && !isolated.targetCount(),
			 "Replay copied stale posed scratch or lost its reserve" );
	require( p.hit.fraction == .5f && p.sourceCorner == 1 && p.targetCorner == 0,
			 "Bounded work queue discarded a tied material pair" );
	require( !ask( true ).arrived(), "Commit from stale packet" );
}
void trials() {
	SurfaceSweep sweep;
	MeshData a{}, b{};
	// Both ends outside and all original corners far from any receiver.
	// Only the moving interior touches. Competing coincident surfaces
	// retain their own original index and material identity.
	for ( uint32_t id : { 97u, 11u, 75u } )
		face( a, V3{ -140, -128, 5 }, V3{ 140, -128, 5 }, V3{ 0, 161, 5 }, id );
	for ( uint32_t id : { 68u, 3u } )
		face( b, V3{ -.25f, -.2f, 0 }, V3{ .25f, -.2f, 0 }, V3{ 0, .2f, 0 }, id );
	// Force at least three levels of top-level partition on both sides,
	// with disjoint subtrees and a shared vertex across the partition.
	for ( uint32_t i = 0; i < 3901; ++i ) {
		const float k = 300.f + i;
		face( a, V3{ k, 0, 5 }, V3{ k, 1, 5 }, V3{ k + 1, 0, 5 }, 200 + i );
		face( b, V3{ -k, 0, 0 }, V3{ -k, 1, 0 }, V3{ -k - 1, 0, 0 }, 200 + i );
	}
	for ( auto mesh : { &a, &b } ) {
		mesh->faces.push_back( { { 0, 1, 2 }, 99u } );
		mesh->index.fit( mesh->faces, *mesh );
		require( mesh->index.clusters.size() >= 8, "Missing coarse branches" );
	}
	SurfaceSweep::Room room;
	room.include( a );
	sweep.bind( room, b );
	auto query = [&]( float since, float through, V3 d, V3 e, bool deny = false ) {
		return sweep.first(
			a, b, since, through, [&]( const auto& g ) { return group( a, g, d ); },
			[&]( const auto& g ) { return group( b, g, e ); },
			[&]( const Vertex& p ) { return moving( p.p.xyz, d ); },
			[&]( uint32_t i ) { return moving( b.bind( i ), e ); },
			[&]( const auto& f ) { return !deny || f.first != 11; } );
	};
	const V3 d{ 0, 0, -5 }, e{ 0, 0, 1 };
	const auto winner = query( 0, 1, d, e );
	require( winner.arrived() && winner.sourceCorner == 11 && winner.targetCorner == 3, "Unstable tie" );
	require( std::abs( winner.hit.fraction - 5.f / 6.f ) < .000001f, "Triangle interior tunneled" );
	require( sweep.sourceCount() < a.size() / 3 && sweep.targetCount() < b.size() / 3,
			 "Inactive vertices posed" );
	const size_t source = sweep.sourceCount(), target = sweep.targetCount();
	require( !query( 0, .8f, d, e ).arrived(), "Contact after deadline" );
	require( !query( .84f, 1, d, e ).arrived(), "Contact before opening" );
	require( !query( 0, 1, d, d ).arrived(), "Common translation awarded an impact" );
	require( !sweep.sourceCount() && !sweep.targetCount(), "Separated pair retained stale active keys" );
	for ( unsigned i = 0; i < 64; ++i ) {
		const auto pair = query( .5f, 1, d, e, bool( i % 2 ) );
		require( pair.arrived() && pair.sourceCorner == ( i % 2 ? 75u : 11u ) && pair.targetCorner == 3 &&
					 std::abs( pair.hit.fraction - 5.f / 6.f ) < .000001f,
				 "Eligibility, time remapping or replay changed" );
		const auto x = weighted( sweep.sourcePose( a.faces[pair.sending] ), pair.hit.source );
		const auto y = weighted( sweep.targetPose( b.faces[pair.receiving] ), pair.hit.target );
		require( simd_length( ( x.from - y.from ) +
							  pair.hit.fraction * ( ( x.to - x.from ) - ( y.to - y.from ) ) ) < .0001f,
				 "Original material features separated at entry" );
	}
	std::printf( "Subtree sweep, retained source %zu/%zu receiver %zu/%zu. 64 stable repeats.\n", source,
				 a.size(), target, b.size() );
}
} // namespace
int main() {
	trials();
	saturation();
}
