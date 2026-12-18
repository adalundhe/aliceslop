// Standalone C++20 fixture. Run from a checkout with its actual OSS1
// or give the path as argv[1]. No film, save files or GPU required.
#include "Game/Enemies/CourtRig.hpp"
#include "Game/Enemies/CourtSurface.hpp"
#include <cstdio>
#include <limits>
#include <source_location>
using namespace orra;
namespace {
constexpr float tick = 1.f / 120.f;
void demand( bool condition, const char* reason, std::source_location line = std::source_location::current() ) {
	if ( !condition )
		throw std::runtime_error( std::to_string( line.line() ) + " " + reason );
}
template <class Action> void reject( Action fn, const char* reason ) {
	try {
		fn();
	} catch ( const std::invalid_argument& ) {
		return;
	} catch ( const std::runtime_error& ) {
		return;
	}
	demand( false, reason );
}
float frame( int i ) {
	const float age = float( i ) / 120.f;
	return std::clamp( age < 2.08f ? .65f * age / 2.08f : .65f + .35f * ( age - 2.08f ) / 1.07f, 0.f, 1.f );
}
void negatives( Mesh& mesh ) {
	const float nan = std::numeric_limits<float>::quiet_NaN();
	const float infinity = std::numeric_limits<float>::infinity();
	CourtDrive drive;
	const auto start = drive.digest();
	drive.step( 0, .654f, 1, false );
	demand( drive.digest() == start, "zero duration changes state" );
	for ( float bad : { nan, infinity, -1.f, 1.01f } ) {
		reject( [&] { drive.step( bad, .4f, 0, false ); }, "accepted dt" );
		reject( [&] { drive.step( tick, bad, 0, false ); }, "accepted phase" );
		reject( [&] { drive.step( tick, .4f, bad, false ); }, "accepted effort" );
		reject( [&] { courtJoints( {}, .4f, bad ); }, "accepted terminal age" );
	}
	reject( [&] { courtJoints( { V4{}, V4{ 0, nan, 0, 0 } }, .6f ); }, "accepted corrupt drag" );
	demand( start == drive.digest(), "invalid input advanced drive" );
	const auto nv = mesh.vertices.size(), ni = mesh.indices.size();
	auto validate = [&] { court::validateCourt( mesh.vertices.data(), nv, mesh.indices.data(), ni ); };
	reject( [&] { court::appendCourt( mesh, "" ); }, "allowed empty path" );
	demand( mesh.vertices.size() == nv && mesh.indices.size() == ni, "lost existing mesh" );
	auto& first = mesh.indices[0];
	const auto old = first;
	first = uint32_t( nv );
	reject( validate, "accepted index outside sculpture" );
	first = mesh.indices[1];
	reject( validate, "accepted repeated index" );
	first = old;
	auto& eye = mesh.vertices[old];
	const auto original = eye;
	eye.n.x = nan;
	reject( validate, "accepted corrupt normal" );
	eye = original;
	eye.uv.w = 31.f;
	reject( validate, "accepted link outside palette" );
	eye = original;
	// Drop all indexed tooth faces without changing the vertex array
	// or its counts. The resulting unreferenced drive must be rejected.
	auto altered = mesh.indices;
	unsigned dropped = 0;
	for ( size_t j = 0; j < ni; j += 3 ) {
		const auto& v = mesh.vertices[altered[j]];
		if ( v.uv.w == 9 && v.uv.y == 112 ) {
			std::copy_n( mesh.indices.begin(), 3, altered.begin() + j );
			++dropped;
		}
	}
	demand( dropped > 0, "rack test did not remove any teeth" );
	reject( [&] { court::validateCourt( mesh.vertices.data(), nv, altered.data(), ni ); },
			"accepted unindexed rack" );
	auto coil = std::find_if( mesh.vertices.begin(), mesh.vertices.end(), []( const Vertex& v ) {
		return v.uv.w == 324 && v.uv.z > .43f && v.uv.z < .5f;
	} );
	demand( coil != mesh.vertices.end(), "no spiral midpoint" );
	const float alpha = coil->uv.z;
	coil->uv.z = 0.f;
	reject( validate, "accepted spring without travel" );
	coil->uv.z = alpha;
	validate();
}
void joints( BodyLoad load, float t, float terminal = 0.f ) {
	const auto pose = courtJoints( load, t, terminal );
	for ( int i = 0; i < 26; ++i )
		demand( std::abs( simd_length_squared( pose.link[i].rotation ) - 1.f ) < 3.e-5f,
				"non-unit bearing rotation" );
	auto point = [&]( int i, V3 p ) { return moveLink( p, pose.link[i], false ); };
	for ( int i = 0; i < 2; ++i ) {
		const float s = i ? -1.f : 1.f;
		const float h = pose.pad[i].front.w;
		demand( h > 96.f && h < 196.f, "knee rod pulled out or bottomed" );
		const int rod = 19 + 2 * i;
		const auto lo = point( rod, V3{ 58, 84.f * s, 39 } );
		const auto hi = point( rod + 1, V3{ -7, 79.f * s, 206 } );
		demand( simd_distance( lo, pose.pad[i].front.xyz ) < .001f &&
					simd_distance( hi, pose.pad[i].side.xyz ) < .001f,
				"knee pin detached" );
		const auto axis = moveLink( V3{ 0, 0, 1 }, pose.link[rod], true );
		demand( simd_distance( lo + axis * h, hi ) < .002f, "ram axes diverged" );
		const auto axle = point( 1, V3{ 58, 50.f * s, 24 } );
		demand( std::abs( axle.z - 24.f ) < .001f && std::abs( axle.y - 50.f * s ) < .001f,
				"leading support broken" );
	}
	demand( simd_distance( point( 3, V3{ 58, 0, 169 } ), point( 4, V3{ 0, 0, 145 } ) ) < .001f,
			"disconnected waist" );
	demand( simd_distance( point( 8, V3{ 0, 0, 310 } ), point( 4, V3{ 0, 0, 310 } ) ) < .001f,
			"disconnected cravat" );
	demand( simd_distance( point( 8, V3{ 0, 0, 386 } ), point( 5, V3{ 0, 0, 386 } ) ) < .001f,
			"disconnected skull" );
	for ( float h : { 382.f, 394.f, 405.f } ) {
		const V3 pin{ -18.5f, 13.7f, h };
		demand( simd_distance( point( 5, pin ), point( 24, pin ) ) < .001f, "temple pin tore out" );
	}
	for ( float u : { 0.f, 1.f } ) {
		const V3 q{ 45.5f, 5.9f, 207.f + 82.f * u };
		const auto spring = courtPoint( q, V4{ 0, 110, u, 324 }, pose, false );
		demand( simd_distance( spring, point( u > 0 ? 9 : 4, q ) ) < .001f, "spring seat lifted" );
	}
}
void geometry( const Mesh& mesh, BodyLoad load, float t, float terminal = 0.f ) {
	const auto pose = courtJoints( load, t, terminal );
	float floor = 1.e6f, cheek = 1.e6f, reach = -1.e6f, front = 1.e6f, rear = 1.e6f;
	unsigned patch = 0;
	int lowPart = -1;
	for ( const auto& v : mesh.vertices ) {
		const auto q = courtPoint( v.p.xyz, v.uv, pose, false );
		const auto n = courtPoint( v.n.xyz, v.uv, pose, true );
		const int part = int( v.uv.w ) & 31;
		demand( std::isfinite( simd_length_squared( q ) ) && std::abs( simd_length_squared( n ) - 1 ) < .00005f,
				"invalid final position or normal" );
		if ( q.z < floor ) {
			floor = q.z;
			lowPart = part;
		}
		if ( part == 1 )
			front = std::min( front, q.z );
		if ( part == 2 )
			rear = std::min( rear, q.z );
		if ( part == 5 || part == 24 ) {
			reach = std::max( reach, q.x );
			if ( v.uv.y == 102 ) {
				cheek = std::min( cheek, q.z );
				patch += q.z <= .025f;
			}
		}
	}
	printf( "phase %.5f terminal %.2f, low %d at %.4f, cheek %.4f (%u), nose of cast %.3f cm\n", t, terminal,
			lowPart, floor, cheek, patch, reach );
	demand( floor >= -.003f && front < .031f && rear < .031f, "grounded geometry" );
	if ( t >= .65f && t <= .751f ) {
		demand( patch > 50 && cheek < .018f, "cheek misses stones" );
		demand( std::abs( reach - 640.f ) < .06f, "presented reach" );
	}
}
void cycle( const Mesh& mesh, float effort ) {
	CourtDrive a, replay;
	unsigned danger = 0;
	float opening = 0, peak = 0, high = 0, ramLow = 1000, ramHigh = 0;
	for ( int i = 0; i <= 378; ++i ) {
		const float t = frame( i );
		a.step( i ? tick : 0, t, effort, false );
		replay.step( i ? tick : 0, t, effort, false );
		demand( a.digest() == replay.digest(), "drive replay changed" );
		const BodyLoad load{ a.pressure(), a.strain() };
		joints( load, t );
		const auto pose = courtJoints( load, t );
		for ( const auto& side : pose.pad ) {
			ramLow = std::min( ramLow, side.front.w );
			ramHigh = std::max( ramHigh, side.front.w );
		}
		const V3 forehead{ 24.f, 10.f, 404.f };
		opening = std::max( opening, simd_distance( moveLink( forehead, pose.link[5], false ),
													moveLink( forehead, pose.link[24], false ) ) );
		peak = std::max( peak, load.pressure.x );
		high = std::max( high, load.pressure.z );
		danger += t >= .65f && t <= .751f;
		if ( t >= .65f && t <= .751f )
			demand( a.available() && a.committed(), "home position leaks into the held bow" );
		if ( !effort && ( i == 0 || i == 61 || i == 154 || i == 201 || i == 231 || ( i >= 247 && i <= 251 ) ||
						  i == 286 || i == 312 || i == 346 || i == 378 ) )
			geometry( mesh, load, t );
		if ( !effort && ( i == 115 || i == 230 || i == 277 || i == 320 ) ) {
			auto lost = a;
			for ( int k = 1; k <= 120; ++k ) {
				const float h = std::clamp( t + ( t >= .65f ? .35f : -.65f ) * tick * k / .52f, 0.f, 1.f );
				lost.step( tick, h, effort, true );
				joints( { lost.pressure(), lost.strain() }, h );
			}
			demand( lost.pressure().x < .005f && std::abs( lost.strain().x ) < .05f, "drive does not release" );
		}
		if ( !effort && i == 251 ) {
			auto seized = a;
			for ( int k = 1; k <= 96; ++k ) {
				seized.step( tick, 0, 0, true );
				BodyLoad jammed{ seized.pressure(), seized.strain() };
				const float age = float( k ) / 96.f;
				joints( jammed, t, age );
				if ( k == 96 )
					geometry( mesh, jammed, t, age );
			}
		}
	}
	printf( "effort %.1f, loaded %.3f, temple %.2f cm, held %u, rod %.3f..%.3f\n", effort, peak, opening,
			danger, ramLow, ramHigh );
	demand( peak > .98f && high > .9f && opening > 8 && danger > 0, "absent mechanical accent" );
}
} // namespace
int main( int argc, char** argv ) {
	Mesh mesh;
	court::appendCourt( mesh, argc > 1 ? argv[1] : court::source );
	negatives( mesh );
	cycle( mesh, 0.f );
	cycle( mesh, 1.f );
	for ( float t : { .65f, .751f } )
		geometry( mesh, {}, t );
	puts( "Courtier CPU fixture complete" );
}
