// Link with the same encounter objects as CastTest and -lz. Run from the project root.
#include "Game/Visibility/CasterBounds.hpp"
#include "Game/City/City.hpp"
#include "Game/Runtime/LightGrid.hpp"
#include <cassert>
#include <cstdio>

using namespace orra;
namespace {
M4 transform( V3 pos, float yaw ) {
	const float c = std::cos( yaw ), s = std::sin( yaw );
	return simd_matrix( V4{ c, s, 0, 0 }, V4{ -s, c, 0, 0 }, V4{ 0, 0, 1, 0 }, simd_make_float4( pos, 1.f ) );
}
M4 perspective( V3 source, V3 target, float scale, float near, float far ) {
	const V3 forward = simd_normalize( target - source );
	const V3 right = simd_normalize( simd_cross( V3{ 0, 0, 1 }, forward ) );
	auto row = [&]( V3 v ) { return simd_make_float4( v, -simd_dot( v, source ) ); };
	auto depth = row( forward ) * ( -near / ( far - near ) );
	depth.w += near * far / ( far - near );
	return simd_transpose( simd_matrix( row( right ) * scale, row( simd_cross( forward, right ) ) * scale,
										depth, row( forward ) ) );
}
M4 moon( V3 centre, float span, float resolution ) {
	const V3 light = simd_normalize( V3{ .43f, .28f, .85f } );
	const V3 side = simd_normalize( simd_cross( V3{ 0, 0, 1 }, -light ) );
	auto row = [&]( V3 v ) {
		const float pixel = span / resolution;
		const float snapped = std::round( simd_dot( v, centre ) / pixel ) * pixel;
		return simd_make_float4( v, -snapped ) * ( 2.f / span );
	};
	return simd_transpose( simd_matrix( row( side ), row( simd_cross( -light, side ) ),
										simd_make_float4( light, 3600.f - simd_dot( light, centre ) ) / 8400.f,
										V4{ 0, 0, 0, 1 } ) );
}
struct Count {
	size_t draws = 0, skipped = 0, triangles = 0, omitted = 0;
	bool check( const CasterBounds& bounds, const Mesh& mesh, const Actor& a, M4 model, M4 clip ) {
		// The unculled submission must issue the entire draw. To omit it,
		// every original vertex must fail at least one common plane using
		// the separate matrix products and homogeneous coordinates of Metal.
		const uint32_t indices = uint32_t( mesh.indices.size() );
		assert( bounds.keep( a, 0.f, model, clip, indices, true ) );
		++draws;
		triangles += a.count / 3;
		if ( bounds.keep( a, 0.f, model, clip, indices, false ) )
			return true;
		assert( a.action == -1 );
		unsigned mask = 63;
		for ( size_t i = a.start; i < a.start + a.count; ++i ) {
			const V3 v = mesh.vertices.at( mesh.indices.at( i ) ).p.xyz;
			const V4 p = simd_mul( clip, simd_mul( model, simd_make_float4( v, 1.f ) ) );
			mask &= ( p.x < -p.w ) | ( p.x > p.w ) << 1 | ( p.y < -p.w ) << 2 | ( p.y > p.w ) << 3 |
					( p.z < 0 ) << 4 | ( p.z > p.w ) << 5;
		}
		assert( mask );
		++skipped;
		omitted += a.count / 3;
		return false;
	}
};

void boundaries() {
	// Long, offset geometry. Only the last triangle enters the light.
	Mesh mesh;
	for ( V3 v : { V3{ 17, 2, .5f }, V3{ 20, 3, .5f }, V3{ 19, 4, .5f }, V3{ -6, -6, .5f }, V3{ 6, -6, .5f },
				   V3{ 0, 6, .5f } } )
		mesh.vertices.push_back( { simd_make_float4( v, 39.f ), {}, {}, {} } );
	for ( size_t i = 0; i < 4 * 4096; ++i )
		mesh.indices.insert( mesh.indices.end(), { 0, 1, 2 } );
	mesh.indices.insert( mesh.indices.end(), { 3, 4, 5 } );
	const uint32_t n = uint32_t( mesh.indices.size() );
	const auto I = matrix_identity_float4x4;
	Actor a{};
	a.count = n - 3;
	CasterBounds bounds;
	assert( bounds.keep( a, 0.f, I, I, n, false ) );
	bounds.build( mesh );
	Count tally;
	for ( float angle : { -.923f, .637f, 2.17f, -2.38f } ) {
		const auto model = transform( {}, angle );
		assert( !tally.check( bounds, mesh, a, model, I ) );
		Actor spans = a;
		spans.start = 4095 * 3;
		spans.count = n - spans.start;
		assert( tally.check( bounds, mesh, spans, model, I ) );
		spans.start = n - 3;
		spans.count = 3;
		assert( tally.check( bounds, mesh, spans, model, I ) );
		const V3 pivot = simd_mul( model, V4{ 17, 2, .5f, 1 } ).xyz;
		assert( tally.check( bounds, mesh, a, transform( -pivot, angle ), I ) );
	}
	const auto back = transform( V3{ -760, -51, -8 }, .67f );
	assert( !tally.check( bounds, mesh, a, back, perspective( {}, V3{ 1, 0, 0 }, 1.5f, 2, 100000 ) ) );
	assert( tally.check( bounds, mesh, a, back, moon( back.columns[3].xyz, 144, 768 ) ) );
	assert( bounds.keep( a, .32f, back, I, n, false ) );
	assert( bounds.keep( a, 0.f, back, I, n - 3, false ) );
	for ( int action : { -2, 0, 21, 23, WidowAction, 100 } ) {
		a.action = action;
		assert( bounds.keep( a, 0.f, back, I, n, false ) );
	}
	a.action = -1;
	for ( uint32_t first : { 1u, n, UINT32_MAX } ) {
		a.start = first;
		assert( bounds.keep( a, 0.f, back, I, n, false ) );
	}
	a.start = 0;
	mesh.indices.back() = UINT32_MAX;
	try {
		bounds.build( mesh );
		assert( false );
	} catch ( const std::out_of_range& ) {
	}
	assert( bounds.keep( a, 0.f, back, I, n, false ) );
	mesh.indices.back() = 5;
	mesh.vertices[0].p.x = std::numeric_limits<float>::quiet_NaN();
	try {
		bounds.build( mesh );
		assert( false );
	} catch ( const std::invalid_argument& ) {
	}
}

void departure( Cast& cast, City& city, const CasterBounds& bounds ) {
	cast.setReview( true );
	const auto feet = Cast::sight( Cast::bellWidow );
	city.stream( feet );
	constexpr float tick = 1.f / 120;
	for ( int i = 0; i < 2; ++i ) {
		for ( int j = 0; j < 140; ++j )
			cast.step( tick, feet, city );
		assert( cast.interact( feet ) );
	}
	const auto n = uint32_t( cast.mesh.indices.size() );
	const M4 distant = transform( V3{ -1340, -1870, -55 }, .771f );
	for ( int i = 0; i < Cast::afterimageTicks; ++i ) {
		const auto* echo = cast.afterimage();
		assert( echo &&
				bounds.keep( echo->actor, echo->elapsed, distant, matrix_identity_float4x4, n, false ) );
		const auto alias = std::find_if( cast.visible.begin(), cast.visible.end(), [&]( const auto& a ) {
			return a.start == echo->actor.start && a.count == echo->actor.count &&
				   a.instance != echo->actor.instance;
		} );
		assert( alias != cast.visible.end() &&
				!bounds.keep( *alias, 0, distant, matrix_identity_float4x4, n, false ) );
		cast.step( tick, feet, city );
	}
	assert( !cast.afterimage() );
	cast.setReview( false );
}
} // namespace

int main() {
	boundaries();
	City city;
	Cast cast;
	cast.load();
	CasterBounds bounds;
	bounds.build( cast.mesh );
	cast.setReview( true );
	Count passes[6]{};
	for ( int site = -1; site < Cast::encounters; ++site ) {
		const V3 feet = site < 0 ? V3{} : Cast::sight( site );
		const V3 origin = V3{ std::round( feet.x / 2500 ), std::round( feet.y / 2500 ), 0 } * 2500;
		const V3 receiver = feet - origin + V3{ 0, 0, 150 };
		city.stream( feet );
		cast.step( 0, feet, city );
		const auto before = cast.digest();
		const LampPair lamps( city.lights, origin, receiver );
		auto check = [&]( unsigned slot, M4 clip ) {
			for ( const Actor& a : cast.visible )
				passes[slot].check( bounds, cast.mesh, a, transform( a.pos - origin, a.yaw ), clip );
		};
		for ( int k = 0; k < 2; ++k )
			if ( lamps.weight[k] > 0.f )
				check( k, perspective( lamps.lights[k].xyz, receiver, .96f, 52.f, 2800.f ) );
		check( 2, moon( receiver, 5600, 2048 ) );
		check( 3, moon( receiver, 144, 768 ) );
		if ( city.hasWindow() ) {
			const auto& pane = city.window();
			const V3 source = pane.source() - origin;
			check( 4, perspective( source, pane.aim() - origin, pane.scale, pane.nearPlane, WindowFarCm ) );
			const float distance = simd_distance( source, receiver );
			if ( source.y > receiver.y && distance > pane.nearPlane && distance < WindowReachCm + 144.f )
				check( 5, perspective( source, receiver, 2.f * distance / 144, pane.nearPlane, WindowFarCm ) );
		}
		assert( before == cast.digest() );
	}
	const char* names[] = { "lamp", "opposing", "moon", "near moon", "pane", "near pane" };
	for ( size_t i = 0; i < std::size( passes ); ++i ) {
		const auto& p = passes[i];
		printf( "%s omitted %zu/%zu cast draws, %zu/%zu triangles\n", names[i], p.skipped, p.draws, p.omitted,
				p.triangles );
	}
	assert( passes[2].draws && passes[2].skipped < passes[2].draws );
	assert( passes[3].skipped && passes[3].skipped < passes[3].draws );
	cast.setReview( false );
	departure( cast, city, bounds );
}
