// Build with -IOrraMetal and OrraMetal/City.cpp from the project root.
#include "Game/Visibility/Skyline.hpp"
#include <bit>
#include <cassert>
#include <cstdio>
#include <set>

using namespace orra;
namespace {
using Batch = std::shared_ptr<const Mesh>;
using Horizon = Skyline<Batch>;
using List = std::vector<uint64_t>;

// Hash each triangle independently in world space, including every original
// attribute. Sorted multisets expose extra cells as well as omitted ones.
uint64_t triangle( const Mesh& mesh, size_t at, V3 base ) {
	uint64_t hash = 14695981039346656037ull;
	for ( size_t i = at; i < at + 3; ++i ) {
		auto v = mesh.vertices.at( mesh.indices.at( i ) );
		v.p.xyz += base;
		for ( V4 row : { v.p, v.n, v.c, v.uv } )
			for ( int k = 0; k < 4; ++k )
				hash = ( hash ^ std::bit_cast<uint32_t>( row[k] ) ) * 1099511628211ull;
	}
	return hash;
}
List expected( const City& city, V3 origin ) {
	List list;
	std::set<std::pair<int, int>> occupied;
	for ( const auto& p : city.parcels() )
		occupied.emplace( p.x, p.y );
	const int x0 = int( std::floor( origin.x / Horizon::pageCm ) ) * Horizon::pageSide;
	const int y0 = int( std::floor( origin.y / Horizon::pageCm ) ) * Horizon::pageSide;
	const int inner = Horizon::radius * Horizon::pageSide;
	const int outer = inner + Horizon::pageSide;
	Mesh mesh;
	for ( int y = std::max( -150, y0 - inner ); y < std::min( 150, y0 + outer ); ++y )
		for ( int x = std::max( -200, x0 - inner ); x < std::min( 200, x0 + outer ); ++x ) {
			if ( occupied.contains( { x, y } ) )
				continue;
			mesh.vertices.clear();
			mesh.indices.clear();
			City::appendSkyline( mesh, x, y );
			for ( size_t j = 0; j < mesh.indices.size(); j += 3 )
				list.push_back( triangle( mesh, j, {} ) );
		}
	std::sort( list.begin(), list.end() );
	return list;
}
struct Capture {
	List triangles, hits;
	unsigned draws = 0;
	float reach = 0;
	Capture( const Horizon& sky, V3 origin, M4 clip, bool all ) {
		sky.submit( Visibility( clip ), origin, all,
					[&]( const Batch& batch, V3 delta, uint32_t first, uint32_t count ) {
						assert( batch && count && first % 3 == 0 && count % 3 == 0 &&
								first + count <= batch->indices.size() );
						++draws;
						for ( size_t j = first; j < first + count; j += 3 ) {
							const auto hash = triangle( *batch, j, delta + origin );
							triangles.push_back( hash );
							unsigned common = 63;
							for ( size_t i = j; i < j + 3; ++i ) {
								const V3 p = batch->vertices.at( batch->indices.at( i ) ).p.xyz + delta;
								const V4 q = simd_mul( clip, simd_make_float4( p, 1.f ) );
								const unsigned outside = ( q.x < -q.w ) | ( q.x > q.w ) << 1 |
														 ( q.y < -q.w ) << 2 | ( q.y > q.w ) << 3 |
														 ( q.z < 0 ) << 4 | ( q.z > q.w ) << 5;
								common &= outside;
								if ( !outside )
									reach = std::max( reach, p.x );
							}
							if ( !common )
								hits.push_back( hash );
						}
					} );
		std::sort( triangles.begin(), triangles.end() );
		std::sort( hits.begin(), hits.end() );
	}
};
struct District {
	City city;
	Horizon sky;
	V3 origin{};
	size_t bytes = 0, uploads = 0;
	void move( V3 pos, bool fail = false ) {
		constexpr float half = City::block * .5f;
		assert( city.stream( pos ) );
		const V3 next{ std::round( pos.x / half ) * half, std::round( pos.y / half ) * half, 0 };
		const auto lamps = city.lights;
		const auto pupil = city.gasAtEye( pos + V3{ 6, 0, 155 }, { 1, 0, 0 } );
		const auto boom = city.camera( pos + V3{ 0, 0, 150 }, pos + V3{ 700, 110, 175 } );
		uploads = bytes = 0;
		sky.stream( next, city.parcels(), [&]( const Mesh& m ) {
			if ( ++uploads == 3 && fail )
				throw std::runtime_error( "interrupted upload" );
			bytes += m.vertices.size() * sizeof( Vertex ) + m.indices.size() * sizeof( uint32_t );
			return std::make_shared<const Mesh>( m );
		} );
		origin = next;
		assert( lamps.size() == city.lights.size() );
		for ( size_t i = 0; i < lamps.size(); ++i )
			assert( simd_equal( lamps[i], city.lights[i] ) );
		assert( city.gasAtEye( pos + V3{ 6, 0, 155 }, { 1, 0, 0 } ) == pupil );
		assert( simd_equal( city.camera( pos + V3{ 0, 0, 150 }, pos + V3{ 700, 110, 175 } ), boom ) );
	}
	List verify() const {
		// Camera looking east at street level with 2 cm / 1 km reversed depth.
		const float q = -2.f / 99998.f;
		const M4 clip = simd_transpose( simd_matrix( V4{ 0, 1.65f, 0, 0 }, V4{ 0, 0, 3, -450 },
													 V4{ q, 0, 0, -100000.f * q }, V4{ 1, 0, 0, 0 } ) );
		const Capture all( sky, origin, clip, true ), camera( sky, origin, clip, false );
		assert( all.triangles.size() * 3 == sky.indexCount() );
		assert( all.triangles == expected( city, origin ) );
		assert( all.hits == camera.hits && camera.triangles.size() < all.triangles.size() );
		printf( "(%.0f %.0f) %zu pages, %zu bytes, %zu/%zu triangles, %u draws, reach %.1f m\n", origin.x,
				origin.y, uploads, bytes, camera.triangles.size(), all.triangles.size(), camera.draws,
				camera.reach / 100.f );
		if ( simd_equal( origin, V3{} ) ) {
			assert( camera.reach > 70000.f );
			// A small independent projector pointing down west of the eye
			// admits movers' offscreen surroundings, never the local overlap.
			auto scene = simd_matrix( V4{ .0005f, 0, 0, 0 }, V4{ 0, .0005f, 0, 0 }, V4{ 0, 0, .0001f, 0 },
									  V4{ 0, 0, .2f, 1 } );
			assert( !Capture( sky, origin, scene, false ).draws );
			scene.columns[3].x = 22.f;
			const Capture light( sky, origin, scene, false );
			assert( !light.hits.empty() && light.hits == Capture( sky, origin, scene, true ).hits );
			for ( auto t : light.hits )
				assert( !std::binary_search( camera.hits.begin(), camera.hits.end(), t ) );
		}
		return all.triangles;
	}
};
} // namespace

int main() {
	District scene;
	scene.move( {} );
	const auto original = scene.verify();
	assert( scene.uploads == 49 );
	scene.move( { 1251, 0, 0 } );
	assert( scene.uploads == 0 && scene.verify() != original );
	scene.move( { 23749, 0, 0 } );
	const auto west = scene.verify();
	assert( scene.uploads == 0 );
	scene.move( { 23751, 0, 0 } );
	assert( scene.uploads == 7 && scene.verify() != west );
	scene.move( { 23749, 0, 0 } );
	assert( !scene.uploads && scene.verify() == west );
	scene.move( {} );
	assert( !scene.uploads && scene.verify() == original );
	District replay = scene;
	try {
		replay.move( { -750000, 550000, 0 }, true );
		assert( false );
	} catch ( const std::runtime_error& ) {
		assert( replay.uploads == 3 &&
				Capture( replay.sky, {}, matrix_identity_float4x4, true ).triangles == original );
	}
	for ( V3 p : { V3{ -751251, 550000, 0 }, V3{ 750000, -550000, 0 }, V3{ -999944, 749944, 0 },
				   V3{ 999944, -749944, 0 } } ) {
		replay.move( p );
		assert( replay.verify() != original );
	}
	assert( scene.verify() == original );
	auto bad = std::vector<City::Parcel>( scene.city.parcels().begin(), scene.city.parcels().end() );
	bad.push_back( bad.front() );
	try {
		scene.sky.stream( {}, bad, []( const Mesh& ) { return Batch{}; } );
		assert( false );
	} catch ( const std::logic_error& ) {
		assert( scene.verify() == original );
	}
}
